#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace NightWingNestTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("FrameL"), TEXT("FrameR"), TEXT("EaveL"), TEXT("EaveR"), TEXT("RoofL"),
		TEXT("RoofR"), TEXT("ClawL"), TEXT("ClawR"), TEXT("SlabL"), TEXT("SlabR")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B08_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("NightWingNest/");
		return LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightWingNestAssets, "GardenOfRealms.Art.NightWingNestAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightWingNestAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B08")) : nullptr;
	const auto* Hull = NightWingNestTest::Load(TEXT("Mesh"));
	const auto* Base = NightWingNestTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Night wing nest specification"), Spec) || !TestNotNull(TEXT("Night wing nest mesh"), Hull)
		|| !TestNotNull(TEXT("Night wing nest base"), Base))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Five by five aerial nest"), Spec->Grid == FIntPoint(5, 5) && Spec->Health == 1700
		&& Bounds.Min.Z > -.1 && Bounds.Max.Z > 500. && Bounds.Max.Z < 680.
		&& Bounds.Min.X >= -500. && Bounds.Min.Y >= -500. && Bounds.Max.X <= 500. && Bounds.Max.Y <= 500.
		&& Bounds.GetSize().X > 960. && Bounds.GetSize().Y > 960.);
	TestEqual(TEXT("Three whole mesh LODs"), Hull->GetNumLODs(), 3);
	for (FName Name : NightWingNestTest::Names)
	{
		const auto* Piece = NightWingNestTest::Load(Name);
		if (!TestNotNull(Name.ToString(), Piece))
		{
			continue;
		}
		TestEqual(Name.ToString() + TEXT(" LODs"), Piece->GetNumLODs(), 3);
		const auto* Pivot = Base->FindSocket(Name);
		const auto* Rest = Hull->FindSocket(Name);
		TestTrue(Name.ToString() + TEXT(" pivot"), Pivot && Rest && Pivot->RelativeLocation.Equals(Rest->RelativeLocation, .1));
	}
	for (const auto* Source : {Base, Hull})
	{
		const auto* Exit = Source->FindSocket(TEXT("AirExit"));
		TestTrue(TEXT("Air exit follows the deployment rule"), Exit && Exit->RelativeLocation.Equals(FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector, true), .1));
		const auto* Left = Source->FindSocket(TEXT("FrameL"));
		const auto* Right = Source->FindSocket(TEXT("FrameR"));
		TestTrue(TEXT("Two hanging frames straddle the cave"), Left && Right
			&& Left->RelativeLocation.Equals(FVector(0., -268., 28.), .1)
			&& Right->RelativeLocation.Equals(FVector(0., 268., 28.), .1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightWingNestRig, "GardenOfRealms.Art.NightWingNestRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightWingNestRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("NGT_B08"));
	Site->SetMaxHealth(1700);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	TMap<FName, UStaticMeshComponent*> Parts;
	for (FName Name : NightWingNestTest::Names)
	{
		const FName Tag(*(TEXT("NightWingNest") + Name.ToString()));
		const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Found.Num(), 1))
		{
			return false;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Found[0]);
		Parts.Add(Name, Part);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->GetStaticMesh() == NightWingNestTest::Load(Name));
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
	for (const auto* Name : {TEXT("ClawL"), TEXT("ClawR"), TEXT("RoofL"), TEXT("RoofR")})
	{
		TestTrue(TEXT("No premature takeoff"), Parts.FindChecked(Name)->GetRelativeRotation().IsNearlyZero());
	}
	TestTrue(TEXT("Side slabs flank the opening"), Base->GetSocketLocation(TEXT("SlabL")).Equals(
		Center + FVector(0., -270., 112.), .1) && Base->GetSocketLocation(TEXT("SlabR")).Equals(
		Center + FVector(0., 270., 112.), .1));
	return true;
}

#endif
