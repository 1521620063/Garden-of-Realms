#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace SoulSpireTest
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Tower"), TEXT("Crown"), TEXT("Prism"), TEXT("Tip"),
		TEXT("FinL"), TEXT("FinR"), TEXT("Flare"), TEXT("Ray")
	};

	const UStaticMesh* Load(FName Name)
	{
		const FString Key = TEXT("NGT_B09_") + Name.ToString();
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("SoulSpire/");
		return LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSoulSpireAssets, "GardenOfRealms.Art.SoulSpireAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSoulSpireAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B09")) : nullptr;
	const auto* Hull = SoulSpireTest::Load(TEXT("Mesh"));
	const auto* Base = SoulSpireTest::Load(TEXT("Base"));
	if (!TestNotNull(TEXT("Soul spire specification"), Spec) || !TestNotNull(TEXT("Soul spire mesh"), Hull)
		|| !TestNotNull(TEXT("Soul spire base"), Base))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Two by two high air defense"), Spec->Grid == FIntPoint(2, 2) && Spec->Health == 1000
		&& Bounds.Min.Z > -.1 && FMath::IsNearlyEqual(Bounds.Max.Z, 960., .1)
		&& Bounds.Min.X >= -200. && Bounds.Min.Y >= -200. && Bounds.Max.X <= 200. && Bounds.Max.Y <= 200.
		&& Bounds.GetSize().X > 365. && Bounds.GetSize().Y > 365.);
	TestEqual(TEXT("Three whole mesh LODs"), Hull->GetNumLODs(), 3);
	for (FName Name : SoulSpireTest::Names)
	{
		const auto* Piece = SoulSpireTest::Load(Name);
		if (!TestNotNull(Name.ToString(), Piece))
		{
			continue;
		}
		TestEqual(Name.ToString() + TEXT(" LODs"), Piece->GetNumLODs(), 3);
		const auto* Pivot = Base->FindSocket(Name);
		const auto* Rest = Hull->FindSocket(Name);
		TestTrue(Name.ToString() + TEXT(" pivot"), Pivot && Rest && Pivot->RelativeLocation.Equals(Rest->RelativeLocation, .1));
		if (Name == TEXT("Ray") || Name == TEXT("Flare"))
		{
			TestTrue(TEXT("Cold fire crystal"), Piece->GetMaterialIndex(TEXT("coldwick")) != INDEX_NONE);
		}
	}
	for (const auto* Source : {Base, Hull})
	{
		const auto* Muzzle = Source->FindSocket(TEXT("Muzzle"));
		TestTrue(TEXT("Upright muzzle"), Muzzle && Muzzle->RelativeLocation.Equals(FVector(0., 0., 860.), .1));
	}
	const auto* Prism = SoulSpireTest::Load(TEXT("Prism"));
	const auto* Socket = Prism ? Prism->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Muzzle follows the prism"), Socket && Socket->RelativeLocation.Equals(FVector(0., 0., 260.), .1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSoulSpireRig, "GardenOfRealms.Art.SoulSpireRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSoulSpireRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("NGT_B09"));
	Site->SetMaxHealth(1000);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	TMap<FName, UStaticMeshComponent*> Parts;
	for (FName Name : SoulSpireTest::Names)
	{
		const FName Tag(*(TEXT("SoulSpire") + Name.ToString()));
		const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" unique"), Found.Num(), 1))
		{
			return false;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Found[0]);
		Parts.Add(Name, Part);
		TestTrue(Tag.ToString() + TEXT(" display only"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->GetStaticMesh() == SoulSpireTest::Load(Name));
	}
	auto* Base = Parts.FindChecked(TEXT("Base"));
	auto* Crown = Parts.FindChecked(TEXT("Crown"));
	const int32 Band = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Owner band"), Band != INDEX_NONE && Base->GetMaterial(Band)
		&& Base->GetMaterial(Band) != Base->GetStaticMesh()->GetMaterial(Band));
	for (const auto& Pair : Parts)
	{
		TestTrue(Pair.Key.ToString() + TEXT(" assembled at rest"),
			Pair.Value->GetComponentLocation().Equals(Base->GetSocketLocation(Pair.Key), .1));
	}
	auto* Prism = Parts.FindChecked(TEXT("Prism"));
	auto* Ray = Parts.FindChecked(TEXT("Ray"));
	auto* Flare = Parts.FindChecked(TEXT("Flare"));
	TestTrue(TEXT("No shot during assembly"), !Ray->IsVisible() && !Flare->IsVisible());
	Crown->SetRelativeRotation(FRotator(0., 90., 0.));
	Prism->SetRelativeRotation(FRotator(-60., 0., 0.));
	const FVector Aim = FRotator(30., 90., 0.).Vector();
	const FVector Pivot = Center + FVector(0., 0., 600.);
	const FVector Muzzle = Pivot + Aim * 260.;
	TestTrue(TEXT("Prism and both effects rotate about the trunnion"),
		Prism->GetSocketLocation(TEXT("Muzzle")).Equals(Muzzle, .1)
		&& Parts.FindChecked(TEXT("Tip"))->GetComponentLocation().Equals(Pivot + Aim * 144., .1)
		&& Ray->GetComponentLocation().Equals(Muzzle, .1) && Ray->GetUpVector().Equals(Aim, .001)
		&& Flare->GetComponentLocation().Equals(Muzzle, .1));
	TestTrue(TEXT("Crown turns the fins without pitching them"),
		Parts.FindChecked(TEXT("FinL"))->GetComponentLocation().Equals(Center + FVector(113., 0., 528.), .1)
		&& Parts.FindChecked(TEXT("FinR"))->GetComponentLocation().Equals(Center + FVector(-113., 0., 528.), .1));
	return true;
}

#endif
