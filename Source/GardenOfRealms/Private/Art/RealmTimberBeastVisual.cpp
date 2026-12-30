#include "Art/RealmTimberBeastVisual.h"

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

URealmTimberBeastVisual::URealmTimberBeastVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmTimberBeastVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmTimberBeastVisual>())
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

URealmTimberBeastVisual* URealmTimberBeastVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_U08_Mesh.EMR_U08_Mesh"));
	const auto* Sling = Hull ? Hull->FindSocket(TEXT("Sling")) : nullptr;
	if (!Sling)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Hoof"), TEXT("Frame"), TEXT("Arm"),
		TEXT("Weight"), TEXT("Rope"), TEXT("Rock")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/TimberBeast/EMR_U08_%s.EMR_U08_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmTimberBeastVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("TimberBeast")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Socket = Sling->RelativeLocation;
	Rig->Body = Piece(Rig, TEXT("Body"), {0.,0.,160.});
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Frame = Piece(Rig->Body, TEXT("Frame"), {0.,0.,66.});
	Rig->Arm = Piece(Rig->Frame, TEXT("Arm"), {-25.,0.,132.});
	Rig->Weight = Piece(Rig->Arm, TEXT("Weight"), {112.,0.,-16.});
	Rig->Rock = Piece(Rig, TEXT("Rock"), Rig->Socket);
	for (double Side : {-1., 1.})
	{
		auto* Rope = Piece(Rig->Arm, TEXT("Rope"), {-248.,Side * 43.,87.});
		Rope->SetRelativeScale3D({1.,-Side,1.});
		for (double X : {125., -125.})
		{
			Rig->Hooves.Add(Piece(Rig, TEXT("Hoof"), {X, Side * 87.,142.}));
		}
	}
	return Rig;
}

void URealmTimberBeastVisual::Present(float Seconds, uint32 Target, int32 Health)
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
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 288., UE_DOUBLE_TWO_PI);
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
		bHasAim = false;
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			const FVector Delta = Victim->GetActorLocation() - Point;
			Heading = Delta.Rotation().Yaw;
			Aim = Victim->GetActorLocation();
			bHasAim = true;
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
	const double Brace = FMath::SmoothStep(0., .14, FireAge) * (1. - FMath::SmoothStep(.6, 1., FireAge));
	const double Gait = Speed * (1. - Brace);
	const double Breath = FMath::Sin(Phase);
	Body->SetRelativeLocation({0.,0.,160. + 3. * Breath + Gait * 6. * FMath::Abs(FMath::Sin(Stride)) - 12. * Brace});
	Frame->SetRelativeLocationAndRotation({-19. * Hit, 0., 66.}, FRotator(0.,0., Hit * 14.));
	const double Throw = FMath::SmoothStep(.12, .44, FireAge) * (1. - FMath::SmoothStep(.57, 1.56, FireAge));
	// Between simulation updates the feet are still in stride. Keep the latch closed until they settle.
	const double Idle = 1. - FMath::SmoothStep(0., .3, Speed);
	const double Pitch = -102. * Throw + 1.6 * Breath * Idle * (1. - Brace);
	Arm->SetRelativeRotation(FRotator(Pitch,0.,0.));
	Weight->SetRelativeRotation(FRotator(-Pitch,0.,0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 4; ++I)
	{
		const double Beat = Stride + I * UE_DOUBLE_PI * .5;
		FVector Foot((I % 2 ? -125. : 125.) + 41. * Gait * FMath::Sin(Beat), I < 2 ? -87. : 87., 142.);
		const double Y = Point.Y + GetComponentQuat().RotateVector(Foot).Y;
		Foot.Z += Road * FRealmRoadGraph::SurfaceZ(Y) - Point.Z + 29. * Gait * FMath::Max(0., FMath::Cos(Beat));
		Hooves[I]->SetRelativeLocation(Foot);
	}
	const FVector Loaded = Arm->GetComponentTransform().TransformPosition(Socket - FVector(-25.,0.,358.));
	if (FireAge < .42 || FireAge >= 1.6)
	{
		Rock->SetVisibility(true);
		Rock->SetWorldLocation(Loaded);
		Release = Loaded;
	}
	else if (FireAge < 1.12 && bHasAim)
	{
		const double T = (FireAge - .42) / .7;
		Rock->SetVisibility(true);
		Rock->SetWorldLocation(FMath::Lerp(Release, Aim, T) + FVector(0.,0.,1800. * T * (1. - T)));
	}
	else
	{
		Rock->SetVisibility(false);
	}
}

void URealmTimberBeastVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		Present(Seconds, Shot ? Shot->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmTimberBeastVisual::Wreck()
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
	Shell->Tags.Add(TEXT("TimberBeastRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->Heading = Heading;
	Rig->Present(0.f, 0, 1);
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmTimberBeastVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Fold = FMath::SmoothStep(0., .78, Seconds);
	Rock->SetVisibility(false);
	Body->SetRelativeLocation({0.,0.,160. - 70. * Fold});
	Frame->SetRelativeRotation(FRotator(0.,0.,75. * Fold));
	for (const auto& Foot : Hooves)
	{
		Foot->SetRelativeScale3D({1.,1.,1. - .47 * Fold});
		FVector Position = Foot->GetRelativeLocation();
		Position.Z = 142. * (1. - .47 * Fold);
		Foot->SetRelativeLocation(Position);
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.42, Seconds)));
}
