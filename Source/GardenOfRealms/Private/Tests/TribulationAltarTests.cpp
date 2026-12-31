#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTribulationAltarAssets, "GardenOfRealms.Art.TribulationAltarAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmTribulationAltarAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B11")) : nullptr;
	if (!TestNotNull(TEXT("Tribulation altar definition"), Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_B11_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Taixu/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("TribulationAltar/")) + Key + TEXT(".") + Key;
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (TestNotNull(Key, Mesh))
		{
			TestEqual(Key + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
		}
		return Mesh;
	};
	const auto* Hull = Load(TEXT("Mesh"));
	const auto* Base = Load(TEXT("Base"));
	if (!Hull || !Base)
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Altar stays inside the footprint and below the sword peak"), FMath::Abs(Bounds.Min.Z) < .2
		&& Bounds.Max.Z > 780. && Bounds.Max.Z < 980.
		&& FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100.);
	for (bool bAir : {false, true})
	{
		const FName Socket(bAir ? TEXT("AirExit") : TEXT("Exit"));
		const FVector Expected = FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector, bAir);
		const auto* Exit = Hull->FindSocket(Socket);
		const auto* Fixed = Base->FindSocket(Socket);
		TestTrue(Socket.ToString(), Exit && Fixed && Exit->RelativeLocation.Equals(Expected, .1)
			&& Fixed->RelativeLocation.Equals(Expected, .1) && Expected.Equals({0., 750., bAir ? 1200. : 0.}, .1));
	}
	TestTrue(TEXT("Seat inlay"), Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Lower = Load(TEXT("Lower"));
	const auto* Upper = Load(TEXT("Upper"));
	const auto* Lift = Load(TEXT("Lift"));
	const auto* Ring = Load(TEXT("Ring"));
	TestTrue(TEXT("Terraces taper towards an independent lift"), Lower && Upper && Lift
		&& Lower->GetBoundingBox().GetSize().X > Upper->GetBoundingBox().GetSize().X
		&& Lift->GetBoundingBox().GetSize().X < 350.);
	TestTrue(TEXT("Jade ring with long raised blades"), Ring && Ring->GetMaterialIndex(TEXT("mint")) != INDEX_NONE
		&& Ring->GetBoundingBox().GetSize().X > 650. && Ring->GetBoundingBox().GetSize().Z > 340.);
	for (const TCHAR* Side : {TEXT("L"), TEXT("R")})
	{
		const auto* Gate = Load(FString(TEXT("Gate")) + Side);
		const auto* Steps = Load(FString(TEXT("Steps")) + Side);
		TestTrue(TEXT("Split inner gate and independent stair flights"), Gate && Steps
			&& Gate->GetBoundingBox().GetSize().Z > 144. && Steps->GetBoundingBox().GetSize().Y > 260.);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTribulationAltarRig, "GardenOfRealms.Art.TribulationAltarRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmTribulationAltarRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	const FVector Center(4300.,-7100.,0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("TAI_B11"));
	Site->SetMaxHealth(2300);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag) -> UStaticMeshComponent*
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(*Tag.ToString(), Parts.Num(), 1))
		{
			return nullptr;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Parts[0]);
		TestTrue(TEXT("Visual only"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
		return Part;
	};
	const auto* Base = Find(TEXT("AltarBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	const auto* Spec = Data->GetCatalog().FindBuilding(TEXT("TAI_B11"));
	TestTrue(TEXT("Fixed exits align with both lanes"), Spec && Base->GetSocketLocation(TEXT("AirExit")).Equals(
		FRealmPlacement::ExitPoint(*Spec, Center, true), .1) && Base->GetSocketLocation(TEXT("Exit")).Equals(
		FRealmPlacement::ExitPoint(*Spec, Center, false), .1));
	const auto* Lower = Find(TEXT("AltarLower"));
	const auto* Upper = Find(TEXT("AltarUpper"));
	const auto* Lift = Find(TEXT("AltarLift"));
	const auto* Ring = Find(TEXT("AltarRing"));
	TestTrue(TEXT("Tier and suspension pivots"), Lower && Upper && Lift && Ring
		&& Lower->GetRelativeLocation().Equals({0., -60., 38.}, .1)
		&& Upper->GetRelativeLocation().Equals({0., -60., 138.}, .1)
		&& Lift->GetRelativeLocation().Equals({0., -60., 248.}, .1)
		&& Ring->GetRelativeLocation().Equals({0., -60., 504.}, .1));
	for (const double Side : {-1., 1.})
	{
		const auto* Gate = Find(Side < 0. ? TEXT("AltarGateL") : TEXT("AltarGateR"));
		const auto* Steps = Find(Side < 0. ? TEXT("AltarStepsL") : TEXT("AltarStepsR"));
		TestTrue(TEXT("Doors meet at the stairhead"), Gate && Steps
			&& Gate->GetRelativeLocation().Equals({Side * 69., 133., 248.}, .1)
			&& Steps->GetRelativeLocation().Equals({Side * 76., 170., 240.}, .1));
	}
	return true;
}

#endif
