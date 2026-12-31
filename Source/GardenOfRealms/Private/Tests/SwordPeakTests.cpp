#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordPeakAssets, "GardenOfRealms.Art.SwordPeakAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSwordPeakAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B08")) : nullptr;
	if (!TestNotNull(TEXT("Sword peak definition"), Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_B08_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Taixu/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("SwordPeak/")) + Key + TEXT(".") + Key;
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
	TestTrue(TEXT("Tall peak rests inside five by five cells"), FMath::Abs(Bounds.Min.Z) < .2
		&& Bounds.Max.Z > 960. && Bounds.Max.Z < 1200.
		&& FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100.);
	const FVector Launch = FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector, true);
	const auto* Exit = Hull->FindSocket(TEXT("AirExit"));
	const auto* Fixed = Base->FindSocket(TEXT("AirExit"));
	TestTrue(TEXT("Launch point remains fixed when the platform rises"), Exit && Fixed
		&& Exit->RelativeLocation.Equals(Launch,.1) && Fixed->RelativeLocation.Equals(Launch,.1));
	AddInfo(FString::Printf(TEXT("Sword Peak air exit %s"), *Launch.ToString()));
	TestTrue(TEXT("Seat inlay on the foundation"), Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	const auto* Lower = Load(TEXT("Lower"));
	const auto* Upper = Load(TEXT("Upper"));
	const auto* Deck = Load(TEXT("Deck"));
	const auto* Jade = Load(TEXT("Jade"));
	const auto* Threads = Load(TEXT("Threads"));
	TestTrue(TEXT("Stepped rock, jade cradle and suspension cords"), Lower && Upper && Deck && Jade && Threads
		&& Lower->GetBoundingBox().GetSize().Z > 200. && Upper->GetBoundingBox().GetSize().Z > 200.
		&& Jade->GetMaterialIndex(TEXT("mint")) != INDEX_NONE && Threads->GetBoundingBox().GetSize().Z > 80.);
	for (const TCHAR* Side : {TEXT("L"),TEXT("R")})
	{
		const auto* Cloud = Load(FString(TEXT("Cloud")) + Side);
		TestTrue(TEXT("Separate cloud banks on each side of the launch path"), Cloud
			&& Cloud->GetBoundingBox().GetSize().Y > 360. && Cloud->GetBoundingBox().GetSize().X < 370.);
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const auto* Span = Load(FString::Printf(TEXT("Span%d"),Index));
		TestTrue(TEXT("Narrow bridge sections that can break away separately"), Span
			&& Span->GetBoundingBox().GetSize().X < 230. && Span->GetBoundingBox().GetSize().Y > 115.);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordPeakRig, "GardenOfRealms.Art.SwordPeakRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSwordPeakRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("TAI_B08"));
	Site->SetMaxHealth(1700);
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
	const auto* Base = Find(TEXT("PeakBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	const auto* Spec = Data->GetCatalog().FindBuilding(TEXT("TAI_B08"));
	TestTrue(TEXT("Deployment matches the air lane"), Spec && Base->GetSocketLocation(TEXT("AirExit")).Equals(
		FRealmPlacement::ExitPoint(*Spec,Center,true),.1));
	const auto* Lower = Find(TEXT("PeakLower"));
	const auto* Upper = Find(TEXT("PeakUpper"));
	const auto* Deck = Find(TEXT("PeakDeck"));
	const auto* Jade = Find(TEXT("PeakJade"));
	const auto* Threads = Find(TEXT("PeakThreads"));
	TestTrue(TEXT("Stacked crags and suspension anchors"), Lower && Upper && Deck && Jade && Threads
		&& Lower->GetRelativeLocation().Equals({0.,-136.,60.},.1)
		&& Upper->GetRelativeLocation().Equals({0.,-136.,317.},.1)
		&& Jade->GetRelativeLocation().Equals({0.,-136.,542.},.1)
		&& Threads->GetRelativeLocation().Equals({0.,-136.,556.},.1)
		&& Deck->GetRelativeLocation().Equals({0.,-136.,694.},.1));
	for (const TCHAR* Name : {TEXT("PeakCloudL"),TEXT("PeakCloudR")})
	{
		const auto* Bank = Find(Name);
		TestTrue(TEXT("Clouds share a single orbit"), Bank && Bank->GetRelativeLocation().Equals({0.,-63.,526.},.1));
	}
	for (int32 I = 0; I < 3; ++I)
	{
		const auto* Span = Find(*FString::Printf(TEXT("PeakSpan%d"),I));
		TestTrue(TEXT("Each section starts at the previous joint"), Span && Span->GetRelativeLocation().Equals(
			{0.,46. + 145. * I,740.},.1));
	}
	return true;
}

#endif
