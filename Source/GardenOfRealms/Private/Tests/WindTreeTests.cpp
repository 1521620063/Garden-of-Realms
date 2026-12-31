#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmCatalogAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWindTreeAssets, "GardenOfRealms.Art.WindTreeAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmWindTreeAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("EMR_B09")) : nullptr;
	if (!TestNotNull(TEXT("Wind tree definition"), Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("EMR_B09_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Emerald/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("WindTree/")) + Key + TEXT(".") + Key;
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
	TestTrue(TEXT("Vertical bow and vane inside the two by two ground footprint"), FMath::Abs(Bounds.Min.Z) < .1
		&& Bounds.Max.Z > 700. && Bounds.Max.Z < 850.
		&& FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100.);
	TestTrue(TEXT("Team inlay on stationary plinth"), Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Grip = Load(TEXT("Grip"));
	const auto* Muzzle = Hull->FindSocket(TEXT("Muzzle"));
	const auto* Tip = Grip ? Grip->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Bow and whole mesh agree on the arrow point"), Muzzle && Tip
		&& Muzzle->RelativeLocation.Equals({185.,0.,440.},.1)
		&& (Tip->RelativeLocation + FVector(0.,0.,440.)).Equals(Muzzle->RelativeLocation,.1));
	for (const auto* Key : {TEXT("Trunk"),TEXT("Vane"),TEXT("Arrow"),TEXT("String")})
	{
		Load(Key);
	}
	for (const auto* Key : {TEXT("Upper"),TEXT("Lower")})
	{
		const auto* Limb = Load(Key);
		const auto* Notch = Limb ? Limb->FindSocket(TEXT("Notch")) : nullptr;
		TestTrue(TEXT("Each limb carries a string notch"), Notch && Notch->RelativeLocation.Equals(
			{-80.,0.,FName(Key) == TEXT("Upper") ? 165. : -165.},.1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWindTreeRig, "GardenOfRealms.Art.WindTreeRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmWindTreeRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("EMR_B09"));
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
	const auto* Base = Find(TEXT("WindBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color stays on the plinth"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	const auto* Grip = Find(TEXT("WindGrip"));
	const auto* Trunk = Find(TEXT("WindTrunk"));
	const auto* Vane = Find(TEXT("WindVane"));
	const auto* Arrow = Find(TEXT("WindArrow"));
	TestTrue(TEXT("Vane above bow and nocked arrow aligned"), Grip && Trunk && Vane && Arrow
		&& Vane->GetRelativeLocation().Equals({0.,0.,736.},.1)
		&& Grip->GetSocketLocation(TEXT("Muzzle")).Equals(Center + FVector(185.,0.,440.),.1)
		&& Arrow->GetComponentTransform().TransformPosition({265.,0.,0.}).Equals(Grip->GetSocketLocation(TEXT("Muzzle")),.1));
	for (const auto* End : {TEXT("Upper"),TEXT("Lower")})
	{
		const auto* Limb = Find(*FString::Printf(TEXT("Wind%s"),End));
		const auto* Cord = Find(*FString::Printf(TEXT("WindString%s"),End));
		TestTrue(TEXT("Resting strings reach the arrow and both limb notches"), Limb && Cord && Arrow
			&& Cord->GetComponentLocation().Equals(Arrow->GetComponentLocation(),.1)
			&& Cord->GetComponentTransform().TransformPosition({0.,0.,100.}).Equals(Limb->GetSocketLocation(TEXT("Notch")),.1));
	}
	return true;
}

#endif
