#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmCatalogAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMigrationCampAssets, "GardenOfRealms.Art.MigrationCampAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmMigrationCampAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("EMR_B10")) : nullptr;
	if (!TestNotNull(TEXT("Migration camp definition"), Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("EMR_B10_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Emerald/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("MigrationCamp/")) + Key + TEXT(".") + Key;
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
	TestTrue(TEXT("Tall flag and triangular tents inside the three by three footprint"), FMath::Abs(Bounds.Min.Z) < .1
		&& Bounds.Max.Z > 410.
		&& FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100.);
	const auto* Sensor = Hull->FindSocket(TEXT("Sensor"));
	const auto* Pivot = Base->FindSocket(TEXT("Sensor"));
	TestTrue(TEXT("Fixed watch pivot matches the whole camp"), Sensor && Pivot
		&& Sensor->RelativeLocation.Equals({0.,0.,410.},.1) && Sensor->RelativeLocation.Equals(Pivot->RelativeLocation,.1));
	for (const auto* Key : {TEXT("Roof"), TEXT("Mast"), TEXT("Flag"), TEXT("RibbonL"), TEXT("RibbonR"), TEXT("Fire")})
	{
		TestNotNull(FString::Printf(TEXT("Base attachment %s"), Key), Base->FindSocket(Key));
		Load(Key);
	}
	Load(TEXT("Tent"));
	Load(TEXT("Watch"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMigrationCampRig, "GardenOfRealms.Art.MigrationCampRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmMigrationCampRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	const FVector Center(4300.,-7100.,0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("EMR_B10"));
	Site->SetMaxHealth(1450);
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
	const auto* Base = Find(TEXT("MigrationCampBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color stays on the plinth"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	for (const auto* Key : {TEXT("Tent"), TEXT("Roof"), TEXT("Mast"), TEXT("Watch"), TEXT("Flag"),
		TEXT("RibbonL"), TEXT("RibbonR"), TEXT("Fire")})
	{
		const auto* Part = Find(*FString::Printf(TEXT("MigrationCamp%s"), Key));
		if (!Part)
		{
			return false;
		}
		const FName Name(Key);
		const FVector Pivot = Name == TEXT("Tent") ? Center : Base->GetSocketLocation(Name == TEXT("Watch") ? FName(TEXT("Sensor")) : Name);
		TestTrue(FString::Printf(TEXT("%s starts on its authored pivot"), Key), Part->GetComponentLocation().Equals(Pivot,.1));
		if (Name == TEXT("RibbonL") || Name == TEXT("RibbonR"))
		{
			TestTrue(TEXT("No selection information on first frame"), FMath::IsNearlyEqual(Part->GetRelativeScale3D().X,.28,.01));
		}
	}
	return true;
}

#endif
