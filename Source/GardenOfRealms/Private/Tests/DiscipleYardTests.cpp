#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmYardAssets, "GardenOfRealms.Art.DiscipleYardAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmYardAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B03")) : nullptr;
	if (!TestNotNull(TEXT("Yard definition"), Spec))
	{
		return false;
	}
	for (const TCHAR* Name : {TEXT("Mesh"), TEXT("Base"), TEXT("WingL"), TEXT("WingR"), TEXT("Gallery"),
		TEXT("DoorL"), TEXT("DoorR"), TEXT("Dummy"), TEXT("Rack"), TEXT("Swords")})
	{
		const bool bWhole = FCString::Strcmp(Name, TEXT("Mesh")) == 0;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/%sTAI_B03_%s.TAI_B03_%s"),
			bWhole ? TEXT("") : TEXT("DiscipleYard/"), Name, Name);
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Mesh))
		{
			continue;
		}
		TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
		if (bWhole)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Full four by three foundation and raised roof"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 440.
				&& Bounds.Min.X >= -400. && Bounds.Max.X <= 400. && Bounds.Min.Y >= -300. && Bounds.Max.Y <= 300.
				&& Bounds.GetSize().X > 750. && Bounds.GetSize().Y > 560.);
		}
		if (bWhole || FCString::Strcmp(Name, TEXT("Base")) == 0)
		{
			const auto* Socket = Mesh->FindSocket(TEXT("Exit"));
			const FVector Point = FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector);
			TestTrue(TEXT("Front courtyard exit"), Socket && Socket->RelativeLocation.Equals(Point, .1)
				&& Point.Equals(FVector(0.,550.,0.), .1));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmYardRig, "GardenOfRealms.Art.DiscipleYardRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmYardRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	const FVector Center(4200.,-7200.,0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("TAI_B03"));
	Site->SetMaxHealth(1100);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	for (const TCHAR* Name : {TEXT("Base"), TEXT("WingL"), TEXT("WingR"), TEXT("Gallery"),
		TEXT("DoorL"), TEXT("DoorR"), TEXT("Dummy"), TEXT("Rack"), TEXT("Swords")})
	{
		const FName Tag(*(FString(TEXT("Yard")) + Name));
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Name, Parts.Num(), 1))
		{
			continue;
		}
		const auto* Part = CastChecked<UStaticMeshComponent>(Parts[0]);
		TestTrue(TEXT("Nonblocking art"), !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		if (Tag == TEXT("YardBase"))
		{
			const int32 Stripe = Part->GetMaterialIndex(TEXT("lamp"));
			TestTrue(TEXT("Seat color"), Stripe != INDEX_NONE && Part->GetMaterial(Stripe)
				&& Part->GetMaterial(Stripe) != Part->GetStaticMesh()->GetMaterial(Stripe));
			TestTrue(TEXT("Lane center"), Part->GetSocketLocation(TEXT("Exit")).Equals(Center + FVector(0.,550.,0.), .1));
		}
		if (Tag == TEXT("YardDummy") || Tag == TEXT("YardRack"))
		{
			const auto Bounds = Part->Bounds.GetBox();
			TestTrue(TEXT("Keep central lane clear"), Bounds.Max.X < Center.X - 110. || Bounds.Min.X > Center.X + 110.);
		}
	}
	return true;
}

#endif
