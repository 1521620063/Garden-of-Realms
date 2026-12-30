#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Art/RealmFactoryVisual.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDroneArtTest, "GardenOfRealms.Art.FederationDrone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmDroneArtTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto* Drone = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,5200,1200), FRotator::ZeroRotator);
	Drone->Initialize(0, TEXT("FED_U09"));
	Drone->SetMaxHealth(255);
	FRealmBlockout::Dress(Drone, Data);
	auto* Hull = Drone->FindComponentByClass<URealmDroneHull>();
	auto Parts = [Drone](FName Tag)
	{
		return Drone->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
	};
	const auto Fans = Parts(TEXT("DroneRotor"));
	if (!TestTrue(TEXT("Four rotors, two tools and ground shadow"), Hull && Fans.Num() == 4
		&& Parts(TEXT("DroneToolL")).Num() == 1 && Parts(TEXT("DroneToolR")).Num() == 1
		&& Parts(TEXT("DroneShadow")).Num() == 1))
	{
		return false;
	}
	for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Drone))
	{
		TestTrue(TEXT("Three levels of detail without collision"), Mesh->GetStaticMesh()
			&& Mesh->GetStaticMesh()->GetNumLODs() == 3 && !Mesh->CanEverAffectNavigation()
			&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	auto* L = CastChecked<UStaticMeshComponent>(Parts(TEXT("DroneToolL"))[0]);
	auto* R = CastChecked<UStaticMeshComponent>(Parts(TEXT("DroneToolR"))[0]);
	TestTrue(TEXT("Both moving welder sockets"), L->DoesSocketExist(TEXT("Tool_L")) && R->DoesSocketExist(TEXT("Tool_R")));
	auto* Rotor = CastChecked<UStaticMeshComponent>(Fans[0]);
	auto* Shadow = CastChecked<UStaticMeshComponent>(Parts(TEXT("DroneShadow"))[0]);
	const auto Rest = Rotor->GetRelativeRotation();
	Hull->TickComponent(.1f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("Idle rotor and shadow on ground"), !Rest.Equals(Rotor->GetRelativeRotation(), 5.)
		&& FMath::Abs(Shadow->GetComponentLocation().Z) < 10.);
	Drone->AddActorWorldOffset({50.,0.,0.});
	Hull->TickComponent(.1f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("Bank into motion"), Hull->GetRelativeRotation().Pitch < -5.);
	for (int32 Frame = 0; Frame < 4; ++Frame)
	{
		Hull->TickComponent(.01f, LEVELTICK_All, nullptr);
		TestTrue(TEXT("Keep pitch between movement steps"), Hull->GetRelativeRotation().Pitch < -5.);
	}
	Hull->TickComponent(.1f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("Brake with counter pitch"), Hull->GetRelativeRotation().Pitch > 3.);
	Hull->TickComponent(.6f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("Hover settles"), FMath::Abs(Hull->GetRelativeRotation().Pitch) < 2.
		&& FMath::Abs(Hull->GetRelativeLocation().Z) < 16.);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFactoryArtTest, "GardenOfRealms.Art.Factory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmFactoryArtTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto* World = Battle.World;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto& Lines = Battle.Match.Production;
	auto& Power = Battle.Match.Civ.Power;
	const auto Home = Registry->Find(Battle.Match.Harvest.GetCore(0))->GetActorLocation();
	auto Site = [&](FName Key, FVector Offset)
	{
		auto* Actor = World->SpawnActor<ARealmBuilding>(Home + Offset, FRotator::ZeroRotator);
		Actor->Initialize(0, Key);
		return Actor;
	};
	auto* Plant = Site(TEXT("FED_B07"), {0,-2600,0});
	const auto Id = Plant->GetEntityId();
	FRealmBlockout::Dress(Plant, Data);
	auto Part = [Plant](FName Tag)
	{
		const auto Found = Plant->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
	};
	auto* Crane = Part(TEXT("FactoryCrane"));
	auto* Relay = Part(TEXT("FactoryRelay"));
	auto* Gate = Part(TEXT("FactoryGate"));
	auto* Hatch = Part(TEXT("FactoryHatchL"));
	auto* Heavy = Part(TEXT("FactoryHeavy"));
	auto* Light = Part(TEXT("FactoryLight"));
	auto* Drone = Part(TEXT("FactoryDrone"));
	if (!TestTrue(TEXT("Movable factory parts"), Crane && Relay && Gate && Hatch && Heavy && Light && Drone))
	{
		return false;
	}
	for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Plant))
	{
		TestTrue(TEXT("Visual parts leave selection to the proxy"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetNumLODs() == 3);
	}
	auto Step = [&](int32 Count)
	{
		while (Count-- > 0)
		{
			Battle.Match.Civ.AdvanceOneStep();
			Lines.AdvanceOneStep();
		}
	};
	const auto Substation = Site(TEXT("FED_B04"), {1400,-1400,0})->GetEntityId();
	const auto Lab = Site(TEXT("FED_B06"), {-1400,-1400,0})->GetEntityId();
	Lines.Queue(0, Lab, TEXT("Age2"));
	Step(1200);
	const auto Exit = FRealmPlacement::ExitPoint(*Data->GetCatalog().FindBuilding(TEXT("FED_B07")), Plant->GetActorLocation());
	const auto Front = Gate->GetComponentLocation() - Plant->GetActorLocation();
	TestTrue(TEXT("Gate faces the deployment lane"), FMath::Abs(Front.X) < 1. && Front.Y > 360.
		&& Front.Y < Exit.Y - Plant->GetActorLocation().Y);
	const auto GateBox = Gate->Bounds.GetBox();
	TestTrue(TEXT("Barrier is clear of the facade and spans at least four pixels at 180 m"),
		GateBox.Min.Y > Plant->GetActorLocation().Y + 400. && GateBox.GetSize().Y * 1280. / 18000. >= 4.
		&& GateBox.Max.Y < Exit.Y);
	TestTrue(TEXT("Initial standard tooling"), Light->IsVisible() && !Heavy->IsVisible() && !Relay->IsVisible() && !Gate->IsVisible());
	if (!TestTrue(TEXT("Start boosted drone"), Power.Assign(Substation, Id) && Lines.Queue(0, Id, TEXT("FED_U09"))))
	{
		return false;
	}
	Step(10);
	const auto Job = [&]() { return Lines.GetJobs(Id).IsEmpty() ? FRealmProductionJob{} : Lines.GetJobs(Id)[0]; };
	const auto Start = Job();
	const auto AtRest = Crane->GetRelativeLocation();
	TestTrue(TEXT("Boost shown"), Relay->IsVisible());
	TestTrue(TEXT("Switch"), Power.Switch(Id));
	Step(15);
	TestTrue(TEXT("Lift before travel"), Crane->GetRelativeLocation().Z > AtRest.Z + 30. && Light->IsVisible());
	Step(60);
	TestTrue(TEXT("Crane travels with old line sign"), FMath::Abs(Crane->GetRelativeLocation().X - AtRest.X) > 80.
		&& Light->IsVisible() && !Heavy->IsVisible() && Job().Steps == Start.Steps && Job().Paid == Start.Paid);
	Step(25);
	TestTrue(TEXT("Heavy clamps lock"), Heavy->IsVisible() && !Light->IsVisible() && Job().Steps == Start.Steps);
	Registry->Find(Substation)->Destroy();
	Step(20);
	TestTrue(TEXT("Power loss removes only boost"), !Relay->IsVisible() && Heavy->IsVisible() && Job().Steps == Start.Steps + 22);
	const auto Closed = Hatch->GetRelativeLocation();
	const auto AirExit = Exit + FVector(0,0,1200);
	auto* Obstacle = World->SpawnActor<ARealmUnit>(AirExit, FRotator::ZeroRotator);
	Obstacle->Initialize(0, TEXT("FED_U09"));
	int32 Deployments = 0;
	Lines.OnProduced.AddLambda([&](ARealmUnit* Unit)
	{
		++Deployments;
		FRealmBlockout::Dress(Unit, Data);
		auto* Hull = Unit->FindComponentByClass<URealmDroneHull>();
		if (TestNotNull(TEXT("Live hull"), Hull))
		{
			TestTrue(TEXT("Start at hatch"), Hull->GetComponentLocation().Equals(Drone->GetComponentLocation(), .1));
			Hull->TickComponent(.32f, LEVELTICK_All, nullptr);
			const double Gap = FVector::Distance(Hull->GetComponentLocation(), AirExit);
			TestTrue(TEXT("Flight in progress"), Gap > 300. && Gap < 700.);
			Hull->TickComponent(.34f, LEVELTICK_All, nullptr);
			TestTrue(TEXT("Flight reaches exit"), Hull->GetComponentLocation().Equals(AirExit, .1));
		}
		TestTrue(TEXT("Spawn at actual air exit"), Unit->GetDefinitionId() == TEXT("FED_U09")
			&& Unit->GetActorLocation().Equals(AirExit, .1));
	});
	Step(340);
	TestTrue(TEXT("Completed drone held at blocked air exit"), Job().Duration > 0 && Job().Steps == Job().Duration
		&& Gate->IsVisible() && Drone->IsVisible() && !Closed.Equals(Hatch->GetRelativeLocation(), 60.));
	TestTrue(TEXT("Blocked drone waits above its own hatch"), Deployments == 0
		&& FVector::Dist2D(Drone->GetComponentLocation(), AirExit) > 500.
		&& Drone->GetComponentLocation().Z > Plant->GetActorLocation().Z + 650.);
	Obstacle->Destroy();
	Step(1);
	TestTrue(TEXT("Clear exit deploys once"), Deployments == 1 && Lines.GetJobs(Id).IsEmpty() && !Gate->IsVisible() && !Drone->IsVisible());
	Step(20);
	TestTrue(TEXT("Hatches close"), Closed.Equals(Hatch->GetRelativeLocation(), .1));
	return true;
}

#endif
