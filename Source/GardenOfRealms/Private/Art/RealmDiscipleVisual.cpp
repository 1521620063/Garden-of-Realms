#include "Art/RealmDiscipleVisual.h"
#include "Art/RealmSanctumVisual.h"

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

URealmDiscipleVisual::URealmDiscipleVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmDiscipleVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmDiscipleVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color);
	if (Rig)
	{
		const auto* Registry = Unit->GetWorld()->GetSubsystem<URealmEntityRegistry>();
		for (uint32 Id : Registry->OwnedIds(Unit->GetOwnerSeat()))
		{
			const auto* Site = Registry->Find(Id);
			if (Site && Site->GetDefinitionId() == TEXT("TAI_B01"))
			{
				const auto* Sanctum = Site->FindComponentByClass<URealmSanctumVisual>();
				if (Sanctum && Sanctum->LaunchPoint().Equals(Unit->GetActorLocation(), 1.))
				{
					Rig->Heading = Sanctum->GetComponentRotation().Yaw;
				}
				break;
			}
		}
		Rig->Present(0.f, false, 0, 0);
	}
	return Rig != nullptr;
}

URealmDiscipleVisual* URealmDiscipleVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Taixu/TAI_U02_Mesh.TAI_U02_Mesh"));
	const auto* Sensor = Hull ? Hull->FindSocket(TEXT("Sensor")) : nullptr;
	const auto* Hand = Hull ? Hull->FindSocket(TEXT("Hand_R")) : nullptr;
	if (!Sensor || !Hand)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Head"), TEXT("Cape"), TEXT("Sleeve"), TEXT("Palm"),
		TEXT("Leaf"), TEXT("Thigh"), TEXT("Boot")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/Disciple/TAI_U02_%s.TAI_U02_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmDiscipleVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Disciple")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	const FVector Hip(0.,0.,111.);
	Rig->Body = Piece(Rig, TEXT("Body"), Hip);
	Rig->Head = Piece(Rig->Body, TEXT("Head"), {3.,0.,75.});
	Rig->Cape = Piece(Rig->Body, TEXT("Cape"), {-12.,0.,67.});
	Rig->Cape->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Brow = Sensor->RelativeLocation + FVector(10.,11.,6.);
	for (double Side : {1., -1.})
	{
		auto* Sleeve = Piece(Rig->Body, TEXT("Sleeve"), {0.,Side * 32.,64.});
		Sleeve->SetRelativeScale3D({1.,Side,1.});
		auto* Palm = Piece(Sleeve, TEXT("Palm"), {20.,17.,-36.});
		Rig->Sleeves.Add(Sleeve);
		if (Side > 0.)
		{
			Rig->Hand = Palm;
			Rig->Grip = Hand->RelativeLocation - FVector(20.,49.,139.);
			Rig->Leaf = Piece(Palm, TEXT("Leaf"), Rig->Grip);
		}
		auto* Thigh = Piece(Rig, TEXT("Thigh"), {0.,Side * 16.5,111.});
		Rig->Thighs.Add(Thigh);
		Rig->Boots.Add(Piece(Thigh, TEXT("Boot"), {6.5,0.,-51.}));
	}
	return Rig;
}

void URealmDiscipleVisual::Present(float Seconds, bool bScanning, uint32 Target, int32 Health)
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
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 342., UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - Seconds * 5.);
	}
	if (Target && !LastTarget)
	{
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Heading = (Victim->GetActorLocation() - Point).Rotation().Yaw;
		}
		Throw = 1.;
	}
	LastTarget = Target;
	Flinch = Health > 0 && Health < PreviousHealth ? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	PreviousHealth = Health;
	Scan = FMath::FInterpConstantTo(Scan, bScanning ? 1. : 0., Seconds, 5.);
	Phase = FMath::Fmod(Phase + Seconds * 2.6, UE_DOUBLE_TWO_PI);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Swing = Speed * FMath::Sin(Stride);
	const double Lift = Speed * FMath::Abs(FMath::Cos(Stride));
	const double Bounce = Lift * 9. - Speed * 6.;
	Body->SetRelativeLocationAndRotation({0.,0.,111. + Bounce + 1.6 * FMath::Sin(Phase)},
		FRotator(-14. * Speed + 9. * Flinch, 7. * Swing, 27. * Flinch));
	Head->SetRelativeRotation(FRotator(9. * Speed + 4. * Scan, 27. * FMath::Sin(Phase) * (1. - Speed) * (1. - Scan), 0.));
	Cape->SetRelativeRotation(FRotator(-Speed * (28. + 9. * FMath::Sin(Stride * 2. - .8)),
		6. * FMath::Sin(Phase * 2.), 11. * Swing));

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
	// Keep the scanning hand at the brow even while the opposite hand swings.
	const FVector Upper(20.,17.,-36.);
	const FVector Elbow(42.,12.,-6.);
	const FQuat Raise = FQuat::FindBetweenNormals(Upper.GetSafeNormal(), Elbow.GetSafeNormal());
	const FVector Reach = Brow - FVector(0.,32.,175.) - Raise.RotateVector(Upper);
	const FQuat Cover = Raise.Inverse() * FQuat::FindBetweenNormals(Grip.GetSafeNormal(), Reach.GetSafeNormal());
	const double CastWeight = FMath::Sin(Throw * UE_DOUBLE_PI);
	const double Shade = Scan * (1. - CastWeight);
	const FQuat Run = FRotator(4. * FMath::Sin(Phase) - 32. * Swing + 29. * CastWeight, -18. * CastWeight, 0.).Quaternion();
	Sleeves[0]->SetRelativeRotation(FQuat::Slerp(Run, Raise, Shade));
	Sleeves[1]->SetRelativeRotation(FRotator(-26. + 39. * Swing, 0., 0.));
	Hand->SetRelativeRotation(FQuat::Slerp(FRotator(-35. * CastWeight,0.,0.).Quaternion(), Cover, Shade));
	Leaf->SetVisibility(Throw > 0. || Scan < .5);
	if (Throw > 0.)
	{
		const double Flight = 1. - Throw;
		const FVector Start = Hand->GetComponentTransform().TransformPosition(Grip);
		Leaf->SetWorldLocationAndRotation(Start + GetForwardVector() * (Flight * 205.),
			GetComponentQuat() * FRotator(-54.,0.,Flight * 540.).Quaternion());
		Leaf->SetRelativeScale3D(FVector(1. + CastWeight, 1., Throw));
		Throw = FMath::Max(0., Throw - Seconds * 3.5);
	}
	else
	{
		Leaf->SetRelativeTransform(FTransform(Grip));
	}
}

void URealmDiscipleVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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

void URealmDiscipleVisual::Wreck()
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
	Shell->Tags.Add(TEXT("DiscipleRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmDiscipleVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Kneel = FMath::SmoothStep(0., .34, Seconds);
	const double Bow = FMath::SmoothStep(.17, .66, Seconds);
	Leaf->SetVisibility(false);
	Body->SetRelativeLocationAndRotation({0.,0.,111. - 53. * Kneel - 37. * Bow},
		FRotator(-84. * Bow, 0., 17. * (Kneel - Bow)));
	Head->SetRelativeRotation(FRotator(-8. * Bow, 32. * Bow, 0.));
	Cape->SetRelativeRotation(FRotator(24. * Bow, 0., 0.));
	for (int32 I = 0; I < 2; ++I)
	{
		Thighs[I]->SetRelativeLocation({0.,I ? -16.5 : 16.5, Body->GetRelativeLocation().Z});
		Thighs[I]->SetRelativeRotation(FRotator(-86. * Bow, 0., 0.));
		Boots[I]->SetRelativeRotation(FRotator(-84. * (Kneel - Bow), 0., 0.));
		Sleeves[I]->SetRelativeRotation(FRotator(-39. * Bow, 0., -24. * Kneel));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.42, Seconds)));
}
