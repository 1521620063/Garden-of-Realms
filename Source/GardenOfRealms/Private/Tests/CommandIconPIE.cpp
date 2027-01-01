#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmEntity.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Tests/RealmWidgetTest.h"
#include "UI/RealmAbilityBar.h"
#include "UI/RealmBuildPreview.h"
#include "UI/RealmProductionBar.h"
#include "Widgets/Images/SImage.h"

namespace RealmCommandIconPIE
{
TAutoConsoleVariable<int32> Result(TEXT("Realm.CommandIconResult"), 0, TEXT("Last checked PIE seat plus one, zero on failure"));

template <typename T>
T* Panel(ARealmPlayerController& Player)
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(&Player, Widgets, T::StaticClass(), true);
	if (Widgets.Num() != 1 || Widgets[0]->GetOwningPlayer() != &Player || !Widgets[0]->GetCachedWidget())
	{
		return nullptr;
	}
	return Cast<T>(Widgets[0]);
}

// Read the live visible Slate subtree. Hidden tabs and inactive cards retain
// their widgets, and must never count as the current seat's command images.
struct FImages
{
	TArray<FString> Names;
	TSet<FString> Painted;

	bool Read(const TSharedRef<SWidget>& Widget, const FString& Code)
	{
		if (!Widget->GetVisibility().IsVisible())
		{
			return true;
		}
		if (Widget->GetType() == TEXT("SImage") && Widget->GetTag() == TEXT("RealmCommandIcon"))
		{
			const auto* Brush = StaticCastSharedRef<SImage>(Widget)->GetImage();
			const auto* Texture = Brush ? Brush->GetResourceObject() : nullptr;
			const FString Name = Texture ? Texture->GetFName().ToString() : TEXT("<missing>");
			// Unreal skips painting rows outside the scroll clip. Check layout for
			// every row, then require painted geometry for the selected and first rows.
			const auto Size = Widget->GetDesiredSize();
			const auto Actual = Widget->GetCachedGeometry().GetLocalSize();
			if (FMath::Abs(Actual.X - 32.f) < .1f && FMath::Abs(Actual.Y - 32.f) < .1f)
			{
				Painted.Add(Name);
			}
			if (!Name.StartsWith(Code + TEXT("_")) || !Name.EndsWith(TEXT("_Icon")) || Names.Contains(Name)
				|| (!Actual.IsNearlyZero() && !Painted.Contains(Name))
				|| FMath::Abs(Size.X - 32.f) > .1f || FMath::Abs(Size.Y - 32.f) > .1f)
			{
				UE_LOG(LogTemp, Error, TEXT("Realm icon PIE %s unexpected %s at %.2f x %.2f"), *Code, *Name, Size.X, Size.Y);
				return false;
			}
			Names.Add(Name);
		}
		auto* Children = Widget->GetChildren();
		for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
		{
			if (!Read(Children->GetChildAt(Index), Code))
			{
				return false;
			}
		}
		return true;
	}
};

bool Select(ARealmPlayerController& Player, const FString& Stage, FName Type)
{
	const auto* Registry = Player.GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->OwnedIds(Player.GetSeatId()))
	{
		const auto* Entity = Registry->Find(Id);
		if (!Entity || Entity->GetDefinitionId() != Type)
		{
			continue;
		}
		if (Stage == TEXT("Core"))
		{
			return Player.SelectFacility(Id);
		}
		const bool bClear = Stage == TEXT("Empty");
		FVector2D Pixel = FVector2D::ZeroVector;
		if ((!bClear || Player.GetSelectedIds() == TArray<uint32>{Id})
			&& Player.ProjectWorldLocationToScreen(Entity->GetActorLocation(), Pixel))
		{
			Player.SelectScreen(Pixel, Pixel, bClear, false);
			if (bClear ? Player.GetSelectedIds().IsEmpty() : Player.GetSelectedIds() == TArray<uint32>{Id})
			{
				return true;
			}
		}
	}
	return false;
}

bool Probe(ARealmPlayerController& Player, const FString& Action, const FString& Code)
{
	auto* Sidebar = Panel<URealmBuildPreview>(Player);
	auto* Production = Panel<URealmProductionBar>(Player);
	auto* Ability = Panel<URealmAbilityBar>(Player);
	if (!Sidebar || !Production || !Ability || Player.CivilizationCode() != Code)
	{
		return false;
	}
	FString Stage = Action;
	const bool bCheck = Stage.RemoveFromStart(TEXT("Check"));
	const bool bCore = Stage == TEXT("Core");
	const bool bWorker = Stage == TEXT("Worker");
	const bool bScout = Stage == TEXT("Scout");
	if (!bCore && !bWorker && !bScout && Stage != TEXT("Empty"))
	{
		return false;
	}
	const FName Type(*(Code + (bCore ? TEXT("_B01") : bWorker ? TEXT("_U01") : TEXT("_U02"))));
	const auto Right = Sidebar->GetCachedWidget().ToSharedRef();
	if (!bCheck)
	{
		const FName Tab(bWorker ? TEXT("TabSpecial") : bScout ? TEXT("TabGround") : TEXT("TabBase"));
		return Select(Player, Stage, Type) && ClickRosterButton(Right, Tab);
	}

	FImages Build, Lines, Skill;
	if (!Build.Read(Right, Code) || !Lines.Read(Production->GetCachedWidget().ToSharedRef(), Code)
		|| !Skill.Read(Ability->GetCachedWidget().ToSharedRef(), Code))
	{
		return false;
	}
	UE_LOG(LogTemp, Display, TEXT("Realm icon PIE %s %s sidebar [%s] production [%s] ability [%s]"),
		*Code, *Stage, *FString::Join(Build.Names, TEXT(",")), *FString::Join(Lines.Names, TEXT(",")), *FString::Join(Skill.Names, TEXT(",")));
	const auto Ids = Player.GetSelectedIds();
	const auto* Selected = Ids.Num() == 1 ? Player.GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Ids[0]) : nullptr;
	if (Stage == TEXT("Empty") ? !Ids.IsEmpty() :
		(!Selected || Selected->GetOwnerSeat() != Player.GetSeatId() || Selected->GetDefinitionId() != Type))
	{
		return false;
	}
	const FString Prefix = Code + (bWorker ? TEXT("_A") : bScout ? TEXT("_U") : TEXT("_B"));
	if (Build.Painted.IsEmpty() || Lines.Painted.Num() != Lines.Names.Num() || Skill.Painted.Num() != Skill.Names.Num()
		|| Build.Names.ContainsByPredicate([&Prefix](const FString& Name) { return !Name.StartsWith(Prefix); }))
	{
		return false;
	}
	auto Has = [&Code](const FImages& PanelImages, const TCHAR* Id)
	{
		return PanelImages.Painted.Contains(Code + TEXT("_") + Id + TEXT("_Icon"));
	};
	const bool bFed = Code == TEXT("FED");
	if (bWorker)
	{
		// ARC_A16 is passive. The worker card must still contain its live text.
		return Build.Names.Num() == (bFed ? 3 : 1) && Has(Build, TEXT("A17"))
			&& Has(Build, TEXT("A16")) == bFed && Has(Build, TEXT("A18")) == bFed
			&& Lines.Names.IsEmpty() && Skill.Names.IsEmpty()
			&& Ability->AbilitySummary().Contains(bFed ? TEXT("自动卸载") : TEXT("浮游牵引"));
	}
	if (bScout)
	{
		return Has(Build, TEXT("U01")) && Has(Build, TEXT("U02")) && Has(Build, TEXT("U03"))
			&& Lines.Names.IsEmpty() && Skill.Names.Num() == 1 && Has(Skill, TEXT("A02"))
			&& Ability->AbilitySummary().Contains(bFed ? TEXT("光学扫描") : TEXT("星辉照明"));
	}
	if (Build.Names.Num() != 9 || !Has(Build, TEXT("B02")) || !Has(Build, TEXT("B03"))
		|| !Skill.Names.IsEmpty() || !Ability->AbilitySummary().IsEmpty())
	{
		return false;
	}
	return bCore ? Lines.Names.Num() == 2 && Has(Lines, TEXT("B01")) && Has(Lines, TEXT("U02")) : Lines.Names.IsEmpty();
}

void Run(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmCommandIconsPIE")))
	{
		return;
	}
	Result->Set(0, ECVF_SetByCode);
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	const bool bHost = World->GetNetMode() == NM_ListenServer;
	if ((!bHost && World->GetNetMode() != NM_Client) || !Player || !Player->IsLocalController()
		|| Player->GetSeatId() != (bHost ? 0 : 1) || !Probe(*Player, Args[0], bHost ? TEXT("FED") : TEXT("ARC")))
	{
		UE_LOG(LogTemp, Error, TEXT("Realm icon PIE %s failed %s"), bHost ? TEXT("host") : TEXT("guest"), *Args[0]);
		return;
	}
	Result->Set(Player->GetSeatId() + 1, ECVF_SetByCode);
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.TestCommandIcons"), TEXT("Inspect seat-local command images during roster PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}

#endif
