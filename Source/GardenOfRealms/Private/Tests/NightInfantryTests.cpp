#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"
#include "Units/RealmUnit.h"

namespace
{
TArray<FName> NightPieces(int32 Kind)
{
	TArray<FName> Names{TEXT("Body"), TEXT("Head"), TEXT("ArmL"), TEXT("ArmR"), TEXT("BracerL"), TEXT("BracerR"),
		TEXT("ThighL"), TEXT("ThighR"), TEXT("BootL"), TEXT("BootR"), TEXT("Weapon"), TEXT("Bolt")};
	if (Kind == 5)
	{
		Names.Add(TEXT("Hook"));
	}
	else
	{
		Names.Add(Kind == 3 ? TEXT("Shield") : TEXT("PlateL"));
		Names.Add(Kind == 3 ? TEXT("Link") : TEXT("PlateR"));
	}
	return Names;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightInfantryAssets, "GardenOfRealms.Art.NightInfantryAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightInfantryAssets::RunTest(const FString& Parameters)
{
	for (int32 Kind = 3; Kind <= 5; ++Kind)
	{
		const FString Prefix = FString::Printf(TEXT("NGT_U0%d_"), Kind);
		auto Load = [&](FName Piece)
		{
			const FString Folder = Piece == TEXT("Mesh") ? TEXT("") : TEXT("NightInfantry/");
			const FString Key = Prefix + Piece.ToString();
			const FString Path = TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key;
			const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
			if (TestNotNull(Key, Mesh))
			{
				TestEqual(Key + TEXT(" LODs"), Mesh->GetNumLODs(), 3);
			}
			return Mesh;
		};
		const auto* Hull = Load(TEXT("Mesh"));
		const auto* Body = Load(TEXT("Body"));
		if (!Hull || !Body)
		{
			continue;
		}
		const FBox Bounds = Hull->GetBoundingBox();
		TestTrue(Prefix + TEXT(" Grounded soldier"), FMath::Abs(Bounds.Min.Z) < .6 && Bounds.Max.Z > 200. && Bounds.Max.Z < 380.);
		TestTrue(Prefix + TEXT(" Seat stripe"), Body->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
		const FName Tip(Kind == 3 ? TEXT("Hand_R") : Kind == 4 ? TEXT("Muzzle") : TEXT("Arrow"));
		for (FName Name : NightPieces(Kind))
		{
			if (Name == TEXT("Body"))
			{
				continue;
			}
			const auto* Mesh = Load(Name);
			const auto* Joint = Body->FindSocket(Name);
			const auto* Ref = Hull->FindSocket(Name);
			if (!TestTrue(Prefix + Name.ToString() + TEXT(" local pivot"), Mesh && Joint && Ref
				&& Ref->RelativeLocation.Equals(Joint->RelativeLocation + FVector(0., 0., 108.), .2)))
			{
				continue;
			}
			if (Name == TEXT("Weapon"))
			{
				const auto* Socket = Mesh->FindSocket(Tip);
				const auto* Fixed = Hull->FindSocket(Tip);
				const auto* Origin = Body->FindSocket(Tip);
				TestTrue(Prefix + Tip.ToString() + TEXT(" on weapon"), Fixed && Socket && Origin
					&& Fixed->RelativeLocation.Equals(Ref->RelativeLocation + Socket->RelativeLocation, .2)
					&& Origin->RelativeLocation.Equals(Joint->RelativeLocation + Socket->RelativeLocation, .2));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightInfantryRig, "GardenOfRealms.Art.NightInfantryRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightInfantryRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Night catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("NGT"));
	for (int32 Kind = 3; Kind <= 5; ++Kind)
	{
		const FName Id(*FString::Printf(TEXT("NGT_U0%d"), Kind));
		auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector(400. * Kind, -6550., 0.), FRotator::ZeroRotator);
		Unit->Initialize(0, Id);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Id).Health);
		FRealmBlockout::Dress(Unit, Data);
		FRealmBlockout::Dress(Unit, Data);
		for (FName Name : NightPieces(Kind))
		{
			const FName Tag(*(TEXT("Night") + Name.ToString()));
			const FString Key = Id.ToString() + TEXT("_") + Name.ToString();
			const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			if (!TestEqual(Key + TEXT(" single component"), Pieces.Num(), 1))
			{
				break;
			}
			const auto* Piece = CastChecked<UStaticMeshComponent>(Pieces[0]);
			const UStaticMesh* Mesh = Piece->GetStaticMesh();
			TestTrue(Key + TEXT(" visual only"), Mesh && Mesh->GetName() == Key
				&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
			if (Name == TEXT("Body") && Mesh)
			{
				const int32 Slot = Mesh->GetMaterialIndex(TEXT("lamp"));
				TestTrue(Key + TEXT(" uses the seat material"), Slot >= 0 && Piece->GetMaterial(Slot)
					&& Piece->GetMaterial(Slot) != Mesh->GetMaterial(Slot));
			}
			if (Name == TEXT("Link"))
			{
				TestFalse(TEXT("No linked shield while alone"), Piece->IsVisible());
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightInfantryCasts, "GardenOfRealms.Art.NightInfantryCasts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightInfantryCasts::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Night catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"), TEXT("ARC"));
	auto Spawn = [&](uint8 Seat, FName Type, int32 X, int32 Y)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(FVector(X, Y, 0), FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(1000);
		return Unit->GetEntityId();
	};
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	const uint32 Guard = Spawn(0, TEXT("NGT_U04"), 0, -8000);
	const uint32 Hunter = Spawn(0, TEXT("NGT_U05"), 0, -12000);
	const uint32 Ground = Spawn(1, TEXT("FED_U06"), 1200, -8000);
	const uint32 Sky = Spawn(1, TEXT("FED_U09"), 0, -11000);
	Fog->Advance();
	auto CastSkill = [&](uint32 Unit, FName Ability, uint32 Victim)
	{
		FRealmOrder Order;
		Order.UnitIds = {Unit};
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = Ability;
		Order.Sequence = M.Router->LastConsumed(0) + 1;
		Order.TargetEntityId = Victim;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	TestTrue(TEXT("Invalid targets produce no cast"), !CastSkill(Guard, TEXT("NGT_A04"), Sky)
		&& !CastSkill(Hunter, TEXT("NGT_A05"), Ground) && !M.Combat->VisibleCastHeading(Guard, 0)
		&& !M.Combat->VisibleCastHeading(Hunter, 0));
	TestTrue(TEXT("Shatter and wing lock accepted"), CastSkill(Guard, TEXT("NGT_A04"), Ground)
		&& CastSkill(Hunter, TEXT("NGT_A05"), Sky));
	for (uint8 Seat : {0, 1})
	{
		TestTrue(TEXT("Only current witnesses see both headings"), M.Combat->VisibleCastHeading(Guard, Seat) == 1
			&& M.Combat->VisibleCastHeading(Hunter, Seat) == 9001);
	}
	Spawn(2, TEXT("ARC_U02"), 500, -8000);
	Spawn(2, TEXT("ARC_U02"), 500, -12000);
	Fog->Advance();
	TestTrue(TEXT("A later sighting cannot replay either cast"), Fog->CanObserve(2, Guard) && Fog->CanObserve(2, Hunter)
		&& !M.Combat->VisibleCastHeading(Guard, 2) && !M.Combat->VisibleCastHeading(Hunter, 2));
	return true;
}

#endif
