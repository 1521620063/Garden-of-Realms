#include "Art/RealmSwordmasterVisual.h"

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

URealmSwordmasterVisual::URealmSwordmasterVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSwordmasterVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmSwordmasterVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color);
	if (Rig)
	{
		Rig->Present(0.f, 0, 0, 0, 0);
	}
	return Rig != nullptr;
}

URealmSwordmasterVisual* URealmSwordmasterVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Taixu/TAI_U06_Mesh.TAI_U06_Mesh"));
	const auto* SwordRoot = Hull ? Hull->FindSocket(TEXT("SwordRoot")) : nullptr;
	const auto* Shield = Hull ? Hull->FindSocket(TEXT("Shield")) : nullptr;
	if (!SwordRoot || !Shield)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Shoulder"), TEXT("Arm"), TEXT("Blade"),
		TEXT("Pearl"), TEXT("Thigh"), TEXT("Boot")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/Swordmaster/TAI_U06_%s.TAI_U06_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmSwordmasterVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Swordmaster")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	const FVector Hip(0.,0.,138.);
	Rig->Body = Piece(Rig, TEXT("Body"), Hip);
	Rig->Chest = Shield->RelativeLocation;
	Rig->Fan = SwordRoot->RelativeLocation;
	Rig->Pearl = Piece(Rig, TEXT("Pearl"), Rig->Chest);
	for (int32 I = 0; I < 5; ++I)
	{
		Rig->Blades.Add(Piece(Rig, TEXT("Blade"), Rig->Fan));
	}
	for (double Side : {1., -1.})
	{
		auto* Shoulder = Piece(Rig->Body, TEXT("Shoulder"), {0.,Side * 57.,84.});
		Shoulder->SetRelativeScale3D({1.,Side,1.});
		Shoulder->SetMaterialByName(TEXT("lamp"), Color);
		auto* Arm = Piece(Rig->Body, TEXT("Arm"), {0.,Side * 62.,71.});
		Arm->SetRelativeScale3D({1.,Side,1.});
		Rig->Arms.Add(Arm);
		auto* Thigh = Piece(Rig, TEXT("Thigh"), {0.,Side * 26.,138.});
		Rig->Thighs.Add(Thigh);
		Rig->Boots.Add(Piece(Thigh, TEXT("Boot"), {8.,0.,-67.}));
	}
	return Rig;
}

void URealmSwordmasterVisual::Present(float Seconds, int32 Shield, int32 Remaining, uint32 Target, int32 Health)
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
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 282., UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - Seconds * 5.);
	}
	Strike = FMath::Max(0., Strike - Seconds * 1.8);
	if (Target && Target != LastTarget)
	{
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Heading = (Victim->GetActorLocation() - Point).Rotation().Yaw;
		}
		Strike = 1.;
	}
	LastTarget = Target;
	const bool bHit = (Health > 0 && Health < PreviousHealth)
		|| (Shield < PreviousShield && (Shield > 0 || PreviousSteps > 4));
	PreviousHealth = Health;
	PreviousShield = Shield;
	PreviousSteps = Remaining;
	Flinch = bHit ? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	Phase = FMath::Fmod(Phase + Seconds * 2.6, UE_DOUBLE_TWO_PI);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Swing = Speed * FMath::Sin(Stride);
	const double Push = FMath::Sin(Strike * UE_DOUBLE_PI);
	const double Rise = 4. * Speed * FMath::Abs(FMath::Sin(Stride)) + 1.6 * FMath::Sin(Phase);
	Body->SetRelativeLocationAndRotation({0.,0.,138. + Rise - Flinch * 7.},
		FRotator(12. * Flinch - 6. * Speed - 8. * Push, 6. * Swing - 15. * Push, 9. * Flinch));

	// The supporting boot stays planted while the other one clears the road.
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const double Lift = Speed * FMath::Max(0., Side * FMath::Cos(Stride));
		const double X = 44. * Side * Swing;
		const FVector Offset(X,Side * 26.,0.);
		const double Ground = Road * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Offset).Y) - Point.Z;
		const FVector Hip(0.,Offset.Y,138. + Rise);
		const FVector Ankle(X,Offset.Y,Ground + 28. * Lift);
		const double Bend = 20. * Lift;
		const FVector Knee = Ankle + FRotator(-Bend,0.,0.).RotateVector({8.,0.,71.});
		const FVector Leg = Knee - Hip;
		const FQuat Angle = FQuat::FindBetweenNormals(FVector(8.,0.,-67.).GetSafeNormal(), Leg.GetSafeNormal());
		Thighs[I]->SetRelativeLocationAndRotation(Hip, Angle);
		Boots[I]->SetRelativeLocationAndRotation(Angle.UnrotateVector(Leg), Angle.Inverse() * FRotator(-Bend,0.,0.).Quaternion());
		Arms[I]->SetRelativeRotation(FRotator(-15. * Side * Swing + (I ? -18. : 33.) * Push, I ? 0. : -19. * Push, 0.));
	}

	for (int32 I = 0; I < Blades.Num(); ++I)
	{
		const double Slot = I - 2.;
		const double Bob = FMath::Sin(Phase * 2. + Slot) * 5.;
		FVector Position = Fan + FVector(-12. * Speed, Slot * 17.8 - 7. * Swing, Bob + Rise);
		FRotator Rotation(5. * Speed + 26. * Flinch, 0., Slot * (26. + 4. * Push) + 6. * Flinch);
		if (I == 2 && Strike > 0.)
		{
			const double Time = 1. - Strike;
			const double Draw = FMath::SmoothStep(0., .46, Time);
			const double Release = FMath::SmoothStep(.46, 1., Time);
			Position = FMath::Lerp(Position, FVector(77.,28.,205.), Draw);
			Position.Y += 124. * FMath::Sin(Draw * UE_DOUBLE_PI);
			Position.Z += 93. * FMath::Sin(Draw * UE_DOUBLE_PI);
			Position.X += 390. * Release;
			Rotation = FRotator(-90. * Draw, 0., 0.);
			Blades[I]->SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.72, 1., Time)));
		}
		else if (I == 2)
		{
			Blades[I]->SetRelativeScale3D(FVector::OneVector);
		}
		Blades[I]->SetRelativeLocationAndRotation(Position, Rotation);
	}
	Pearl->SetVisibility(Shield > 0);
	if (Shield > 0)
	{
		const double Spread = FMath::Clamp(Remaining / 7., 0., 1.) * FMath::Clamp((120. - Remaining) / 7., 0., 1.);
		const FVector Orbit(148. * FMath::Cos(Phase * 2.), 148. * FMath::Sin(Phase * 2.),
			199. + 38. * FMath::Sin(Phase * 4.));
		Pearl->SetRelativeLocationAndRotation(FMath::Lerp(Chest, Orbit, Spread), FRotator(Phase * 90.,0.,32.));
		Pearl->SetRelativeScale3D(FVector(.8 + Shield / 180. + Flinch * .35));
	}
}

void URealmSwordmasterVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		Present(Seconds, Unit->GetShield(), Unit->MobileSteps(), Hit ? Hit->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->Shield, Row->MobileSteps, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmSwordmasterVisual::Wreck()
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
	Shell->Tags.Add(TEXT("SwordmasterRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmSwordmasterVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Drop = FMath::SmoothStep(0., .64, Seconds);
	const double Scatter = FMath::SmoothStep(0., .48, Seconds);
	Pearl->SetVisibility(false);
	Body->SetRelativeLocationAndRotation({0.,0.,138. - 103. * Drop}, FRotator(-80. * Drop,0.,0.));
	for (int32 I = 0; I < Blades.Num(); ++I)
	{
		const double Slot = I - 2.;
		Blades[I]->SetRelativeLocationAndRotation(Fan + FVector(-60. * Scatter, Slot * (17.8 + Scatter * 69.), -141. * Drop),
			FRotator(79. * Scatter, Slot * 18. * Scatter, Slot * 26.));
		Blades[I]->SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.48,.95,Seconds)));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		Thighs[I]->SetRelativeLocationAndRotation({0.,I ? -26. : 26.,Body->GetRelativeLocation().Z}, FRotator(-86. * Drop,0.,0.));
		Arms[I]->SetRelativeRotation(FRotator(-26. * Drop,0.,-38. * Drop));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.42, Seconds)));
}
