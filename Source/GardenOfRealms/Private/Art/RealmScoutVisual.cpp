#include "Art/RealmScoutVisual.h"
#include "Art/RealmStationVisual.h"

#include "Art/RealmWheelContact.h"
#include "Art/RealmBridgeVisual.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Units/RealmUnit.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"

URealmScoutVisual::URealmScoutVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmScoutVisual::Attach(ARealmEntity* Entity, UMaterialInterface* SeatColor)
{
	if (Entity->FindComponentByClass<URealmScoutVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Entity, SeatColor);
	if (!Rig)
	{
		return false;
	}
	const auto* Registry = Entity->GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->OwnedIds(Entity->GetOwnerSeat()))
	{
		const auto* Site = Registry->Find(Id);
		if (Site && Site->GetDefinitionId() == TEXT("FED_B01"))
		{
			const auto* Station = Site->FindComponentByClass<URealmStationVisual>();
			if (Station && Station->LaunchPoint().Equals(Entity->GetActorLocation(), 1.))
			{
				Rig->Heading = Station->GetComponentRotation().Yaw;
				Rig->SetRelativeRotation(FRotator(0., Rig->Heading, 0.));
			}
			break;
		}
	}
	return true;
}

URealmScoutVisual* URealmScoutVisual::Assemble(AActor* Entity, UMaterialInterface* SeatColor)
{
	auto Load = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Scout/FED_U02_%s.FED_U02_%s"), Name, Name);
		return LoadObject<UStaticMesh>(nullptr, *Path);
	};
	auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U02_Mesh.FED_U02_Mesh"));
	const auto* Eye = Hull ? Hull->FindSocket(TEXT("Sensor")) : nullptr;
	const auto* Barrel = Hull ? Hull->FindSocket(TEXT("Gun")) : nullptr;
	auto* BodyMesh = Load(TEXT("Body"));
	auto* Wheel = Load(TEXT("Wheel"));
	auto* Head = Load(TEXT("Sensor"));
	auto* Cannon = Load(TEXT("Gun"));
	auto* Left = Load(TEXT("Left"));
	auto* Right = Load(TEXT("Right"));
	auto* Whip = Load(TEXT("Antenna"));
	if (!Eye || !Barrel || !BodyMesh || !Wheel || !Head || !Cannon || !Left || !Right || !Whip)
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmScoutVisual>(Entity);
	Rig->SetupAttachment(Entity->GetRootComponent());
	Rig->Previous = Entity->GetActorLocation();
	Rig->GunBase = Barrel->RelativeLocation;
	Rig->RegisterComponent();
	auto Part = [Entity](USceneComponent* Parent, UStaticMesh* Mesh, FName Tag, FVector Pivot)
	{
		auto* Piece = NewObject<UStaticMeshComponent>(Entity);
		Piece->SetupAttachment(Parent);
		Piece->SetStaticMesh(Mesh);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->ComponentTags.Add(Tag);
		Piece->SetRelativeLocation(Pivot);
		Piece->RegisterComponent();
		return Piece;
	};
	Rig->Body = Part(Rig, BodyMesh, TEXT("ScoutBody"), FVector::ZeroVector);
	Rig->Body->SetMaterialByName(TEXT("lamp"), SeatColor);
	Rig->Antenna = Part(Rig->Body, Whip, TEXT("ScoutAntenna"), {-112.,52.,112.});
	Rig->Gun = Part(Rig->Body, Cannon, TEXT("ScoutGun"), Rig->GunBase);
	Rig->Sensor = Part(Rig->Body, Head, TEXT("ScoutSensor"), Eye->RelativeLocation);
	Rig->Doors.Add(Part(Rig->Sensor, Left, TEXT("ScoutShutter"), FVector::ZeroVector));
	Rig->Doors.Add(Part(Rig->Sensor, Right, TEXT("ScoutShutter"), FVector::ZeroVector));
	for (double X : {92., -92.})
	{
		for (double Y : {-86., 86.})
		{
			Rig->Wheels.Add(Part(Rig, Wheel, TEXT("ScoutWheel"), {X,Y,42.}));
		}
	}
	Rig->Present(0.f, false, false, 0);
	return Rig;
}

void URealmScoutVisual::Wreck()
{
	auto* Unit = Cast<ARealmUnit>(GetOwner());
	if (!Unit || bReleased || Unit->IsHidden() || !GetWorld()->IsGameWorld() || GetNetMode() == NM_DedicatedServer
		|| ARealmBridgeVisual::OnOtherLevel(*Unit, ARealmBridgeVisual::WantsLower(GetWorld())))
	{
		return;
	}
	if (const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		if (!Unit->IsVisibleTo(Player->GetSeatId()))
		{
			return;
		}
	}
	bReleased = true;
	auto* Shell = GetWorld()->SpawnActor<AActor>();
	if (!Shell)
	{
		return;
	}
	auto* Ground = NewObject<USceneComponent>(Shell);
	Shell->SetRootComponent(Ground);
	Ground->RegisterComponent();
	Shell->SetActorTransform(Unit->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Dark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/RealmPalette/MI_Realm_graphite.MI_Realm_graphite"));
	auto* Rig = Assemble(Shell, Dark);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("ScoutRemnant"));
	Shell->SetLifeSpan(1.6f);
	Rig->Sensor->SetMaterialByName(TEXT("lamp"), Dark);
	Rig->Body->SetMaterialByName(TEXT("glass"), Dark);
	Rig->Body->SetMaterialByName(TEXT("signal"), Dark);
	Rig->SetRelativeRotation(GetRelativeRotation());
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		Rig->Wheels[I]->SetRelativeTransform(Wheels[I]->GetRelativeTransform());
	}
	Rig->RestPosition = Body->GetRelativeLocation();
	Rig->RestPose = Body->GetRelativeRotation();
	Rig->SensorYaw = Sensor->GetRelativeRotation().Yaw;
	Rig->Settle(0.);
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmScoutVisual::Settle(double Seconds)
{
	WreckAge = Seconds;
	const double Drop = FMath::SmoothStep(0., .46, Seconds);
	const double Bounce = FMath::Sin(Seconds * 23.) * FMath::Exp(-6. * Seconds);
	Body->SetRelativeLocationAndRotation(RestPosition - FVector(0.,0.,10. * Drop + 6. * Bounce),
		RestPose + FRotator(-3. * Drop - 4. * Bounce, 0., 10. * Drop + 5. * Bounce));
	Antenna->SetRelativeRotation(FRotator(38. * Bounce, 0., 17. * Drop));
	Sensor->SetRelativeRotation(FRotator(-37. * Drop, SensorYaw, 0.));
	Gun->SetRelativeRotation(FRotator(-15. * Drop, 0., 0.));
}

void URealmScoutVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (WreckAge >= 0.)
	{
		Settle(WreckAge + DeltaTime);
		return;
	}
	const auto* Controller = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Controller || GetOwner()->IsHidden())
	{
		return;
	}
	const auto* Unit = CastChecked<ARealmUnit>(GetOwner());
	const uint32 Id = Unit->GetEntityId();
	if (GetWorld()->GetNetMode() == NM_Standalone)
	{
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const uint8 Seat = Controller->GetSeatId();
		const bool bScan = Civ && Seat == Unit->GetOwnerSeat() && Civ->Abilities.DetectionRadius(Id) > 0;
		const bool bShot = Combat && Combat->RecentShots().ContainsByPredicate([&](const FRealmShot& Shot)
		{
			return Shot.Source == Id && Fog->CanObserve(Seat, Shot.Target);
		});
		Present(DeltaTime, bScan, bShot, Unit->GetHealth());
		return;
	}
	const auto* Row = Controller->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	// Only use this seat's filtered snapshot, including on the listen server.
	if (Row && !Row->bRemembered)
	{
		Present(DeltaTime, Row->ScanRadius > 0, !Row->ShotTargets.IsEmpty(), Row->Health);
	}
}

void URealmScoutVisual::Present(float Seconds, bool bScanning, bool bFiring, int32 Health)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	const bool bMoving = Travel.SizeSquared2D() > .01 && Travel.SizeSquared() < 90000.;
	Steering = FMath::FInterpTo(Steering, 0., Seconds, 7.);
	if (bMoving)
	{
		const double Yaw = Travel.Rotation().Yaw;
		const double Turn = FMath::FindDeltaAngleDegrees(Heading, Yaw);
		if (FMath::Abs(Turn) > .5)
		{
			Steering = FMath::Clamp(Turn, -26., 26.);
		}
		Heading = Yaw;
	}
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	double Lift[4] = {};
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		auto Offset = Wheels[I]->GetRelativeLocation();
		const double Y = Point.Y + GetComponentQuat().RotateVector(Offset).Y;
		const double Z = RealmHubHeight(Y, Road, 42.);
		if (bMoving)
		{
			const double Distance = FMath::Sqrt(Travel.SizeSquared2D() + FMath::Square(Z - Previous.Z - Offset.Z));
			Spins[I] = FMath::Fmod(Spins[I] + Distance / 42., UE_DOUBLE_TWO_PI);
		}
		Offset.Z = Z - Point.Z;
		Lift[I] = Offset.Z - 42.;
		const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(I < 2 ? Steering : 0.));
		const FQuat Mirror(FVector::UpVector, I % 2 ? UE_DOUBLE_PI : 0.);
		Wheels[I]->SetRelativeLocationAndRotation(Offset, Turn * FQuat(FVector::RightVector, Spins[I]) * Mirror);
	}
	Previous = Point;
	const double Front = (Lift[0] + Lift[1]) * .5;
	const double Rear = (Lift[2] + Lift[3]) * .5;
	const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Front - Rear, 184.));
	const double Roll = FMath::RadiansToDegrees(FMath::Atan2((Lift[0] - Lift[1] + Lift[2] - Lift[3]) * .5, 172.));
	Body->SetRelativeLocationAndRotation({0.,0.,(Front + Rear) * .5}, FRotator(Pitch, 0., Roll));
	Aperture = FMath::FInterpConstantTo(Aperture, bScanning ? 1. : 0., Seconds, 5.);
	Sweep = FMath::Fmod(Sweep + Seconds * (1.6 + Aperture * 2.4), UE_DOUBLE_TWO_PI);
	Shake = Health < LastHealth ? 1. : FMath::Max(0., Shake - 3. * Seconds);
	LastHealth = Health;
	Antenna->SetRelativeRotation(FRotator(27. * Shake * FMath::Cos(25. * (1. - Shake)), 0., 0.));
	Sensor->SetRelativeRotation(FRotator(22. * Aperture, (23. + 33. * Aperture) * FMath::Sin(Sweep),
		Shake * 17. * FMath::Sin(Shake * 17.)));
	Doors[0]->SetRelativeLocation({0., 21. * Aperture, 0.});
	Doors[1]->SetRelativeLocation({0., -21. * Aperture, 0.});
	Kick = bFiring && !bLastFiring ? 1. : FMath::Max(0., Kick - 6. * Seconds);
	bLastFiring = bFiring;
	Gun->SetRelativeLocation(GunBase - FVector(14. * Kick, 0., 0.));
}
