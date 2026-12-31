#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHeavenShrineAssets, "GardenOfRealms.Art.HeavenShrineAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmHeavenShrineAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B12")) : nullptr;
	if (!TestNotNull(TEXT("Heaven shrine definition"), Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_B12_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Taixu/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("HeavenShrine/")) + Key + TEXT(".") + Key;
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
	TestTrue(TEXT("Twin pillar shrine fits the site"), FMath::Abs(Bounds.Min.Z) < .2 && Bounds.Max.Z > 940.
		&& Bounds.Max.Z < 1110. && FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100.);
	TestTrue(TEXT("Team colour on the dais"), Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Sword = Load(TEXT("Sword"));
	const auto* Tip = Sword ? Sword->FindSocket(TEXT("Emitter")) : nullptr;
	const auto* Socket = Hull->FindSocket(TEXT("Emitter"));
	TestTrue(TEXT("Emitter follows the sword tip"), Sword && Tip && Socket
		&& Tip->RelativeLocation.Equals({0., 0., 578.}, .2)
		&& Socket->RelativeLocation.Equals(Tip->RelativeLocation + FVector(0., 0., 464.), .2)
		&& FMath::Abs(Sword->GetBoundingBox().Max.Z - Tip->RelativeLocation.Z) < 1.);
	const auto* Dais = Load(TEXT("Dais"));
	TestTrue(TEXT("Freestanding altar"), Dais && Dais->GetBoundingBox().GetSize().Z > 160.);
	for (const TCHAR* Side : {TEXT("L"), TEXT("R")})
	{
		const auto* Pillar = Load(FString(TEXT("Pillar")) + Side);
		const auto* Banner = Load(FString(TEXT("Banner")) + Side);
		TestTrue(TEXT("Separate lightning pillars and wind vanes"), Pillar && Banner
			&& Pillar->GetBoundingBox().GetSize().Z > 690. && Banner->GetBoundingBox().GetSize().X > 225.);
	}
	for (int32 I = 0; I < 4; ++I)
	{
		const auto* Seal = Load(FString::Printf(TEXT("Seal%d"), I));
		TestTrue(TEXT("One illuminated seal per strike"), Seal && Seal->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHeavenShrineRig, "GardenOfRealms.Art.HeavenShrineRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmHeavenShrineRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("TAI_B12"));
	Site->SetMaxHealth(2500);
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
	const auto* Base = Find(TEXT("ShrineBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	const auto* Sword = Find(TEXT("ShrineSword"));
	const auto* Dais = Find(TEXT("ShrineDais"));
	TestTrue(TEXT("Blade aligned with the emitter"), Sword && Dais
		&& Sword->GetRelativeLocation().Equals({0., 0., 464.}, .1)
		&& Sword->GetSocketLocation(TEXT("Emitter")).Equals(Center + FVector(0., 0., 1042.), .2)
		&& Dais->GetRelativeLocation().Equals({0., 0., 58.}, .1));
	for (double Side : {-1., 1.})
	{
		const auto* Pillar = Find(Side > 0. ? TEXT("ShrinePillarL") : TEXT("ShrinePillarR"));
		const auto* Flag = Find(Side > 0. ? TEXT("ShrineBannerL") : TEXT("ShrineBannerR"));
		TestTrue(TEXT("Banners start on the pole tips"), Pillar && Flag
			&& Pillar->GetRelativeLocation().Equals({65., Side * 325., 58.}, .1)
			&& Flag->GetRelativeLocation().Equals({65., Side * 325., 812.}, .1));
	}
	for (int32 I = 0; I < 4; ++I)
	{
		const auto* Seal = Find(*FString::Printf(TEXT("ShrineSeal%d"), I));
		TestTrue(TEXT("Seals start dark on the front sockets"), Seal && !Seal->IsVisible()
			&& Seal->GetRelativeLocation().Equals({-252., (1.5 - I) * 117., 74.}, .1));
	}
	return true;
}

#endif
