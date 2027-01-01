#include "Art/RealmSwordCannonVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Art/RealmWheelContact.h"
#include "Combat/RealmAbilityResolver.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

URealmSwordCannonVisual::URealmSwordCannonVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSwordCannonVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmSwordCannonVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color);
	if (Rig)
	{
		Rig->Present(0.f, -1, 0, 0);
	}
	return Rig != nullptr;
}

URealmSwordCannonVisual* URealmSwordCannonVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Taixu/TAI_U08_Mesh.TAI_U08_Mesh"));
	const auto* Muzzle = Hull ? Hull->FindSocket(TEXT("Muzzle")) : nullptr;
	if (!Muzzle)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Wheel"), TEXT("Case"), TEXT("Volley")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/SwordCannon/TAI_U08_%s.TAI_U08_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmSwordCannonVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Previous = Owner->GetActorLocation();
	Rig->Team = Color;
	Rig->RegisterComponent();
	auto Piece = [&](USceneComponent* Parent, const TCHAR* Name, FVector Offset)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Name));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("SwordCannon")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Body = Piece(Rig, TEXT("Body"), FVector::ZeroVector);
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	for (double X : {138., -138.})
	{
		for (double Y : {129., -129.})
		{
			Rig->Wheels.Add(Piece(Rig, TEXT("Wheel"), {X,Y,64.}));
		}
	}
	const FVector Pivot(-118.,0.,189.);
	Rig->MuzzleOffset = Muzzle->RelativeLocation - Pivot;
	for (int32 I = -1; I <= 1; ++I)
	{
		auto* Rack = Piece(Rig->Body, TEXT("Case"), Pivot + FVector(0.,I * 63.7,0.));
		Rig->Cases.Add(Rack);
		Rig->Volleys.Add(Piece(Rack, TEXT("Volley"), Rig->MuzzleOffset));
	}
	return Rig;
}

void URealmSwordCannonVisual::Present(float Seconds, int32 Cooldown, uint32 Target, int32 Health)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	const double Distance = Travel.Size2D();
	const bool bRolling = Distance > .1 && Distance < 300.;
	if (bRolling)
	{
		Heading = Travel.Rotation().Yaw;
	}
	Speed = bRolling ? 1. : FMath::Max(0., Speed - Seconds * 4.);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	double Heights[4] = {};
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		auto Offset = Wheels[I]->GetRelativeLocation();
		const FVector Sample = Point + GetComponentQuat().RotateVector(Offset);
		const double Z = RealmHubHeight(GetWorld(), Sample, Road, 64.);
		if (bRolling)
		{
			const double Arc = FMath::Sqrt(Travel.SizeSquared2D() + FMath::Square(Z - Previous.Z - Offset.Z));
			Spins[I] = FMath::Fmod(Spins[I] + Arc / 64., UE_DOUBLE_TWO_PI);
		}
		Offset.Z = Z - Point.Z;
		Heights[I] = Offset.Z - 64.;
		const FQuat Mirror(FVector::UpVector, I % 2 ? UE_DOUBLE_PI : 0.);
		Wheels[I]->SetRelativeLocationAndRotation(Offset, FQuat(FVector::RightVector, Spins[I]) * Mirror);
	}
	Previous = Point;
	const double Front = (Heights[0] + Heights[1]) * .5;
	const double Rear = (Heights[2] + Heights[3]) * .5;
	const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Front - Rear, 276.));
	const double Roll = FMath::RadiansToDegrees(FMath::Atan2((Heights[1] - Heights[0] + Heights[3] - Heights[2]) * .5, 258.));
	Shake = Health > 0 && Health < LastHealth ? 1. : FMath::Max(0., Shake - Seconds * 3.);
	LastHealth = Health;
	Body->SetRelativeLocationAndRotation({0.,0.,(Front + Rear) * .5},
		FRotator(Pitch,0.,Roll + 9. * Shake * FMath::Cos(Shake * 18.)));

	// Follow simulation steps even under time dilation. A restored cooldown is not a new cast.
	if (LastCooldown == 0 && Cooldown > 0)
	{
		CastStart = Cooldown;
	}
	LastCooldown = Cooldown;
	const int32 Elapsed = CastStart - Cooldown;
	constexpr int32 Interval = FRealmGroundBurst::SalvoInterval;
	const bool bRain = CastStart > 0 && Cooldown > 0 && Elapsed >= 0 && Elapsed < Interval * FRealmGroundBurst::SalvoCount;
	if (!bRain)
	{
		CastStart = 0;
	}
	ShotAge += Seconds;
	if (Target && Target != LastTarget && !bRain)
	{
		ShotAge = 0.;
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Aim = FMath::FindDeltaAngleDegrees(Heading, (Victim->GetActorLocation() - Point).Rotation().Yaw);
		}
	}
	LastTarget = Target;
	const double Age = bRain ? Elapsed / double(Interval) : ShotAge;
	const double Open = bRain ? FMath::SmoothStep(0., .32, Age) * (1. - FMath::SmoothStep(2.55, 3., Age))
		: FMath::SmoothStep(0., .14, Age) * (1. - FMath::SmoothStep(.46, .83, Age));
	for (int32 I = 0; I < Cases.Num(); ++I)
	{
		const double Slot = I - 1.;
		const double Progress = bRain ? (Age - I - .12) / .52 : (Age - .12) / .34;
		const double Fly = FMath::Clamp(Progress, 0., 1.);
		const double Kick = FMath::Sin(Fly * UE_DOUBLE_PI);
		Cases[I]->SetRelativeLocationAndRotation({-118. - Kick * 32.,Slot * 63.7,189.},
			FRotator(5. * (1. - Speed) + Open * (bRain ? 34. : 14.), Slot * (3. + 14. * Open) + (bRain ? 0. : Aim * Open), 0.));
		const double Reload = bRain ? FMath::SmoothStep(2.82, 3., Age) : FMath::SmoothStep(.49, .8, Age);
		const bool bSpent = Progress >= 1.;
		Volleys[I]->SetRelativeLocation(MuzzleOffset + FVector(bSpent ? 0. : Fly * 372.,0.,0.));
		Volleys[I]->SetRelativeScale3D(FVector(bSpent ? Reload : 1. - FMath::SmoothStep(.62,1.,Fly)));
		Volleys[I]->SetVisibility(!bSpent || Reload > .01);
	}
}

void URealmSwordCannonVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(Seconds, TickType, Tick);
	if (Fall >= 0.)
	{
		Collapse(Fall + Seconds);
		return;
	}
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Player || GetOwner()->IsHidden())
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
		const auto* Hit = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Shot)
		{
			return Shot.Source == Id && Fog->CanObserve(Player->GetSeatId(), Shot.Target);
		}) : nullptr;
		Present(Seconds, Unit->CombatSkillCooldown(), Hit ? Hit->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->AbilityCooldown, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmSwordCannonVisual::Wreck()
{
	const auto* Unit = Cast<ARealmEntity>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Unit || bReleased || Unit->IsHidden() || !GetWorld()->IsGameWorld() || GetNetMode() == NM_DedicatedServer
		|| (Player && !Unit->IsVisibleTo(Player->GetSeatId()))
		|| ARealmBridgeVisual::OnOtherLevel(*Unit, ARealmBridgeVisual::WantsLower(GetWorld())))
	{
		return;
	}
	auto* Shell = GetWorld()->SpawnActor<AActor>();
	if (!Shell)
	{
		return;
	}
	auto* Anchor = NewObject<USceneComponent>(Shell);
	Shell->SetRootComponent(Anchor);
	Anchor->RegisterComponent();
	Shell->SetActorTransform(Unit->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Team);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("SwordCannonRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		Rig->Wheels[I]->SetRelativeTransform(Wheels[I]->GetRelativeTransform());
	}
	Rig->Body->SetRelativeTransform(Body->GetRelativeTransform());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmSwordCannonVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Drop = FMath::SmoothStep(0., .65, Seconds);
	Body->SetRelativeScale3D({1.,1.,1. - .38 * Drop});
	for (int32 I = 0; I < Cases.Num(); ++I)
	{
		const double Snap = FMath::SmoothStep(.1 * I, .43 + .1 * I, Seconds);
		Volleys[I]->SetVisibility(false);
		Cases[I]->SetRelativeLocationAndRotation({-118. - 70. * Snap,(I - 1.) * (63.7 + 47. * Snap),189.},
			FRotator(-19. * Snap, (I - 1.) * 29. * Snap, (I - 1.) * 65. * Snap));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.42, Seconds)));
}
