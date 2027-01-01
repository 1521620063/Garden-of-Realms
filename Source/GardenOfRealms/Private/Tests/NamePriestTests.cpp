#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Misc/ScopeExit.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

namespace
{
const TCHAR* const NamePriestParts[] = {
	TEXT("Body"), TEXT("Head"), TEXT("ArmL"), TEXT("ArmR"), TEXT("BracerL"), TEXT("BracerR"),
	TEXT("ThighL"), TEXT("ThighR"), TEXT("BootL"), TEXT("BootR"), TEXT("Mantle"), TEXT("Staff"),
	TEXT("Wick"), TEXT("Book"), TEXT("Cover"), TEXT("Page"), TEXT("Ink")
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNamePriestAssets, "GardenOfRealms.Art.NamePriestAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNamePriestAssets::RunTest(const FString& Parameters)
{
	auto Load = [&](FName Name)
	{
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("NamePriest/");
		const FString Key = TEXT("NGT_U09_") + Name.ToString();
		const FString Path = TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key;
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (TestNotNull(Key, Mesh))
		{
			TestEqual(Key + TEXT(" LODs"), Mesh->GetNumLODs(), 3);
		}
		return Mesh;
	};
	const auto* Whole = Load(TEXT("Mesh"));
	const auto* Body = Load(TEXT("Body"));
	if (!Whole || !Body)
	{
		return false;
	}
	const auto Bounds = Whole->GetBoundingBox();
	TestTrue(TEXT("Grounded reader with tall staff"), FMath::Abs(Bounds.Min.Z) < .6 && Bounds.Max.Z > 300.);
	TestTrue(TEXT("Seat bands and dark wreck material"), Body->GetMaterialIndex(TEXT("lamp")) >= 0
		&& Body->GetMaterialIndex(TEXT("graphite")) >= 0);
	const auto* Origin = Whole->FindSocket(TEXT("Body"));
	if (!TestNotNull(TEXT("Hip"), Origin))
	{
		return false;
	}
	for (FName Name : NamePriestParts)
	{
		const auto* Part = Name == TEXT("Body") ? Body : Load(Name);
		const auto* Joint = Body->FindSocket(Name);
		const auto* Pivot = Whole->FindSocket(Name);
		if (!TestTrue(Name.ToString() + TEXT(" joint"), Part && Joint && Pivot
			&& Pivot->RelativeLocation.Equals(Origin->RelativeLocation + Joint->RelativeLocation, .2)))
		{
			continue;
		}
		auto Check = [&](FName Key)
		{
			const auto* Socket = Part->FindSocket(Key);
			const auto* Full = Whole->FindSocket(Key);
			TestTrue(Name.ToString() + TEXT(" socket ") + Key.ToString(), Socket && Full
				&& Full->RelativeLocation.Equals(Pivot->RelativeLocation + Socket->RelativeLocation, .2));
		};
		if (Name == TEXT("Staff") || Name == TEXT("BracerR"))
		{
			Check(TEXT("Hand_R"));
			if (Name == TEXT("Staff"))
			{
				Check(TEXT("Lantern"));
				Check(TEXT("Wick"));
				TestTrue(TEXT("Long staff"), Part->GetBoundingBox().GetSize().Z > 285.);
			}
		}
		if (Name == TEXT("BracerL") || Name == TEXT("Book"))
		{
			Check(TEXT("Hand_L"));
			Check(TEXT("Book"));
			if (Name == TEXT("Book"))
			{
				Check(TEXT("Cover"));
				Check(TEXT("Page"));
				Check(TEXT("Ink"));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNamePriestRig, "GardenOfRealms.Art.NamePriestRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNamePriestRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Priest catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"));
	auto* Unit = M.World->SpawnActor<ARealmUnit>(FVector(-450., -8000., 0.), FRotator::ZeroRotator);
	Unit->Initialize(0, TEXT("NGT_U09"));
	Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("NGT_U09")).Health);
	FRealmBlockout::Dress(Unit, Data);
	FRealmBlockout::Dress(Unit, Data);
	TMap<FName, const UStaticMeshComponent*> Parts;
	for (FName Name : NamePriestParts)
	{
		const FName Tag(*(TEXT("NamePriest") + Name.ToString()));
		const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" single component"), Pieces.Num(), 1))
		{
			return false;
		}
		const auto* Piece = CastChecked<UStaticMeshComponent>(Pieces[0]);
		Parts.Add(Name, Piece);
		const UStaticMesh* Mesh = Piece->GetStaticMesh();
		TestTrue(Tag.ToString() + TEXT(" visual only"), Mesh && Mesh->GetName() == TEXT("NGT_U09_") + Name.ToString()
			&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
		if (Name == TEXT("Body") && Mesh)
		{
			const int32 Slot = Mesh->GetMaterialIndex(TEXT("lamp"));
			TestTrue(TEXT("Seat bands assigned"), Slot >= 0 && Piece->GetMaterial(Slot)
				&& Piece->GetMaterial(Slot) != Mesh->GetMaterial(Slot));
		}
	}
	const auto* Staff = Parts.FindChecked(TEXT("Staff"));
	const auto* Book = Parts.FindChecked(TEXT("Book"));
	const auto* Wick = Parts.FindChecked(TEXT("Wick"));
	TestTrue(TEXT("Staff in right hand"), Staff->GetSocketLocation(TEXT("Hand_R")).Equals(
		Parts.FindChecked(TEXT("BracerR"))->GetSocketLocation(TEXT("Hand_R")), .25));
	TestTrue(TEXT("Book in left hand"), Book->GetSocketLocation(TEXT("Hand_L")).Equals(
		Parts.FindChecked(TEXT("BracerL"))->GetSocketLocation(TEXT("Hand_L")), .25));
	TestTrue(TEXT("Empty lantern and ledger"), !Wick->IsVisible() && !Parts.FindChecked(TEXT("Ink"))->IsVisible()
		&& Wick->GetComponentLocation().Equals(Staff->GetSocketLocation(TEXT("Lantern")), .25));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNamePriestContest, "GardenOfRealms.Art.NamePriestContest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNamePriestContest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Priest catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"), TEXT("ARC"));
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(M.World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(M.World);
	};
	const FVector At(0., -8000., 0.);
	auto Spawn = [&](uint8 Seat, FName Type, FVector Offset)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(At + Offset, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(100);
		return Unit;
	};
	const uint32 First = Spawn(0, TEXT("NGT_U09"), {0., -600., 0.})->GetEntityId();
	const uint32 Second = Spawn(0, TEXT("NGT_U09"), {-500., 0., 0.})->GetEntityId();
	const uint32 Guard = Spawn(0, TEXT("NGT_U04"), FVector::ZeroVector)->GetEntityId();
	Spawn(1, TEXT("FED_U01"), {440., -450., 0.});
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	M.Combat->ScheduleImpact(1, Guard, 100, M.State->Step() + 1);
	M.Combat->ResolveStep(M.State->Step() + 1);
	Fog->Advance();
	const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Lamp = View.Own(TEXT("SoulLamp"));
	if (!TestTrue(TEXT("Guard leaves one lamp in reach"), Lamp && Lamp->Location.Equals(At, .1)))
	{
		return false;
	}
	auto Collect = [&](uint32 Id)
	{
		FRealmOrder Order;
		Order.Sequence = M.Router->LastConsumed(0) + 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Id};
		Order.DefinitionId = TEXT("NGT_A09");
		Order.TargetEntityId = Lamp->Id;
		return M.Router->Submit(0, Order);
	};
	TestTrue(TEXT("Only first priest takes the lamp"), Collect(First) == ERealmOrderResult::Accepted
		&& Collect(Second) == ERealmOrderResult::InvalidTarget && M.Civ->Souls.Carrying(First)
		&& !M.Civ->Souls.Carrying(Second) && !M.Civ->Souls.Cooldown(Second));
	TestTrue(TEXT("Only witnesses see the successful reach"), M.Combat->VisibleCastHeading(First, 0) == 9001
		&& M.Combat->VisibleCastHeading(First, 1) == 9001 && !M.Combat->VisibleCastHeading(Second, 0)
		&& !M.Combat->VisibleCastHeading(Second, 1));
	Spawn(2, TEXT("ARC_U02"), {0., -1100., 0.});
	Fog->Advance();
	const auto Late = FRealmSeatView::Build(2, *M.Harvest, *M.Lines);
	const auto* Row = Late.Entities.FindByPredicate([First](const auto& Item) { return Item.Id == First; });
	TestTrue(TEXT("Late observer sees lit staff without replay or private data"),
		Row && !Row->bRemembered && Row->bCarryingSoul && !Row->AbilityCooldown
		&& Late.Souls.IsEmpty() && !M.Combat->VisibleCastHeading(First, 2));
	return true;
}

#endif
