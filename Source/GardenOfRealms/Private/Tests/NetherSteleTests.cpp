#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace NetherSteleTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Stone"), TEXT("WingL"), TEXT("WingR"), TEXT("Head"), TEXT("Mirror"),
		TEXT("Light"), TEXT("RibbonL"), TEXT("RibbonR"), TEXT("BorderL"), TEXT("BorderR")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B10_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("NetherStele/");
		return LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNetherSteleAssets, "GardenOfRealms.Art.NetherSteleAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNetherSteleAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B10")) : nullptr;
	const auto* Hull = NetherSteleTest::Load(TEXT("Mesh"));
	const auto* Base = NetherSteleTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Nether stele specification"), Spec) || !TestNotNull(TEXT("Nether stele mesh"), Hull)
		|| !TestNotNull(TEXT("Nether stele base"), Base))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Three by three expansion with a raised mirror"), Spec->Grid == FIntPoint(3, 3) && Spec->Health == 1450
		&& FMath::Abs(Bounds.Min.Z) < .1 && Bounds.Max.Z > 600. && Bounds.Max.Z < 700.
		&& Bounds.Min.X >= -300. && Bounds.Min.Y >= -300. && Bounds.Max.X <= 300. && Bounds.Max.Y <= 300.
		&& Bounds.GetSize().X > 565. && Bounds.GetSize().Y > 565.);
	TestEqual(TEXT("Three whole mesh LODs"), Hull->GetNumLODs(), 3);
	for (FName Name : NetherSteleTest::Names)
	{
		const auto* Piece = NetherSteleTest::Load(Name);
		if (!TestNotNull(Name.ToString(), Piece))
		{
			continue;
		}
		TestEqual(Name.ToString() + TEXT(" LODs"), Piece->GetNumLODs(), 3);
		const auto* Pivot = Base->FindSocket(Name);
		const auto* Rest = Hull->FindSocket(Name);
		TestTrue(Name.ToString() + TEXT(" pivot"), Pivot && Rest && Pivot->RelativeLocation.Equals(Rest->RelativeLocation, .1));
		if (Name == TEXT("Light"))
		{
			TestTrue(TEXT("Cold lens"), Piece->GetMaterialIndex(TEXT("coldwick")) != INDEX_NONE);
		}
	}
	for (const auto* Source : {Base, Hull})
	{
		const auto* Sensor = Source->FindSocket(TEXT("Sensor"));
		TestTrue(TEXT("Sensor at the top of the main stone"), Sensor && Sensor->RelativeLocation.Equals(FVector(0., 0., 575.), .1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNetherSteleRig, "GardenOfRealms.Art.NetherSteleRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNetherSteleRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("NGT"));
	const FVector Center(4200., -7200., 0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("NGT_B10"));
	Site->SetMaxHealth(1450);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	TMap<FName, UStaticMeshComponent*> Parts;
	for (FName Name : NetherSteleTest::Names)
	{
		const FName Tag(*(TEXT("NetherStele") + Name.ToString()));
		const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Found.Num(), 1))
		{
			return false;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Found[0]);
		Parts.Add(Name, Part);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->GetStaticMesh() == NetherSteleTest::Load(Name));
	}
	auto* Base = Parts.FindChecked(TEXT("Base"));
	const int32 Band = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Owner band"), Band != INDEX_NONE && Base->GetMaterial(Band)
		&& Base->GetMaterial(Band) != Base->GetStaticMesh()->GetMaterial(Band));
	for (const auto& Pair : Parts)
	{
		TestTrue(Pair.Key.ToString() + TEXT(" assembled at rest"),
			Pair.Value->GetComponentLocation().Equals(Base->GetSocketLocation(Pair.Key), .1));
	}
	const FVector Sensor = Base->GetSocketLocation(TEXT("Sensor"));
	TestTrue(TEXT("Both mirror and lens start at the fixed sensor pivot"),
		Parts.FindChecked(TEXT("Mirror"))->GetComponentLocation().Equals(Sensor, .1)
		&& Parts.FindChecked(TEXT("Light"))->GetComponentLocation().Equals(Sensor, .1));
	TestTrue(TEXT("The two wing steles flank the main stone"),
		Parts.FindChecked(TEXT("WingL"))->GetComponentLocation().Equals(Center + FVector(0., -197., 23.), .1)
		&& Parts.FindChecked(TEXT("WingR"))->GetComponentLocation().Equals(Center + FVector(0., 197., 23.), .1));
	TestTrue(TEXT("Local selection is hidden on initial assembly"),
		!Parts.FindChecked(TEXT("BorderL"))->IsVisible() && !Parts.FindChecked(TEXT("BorderR"))->IsVisible());
	return true;
}

#endif
