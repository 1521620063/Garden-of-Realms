#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpiritCircleAssets, "GardenOfRealms.Art.SpiritCircleAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSpiritCircleAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B04")) : nullptr;
	if (!TestNotNull(TEXT("SpiritCircle definition"), Spec))
	{
		return false;
	}
	for (const TCHAR* Name : {TEXT("Mesh"), TEXT("Base"), TEXT("Stele0"), TEXT("Stele1"), TEXT("Stele2"),
		TEXT("Screen0"), TEXT("Screen1"), TEXT("Screen2"), TEXT("Jade0"), TEXT("Jade1"), TEXT("Jade2"),
		TEXT("Light0"), TEXT("Light1"), TEXT("Light2")})
	{
		const bool bWhole = FCString::Strcmp(Name, TEXT("Mesh")) == 0;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/%sTAI_B04_%s.TAI_B04_%s"),
			bWhole ? TEXT("") : TEXT("SpiritCircle/"), Name, Name);
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Mesh))
		{
			continue;
		}
		TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
		if (bWhole)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Three by three platform and three elevated steles"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 360.
				&& Bounds.Min.X >= -300. && Bounds.Max.X <= 300. && Bounds.Min.Y >= -300. && Bounds.Max.Y <= 300.
				&& Bounds.GetSize().X > 560. && Bounds.GetSize().Y > 560.);
		}
		if (bWhole || FCString::Strcmp(Name, TEXT("Base")) == 0)
		{
			const auto* Retreat = Mesh->FindSocket(TEXT("Retreat"));
			const auto* Formation = Mesh->FindSocket(TEXT("Formation"));
			TestTrue(TEXT("Meditation mat and formation axis"), Retreat && Formation
				&& Retreat->RelativeLocation.Equals(FVector(0.,0.,58.), .1)
				&& Formation->RelativeLocation.Equals(FVector(0.,0.,102.), .1));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpiritCircleRig, "GardenOfRealms.Art.SpiritCircleRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSpiritCircleRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("TAI_B04"));
	Site->SetMaxHealth(950);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag) -> UStaticMeshComponent*
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	const auto* Base = Find(TEXT("CircleBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	TestTrue(TEXT("Retreat on mat"), Base->GetSocketLocation(TEXT("Retreat")).Equals(Center + FVector(0.,0.,58.), .1));
	for (int32 I = 0; I < 3; ++I)
	{
		const auto* Stone = Find(*FString::Printf(TEXT("CircleStele%d"), I));
		const auto* Light = Find(*FString::Printf(TEXT("CircleLight%d"), I));
		const auto* Screen = Find(*FString::Printf(TEXT("CircleScreen%d"), I));
		const auto* Jade = Find(*FString::Printf(TEXT("CircleJade%d"), I));
		if (!Stone || !Light || !Screen || !Jade)
		{
			return false;
		}
		TestTrue(TEXT("Unlit rune aligned with stone"), !Light->IsVisible()
			&& Stone->GetComponentLocation().Equals(Light->GetComponentLocation(), .1)
			&& FMath::IsNearlyEqual(FVector::Dist2D(Stone->GetComponentLocation(), Center),234.,.1));
		TestTrue(TEXT("Segment rotates around the formation socket"), Jade->GetComponentLocation().Equals(
			Base->GetSocketLocation(TEXT("Formation")), .1));
		TestTrue(TEXT("Screen starts below jade"), Screen->GetRelativeScale3D().Z <= 1.
			&& Screen->GetComponentLocation().Equals(Center + FVector(0.,0.,50.),.1));
	}
	for (const auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Site))
	{
		TestTrue(TEXT("No extra navigation or selection targets"),
			Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
	}
	return true;
}

#endif
