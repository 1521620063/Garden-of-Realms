#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpiritForgeAssets, "GardenOfRealms.Art.SpiritForgeAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSpiritForgeAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B07")) : nullptr;
	if (!TestNotNull(TEXT("SpiritForge definition"), Spec))
	{
		return false;
	}
	for (const TCHAR* Name : {TEXT("Mesh"), TEXT("Base"), TEXT("Frame"), TEXT("Hammer"), TEXT("Handle"),
		TEXT("Wing0"), TEXT("Wing1"), TEXT("Furnace"), TEXT("Billet"), TEXT("Door0"),
		TEXT("Door1"), TEXT("Fire"), TEXT("Anvil")})
	{
		const bool bWhole = FCString::Strcmp(Name, TEXT("Mesh")) == 0;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/%sTAI_B07_%s.TAI_B07_%s"),
			bWhole ? TEXT("") : TEXT("SpiritForge/"), Name, Name);
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Mesh))
		{
			continue;
		}
		TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
		if (bWhole)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Five by four forge below the crossbeam"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 580. && Bounds.Max.Z < 850.
				&& Bounds.Min.X >= -500. && Bounds.Max.X <= 500. && Bounds.Min.Y >= -400. && Bounds.Max.Y <= 400.
				&& Bounds.GetSize().X > 950. && Bounds.GetSize().Y > 750.);
		}
		if (bWhole || FCString::Strcmp(Name, TEXT("Base")) == 0)
		{
			const auto* Exit = Mesh->FindSocket(TEXT("Exit"));
			const FVector Landing = FRealmPlacement::ExitPoint(*Spec,FVector::ZeroVector,false);
			TestTrue(TEXT("Exit matches the production landing point"), Exit && Exit->RelativeLocation.Equals(Landing, .1));
			AddInfo(FString::Printf(TEXT("Spirit Forge ground exit %s"), *Landing.ToString()));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpiritForgeRig, "GardenOfRealms.Art.SpiritForgeRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSpiritForgeRig::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("TAI_B07"));
	Site->SetMaxHealth(2100);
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
	const auto* Base = Find(TEXT("ForgeBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	const auto* Spec = Data->GetCatalog().FindBuilding(TEXT("TAI_B07"));
	TestTrue(TEXT("Deployment matches the door axis"), Spec && Base->GetSocketLocation(TEXT("Exit")).Equals(
		FRealmPlacement::ExitPoint(*Spec,Center,false),.1));
	const auto* Frame = Find(TEXT("ForgeFrame"));
	const auto* Hammer = Find(TEXT("ForgeHammer"));
	const auto* Handle = Find(TEXT("ForgeHandle"));
	const auto* Anvil = Find(TEXT("ForgeAnvil"));
	const auto* Furnace = Find(TEXT("ForgeFurnace"));
	const auto* Fire = Find(TEXT("ForgeFire"));
	const auto* Billet = Find(TEXT("ForgeBillet"));
	TestTrue(TEXT("Hammer hangs from the crossbeam over the anvil"), Frame && Hammer && Handle && Anvil
		&& Frame->GetComponentLocation().Equals(Center + FVector(159.,-36.,38.),.1)
		&& Handle->GetComponentLocation().Equals(Center + FVector(0.,-36.,541.),.1)
		&& Hammer->GetComponentLocation().Equals(Center + FVector(0.,-36.,304.),.1)
		&& Anvil->GetComponentLocation().Equals(Center + FVector(0.,-36.,38.),.1));
	const auto* Arm = Find(TEXT("ForgeArm"));
	TestTrue(TEXT("The support spans the screen behind the hammer and clears the gate"), Frame && Hammer
		&& Frame->GetForwardVector().Equals(FVector::RightVector,.01)
		&& Frame->Bounds.GetBox().Min.X > Hammer->Bounds.GetBox().Max.X
		&& Frame->Bounds.GetBox().Min.Y > Center.Y - 400. && Frame->Bounds.GetBox().Max.Y < Center.Y + 400.
		&& Frame->GetComponentTransform().TransformPosition({198.,0.,0.}).Y + 47. < Center.Y + 170.);
	TestTrue(TEXT("Cantilever connects the rear frame to the handle pivot"), Arm && Frame && Handle
		&& Arm->GetComponentLocation().Equals(Frame->GetComponentLocation() + FVector(0.,0.,503.),.1)
		&& Arm->GetComponentTransform().TransformPosition({0.,0.,-191.}).Equals(Handle->GetComponentLocation(),.1));
	TestTrue(TEXT("No active job on initial assembly"), Furnace && Fire && Billet && !Billet->IsVisible() && !Fire->IsVisible()
		&& Furnace->GetComponentLocation().Equals(Center + FVector(0.,-233.,38.),.1)
		&& Fire->GetComponentLocation().Equals(Center + FVector(0.,-154.,164.),.1));
	for (int32 I = 0; I < 2; ++I)
	{
		const auto* Wing = Find(*FString::Printf(TEXT("ForgeWing%d"),I));
		const auto* Door = Find(*FString::Printf(TEXT("ForgeDoor%d"),I));
		const double Side = I ? 1. : -1.;
		TestTrue(TEXT("Closed gates between the side workshops"), Wing && Door
			&& Wing->GetComponentLocation().Equals(Center + FVector(Side * 347.,-25.,38.),.1)
			&& Door->GetComponentLocation().Equals(Center + FVector(Side * 171.,184.,44.),.1)
			&& Door->GetRelativeRotation().IsNearlyZero());
	}
	return true;
}

#endif
