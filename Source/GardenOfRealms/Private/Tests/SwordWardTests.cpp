#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordWardAssets, "GardenOfRealms.Art.SwordWardAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSwordWardAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B05")) : nullptr;
	if (!TestNotNull(TEXT("SwordWard definition"), Spec))
	{
		return false;
	}
	for (const TCHAR* Name : {TEXT("Mesh"), TEXT("Base"), TEXT("Rack0"), TEXT("Rack1"), TEXT("Rack2"),
		TEXT("Blade0"), TEXT("Blade1"), TEXT("Blade2"), TEXT("Patrol0"), TEXT("Patrol1")})
	{
		const bool bWhole = FCString::Strcmp(Name, TEXT("Mesh")) == 0;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/%sTAI_B05_%s.TAI_B05_%s"),
			bWhole ? TEXT("") : TEXT("SwordWard/"), Name, Name);
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Mesh))
		{
			continue;
		}
		TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
		if (bWhole)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Low two by two plinth"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 130. && Bounds.Max.Z < 200.
				&& Bounds.Min.X >= -200. && Bounds.Max.X <= 200. && Bounds.Min.Y >= -200. && Bounds.Max.Y <= 200.
				&& Bounds.GetSize().X > 360. && Bounds.GetSize().Y > 360.);
		}
		if (bWhole || FCString::Strcmp(Name, TEXT("Base")) == 0)
		{
			const auto* Muzzle = Mesh->FindSocket(TEXT("Muzzle"));
			TestTrue(TEXT("Central blade tip"), Muzzle && Muzzle->RelativeLocation.Equals(FVector(181.,0.,154.), .1));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordWardRig, "GardenOfRealms.Art.SwordWardRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSwordWardRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("TAI_B05"));
	Site->SetMaxHealth(820);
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
	const auto* Base = Find(TEXT("WardBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	TestTrue(TEXT("Muzzle on raised blade"), Base->GetSocketLocation(TEXT("Muzzle")).Equals(Center + FVector(181.,0.,154.), .1));
	for (int32 I = 0; I < 3; ++I)
	{
		const auto* Rack = Find(*FString::Printf(TEXT("WardRack%d"), I));
		const auto* Blade = Find(*FString::Printf(TEXT("WardBlade%d"), I));
		const double Lane = I == 0 ? 0. : I == 1 ? 86. : -86.;
		TestTrue(TEXT("Three launch lanes with raised spine"), Rack && Blade && Blade->GetAttachParent() == Rack
			&& Rack->GetComponentLocation().Equals(Center + FVector(0.,Lane,58.), .1)
			&& Blade->GetComponentLocation().Equals(Center + FVector(0.,Lane,I ? 119. : 154.), .1));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const auto* Patrol = Find(*FString::Printf(TEXT("WardPatrol%d"), I));
		TestTrue(TEXT("Short blades share the central pivot"), Patrol
			&& Patrol->GetComponentLocation().Equals(Center + FVector(0.,0.,82.), .1));
	}
	return true;
}

#endif
