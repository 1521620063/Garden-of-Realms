#include "Art/RealmTrackedVisual.h"

#include "Art/RealmBayTrainVisual.h"
#include "Art/RealmBridgeVisual.h"
#include "Art/RealmWheelContact.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

URealmTrackedVisual::URealmTrackedVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmTrackedVisual::Build(AActor* Actor, UMaterialInterface* SeatColor, const TCHAR* Folder,
	const TCHAR* UnitId, const TCHAR* Prefix, std::initializer_list<const TCHAR*> Extra)
{
	TMap<FName, UStaticMesh*> Assets;
	auto Load = [&](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/%s/%s_%s.%s_%s"),
			Folder, UnitId, Name, UnitId, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		Assets.Add(Name, Mesh);
		return Mesh != nullptr;
	};
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Track"), TEXT("Turret"), TEXT("Link")})
	{
		if (!Load(Name))
		{
			return false;
		}
	}
	for (const TCHAR* Name : Extra)
	{
		if (!Load(Name))
		{
			return false;
		}
	}
	const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/%s_Mesh.%s_Mesh"), UnitId, UnitId);
	auto* Hull = LoadObject<UStaticMesh>(nullptr, *Path);
	const auto* Pivot = Hull ? Hull->FindSocket(TEXT("Turret")) : nullptr;
	const auto* Tip = Hull ? Hull->FindSocket(TEXT("Muzzle")) : nullptr;
	if (!Pivot || !Tip || !ReadAnchors(Hull))
	{
		return false;
	}
	SetupAttachment(Actor->GetRootComponent());
	Previous = Actor->GetActorLocation();
	RegisterComponent();
	auto Part = [&](USceneComponent* Parent, const TCHAR* Name, FVector Position)
	{
		UStaticMeshComponent* Mesh = FName(Name) == TEXT("Link")
			? NewObject<UInstancedStaticMeshComponent>(Actor) : NewObject<UStaticMeshComponent>(Actor);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Name));
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->ComponentTags.Add(FName(*(FString(Prefix) + Name)));
		Mesh->SetRelativeLocation(Position);
		if (FName(Name) != TEXT("Cell") && Mesh->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Mesh->SetMaterialByName(TEXT("lamp"), SeatColor);
		}
		Mesh->RegisterComponent();
		return Mesh;
	};
	Body = Part(this, TEXT("Body"), FVector::ZeroVector);
	Turret = Part(Body, TEXT("Turret"), Pivot->RelativeLocation);
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Track = Part(this, TEXT("Track"), {0.,I ? 143. : -143.,50.});
		if (I)
		{
			Track->SetRelativeScale3D({1.,-1.,1.});
		}
		Tracks.Add(Track);
		Belts.Add(CastChecked<UInstancedStaticMeshComponent>(Part(Track, TEXT("Link"), FVector::ZeroVector)));
		RollBelt(I, 0.);
	}
	BuildWeapon(Part);
	Muzzle = NewObject<USceneComponent>(Actor);
	Muzzle->SetupAttachment(Breech);
	Muzzle->ComponentTags.Add(TEXT("Muzzle"));
	Muzzle->SetRelativeLocation(Tip->RelativeLocation - Pivot->RelativeLocation);
	Muzzle->RegisterComponent();
	return true;
}

// Follow two 400 cm straight runs joined by semicircles. The bottom run moves
// backwards at ground speed. One instance batch per side, updated only on travel.
void URealmTrackedVisual::RollBelt(int32 Index, double Travel)
{
	constexpr double Half = 400. + UE_DOUBLE_PI * 45.;
	constexpr int32 Count = 36;
	auto* Belt = Belts[Index].Get();
	Distance[Index] = FMath::Fmod(Distance[Index] + Travel, 2. * Half);
	TArray<FTransform> Pads;
	Pads.Reserve(Count);
	for (int32 Pad = 0; Pad < Count; ++Pad)
	{
		const double D = FMath::Fmod(Distance[Index] + (1. + double(Pad) / Count) * 2. * Half, 2. * Half);
		const double Side = D < Half ? 1. : -1.;
		const double Run = D < Half ? D : D - Half;
		const double Arc = FMath::Max(0., Run - 400.) / 45.;
		const double X = Side * (-200. + FMath::Min(400., Run) + 45. * FMath::Sin(Arc));
		Pads.Emplace(FQuat(FVector::RightVector, Arc), FVector(X, 0., Side * 45. * FMath::Cos(Arc)));
	}
	if (Belt->GetInstanceCount())
	{
		Belt->BatchUpdateInstancesTransforms(0, Pads, false, true, true);
	}
	else
	{
		Belt->AddInstances(Pads, false, false, false);
	}
}

void URealmTrackedVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (WreckAge >= 0.)
	{
		Settle(WreckAge + DeltaTime);
		return;
	}
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Player || GetOwner()->IsHidden())
	{
		return;
	}
	const auto* Unit = CastChecked<ARealmUnit>(GetOwner());
	const uint32 Id = Unit->GetEntityId();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const uint8 Seat = Player->GetSeatId();
		const auto* Shot = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Event)
		{
			return Event.Source == Id && Fog->CanObserve(Seat, Event.Target);
		}) : nullptr;
		const auto* Target = Shot ? GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Shot->Target) : nullptr;
		const bool bReady = Unit->GetOwnerSeat() == Seat && !Unit->CombatSkillCooldown();
		ShowState(DeltaTime, bReady ? Unit->ChargeSteps() : 0, Unit->SiegeLocked(), Unit->DeploySteps(), Unit->GetHealth(),
			Target ? Target->GetActorLocation() - Unit->GetActorLocation() : FVector::ZeroVector);
		return;
	}
	const auto& Rows = Player->BattleView().Entities;
	const auto* Row = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		const auto* Target = Row->ShotTargets.IsEmpty() ? nullptr : Rows.FindByPredicate([&](const auto& Item)
		{
			return Item.Id == Row->ShotTargets[0] && !Item.bRemembered;
		});
		ShowState(DeltaTime, Row->AbilityCooldown ? 0 : Row->ChargeSteps, Row->bSiegeLocked, Row->DeploySteps, Row->Health,
			Target ? Target->Location - Row->Location : FVector::ZeroVector);
	}
}

void URealmTrackedVisual::UpdateChassis(float Seconds, int32 Health, FVector Shot, double Lower)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	if (Travel.SizeSquared2D() > .01 && Travel.SizeSquared() < 90000.)
	{
		const double Yaw = Travel.Rotation().Yaw;
		const double Delta = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(GetComponentRotation().Yaw, Yaw));
		SetWorldRotation(FRotator(0., Yaw, 0.));
		RollBelt(0, Travel.Size() + 143. * Delta);
		RollBelt(1, Travel.Size() - 143. * Delta);
	}
	const double Scale = FRealmRoadGraph::RaisedRoadScale(Point);
	auto Height = [&](double X, double Y)
	{
		const FVector Sample = Point + GetComponentQuat().RotateVector({X,Y,0.});
		return RealmHubHeight(GetWorld(), Sample, Scale, 50.) - Point.Z - 50.;
	};
	const double FL = Height(200., -143.), FR = Height(200., 143.);
	const double BL = Height(-200., -143.), BR = Height(-200., 143.);
	const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(FL + FR - BL - BR, 800.));
	const double Roll = FMath::RadiansToDegrees(FMath::Atan2(FL + BL - FR - BR, 572.));
	double Lift = (FL + FR + BL + BR) * .25;
	const FRotator Tilt(Pitch, 0., Roll);
	// A raised crossing can be entirely between the four suspension points.
	// Keep the fitted pitch and roll, then clear the surface along both edges of each belt.
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	if (Nav && Nav->HasBayTrack() && ARealmBayTrainVisual::NearTrack(Point, 280.))
	{
		const FQuat Pose = GetComponentQuat() * Tilt.Quaternion();
		const FVector Forward = Pose.GetAxisX();
		const FVector Right = Pose.GetAxisY();
		for (double Side : {-186., -100., 100., 186.})
		{
			for (int32 X = -200; X <= 200; X += 20)
			{
				const FVector Pad = Point + Forward * X + Right * Side;
				Lift = FMath::Max(Lift, ARealmBayTrainVisual::TrackHeight(Pad) - Pad.Z);
			}
		}
	}
	Body->SetRelativeLocationAndRotation({0.,0.,Lift - Lower}, Tilt);
	for (int32 I = 0; I < Tracks.Num(); ++I)
	{
		Tracks[I]->SetRelativeLocationAndRotation(Tilt.RotateVector({0.,I ? 143. : -143.,50.}) + FVector(0.,0.,Lift), Tilt);
	}

	const bool bShot = Shot.SizeSquared2D() > .01;
	if (bShot)
	{
		Aim = Body->GetComponentTransform().InverseTransformVectorNoScale(Shot).Rotation().Yaw;
	}
	AfterShot = bShot && !bFiring ? 0. : AfterShot + Seconds;
	bFiring = bShot;
	Shake = Health < LastHealth ? 1. : FMath::Max(0., Shake - 3. * Seconds);
	LastHealth = Health;
}

void URealmTrackedVisual::Wreck()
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
	auto* Rig = BuildRemnant(Shell, Dark);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->SetLifeSpan(1.6f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Body->SetRelativeTransform(Body->GetRelativeTransform());
	Rig->Turret->SetRelativeTransform(Turret->GetRelativeTransform());
	for (int32 I = 0; I < 2; ++I)
	{
		Rig->Tracks[I]->SetRelativeTransform(Tracks[I]->GetRelativeTransform());
		Rig->RollBelt(I, Distance[I]);
	}
	Rig->Settle(0.);
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
