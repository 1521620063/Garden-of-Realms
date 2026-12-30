#include "Art/RealmArmoredBearVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

URealmArmoredBearVisual::URealmArmoredBearVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmArmoredBearVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmArmoredBearVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color);
	if (Rig)
	{
		Rig->Present(0.f, false, 0, 0);
	}
	return Rig != nullptr;
}

URealmArmoredBearVisual* URealmArmoredBearVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_U06_Mesh.EMR_U06_Mesh"));
	const auto* Paw = Hull ? Hull->FindSocket(TEXT("Paw")) : nullptr;
	const auto* Mouth = Hull ? Hull->FindSocket(TEXT("Mouth")) : nullptr;
	if (!Paw || !Mouth)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Head"), TEXT("Ear"), TEXT("Jaw"),
		TEXT("Plate"), TEXT("Leg"), TEXT("Paw"), TEXT("Wave")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/ArmoredBear/EMR_U06_%s.EMR_U06_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmArmoredBearVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("ArmoredBear")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Socket = Paw->RelativeLocation;
	const FVector Spine(0.,0.,178.);
	const FVector Neck(139.,0.,203.);
	Rig->Body = Piece(Rig, TEXT("Body"), Spine);
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Head = Piece(Rig->Body, TEXT("Head"), Neck - Spine);
	Rig->Jaw = Piece(Rig->Head, TEXT("Jaw"), Mouth->RelativeLocation - Neck - FVector(54.,0.,0.));
	Rig->Wave = Piece(Rig, TEXT("Wave"), Rig->Socket);
	Rig->Wave->SetVisibility(false);
	for (double Side : {-1., 1.})
	{
		auto* Ear = Piece(Rig->Head, TEXT("Ear"), {45.,Side * 49.,52.});
		Ear->SetRelativeScale3D({1.,-Side,1.});
		auto* Plate = Piece(Rig->Body, TEXT("Plate"), {94.,Side * 93.,37.});
		Plate->SetRelativeScale3D({1.,-Side,1.});
		Rig->Plates.Add(Plate);
	}
	for (double X : {108., -108.})
	{
		for (double Y : {-73., 73.})
		{
			Rig->Legs.Add(Piece(Rig, TEXT("Leg"), {X,Y,154.}));
			Rig->Paws.Add(Piece(Rig, TEXT("Paw"), {X,Y,66.}));
		}
	}
	return Rig;
}

void URealmArmoredBearVisual::Present(float Seconds, bool bRoaring, uint32 Target, int32 Health)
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
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 350., UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - 4. * Seconds);
	}
	// Shot targets have already passed this seat's fog filter.
	if (Target && Target != LastTarget)
	{
		FireAge = 0.;
		RingDistance = 0.;
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			const FVector Delta = Victim->GetActorLocation() - Point;
			Heading = Delta.Rotation().Yaw;
			RingDistance = FMath::Clamp(Delta.Size2D() - Socket.X, 0., 1700.);
		}
	}
	else
	{
		FireAge += Seconds;
	}
	LastTarget = Target;
	SetRelativeRotation(FRotator(0., Heading, 0.));
	Phase = FMath::Fmod(Phase + Seconds * 2., UE_DOUBLE_TWO_PI);
	Hit = Health > 0 && Health < LastHealth ? 1. : FMath::Max(0., Hit - 2.5 * Seconds);
	LastHealth = Health;
	Roar = FMath::FInterpConstantTo(Roar, bRoaring ? 1. : 0., Seconds, 4.);
	const double Breath = FMath::Sin(Phase * 1.65);
	const double Lift = FMath::SmoothStep(0., .15, FireAge) * (1. - FMath::SmoothStep(.15, .25, FireAge));
	const double Impact = FMath::SmoothStep(.15, .25, FireAge) * (1. - FMath::SmoothStep(.25, .53, FireAge));
	const double Squat = 26. * Impact + 13. * Hit;
	const double Bob = 5. * Breath + 8. * Speed * FMath::Abs(FMath::Sin(Stride)) - Squat;
	Body->SetRelativeLocationAndRotation({0.,0.,178. + Bob}, FRotator(8. * Lift - 8. * Impact,0.,3. * Speed * FMath::Sin(Stride)));
	Head->SetRelativeRotation(FRotator(FMath::Lerp(-14. + 8. * Breath, 34. + 3. * Breath, Roar), 6. * Breath,0.));
	Jaw->SetRelativeRotation(FRotator(-Roar * (32. + 5. * Breath),0.,0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Plates[I]->SetRelativeLocationAndRotation({94.,Side * (93. + 19. * Hit),37. + 6. * Breath + 14. * Lift},
			FRotator(5. * Side * Speed * FMath::Sin(Stride),0.,Side * 23. * Hit * FMath::Cos(15. * Hit)));
	}
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	auto Ground = [&](FVector Offset)
	{
		const double Y = Point.Y + GetComponentQuat().RotateVector(Offset).Y;
		return Road * FRealmRoadGraph::SurfaceZ(Y) - Point.Z;
	};
	for (int32 I = 0; I < 4; ++I)
	{
		const double X = I < 2 ? 108. : -108.;
		const double Y = I % 2 ? 73. : -73.;
		const double Beat = Stride + (I % 2 ? UE_DOUBLE_PI : 0.) + (I >= 2 ? UE_DOUBLE_PI * .55 : 0.);
		const double Rise = I < 2 ? Lift : 0.;
		const double Reach = 46. * Speed * FMath::Sin(Beat) + Rise * 57.;
		FVector Ankle(X + Reach,Y,66.);
		Ankle.Z += Ground(Ankle) + 32. * Speed * FMath::Max(0., FMath::Cos(Beat)) + Rise * 76.;
		Paws[I]->SetRelativeLocationAndRotation(Ankle, FRotator(24. * Rise,0.,0.));
		const FVector Hip(X,Y,154. + Bob);
		const FVector Bone = Ankle - Hip;
		Legs[I]->SetRelativeLocationAndRotation(Hip, FQuat::FindBetweenNormals(-FVector::UpVector, Bone.GetSafeNormal()));
		Legs[I]->SetRelativeScale3D({1.,1.,Bone.Size() / 88.});
	}
	const double TravelTime = FMath::Clamp((FireAge - .25) / .43, 0., 1.);
	Wave->SetVisibility(RingDistance > 0. && FireAge >= .25 && FireAge < .68);
	FVector WavePoint = Socket + FVector(RingDistance * TravelTime,0.,0.);
	WavePoint.Z += Ground(WavePoint);
	Wave->SetRelativeLocation(WavePoint);
	Wave->SetRelativeScale3D({1.,1. + TravelTime,1.});
}

void URealmArmoredBearVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		const auto* Shot = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Event)
		{
			return Event.Source == Id && Fog->CanObserve(Player->GetSeatId(), Event.Target);
		}) : nullptr;
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		Present(Seconds, Civ && Civ->Abilities.FieldSteps(Id) > 0, Shot ? Shot->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->bRoaring, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmArmoredBearVisual::Wreck()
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
	Shell->Tags.Add(TEXT("ArmoredBearRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->Heading = Heading;
	Rig->Present(0.f, false, 0, 1);
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmArmoredBearVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Front = FMath::SmoothStep(0., .46, Seconds);
	const double Rear = FMath::SmoothStep(.2, .7, Seconds);
	Wave->SetVisibility(false);
	Head->SetRelativeRotation(FRotator(-17. * Front,0.,0.));
	Jaw->SetRelativeRotation(FRotator::ZeroRotator);
	Body->SetRelativeLocationAndRotation({-18. * Front,0.,178. - 49. * Front - 37. * Rear},
		FRotator(-17. * Front + 12. * Rear,0.,8. * Rear));
	for (int32 I = 0; I < 4; ++I)
	{
		const double Drop = I < 2 ? Front : Rear;
		const double Side = I % 2 ? 1. : -1.;
		const double X = I < 2 ? 108. : -108.;
		Legs[I]->SetRelativeLocationAndRotation({X,Side * 73.,154. - 83. * Drop},
			FRotator((I < 2 ? 82. : -82.) * Drop,0.,0.));
		Paws[I]->SetRelativeLocationAndRotation({X + (I < 2 ? 86. : -86.) * Drop,Side * 73.,66. - 14. * Drop},
			FRotator(-17. * Drop,0.,0.));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.42, Seconds)));
}
