#include "Art/RealmCorrosionCartVisual.h"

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

URealmCorrosionCartVisual::URealmCorrosionCartVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmCorrosionCartVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmCorrosionCartVisual>())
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

URealmCorrosionCartVisual* URealmCorrosionCartVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/EternalNight/NGT_U08_Mesh.NGT_U08_Mesh"));
	const auto* Sling = Hull ? Hull->FindSocket(TEXT("Sling")) : nullptr;
	if (!Sling)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Wheel"), TEXT("Arm"), TEXT("Winch"),
		TEXT("Latch"), TEXT("Jar"), TEXT("Lid")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/CorrosionCart/NGT_U08_%s.NGT_U08_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmCorrosionCartVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("CorrosionCart")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Socket = Sling->RelativeLocation;
	Rig->Body = Piece(Rig, TEXT("Body"), {0.,0.,92.});
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Arm = Piece(Rig->Body, TEXT("Arm"), {49.,0.,137.});
	Rig->Winch = Piece(Rig->Body, TEXT("Winch"), {138.,0.,46.});
	Rig->Latch = Piece(Rig->Body, TEXT("Latch"), {115.,0.,85.});
	Rig->Jar = Piece(Rig, TEXT("Jar"), Rig->Socket);
	Rig->Lid = Piece(Rig->Jar, TEXT("Lid"), {-27.,0.,54.});
	for (double Side : {-1., 1.})
	{
		for (double End : {-1., 1.})
		{
			auto* Wheel = Piece(Rig, TEXT("Wheel"), {142. * End,139. * Side,78.});
			Wheel->SetRelativeScale3D({1.,-Side,1.});
			Rig->Wheels.Add(Wheel);
		}
	}
	return Rig;
}

void URealmCorrosionCartVisual::Present(float Seconds, uint32 Target, int32 Health)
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
		Stride = FMath::Fmod(Stride - Distance / 78., UE_DOUBLE_TWO_PI);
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
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		const double Side = I < 2 ? -1. : 1.;
		FVector Axle(I % 2 ? 142. : -142., Side * (139. + Hit * 24.), 78.);
		const double Y = Point.Y + GetComponentQuat().RotateVector(Axle).Y;
		Axle.Z += Road * FRealmRoadGraph::SurfaceZ(Y) - Point.Z;
		Wheels[I]->SetRelativeLocationAndRotation(Axle, FRotator(FMath::RadiansToDegrees(Stride),0.,Side * Hit * 13.));
	}
	const double Open = FMath::SmoothStep(0., .12, FireAge) * (1. - FMath::SmoothStep(1.51, 1.68, FireAge));
	const double Wind = FMath::SmoothStep(.12, .42, FireAge) * (1. - FMath::SmoothStep(.63, 1.53, FireAge));
	Body->SetRelativeLocationAndRotation({-12. * Hit,0.,92.}, FRotator(0.,0.,6. * Hit));
	Latch->SetRelativeRotation(FRotator(-72. * Open,0.,0.));
	Winch->SetRelativeRotation(FRotator(330. * Wind,0.,0.));
	Arm->SetRelativeRotation(FRotator(-94. * Wind,0.,0.));
	Lid->SetRelativeRotation(FRotator(22. * Open,0.,0.));

	// Freeze the launch point and the last visible target position in world space.
	const FVector Offset = Socket - FVector(49.,0.,229.);
	const bool bLoaded = FireAge < .42 || FireAge >= 1.68;
	Jar->SetVisibility(bLoaded || (FireAge < 1.12 && bHasAim), true);
	if (bLoaded)
	{
		Jar->SetWorldLocation(Arm->GetComponentTransform().TransformPosition(Offset));
		Jar->SetRelativeRotation(FRotator(3. * FMath::Sin(Phase),0.,0.));
		Release = Arm->GetComponentLocation() + GetComponentQuat().RotateVector(FRotator(-94.,0.,0.).RotateVector(Offset));
	}
	else if (FireAge < 1.12 && bHasAim)
	{
		const double T = (FireAge - .42) / .7;
		Jar->SetWorldLocation(FMath::Lerp(Release, Aim, T) + FVector(0.,0.,1720. * T * (1. - T)));
		Jar->SetRelativeRotation(FRotator(-315. * T,0.,0.));
	}
}

void URealmCorrosionCartVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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

void URealmCorrosionCartVisual::Wreck()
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
	Shell->Tags.Add(TEXT("CorrosionCartRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->Heading = Heading;
	Rig->Present(0.f, 0, 1);
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmCorrosionCartVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Fold = FMath::SmoothStep(0., .78, Seconds);
	Jar->SetVisibility(false, true);
	Body->SetRelativeLocationAndRotation({0.,0.,92. - 52. * Fold}, FRotator(0.,0.,15. * Fold));
	Arm->SetRelativeRotation(FRotator(36. * Fold,0.,0.));
	Latch->SetRelativeRotation(FRotator(-79. * Fold,0.,0.));
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		const double Side = I < 2 ? -1. : 1.;
		auto& Wheel = Wheels[I];
		const double Tilt = 78. * Fold;
		Wheel->SetRelativeLocationAndRotation({I % 2 ? 142. : -142.,Side * (139. + 84. * Fold),
			20. + 58. * FMath::Cos(FMath::DegreesToRadians(Tilt))}, FRotator(0.,0.,Side * Tilt));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.42, Seconds)));
}
