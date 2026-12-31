#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmShedAssets, "GardenOfRealms.Art.CrystalShedAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmShedAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("EMR_B02")) : nullptr;
	if (!TestNotNull(TEXT("Shed definition"), Spec))
	{
		return false;
	}
	for (const TCHAR* Name : {TEXT("Mesh"), TEXT("Base"), TEXT("Frame"), TEXT("Roof"), TEXT("Lashings"),
		TEXT("Beam"), TEXT("Weight"), TEXT("Pan"), TEXT("Sacks"), TEXT("Ropes"), TEXT("Door"), TEXT("Streamers")})
	{
		const bool bWhole = FCString::Strcmp(Name, TEXT("Mesh")) == 0;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/%sEMR_B02_%s.EMR_B02_%s"),
			bWhole ? TEXT("") : TEXT("CrystalShed/"), Name, Name);
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Mesh))
		{
			continue;
		}
		TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
		if (FCString::Strcmp(Name, TEXT("Beam")) == 0)
		{
			TestTrue(TEXT("Scale crossbar spans the court"), Mesh->GetBoundingBox().GetSize().X > 460.);
		}
		if (FCString::Strcmp(Name, TEXT("Pan")) == 0)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Wide suspended weighing pan"), Bounds.GetSize().X > 165. && Bounds.Min.Z < -98.);
		}
		if (FCString::Strcmp(Name, TEXT("Roof")) == 0)
		{
			TestTrue(TEXT("Keep forecourt open from above"), Mesh->GetBoundingBox().GetSize().Y < 520.);
		}
		if (bWhole)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Full four by four foundation and raised roof"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 550.
				&& Bounds.Min.X >= -400. && Bounds.Max.X <= 400. && Bounds.Min.Y >= -400. && Bounds.Max.Y <= 400.
				&& Bounds.GetSize().X > 750. && Bounds.GetSize().Y > 750.);
		}
		if (bWhole || FCString::Strcmp(Name, TEXT("Base")) == 0)
		{
			for (FName Key : {FName(TEXT("Dock")), FName(TEXT("Exit"))})
			{
				const auto* Socket = Mesh->FindSocket(Key);
				const FVector Point = Key == TEXT("Dock") ? FVector(0.,550.,0.) : FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector);
				TestTrue(*Key.ToString(), Socket && Socket->RelativeLocation.Equals(Point, .1));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmShedRig, "GardenOfRealms.Art.CrystalShedRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmShedRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	const FVector Center(4200.,-7200.,0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("EMR_B02"));
	Site->SetMaxHealth(1500);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	for (const TCHAR* Name : {TEXT("Base"), TEXT("Frame"), TEXT("Roof"), TEXT("Lashings"),
		TEXT("Beam"), TEXT("Weight"), TEXT("Pan"), TEXT("Sacks"), TEXT("Ropes"), TEXT("Door"), TEXT("Streamers")})
	{
		const FName Tag(*(FString(TEXT("Shed")) + Name));
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Name, Parts.Num(), 1))
		{
			continue;
		}
		const auto* Part = CastChecked<UStaticMeshComponent>(Parts[0]);
		TestTrue(TEXT("Nonblocking art"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		if (Tag == TEXT("ShedBase"))
		{
			const int32 Stripe = Part->GetMaterialIndex(TEXT("lamp"));
			TestTrue(TEXT("Seat color"), Stripe != INDEX_NONE && Part->GetMaterial(Stripe)
				&& Part->GetMaterial(Stripe) != Part->GetStaticMesh()->GetMaterial(Stripe));
			TestTrue(TEXT("Queue and spawn"), Part->GetSocketLocation(TEXT("Dock")).Equals(Center + FVector(0.,550.,0.), .1)
				&& Part->GetSocketLocation(TEXT("Exit")).Equals(Center + FVector(0.,650.,0.), .1));
		}
		if (Tag == TEXT("ShedSacks"))
		{
			TestFalse(TEXT("No phantom delivery"), Part->IsVisible());
		}
	}
	return true;
}

#endif
