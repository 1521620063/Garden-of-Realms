#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace BlackIronFoundryTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("StackL"), TEXT("StackR"), TEXT("Bellows"), TEXT("Wheel"), TEXT("Chain"),
		TEXT("Mold"), TEXT("Stream"), TEXT("Pool"), TEXT("GateL"), TEXT("GateR"), TEXT("SpillL"), TEXT("SpillR")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B07_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("BlackIronFoundry/");
		return LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBlackIronFoundryAssets, "GardenOfRealms.Art.BlackIronFoundryAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBlackIronFoundryAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B07")) : nullptr;
	const auto* Hull = BlackIronFoundryTest::Load(TEXT("Mesh"));
	const auto* Base = BlackIronFoundryTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Black iron foundry specification"), Spec) || !TestNotNull(TEXT("Black iron foundry mesh"), Hull)
		|| !TestNotNull(TEXT("Black iron foundry base"), Base))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Five by four heavy foundry"), Spec->Grid == FIntPoint(5, 4) && Spec->Health == 2100
		&& Bounds.Min.Z > -.1 && Bounds.Max.Z > 520. && Bounds.Max.Z < 780.
		&& Bounds.Min.X >= -500. && Bounds.Min.Y >= -400. && Bounds.Max.X <= 500. && Bounds.Max.Y <= 400.
		&& Bounds.GetSize().X > 960. && Bounds.GetSize().Y > 760.);
	TestEqual(TEXT("Three whole mesh LODs"), Hull->GetNumLODs(), 3);
	for (FName Name : BlackIronFoundryTest::Names)
	{
		const auto* Piece = BlackIronFoundryTest::Load(Name);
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
		const auto* Exit = Source->FindSocket(TEXT("Exit"));
		TestTrue(TEXT("Exit beyond the heavy doors"), Exit && Exit->RelativeLocation.Equals(FVector(0., 650., 0.), .1));
		const auto* Left = Source->FindSocket(TEXT("StackL"));
		const auto* Right = Source->FindSocket(TEXT("StackR"));
		TestTrue(TEXT("The twin flues straddle the mold"), Left && Right
			&& Left->RelativeLocation.Equals(FVector(162., -255., 24.), .1)
			&& Right->RelativeLocation.Equals(FVector(162., 255., 24.), .1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBlackIronFoundryRig, "GardenOfRealms.Art.BlackIronFoundryRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBlackIronFoundryRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("NGT_B07"));
	Site->SetMaxHealth(2100);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	TMap<FName, UStaticMeshComponent*> Parts;
	for (FName Name : BlackIronFoundryTest::Names)
	{
		const FName Tag(*(TEXT("BlackIronFoundry") + Name.ToString()));
		const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Found.Num(), 1))
		{
			return false;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Found[0]);
		Parts.Add(Name, Part);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->GetStaticMesh() == BlackIronFoundryTest::Load(Name));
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
	for (const auto* Name : {TEXT("Stream"), TEXT("Pool"), TEXT("SpillL"), TEXT("SpillR")})
	{
		TestFalse(TEXT("No molten metal at rest"), Parts.FindChecked(Name)->IsVisible());
	}
	TestTrue(TEXT("The hoist spans the full length of the chain"), Base->GetSocketLocation(TEXT("Chain")).Equals(
		Center + FVector(-185., 0., 316.), .1) && Base->GetSocketLocation(TEXT("Mold")).Equals(
		Center + FVector(0., 0., 124.), .1));
	return true;
}

#endif
