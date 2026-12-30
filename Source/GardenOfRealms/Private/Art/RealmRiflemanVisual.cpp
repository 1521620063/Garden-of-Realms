#include "Art/RealmRiflemanVisual.h"

#include "Art/RealmBridgeVisual.h"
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

URealmRiflemanVisual::URealmRiflemanVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmRiflemanVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmRiflemanVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color);
	if (Rig)
	{
		Rig->Present(0.f, 0, 0);
	}
	return Rig != nullptr;
}

URealmRiflemanVisual* URealmRiflemanVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Head"), TEXT("Rifle"), TEXT("ArmR"), TEXT("ArmL"),
		TEXT("ForearmR"), TEXT("ForearmL"), TEXT("ThighR"), TEXT("ThighL"), TEXT("BootR"), TEXT("BootL")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Rifleman/FED_U03_%s.FED_U03_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmRiflemanVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Rifleman")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Body = Piece(Rig, TEXT("Body"), {0.,0.,91.});
	Rig->Head = Piece(Rig->Body, TEXT("Head"), {4.,0.,64.});
	Rig->Head->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Rifle = Piece(Rig->Body, TEXT("Rifle"), {6.,42.,25.});
	for (bool bRight : {true, false})
	{
		const double Side = bRight ? 1. : -1.;
		auto* Arm = Piece(Rig->Body, bRight ? TEXT("ArmR") : TEXT("ArmL"), {0.,37. * Side,46.});
		Arm->SetMaterialByName(TEXT("lamp"), Color);
		Rig->Arms.Add(Arm);
		Rig->Forearms.Add(Piece(Arm, bRight ? TEXT("ForearmR") : TEXT("ForearmL"),
			bRight ? FVector(7.,7.,-40.) : FVector(39.,11.,-37.)));
		auto* Leg = Piece(Rig, bRight ? TEXT("ThighR") : TEXT("ThighL"), {0.,19. * Side,91.});
		Rig->Thighs.Add(Leg);
		Rig->Boots.Add(Piece(Leg, bRight ? TEXT("BootR") : TEXT("BootL"), {bRight ? -2. : 20.,0.,-42.}));
	}
	return Rig;
}

void URealmRiflemanVisual::Present(float Seconds, uint32 Target, int32 Health)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	const double Distance = Travel.Size2D();
	if (Distance > .1 && Distance < 300.)
	{
		Heading = Travel.Rotation().Yaw;
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 284., UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - Seconds * 5.);
	}
	if (Target && Target != LastTarget)
	{
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Heading = (Victim->GetActorLocation() - Point).Rotation().Yaw;
		}
		Recoil = 1.;
		Aim = 1.;
	}
	else
	{
		Recoil = FMath::Max(0., Recoil - Seconds * 5.);
		Aim = FMath::Max(0., Aim - Seconds * 1.5);
	}
	LastTarget = Target;
	Flinch = Health > 0 && Health < PreviousHealth ? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	PreviousHealth = Health;
	Phase = FMath::Fmod(Phase + Seconds * 2.2, UE_DOUBLE_TWO_PI);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Swing = Speed * FMath::Sin(Stride);
	const double HipZ = 91. - Speed * (7. + 4. * FMath::Abs(FMath::Sin(Stride)));
	const double Brace = FMath::SmoothStep(0., .4, Aim);
	const double Look = FMath::Sin(Phase) * (1. - Speed) * (1. - Brace);
	Body->SetRelativeLocationAndRotation({0.,0.,HipZ},
		FRotator(-15. * Speed + 6. * Flinch, 5. * Swing, 19. * Flinch));
	Head->SetRelativeRotation(FRotator(10. * Speed, 32. * Look, 0.));
	Rifle->SetRelativeLocationAndRotation({6. - 10. * Recoil,42.,25. + 14. * Brace},
		FRotator(6. * Recoil + 8. * Speed, 4. * Look, 0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const double Knee = 36. * Side * Swing + 10. * Speed;
		const double Bend = Speed * (18. + 46. * FMath::Max(0., Side * FMath::Cos(Stride)));
		const FRotator Upper(Knee,0.,0.);
		const FRotator Lower(Knee - Bend,0.,0.);
		const FVector Pivot = Boots[I]->GetRelativeLocation();
		const FVector Toe = Upper.RotateVector(Pivot)
			+ Lower.RotateVector({(I ? 24. : -12.) - Pivot.X + (Knee < Bend ? 19.5 : -19.5),0.,-49.});
		const FVector Offset(Toe.X,Side * 19.,0.);
		const double Ground = Road * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Offset).Y) - Point.Z;
		Thighs[I]->SetRelativeLocationAndRotation({0.,Offset.Y,FMath::Max(HipZ, Ground - Toe.Z)}, Upper);
		Boots[I]->SetRelativeRotation(FRotator(-Bend,0.,0.));

		// Rotate the forearm about its elbow so the glove follows the moving grip.
		auto* Arm = Arms[I].Get();
		auto* Forearm = Forearms[I].Get();
		Arm->SetRelativeLocationAndRotation({I ? 0. : -8. * Recoil,Side * 37.,46.},
			FRotator(Brace * (I ? 10. : 17.),0.,Side * 23. * Flinch));
		const FVector Grip = Rifle->GetRelativeTransform().TransformPosition(I ? FVector(64.,-6.,-10.) : FVector(22.,0.,-10.));
		const FVector Reach = Arm->GetRelativeTransform().InverseTransformPosition(Grip) - Forearm->GetRelativeLocation();
		const FVector Rest = I ? FVector(31.,62.,9.) : FVector(21.,-2.,9.);
		Forearm->SetRelativeRotation(FQuat::FindBetweenNormals(Rest.GetSafeNormal(), Reach.GetSafeNormal()));
		Forearm->SetRelativeScale3D(FVector(Reach.Size() / Rest.Size()));
	}
}

void URealmRiflemanVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		Present(Seconds, Hit ? Hit->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmRiflemanVisual::Wreck()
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
	Shell->Tags.Add(TEXT("RiflemanRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmRiflemanVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Kneel = FMath::SmoothStep(0., .34, Seconds);
	const double Bow = FMath::SmoothStep(.17, .66, Seconds);
	const double Drop = FMath::SmoothStep(.18, .6, Seconds);
	const double HipZ = 91. - 37. * Kneel;
	Body->SetRelativeLocationAndRotation({0.,0.,HipZ}, FRotator(-41. * Bow, 0., 7. * Kneel));
	Head->SetRelativeRotation(FRotator(-25. * Bow, 0., 0.));
	for (int32 I = 0; I < 2; ++I)
	{
		Thighs[I]->SetRelativeLocation({0.,I ? -19. : 19.,HipZ});
		Boots[I]->SetRelativeRotation(FRotator((I ? -86. : -63.) * Kneel,0.,0.));
		Arms[I]->SetRelativeRotation(FRotator(-30. * Bow,0.,0.));
		Forearms[I]->SetRelativeRotation(FRotator(-40. * Drop,0.,0.));
	}
	const FTransform Start = FTransform(FVector(6.,42.,25.)) * Body->GetRelativeTransform();
	const FTransform Landed(FRotator(0.,-12.,90.), FVector(35.,57.,15.));
	FTransform Gun;
	Gun.Blend(Start, Landed, Drop);
	Rifle->SetRelativeTransform(Gun.GetRelativeTransform(Body->GetRelativeTransform()));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.42, Seconds)));
}
