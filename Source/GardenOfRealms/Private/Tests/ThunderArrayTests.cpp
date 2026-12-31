#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmCatalogAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmThunderArrayAssets, "GardenOfRealms.Art.ThunderArrayAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmThunderArrayAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B09")) : nullptr;
	if (!TestNotNull(TEXT("Thunder array definition"), Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_B09_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Taixu/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("ThunderArray/")) + Key + TEXT(".") + Key;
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
	TestTrue(TEXT("Tall lightning crown inside the two by two ground footprint"), FMath::Abs(Bounds.Min.Z) < .1
		&& Bounds.Max.Z > 700. && Bounds.Max.Z < 850.
		&& FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100.);
	TestTrue(TEXT("Team inlay on stationary plinth"), Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Pier = Load(TEXT("Pier"));
	const auto* Ring = Load(TEXT("Ring"));
	const auto* Spindle = Load(TEXT("Spindle"));
	TestTrue(TEXT("Raised pier and separately extinguishable ring"), Pier && Ring
		&& Pier->GetBoundingBox().GetSize().Z > 240. && Ring->GetBoundingBox().GetSize().X > 300.
		&& Ring->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Muzzle = Hull->FindSocket(TEXT("Muzzle"));
	const auto* Apex = Spindle ? Spindle->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Central conductor and whole mesh share the discharge point"), Muzzle && Apex
		&& Muzzle->RelativeLocation.Equals({0.,0.,812.},.1)
		&& (Apex->RelativeLocation + FVector(0.,0.,356.)).Equals(Muzzle->RelativeLocation,.1)
		&& FMath::Abs(Spindle->GetBoundingBox().Max.Z - Apex->RelativeLocation.Z) < .2);
	for (int32 I = 0; I < 6; ++I)
	{
		const auto* Needle = Load(FString::Printf(TEXT("Needle%d"), I));
		const auto* Tip = Needle ? Needle->FindSocket(TEXT("Tip")) : nullptr;
		TestTrue(TEXT("Each movable needle pivots at its heel and ends at a physical tip"), Tip
			&& Tip->RelativeLocation.Equals({0.,0.,324.},.1)
			&& FMath::Abs(Needle->GetBoundingBox().Max.Z - Tip->RelativeLocation.Z) < .2
			&& Needle->GetBoundingBox().Min.Z >= -.1 && Needle->GetBoundingBox().GetSize().X < 85.);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmThunderArrayRig, "GardenOfRealms.Art.ThunderArrayRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmThunderArrayRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("TAI_B09"));
	Site->SetMaxHealth(1000);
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
	const auto* Base = Find(TEXT("ThunderBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color stays on the plinth"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	const auto* Pier = Find(TEXT("ThunderPier"));
	const auto* Ring = Find(TEXT("ThunderRing"));
	const auto* Spindle = Find(TEXT("ThunderSpindle"));
	TestTrue(TEXT("Ring and discharge point above the pier"), Pier && Ring && Spindle
		&& Pier->GetRelativeLocation().Equals({0.,0.,64.},.1)
		&& Ring->GetRelativeLocation().Equals({0.,0.,335.},.1)
		&& Spindle->GetSocketLocation(TEXT("Muzzle")).Equals(Base->GetComponentLocation() + FVector(0.,0.,812.),.1));
	for (int32 I = 0; I < 6; ++I)
	{
		const auto* Needle = Find(*FString::Printf(TEXT("ThunderNeedle%d"),I));
		const double Angle = FMath::DegreesToRadians(-15. - 60. * I);
		const FVector Foot(131. * FMath::Cos(Angle),131. * FMath::Sin(Angle),393.);
		TestTrue(TEXT("Evenly spaced upright needles"), Needle && Needle->GetRelativeLocation().Equals(Foot,.1)
			&& Needle->GetSocketLocation(TEXT("Tip")).Equals(Base->GetComponentLocation() + Foot + FVector(0.,0.,324.),.1));
	}
	return true;
}

#endif
