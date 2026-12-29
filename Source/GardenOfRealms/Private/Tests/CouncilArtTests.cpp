#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Art/RealmCouncilVisual.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCouncilArt, "GardenOfRealms.Art.Council",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmCouncilArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	const uint32 Id = Match.Harvest->GetCore(0);
	auto* Core = Cast<ARealmBuilding>(Match.Registry->Find(Id));
	if (!TestNotNull(TEXT("Live council"), Core))
	{
		return false;
	}
	FRealmBlockout::Dress(Core, Data);
	auto Parts = [Core](FName Tag) { return Core->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Root platform, five crowns, seven seats and beacon"), Parts(TEXT("CouncilBase")).Num() == 1
		&& Parts(TEXT("CouncilCrown")).Num() == 5 && Parts(TEXT("CouncilSeat")).Num() == 7
		&& Parts(TEXT("CouncilBeacon")).Num() == 1))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Core))
	{
		TestTrue(TEXT("Three LODs, no picking collision"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
	}
	auto* Visual = Core->FindComponentByClass<URealmCouncilVisual>();
	auto* Crown = CastChecked<UStaticMeshComponent>(Parts(TEXT("CouncilCrown"))[0]);
	auto* Beacon = CastChecked<UStaticMeshComponent>(Parts(TEXT("CouncilBeacon"))[0]);
	const auto* Definition = Data->GetCatalog().FindBuilding(TEXT("EMR_B01"));
	if (!Visual || !Definition || !TestEqual(TEXT("Full health"), Core->GetHealth(), 6500))
	{
		return false;
	}
	const FVector Exit = FRealmPlacement::ExitPoint(*Definition, Core->GetActorLocation()) - Core->GetActorLocation();
	TestTrue(TEXT("Root steps face the scout exit"), Visual->GetForwardVector().Equals(Exit.GetSafeNormal(), .001));
	const int32 Bud = Crown->GetMaterialIndex(TEXT("bud"));
	auto* Green = Crown->GetMaterial(Bud);
	const double Height = Crown->GetRelativeLocation().Z;
	TestTrue(TEXT("Live canopy and beacon"), Green && Beacon->IsVisible());
	TestTrue(TEXT("Nonlethal volley"), Match.Combat->ScheduleImpact(1, Id, 4200, 1));
	Match.Combat->ResolveStep(1);
	Visual->Present(Core->GetHealth(), Core->GetMaxHealth());
	TestTrue(TEXT("Wilt, retain beacon"), Crown->GetMaterial(Bud) != Green
		&& Crown->GetRelativeLocation().Z < Height && Beacon->IsVisible());
	for (int32 I = 0; I < 100; ++I)
	{
		Core->AdvanceRepairLock();
	}
	Core->Repair(6500);
	Visual->Present(Core->GetHealth(), Core->GetMaxHealth());
	TestTrue(TEXT("Canopy recovers"), Crown->GetMaterial(Bud) == Green && Crown->GetRelativeLocation().Z == Height);
	TestTrue(TEXT("Lethal volley"), Match.Combat->ScheduleImpact(1, Id, 10000, 2));
	Match.Combat->ResolveStep(2);
	TestTrue(TEXT("Core retired in impact step"), Match.State->Winner() == 1 && !Match.Registry->Find(Id));
	int32 Remnants = 0;
	for (TActorIterator<AActor> It(Match.World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("CouncilRemnant")))
		{
			++Remnants;
			TestFalse(TEXT("No selectable entity in the remains"), It->IsA<ARealmEntity>());
			for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(*It))
			{
				TestTrue(TEXT("No remnant collision"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			}
		}
	}
	TestEqual(TEXT("One local prop"), Remnants, 1);
	return true;
}

#endif
