#include "Art/RealmElfScoutVisual.h"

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

URealmElfScoutVisual::URealmElfScoutVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmElfScoutVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmElfScoutVisual>())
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

URealmElfScoutVisual* URealmElfScoutVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_U02_Mesh.EMR_U02_Mesh"));
	const auto* Sensor = Hull ? Hull->FindSocket(TEXT("Sensor")) : nullptr;
	const auto* Nock = Hull ? Hull->FindSocket(TEXT("Arrow")) : nullptr;
	if (!Sensor || !Nock)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Head"), TEXT("Bow"), TEXT("Arrow"), TEXT("Plume"),
		TEXT("String"), TEXT("Arm"), TEXT("Bracer"), TEXT("Thigh"), TEXT("Boot")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/ElfScout/EMR_U02_%s.EMR_U02_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmElfScoutVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("ElfScout")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	const FVector Hip(0.,0.,111.);
	Rig->Body = Piece(Rig, TEXT("Body"), Hip);
	Rig->Head = Piece(Rig->Body, TEXT("Head"), {3.,0.,75.});
	Rig->Plume = Piece(Rig->Head, TEXT("Plume"), {-12.,0.,42.});
	Rig->Plume->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Grip = Nock->RelativeLocation - Hip;
	Rig->EyeHeight = Sensor->RelativeLocation.Z - Hip.Z;
	Rig->Bow = Piece(Rig->Body, TEXT("Bow"), Rig->Grip);
	Rig->Arrow = Piece(Rig->Bow, TEXT("Arrow"), FVector::ZeroVector);
	for (double Side : {1., -1.})
	{
		Rig->Strings.Add(Piece(Rig->Bow, TEXT("String"), {-32.,0.,0.}));
		Rig->Arms.Add(Piece(Rig->Body, TEXT("Arm"), {0.,Side * 32.,60.}));
		Rig->Bracers.Add(Piece(Rig->Body, TEXT("Bracer"), FVector::ZeroVector));
		auto* Thigh = Piece(Rig, TEXT("Thigh"), {0.,Side * 16.5,111.});
		Rig->Thighs.Add(Thigh);
		Rig->Boots.Add(Piece(Thigh, TEXT("Boot"), {6.5,0.,-51.}));
	}
	return Rig;
}

void URealmElfScoutVisual::PoseBow(double Draw, double Flight, double Rest, double Fold)
{
	const FVector Handle = Grip + FVector(-12. * Rest - 47. * Fold, -11. * Rest, (EyeHeight - Grip.Z - 8.) * Draw - 34. * Fold);
	const FQuat Tilt = FRotator(-22. * Rest,0.,-49. * Rest - 86. * Fold).Quaternion();
	Bow->SetRelativeLocationAndRotation(Handle, Tilt);
	const FVector Nock(-32. - 33. * Draw,0.,0.);
	Arrow->SetRelativeLocation({-33. * Draw + 445. * Flight,0.,0.});
	Arrow->SetVisibility(Fold == 0. && Flight < 1.);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const FVector Cord = FVector(-32.,0.,Side * 83.) - Nock;
		Strings[I]->SetRelativeLocationAndRotation(Nock, FQuat::FindBetweenNormals(FVector::UpVector, Cord.GetSafeNormal()));
		Strings[I]->SetRelativeScale3D({1.,1.,Cord.Size() / 83.});
		const FVector Shoulder = Arms[I]->GetRelativeLocation();
		const FVector Palm = I ? Handle : Handle + Tilt.RotateVector(Nock);
		const FVector Reach = Palm - Shoulder;
		const FVector Direction = Reach.GetSafeNormal();
		const FVector Out(0.,Side,-.8);
		const FVector Bend = (Out - Direction * (Out | Direction)).GetSafeNormal();
		const double Height = FMath::Sqrt(FMath::Max(0., FMath::Square(40.) - .25 * Reach.SizeSquared()));
		const FVector Elbow = Shoulder + .5 * Reach + Bend * Height;
		auto Link = [](UStaticMeshComponent* Part, FVector Origin, FVector End, FVector Bind)
		{
			const FVector Segment = End - Origin;
			Part->SetRelativeLocationAndRotation(Origin, FQuat::FindBetweenNormals(Bind.GetSafeNormal(), Segment.GetSafeNormal()));
			Part->SetRelativeScale3D(FVector(Segment.Size() / Bind.Size()));
		};
		Link(Arms[I], Shoulder, Elbow, {34.,-4.,-19.});
		Link(Bracers[I], Elbow, Palm, {36.,15.,7.});
	}
}

void URealmElfScoutVisual::Present(float Seconds, bool bScanning, uint32 Target, int32 Health)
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
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 311., UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - Seconds * 5.);
	}
	ShotAge += Seconds;
	if (Target && Target != LastTarget)
	{
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Heading = (Victim->GetActorLocation() - Point).Rotation().Yaw;
		}
		ShotAge = 0.;
	}
	LastTarget = Target;
	Flinch = Health > 0 && Health < PreviousHealth ? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	PreviousHealth = Health;
	Scan = FMath::FInterpConstantTo(Scan, bScanning ? 1. : 0., Seconds, 5.);
	Phase = FMath::Fmod(Phase + Seconds * 2.6, UE_DOUBLE_TWO_PI);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Swing = Speed * FMath::Sin(Stride);
	const double Lift = Speed * FMath::Abs(FMath::Cos(Stride));
	const double Bounce = Lift * 15. - Speed * 10.;
	Body->SetRelativeLocationAndRotation({0.,0.,111. + Bounce + 1.6 * FMath::Sin(Phase)},
		FRotator(-19. * Speed + 9. * Flinch, 7. * Swing, 27. * Flinch));
	Head->SetRelativeRotation(FRotator(11. * Speed + 21. * Scan,
		25. * FMath::Sin(Phase) * (1. - Speed) * (1. - Scan), -12. * FMath::Sin(Phase) * (1. - Scan)));
	Plume->SetRelativeRotation(FRotator(44. * (1. - Scan) + 12. * Speed + 4. * Swing,0.,0.));
	const double Draw = FMath::SmoothStep(0., .14, ShotAge) * (1. - FMath::SmoothStep(.14, .2, ShotAge));
	const double Flight = ShotAge < .52 ? FMath::Clamp((ShotAge - .2) / .26, 0., 1.) : 0.;
	const double Rest = 1. - FMath::SmoothStep(0., .1, ShotAge) * (1. - FMath::SmoothStep(.45, .66, ShotAge));
	PoseBow(Draw, Flight, Rest * (.85 + .14 * FMath::Sin(Phase * 2.)), 0.);
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const double Knee = 41. * Swing * Side + 8. * Speed;
		const double Bend = Speed * (19. + 37. * FMath::Max(0., Side * FMath::Cos(Stride)));
		auto* Thigh = Thighs[I].Get();
		Thigh->SetRelativeRotation(FRotator(Knee,0.,0.));
		Boots[I]->SetRelativeRotation(FRotator(-Bend,0.,0.));
		const FVector Toe = Thigh->GetRelativeRotation().RotateVector({6.5,0.,-51.})
			+ FRotator(Knee - Bend,0.,0.).RotateVector({Knee < Bend ? 18. : -15.,0.,-60.});
		const FVector Offset(Toe.X,Side * 16.5,0.);
		const double Ground = Road * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Offset).Y) - Point.Z;
		Thigh->SetRelativeLocation({0.,Offset.Y, FMath::Max(111. + Bounce, Ground - Toe.Z)});
	}
}

void URealmElfScoutVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto* Hit = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Shot)
		{
			return Shot.Source == Id && Fog->CanObserve(Player->GetSeatId(), Shot.Target);
		}) : nullptr;
		Present(Seconds, Civ && Civ->Abilities.DetectionRadius(Id) > 0, Hit ? Hit->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->bIlluminating, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmElfScoutVisual::Wreck()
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
	Shell->Tags.Add(TEXT("ElfScoutRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmElfScoutVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Kneel = FMath::SmoothStep(0., .34, Seconds);
	const double Drop = FMath::SmoothStep(.17, .66, Seconds);
	PoseBow(0., 0., 0., Kneel);
	Arrow->SetVisibility(false);
	Body->SetRelativeLocationAndRotation({0.,0.,111. - 53. * Kneel - 37. * Drop},
		FRotator(-84. * Drop, 0., 17. * (Kneel - Drop)));
	Head->SetRelativeRotation(FRotator(-8. * Drop, 32. * Drop, 0.));
	Plume->SetRelativeRotation(FRotator(52. * Drop, 0., 0.));
	for (int32 I = 0; I < 2; ++I)
	{
		Thighs[I]->SetRelativeLocation({0.,I ? -16.5 : 16.5, Body->GetRelativeLocation().Z});
		Thighs[I]->SetRelativeRotation(FRotator(-86. * Drop, 0., 0.));
		Boots[I]->SetRelativeRotation(FRotator(-84. * (Kneel - Drop), 0., 0.));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.42, Seconds)));
}
