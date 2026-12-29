#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshSocket.h"
#include "Art/RealmStationVisual.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmStationArt, "GardenOfRealms.Art.FederationStation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmStationArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("FED"));
	const uint32 Id = Match.Harvest->GetCore(0);
	auto* Core = Cast<ARealmBuilding>(Match.Registry->Find(Id));
	if (!TestNotNull(TEXT("Live station"), Core))
	{
		return false;
	}
	FRealmBlockout::Dress(Core, Data);
	auto Parts = [Core](FName Tag) { return Core->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Double rail signals, folding arms, cabin and beacon"), Parts(TEXT("StationSignal")).Num() == 6
		&& Parts(TEXT("StationArm")).Num() == 2 && Parts(TEXT("StationCabin")).Num() == 1
		&& Parts(TEXT("StationBeacon")).Num() == 1 && Parts(TEXT("StationAntenna")).Num() == 1
		&& Parts(TEXT("StationScout")).Num() == 1))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Core))
	{
		TestTrue(TEXT("Three LODs, no picking collision"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B01_Mesh.FED_B01_Mesh"));
	const auto* Exit = Mesh ? Mesh->FindSocket(TEXT("Exit")) : nullptr;
	const auto* Beacon = Mesh ? Mesh->FindSocket(TEXT("Beacon")) : nullptr;
	const auto* Rig = CastChecked<UStaticMeshComponent>(Parts(TEXT("StationCabin"))[0])->GetAttachParent();
	const auto* Spec = Data->GetCatalog().FindBuilding(TEXT("FED_B01"));
	TestTrue(TEXT("Exit socket matches actual spawn"), Spec && Exit && Rig && Rig->GetComponentTransform()
		.TransformPosition(Exit->RelativeLocation).Equals(FRealmPlacement::ExitPoint(*Spec, Core->GetActorLocation()), .1));
	TestTrue(TEXT("Beacon above roof"), Beacon && Beacon->RelativeLocation.Z > 600.);
	auto* View = Core->FindComponentByClass<URealmStationVisual>();
	if (!TestTrue(TEXT("Station production"), View && Match.Lines->Queue(0, Id, TEXT("FED_U02")) != 0))
	{
		return false;
	}
	const auto* Preview = CastChecked<UStaticMeshComponent>(Parts(TEXT("StationScout"))[0]);
	auto Advance = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Match.Lines->AdvanceOneStep();
		}
		View->Present(Core->GetHealth(), Core->GetMaxHealth(), Match.Lines->GetJobs(Id));
	};
	Advance(143);
	const FVector Paused = Preview->GetComponentLocation();
	TestTrue(TEXT("Pause launch"), Preview->IsVisible() && Match.Lines->SetPaused(0, Id, true));
	Advance(30);
	TestTrue(TEXT("No progress while paused"), Paused.Equals(Preview->GetComponentLocation()));
	auto* Blocker = Match.World->SpawnActor<ARealmUnit>(FRealmPlacement::ExitPoint(*Spec, Core->GetActorLocation()), FRotator::ZeroRotator);
	Blocker->Initialize(0, TEXT("FED_U01"));
	Match.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	TestTrue(TEXT("Resume"), Match.Lines->SetPaused(0, Id, false));
	Advance(16);
	const FVector Held = Preview->GetComponentLocation();
	Advance(5);
	TestTrue(TEXT("Blocked exit retains the order without drawing a second vehicle at the exit"),
		!Match.Lines->GetJobs(Id).IsEmpty() && Preview->IsVisible() && Held.Equals(Preview->GetComponentLocation())
		&& FVector::Dist2D(Blocker->GetActorLocation(), Held) > 320.);
	for (auto* Arm : Parts(TEXT("StationArm")))
	{
		const auto* GateArm = CastChecked<UStaticMeshComponent>(Arm);
		TestTrue(TEXT("Both arms rise"), GateArm->Bounds.Origin.Z > GateArm->GetComponentLocation().Z + 65.);
	}
	Blocker->AddActorWorldOffset({2300.,0.,0.});
	Advance(1);
	TestTrue(TEXT("Recruit replaces preview"), !Preview->IsVisible() && Match.Lines->GetJobs(Id).IsEmpty());
	bool bAligned = false;
	for (uint32 UnitId : Match.Registry->OwnedIds(0))
	{
		auto* Recruit = Match.Registry->Find(UnitId);
		if (Recruit && Recruit->GetDefinitionId() == TEXT("FED_U02")
			&& Recruit->GetActorLocation().Equals(FRealmPlacement::ExitPoint(*Spec, Core->GetActorLocation()), 1.))
		{
			FRealmBlockout::Dress(Recruit, Data);
			for (auto* Body : Recruit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutBody")))
			{
				bAligned = CastChecked<UStaticMeshComponent>(Body)->GetForwardVector().Equals(Preview->GetForwardVector(), .01);
			}
		}
	}
	TestTrue(TEXT("Recruit faces down the lane"), bAligned);
	auto Lit = [&]()
	{
		int32 Count = 0;
		for (auto* Part : Parts(TEXT("StationSignal")))
		{
			Count += CastChecked<UStaticMeshComponent>(Part)->IsVisible();
		}
		return Count;
	};
	TestTrue(TEXT("Hit core"), Match.Combat->ScheduleImpact(1, Id, 4500, 1));
	Match.Combat->ResolveStep(1);
	View->Present(Core->GetHealth(), Core->GetMaxHealth(), {});
	// No world time has elapsed since deployment. Both sides remain lit until the arms close.
	TestEqual(TEXT("One working signal pair"), Lit(), 2);
	for (int32 I = 0; I < 100; ++I)
	{
		Core->AdvanceRepairLock();
	}
	Core->Repair(6500);
	View->Present(Core->GetHealth(), Core->GetMaxHealth(), {});
	TestEqual(TEXT("Repaired lights"), Lit(), 6);
	TestTrue(TEXT("Lethal damage"), Match.Combat->ScheduleImpact(1, Id, 6500, 2));
	Match.Combat->ResolveStep(2);
	TestTrue(TEXT("Winner decided immediately"), Match.State->Winner() == 1 && !Match.Registry->Find(Id));
	return true;
}

#endif
