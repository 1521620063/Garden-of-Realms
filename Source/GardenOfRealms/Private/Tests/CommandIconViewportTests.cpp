#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmEntity.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/RealmWidgetTest.h"
#include "UI/RealmAbilityBar.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmBuildPreview.h"
#include "UI/RealmMatchSetup.h"
#include "UI/RealmProductionBar.h"
#include "UnrealClient.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCommandIconViewport, "GardenOfRealms.Art.CommandIconViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

namespace RealmIconViewport
{
template <typename T>
T* Panel(UWorld* World)
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, T::StaticClass(), true);
	return Widgets.Num() == 1 ? Cast<T>(Widgets[0]) : nullptr;
}

struct FPanel
{
	TMap<FName, const SWidget*> Icons;
	TMap<FName, const SWidget*> Buttons;
	const SWidget* LongText = nullptr;
	TSharedPtr<SScrollBox> Scroll;

	void Read(const TSharedRef<SWidget>& Widget)
	{
		if (!Widget->GetVisibility().IsVisible())
		{
			return;
		}
		if (Widget->GetType() == TEXT("SScrollBox"))
		{
			Scroll = StaticCastSharedRef<SScrollBox>(Widget);
		}
		else if (Widget->GetType() == TEXT("SImage") && Widget->GetTag() == TEXT("RealmCommandIcon"))
		{
			const auto* Brush = StaticCastSharedRef<SImage>(Widget)->GetImage();
			if (const auto* Texture = Brush ? Brush->GetResourceObject() : nullptr)
			{
				Icons.Add(Texture->GetFName(), &Widget.Get());
			}
		}
		else if (Widget->GetType() == TEXT("SButton"))
		{
			Buttons.Add(Widget->GetTag(), &Widget.Get());
		}
		else if (Widget->GetType() == TEXT("STextBlock") && StaticCastSharedRef<STextBlock>(Widget)->GetText()
			.ToString().Contains(TEXT("U03 连续射击时第二发起伤害提高 12%，换目标重置")))
		{
			LongText = &Widget.Get();
		}
		auto* Children = Widget->GetChildren();
		for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
		{
			Read(Children->GetChildAt(Index));
		}
	}

	bool Has(FName Key) const
	{
		const auto* Image = Icons.FindRef(Key);
		if (!Image)
		{
			return false;
		}
		const auto Size = Image->GetCachedGeometry().GetLocalSize();
		return Image->GetVisibility() == EVisibility::HitTestInvisible && FMath::Abs(Size.X - 32.f) < .1f && FMath::Abs(Size.Y - 32.f) < .1f;
	}

	// The sidebar button and its image are siblings in an overlay.
	bool Row(FName Id, bool bEnabled) const
	{
		const FName Key(*(Id.ToString() + TEXT("_Icon")));
		const auto* Button = Buttons.FindRef(Id);
		return Button && Button->IsEnabled() == bEnabled && Has(Key) && Button->GetCachedGeometry().IsUnderLocation(
			Icons.FindRef(Key)->GetCachedGeometry().GetAbsolutePositionAtCoordinates(FVector2f(.5f, .5f)));
	}

	bool WrappedResearch() const
	{
		const auto* Icon = Icons.FindRef(TEXT("FED_T04_Icon"));
		if (!Icon || !LongText)
		{
			return false;
		}
		const auto& Label = LongText->GetCachedGeometry();
		const auto& Image = Icon->GetCachedGeometry();
		return Label.GetLocalSize().Y > 50.f && Label.GetAbsolutePosition().X >= Image.GetAbsolutePosition().X + Image.GetAbsoluteSize().X;
	}
};

bool SelectUnit(ARealmPlayerController& Player, FName Type)
{
	const auto* Registry = Player.GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->OwnedIds(0))
	{
		const auto* Unit = Registry->Find(Id);
		FVector2D Pixel = FVector2D::ZeroVector;
		if (Unit && Unit->GetDefinitionId() == Type && Player.ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel))
		{
			Player.SelectScreen(Pixel, Pixel, false, false);
			if (Player.GetSelectedIds() == TArray<uint32>{Id})
			{
				return true;
			}
		}
	}
	return false;
}

class FSequence : public IAutomationLatentCommand
{
public:
	explicit FSequence(FAutomationTestBase& InTest) : Test(InTest) {}

	virtual bool Update() override
	{
		const double Now = GetCurrentRunTime();
		if (Now > Next + 30.)
		{
			Test.AddError(FString::Printf(TEXT("Timed out at command icon step %d (%s)"), Step, *Pending));
			return true;
		}
		if (Now < Next || FScreenshotRequest::IsScreenshotRequested())
		{
			return false;
		}
		if (!Pending.IsEmpty())
		{
			if (IFileManager::Get().FileSize(*Pending) <= 0)
			{
				return false;
			}
			Pending.Reset();
		}

		auto* World = AutomationCommon::GetAnyGameWorld();
		if (!World)
		{
			return false;
		}
		if (Step == 0)
		{
			auto* Menu = Panel<URealmBootMenu>(World);
			if (!Menu)
			{
				return false;
			}
			Menu->OpenSetup();
			auto* Setup = Panel<URealmMatchSetup>(World);
			++Step;
			Next = Now + .6;
			return !Test.TestTrue(TEXT("Launch single-player BAY"), Setup && Setup->SelectBattle(TEXT("BAY"), 2, TEXT("FED"), 0)
				&& Setup->LaunchSelected());
		}

		auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		auto* Mode = World->GetAuthGameMode();
		auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
		auto* Sidebar = Panel<URealmBuildPreview>(World);
		auto* Production = Panel<URealmProductionBar>(World);
		auto* Ability = Panel<URealmAbilityBar>(World);
		if (!Player || !Harvest || !Player->GetProduction() || !Sidebar || !Production || !Ability
			|| !Sidebar->GetCachedWidget() || !Production->GetCachedWidget() || !Ability->GetCachedWidget())
		{
			return false;
		}
		const auto Right = Sidebar->GetCachedWidget().ToSharedRef();
		const auto Left = Production->GetCachedWidget().ToSharedRef();
		const auto Card = Ability->GetCachedWidget().ToSharedRef();
		const uint32 Core = Harvest->GetCore(0);
		auto CheckQueue = [&](uint32 Facility, FName Expected)
		{
			const auto& Jobs = Player->GetProduction()->GetJobs(Facility);
			Test.TestTrue(TEXT("Correct producer and queue entry"), Jobs.Num() == 1 && Jobs[0].Definition == Expected);
			Test.TestTrue(TEXT("Refund first job"), Player->CancelProduction());
		};

		FPanel Build, Lines, Skill;
		Next = Now + .4;
		switch (Step++)
		{
		case 1:
		{
			int32 Width, Height;
			Player->GetViewportSize(Width, Height);
			Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/CommandIcons")
				/ FString::Printf(TEXT("%dx%d"), Width, Height) / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")));
			Test.AddInfo(Directory);
			Test.TestTrue(TEXT("Create screenshot directory"), IFileManager::Get().MakeDirectory(*Directory, true));
			Test.TestTrue(TEXT("Select starting core"), Player->SelectFacility(Core));
			break;
		}
		case 2:
			Build.Read(Right);
			Lines.Read(Left);
			Test.TestTrue(TEXT("Available barracks and locked laboratory"), Build.Row(TEXT("FED_B03"), true) && Build.Row(TEXT("FED_B06"), false));
			Test.TestTrue(TEXT("Core portrait and recruit button"), Lines.Has(TEXT("FED_B01_Icon")) && Lines.Row(TEXT("FED_U02"), true));
			Shot(TEXT("01-Base"));
			break;
		case 3:
			Test.TestTrue(TEXT("Recruit from core"), ClickRosterButton(Left, TEXT("FED_U02")));
			Test.TestTrue(TEXT("Switch to ground"), ClickRosterButton(Right, TEXT("TabGround")));
			break;
		case 4:
			Build.Read(Right);
			Test.TestTrue(TEXT("Worker, scout and locked infantry"), Build.Row(TEXT("FED_U01"), true)
				&& Build.Row(TEXT("FED_U02"), true) && Build.Row(TEXT("FED_U03"), false) && !Build.Icons.Contains(TEXT("FED_B03_Icon")));
			Shot(TEXT("02-Training"));
			break;
		case 5:
		{
			CheckQueue(Core, TEXT("FED_U02"));
			auto* Lab = World->SpawnActor<ARealmBuilding>(FVector(0., -11400., 0.), FRotator::ZeroRotator);
			if (!Test.TestNotNull(TEXT("Research fixture"), Lab))
			{
				return true;
			}
			LabId = Lab->Initialize(0, TEXT("FED_B06"));
			Lab->SetMaxHealth(1350);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Test.TestTrue(TEXT("Select laboratory and research page"), Player->SelectFacility(LabId) && ClickRosterButton(Right, TEXT("TabResearch")));
			break;
		}
		case 6:
			Build.Read(Right);
			Lines.Read(Left);
			Test.TestTrue(TEXT("Lock next tier"), Build.Row(TEXT("FED_T01"), true) && Build.Row(TEXT("FED_T02"), false));
			Test.TestTrue(TEXT("Research replaces training"), Lines.Has(TEXT("FED_B06_Icon")) && Lines.Row(TEXT("FED_T01"), true)
				&& !Lines.Icons.Contains(TEXT("FED_U02_Icon")));
			Test.TestTrue(TEXT("Long Chinese research wraps clear of its icon"), Lines.Row(TEXT("FED_T04"), true) && Lines.WrappedResearch());
			Shot(TEXT("03-Research"));
			break;
		case 7:
			Build.Read(Right);
			if (!Test.TestTrue(TEXT("Scrollable research"), Build.Scroll.IsValid() && Build.Scroll->GetScrollOffsetOfEnd() > 0.f))
			{
				return true;
			}
			Build.Scroll->ScrollToEnd();
			Test.TestTrue(TEXT("Order research"), ClickRosterButton(Left, TEXT("FED_T01")));
			break;
		case 8:
			Build.Read(Right);
			Test.TestTrue(TEXT("Last research visible after scrolling"), Build.Scroll && Build.Scroll->GetScrollOffset() > 0.f
				&& Build.Row(TEXT("FED_T12"), false) && Build.Scroll->GetCachedGeometry().IsUnderLocation(
					Build.Icons.FindRef(TEXT("FED_T12_Icon"))->GetCachedGeometry().GetAbsolutePositionAtCoordinates(FVector2f(.5f, .5f))));
			CheckQueue(LabId, TEXT("FED_T01"));
			Test.TestTrue(TEXT("Select scout"), SelectUnit(*Player, TEXT("FED_U02")));
			break;
		case 9:
			Skill.Read(Card);
			Test.TestTrue(TEXT("One active scan icon"), Skill.Icons.Num() == 1 && Skill.Has(TEXT("FED_A02_Icon")));
			Shot(TEXT("04-Scan"));
			break;
		case 10:
			Test.TestTrue(TEXT("Cast scan"), ClickRosterButton(Card, TEXT("CastSelf")));
			break;
		case 11:
			Skill.Read(Card);
			Test.TestTrue(TEXT("Scan stays visible during cooldown"), Skill.Has(TEXT("FED_A02_Icon")) && Skill.Buttons.Contains(TEXT("CastSelf"))
				&& !Skill.Buttons.FindRef(TEXT("CastSelf"))->IsEnabled() && Ability->AbilitySummary().Contains(TEXT("冷却剩余")));
			Shot(TEXT("05-Cooldown"));
			break;
		case 12:
			Test.TestTrue(TEXT("Switch to harvester"), SelectUnit(*Player, TEXT("FED_U01")));
			break;
		case 13:
			Skill.Read(Card);
			Test.TestTrue(TEXT("Automatic unload has no command image or button"), Ability->AbilitySummary().Contains(TEXT("自动卸载"))
				&& Skill.Icons.IsEmpty() && !Skill.Buttons.Contains(TEXT("CastSelf")));
			Shot(TEXT("06-Automatic"));
			break;
		case 14:
			Test.TestTrue(TEXT("Reselect scout"), SelectUnit(*Player, TEXT("FED_U02")));
			break;
		default:
			Skill.Read(Card);
			Test.TestTrue(TEXT("Scan image restored"), Skill.Icons.Num() == 1 && Skill.Has(TEXT("FED_A02_Icon")));
			return true;
		}
		return false;
	}

private:
	void Shot(const TCHAR* Name)
	{
		Pending = Directory / (FString(Name) + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Pending, true, false);
	}

	FAutomationTestBase& Test;
	int32 Step = 0;
	uint32 LabId = 0;
	double Next = .4;
	FString Directory;
	FString Pending;
};
}

bool FRealmCommandIconViewport::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(RealmIconViewport::FSequence(*this));
	return true;
}

#endif
