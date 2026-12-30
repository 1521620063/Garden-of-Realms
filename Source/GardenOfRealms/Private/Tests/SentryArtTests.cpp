#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

namespace
{
TAutoConsoleVariable<int32> SentrySiteX(TEXT("Realm.SentrySiteX"), -1, TEXT("PIE build point X in cm"));
TAutoConsoleVariable<int32> SentrySiteY(TEXT("Realm.SentrySiteY"), -1, TEXT("PIE build point Y in cm"));

void FindSentrySite(const TArray<FString>& Args, UWorld* World)
{
	SentrySiteX.AsVariable()->Set(-1, ECVF_SetByCode);
	SentrySiteY.AsVariable()->Set(-1, ECVF_SetByCode);
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || (Args[0] != TEXT("FED_B03") && Args[0] != TEXT("FED_B05")))
	{
		return;
	}
	const auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	const FName Kind(*Args[0]);
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("FED_B01"))
		{
			continue;
		}
		const FIntPoint Home = FRealmPlacement::Snap(It->GetActorLocation());
		const int32 Side = Kind == TEXT("FED_B03") ? -1 : 1;
		for (int32 X : {7, 8, 9, 6, 10, 11, 12})
		{
			for (int32 Y : {-7, 6, -5, 4, -3, 2, 0, -9, 8})
			{
				const auto Cell = Home + FIntPoint(Side * X, Y);
				if (Rules.Check(1, Kind, Cell) == ERealmPlacementResult::Allowed)
				{
					const auto Point = FRealmPlacement::Center(Cell);
					SentrySiteX.AsVariable()->Set(static_cast<int32>(Point.X), ECVF_SetByCode);
					SentrySiteY.AsVariable()->Set(static_cast<int32>(Point.Y), ECVF_SetByCode);
					return;
				}
			}
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs SentrySiteProbe(TEXT("Realm.TestSentrySite"), TEXT("Find a legal guest construction cell in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FindSentrySite));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSentryArt, "GardenOfRealms.Art.FederationSentry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSentryArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("FED"));
	const FVector Center(4200.,-7200.,0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("FED_B05"));
	Site->SetMaxHealth(820);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag)
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return TestEqual(*Tag.ToString(), Parts.Num(), 1) ? CastChecked<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Base = Find(TEXT("SentryBase"));
	auto* Mount = Find(TEXT("SentryMount"));
	auto* Head = Find(TEXT("SentryHead"));
	auto* Barrel = Find(TEXT("SentryBarrel"));
	if (!Base || !Mount || !Head || !Barrel)
	{
		return false;
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B05_Mesh.FED_B05_Mesh"));
	if (!TestTrue(TEXT("Whole sentry with three LODs"), Hull && Hull->GetNumLODs() == 3))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Low ground turret within two by two cells"), Bounds.Min.Z >= -.1 && Bounds.Max.Z < 300.
		&& Bounds.Min.X >= -200. && Bounds.Max.X <= 200. && Bounds.Min.Y >= -200. && Bounds.Max.Y <= 200.);
	const auto* Tip = Hull->FindSocket(TEXT("Muzzle"));
	TestTrue(TEXT("Single muzzle ahead of cradle matches the assembled model"), Tip && Barrel->DoesSocketExist(TEXT("Muzzle"))
		&& Barrel->GetSocketLocation(TEXT("Muzzle")).Equals(Center + Tip->RelativeLocation, .1)
		&& Tip->RelativeLocation.X > 160. && FMath::Abs(Tip->RelativeLocation.Y) < .1
		&& Tip->RelativeLocation.Z > 130. && Tip->RelativeLocation.Z < 240.);
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat stripe"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Site))
	{
		TestTrue(TEXT("Three LODs, no extra navigation or click targets"), Part->GetStaticMesh()
			&& Part->GetStaticMesh()->GetNumLODs() == 3 && !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	return true;
}

#endif
