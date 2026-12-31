#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmCatalogAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmObservatoryAssets, "GardenOfRealms.Art.ObservatoryAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmObservatoryAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto* Spec = Data->GetCatalog().FindBuilding(TEXT("ARC_B12"));
	auto Load = [&](const FString& Name)
	{
		const FString Key = TEXT("ARC_B12_") + Name;
		const FString Path = TEXT("/Game/Civilizations/Arcane/") +
			(Name == TEXT("Mesh") ? FString() : FString(TEXT("Observatory/"))) + Key + TEXT(".") + Key;
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (TestNotNull(Key, Mesh))
		{
			TestEqual(Key + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
		}
		return Mesh;
	};
	const auto* Hull = Load(TEXT("Mesh"));
	if (!TestNotNull(TEXT("Observatory definition"), Spec) || !Hull)
	{
		return false;
	}
	const auto Box = Hull->GetBoundingBox();
	TestTrue(TEXT("Sloping telescope fits the site"), FMath::Abs(Box.Min.Z) < .2 && Box.Max.Z > 800.
		&& FMath::Max(-Box.Min.X, Box.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Box.Min.Y, Box.Max.Y) <= Spec->Grid.Y * 100.);
	const auto* Base = Load(TEXT("Base"));
	TestTrue(TEXT("Stationary team light"), Base && Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Orbit = Load(TEXT("Orbit"));
	const auto* Dial = Load(TEXT("Dial"));
	const auto* Fork = Load(TEXT("Fork"));
	const auto* Scope = Load(TEXT("Scope"));
	if (!Orbit || !Dial || !Fork || !Scope)
	{
		return false;
	}
	TestTrue(TEXT("Distinct concentric tracks"), Orbit->GetBoundingBox().GetSize().X > 720.
		&& Orbit->GetBoundingBox().GetSize().X > Dial->GetBoundingBox().GetSize().X + 110.
		&& Dial->GetBoundingBox().GetSize().X > 445.);
	TestTrue(TEXT("Elevation bearing above azimuth track"), Fork->GetBoundingBox().GetSize().Z > 250.);
	const auto* Whole = Hull->FindSocket(TEXT("Emitter"));
	const auto* Moving = Scope->FindSocket(TEXT("Emitter"));
	const FVector Pivot(0.,0.,534.);
	TestTrue(TEXT("Socket on the objective, measured relative to the elevation bearing"), Whole && Moving
		&& Whole->RelativeLocation.Equals(Pivot + Moving->RelativeLocation, .2)
		&& Moving->RelativeLocation.Equals(FVector(312.,0.,416.), .2)
		&& Scope->GetBoundingBox().Min.X < -85.);
	for (int32 I = 0; I < 4; ++I)
	{
		const auto* Lens = Load(FString::Printf(TEXT("Lens%d"), I));
		TestTrue(TEXT("Independently breakable crystal objective"), Lens
			&& Lens->GetMaterialIndex(TEXT("crystal")) != INDEX_NONE
			&& Lens->GetBoundingBox().GetSize().Y > 75.);
	}
	const auto* Mark = Load(TEXT("Mark"));
	TestTrue(TEXT("Repeatable batch indicator"), Mark && Mark->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE
		&& Mark->GetBoundingBox().GetSize().X > 25.);
	return true;
}

#endif
