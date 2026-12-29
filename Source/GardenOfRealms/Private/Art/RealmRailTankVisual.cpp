#include "Art/RealmRailTankVisual.h"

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

URealmRailTankVisual::URealmRailTankVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmRailTankVisual::Attach(ARealmEntity* Entity, UMaterialInterface* SeatColor)
{
	return Entity->FindComponentByClass<URealmRailTankVisual>() || Assemble(Entity, SeatColor);
}

URealmRailTankVisual* URealmRailTankVisual::Assemble(AActor* Actor, UMaterialInterface* SeatColor)
{
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Track"), TEXT("Skirt"), TEXT("Turret"), TEXT("Breech"),
		TEXT("Vent"), TEXT("Rail"), TEXT("Cell"), TEXT("Link")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/RailTank/FED_U06_%s.FED_U06_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U06_Mesh.FED_U06_Mesh"));
	const auto* Pivot = Hull ? Hull->FindSocket(TEXT("Turret")) : nullptr;
	const auto* Tip = Hull ? Hull->FindSocket(TEXT("Muzzle")) : nullptr;
	if (!Pivot || !Tip)
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmRailTankVisual>(Actor);
	Rig->SetupAttachment(Actor->GetRootComponent());
	Rig->Previous = Actor->GetActorLocation();
	Rig->RegisterComponent();
	auto Part = [&](USceneComponent* Parent, const TCHAR* Name, FVector Position)
	{
		UStaticMeshComponent* Mesh = FName(Name) == TEXT("Link")
			? NewObject<UInstancedStaticMeshComponent>(Actor) : NewObject<UStaticMeshComponent>(Actor);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Name));
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Tank")) + Name)));
		Mesh->SetRelativeLocation(Position);
		if (FName(Name) != TEXT("Cell") && Mesh->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Mesh->SetMaterialByName(TEXT("lamp"), SeatColor);
		}
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Body = Part(Rig, TEXT("Body"), FVector::ZeroVector);
	Rig->Turret = Part(Rig->Body, TEXT("Turret"), Pivot->RelativeLocation);
	Rig->Breech = Part(Rig->Turret, TEXT("Breech"), FVector::ZeroVector);
	Rig->Muzzle = NewObject<USceneComponent>(Actor);
	Rig->Muzzle->SetupAttachment(Rig->Breech);
	Rig->Muzzle->ComponentTags.Add(TEXT("Muzzle"));
	Rig->Muzzle->SetRelativeLocation(Tip->RelativeLocation - Pivot->RelativeLocation);
	Rig->Muzzle->RegisterComponent();
	for (int32 I = 0; I < 2; ++I)
	{
		const double Sign = I ? 1. : -1.;
		auto* Track = Part(Rig->Body, TEXT("Track"), {0.,143. * Sign,50.});
		auto* Skirt = Part(Rig->Body, TEXT("Skirt"), {0.,143. * Sign,110.});
		if (I)
		{
			Track->SetRelativeScale3D({1.,-1.,1.});
			Skirt->SetRelativeScale3D({1.,-1.,1.});
		}
		Rig->Tracks.Add(Track);
		Rig->Skirts.Add(Skirt);
		Rig->Belts.Add(CastChecked<UInstancedStaticMeshComponent>(Part(Track, TEXT("Link"), FVector::ZeroVector)));
		Rig->RollBelt(I, 0.);
		Rig->Vents.Add(Part(Rig->Turret, TEXT("Vent"), {-107.,67. * Sign,18.}));
		auto* Rail = Part(Rig->Breech, TEXT("Rail"), {87.,41. * Sign,20.});
		Rig->Rails.Add(Rail);
		auto* Cell = Part(Rail, TEXT("Cell"), {6.,0.,23.});
		Cell->SetVisibility(false);
		Rig->Cells.Add(Cell);
	}
	return Rig;
}

// Follow two 400 cm straight runs joined by semicircles. The bottom run moves
// backwards at ground speed. One instance batch per side, updated only on travel.
void URealmRailTankVisual::RollBelt(int32 Index, double Travel)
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

void URealmRailTankVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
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
		Present(DeltaTime, bReady ? Unit->ChargeSteps() : 0, Unit->GetHealth(),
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
		Present(DeltaTime, Row->AbilityCooldown ? 0 : Row->ChargeSteps, Row->Health,
			Target ? Target->Location - Row->Location : FVector::ZeroVector);
	}
}

void URealmRailTankVisual::Present(float Seconds, uint8 Charge, int32 Health, FVector Shot)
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
		return RealmHubHeight(Point.Y + GetComponentQuat().RotateVector({X,Y,0.}).Y, Scale, 50.) - Point.Z - 50.;
	};
	const double FL = Height(200., -143.), FR = Height(200., 143.);
	const double BL = Height(-200., -143.), BR = Height(-200., 143.);
	const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(FL + FR - BL - BR, 800.));
	const double Roll = FMath::RadiansToDegrees(FMath::Atan2(FL + BL - FR - BR, 572.));
	Body->SetRelativeLocationAndRotation({0.,0.,(FL + FR + BL + BR) * .25}, FRotator(Pitch, 0., Roll));

	const bool bShot = Shot.SizeSquared2D() > .01;
	Sweep = FMath::Fmod(Sweep + Seconds, UE_DOUBLE_TWO_PI);
	if (bShot)
	{
		Aim = Body->GetComponentTransform().InverseTransformVectorNoScale(Shot).Rotation().Yaw;
	}
	else
	{
		Aim = FMath::FixedTurn(Aim, 19. * FMath::Sin(Sweep), Seconds * 65.);
	}
	Turret->SetRelativeRotation(FRotator(0., Aim, 0.));
	if (bShot && !bFiring)
	{
		AfterShot = 0.;
		bDischarge = bFull;
	}
	else
	{
		AfterShot += Seconds;
	}
	bFiring = bShot;
	bFull = Charge >= 60;
	const double Kick = 1. - FMath::SmoothStep(0., .31, AfterShot);
	Breech->SetRelativeLocation({-27. * Kick,0.,0.});
	Shake = Health < LastHealth ? 1. : FMath::Max(0., Shake - 3. * Seconds);
	LastHealth = Health;
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Skirts[I]->SetRelativeRotation(FRotator(0.,0.,Side * 11. * Shake * FMath::Cos(18. * (1. - Shake))));
		Rails[I]->SetRelativeLocation({87., Side * (41. - 11. * Kick), 20.});
		const double Vent = FMath::Clamp((AfterShot - .09 * I) / .52, 0., 1.);
		Vents[I]->SetRelativeRotation(FRotator(32. * FMath::Sin(UE_DOUBLE_PI * Vent),0.,0.));
		const bool bPulse = bDischarge && AfterShot < .12;
		const double Progress = bPulse ? 1. : FMath::Clamp(Charge / 60., 0., 1.);
		Cells[I]->SetVisibility(Progress > 0.);
		Cells[I]->SetRelativeLocation({6. + (bPulse ? 140. : 280. * Progress), 0., 23.});
		Cells[I]->SetRelativeScale3D({bPulse ? 11.7 : 1., 1., 1.});
	}
}

void URealmRailTankVisual::Wreck()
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
	Shell->Tags.Add(TEXT("TankRemnant"));
	Shell->SetLifeSpan(1.6f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Body->SetRelativeTransform(Body->GetRelativeTransform());
	Rig->Turret->SetRelativeTransform(Turret->GetRelativeTransform());
	for (int32 I = 0; I < 2; ++I)
	{
		Rig->RollBelt(I, Distance[I]);
	}
	Rig->Belts[0]->RemoveInstance(15);
	Rig->Belts[0]->RemoveInstance(14);
	Rig->Settle(0.);
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmRailTankVisual::Settle(double Seconds)
{
	WreckAge = Seconds;
	const double Drop = FMath::SmoothStep(0., .5, Seconds);
	Breech->SetRelativeRotation(FRotator(-14. * Drop, 0., 0.));
	Tracks[0]->SetRelativeLocationAndRotation({-33. * Drop, -143. - 38. * Drop, 50.}, FRotator(0., -8. * Drop, 0.));
	Skirts[0]->SetRelativeRotation(FRotator(0., 0., 31. * Drop));
}
