#include "Art/RealmBlackKnightVisual.h"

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

URealmBlackKnightVisual::URealmBlackKnightVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmBlackKnightVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmBlackKnightVisual>())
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

URealmBlackKnightVisual* URealmBlackKnightVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/EternalNight/NGT_U06_Mesh.NGT_U06_Mesh"));
	const auto* Shield = Hull ? Hull->FindSocket(TEXT("Shield")) : nullptr;
	if (!Shield || !Hull->FindSocket(TEXT("Hand_R")))
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Neck"), TEXT("Rider"), TEXT("Shield"), TEXT("Corner"),
		TEXT("Spike"), TEXT("Rib"), TEXT("Thigh"), TEXT("Hoof")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/BlackKnight/NGT_U06_%s.NGT_U06_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmBlackKnightVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("BlackKnight")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Body = Piece(Rig, TEXT("Body"), {0.,0.,168.});
	Rig->Neck = Piece(Rig->Body, TEXT("Neck"), {108.,0.,24.});
	Rig->Rider = Piece(Rig->Body, TEXT("Rider"), {-12.,0.,54.});
	Rig->Rider->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Mount = Shield->RelativeLocation - Rig->Body->GetRelativeLocation();
	Rig->Plate = Piece(Rig->Body, TEXT("Shield"), Rig->Mount);
	Rig->Corner = Piece(Rig->Plate, TEXT("Corner"), {51.,-4.,57.});
	Rig->Spike = Piece(Rig->Body, TEXT("Spike"), Rig->Mount + FVector(56.,-1.,8.));
	for (double End : {1., -1.})
	{
		for (int32 Slot = -1; Slot <= 1; ++Slot)
		{
			auto* Rib = Piece(Rig->Plate, TEXT("Rib"), {-37. * End,-4.,2. + 35.9 * Slot});
			Rib->SetRelativeScale3D({End,1.,1.});
			Rig->Ribs.Add(Rib);
		}
		for (double Side : {-1., 1.})
		{
			auto* Leg = Piece(Rig, TEXT("Thigh"), {102. * End,48. * Side,161.});
			Rig->Thighs.Add(Leg);
			Rig->Hooves.Add(Piece(Leg, TEXT("Hoof"), {0.,0.,-96.}));
		}
	}
	return Rig;
}

void URealmBlackKnightVisual::Present(float Seconds, int32 Shield, int32 Remaining, uint32 Target, int32 Health)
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
	// Enemy views omit guard duration. Shield and health losses remain observable.
	const bool bDamaged = Health > 0 && Health < PreviousHealth;
	const bool bBroken = !Shield && PreviousShield > 0 && (bDamaged || PreviousSteps > 4);
	const bool bHit = bDamaged || bBroken || (Shield > 0 && Shield < PreviousShield);
	PreviousHealth = Health;
	PreviousShield = Shield;
	PreviousSteps = Remaining;
	Flinch = bHit ? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	BreakAway = bBroken ? 1. : FMath::Max(0., BreakAway - Seconds * 2.5);
	Brace = FMath::Clamp(Brace + Seconds * (Shield > 0 ? 4. : -3.), 0., 1.);
	Phase = FMath::Fmod(Phase + Seconds * 2.6, UE_DOUBLE_TWO_PI);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Swing = Speed * FMath::Sin(Stride);
	const double Push = FMath::Sin(Strike * UE_DOUBLE_PI);
	const double Rise = 6. * FMath::Abs(Swing) + 1.6 * FMath::Sin(Phase);
	Body->SetRelativeLocationAndRotation({0.,0.,168. + Rise - Flinch * 6.},
		FRotator(8. * Flinch - 3. * Push, 0., 2. * Swing));
	Neck->SetRelativeRotation(FRotator(6. + 3. * FMath::Sin(Phase) - 9. * Speed - 8. * Push,0.,0.));
	Rider->SetRelativeRotation(FRotator(-8. * Swing + 8. * Flinch - 12. * Push, -10. * Brace, -3. * Swing));

	// Stagger the hind pair and sample each hoof at its own position on the current road layer.
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < Thighs.Num(); ++I)
	{
		const double Step = Stride + I * UE_DOUBLE_PI + (I >= 2 ? UE_DOUBLE_PI * .82 : 0.);
		const double Lift = Speed * FMath::Max(0., FMath::Cos(Step));
		const FVector Hip(I < 2 ? 102. : -102., I % 2 ? 48. : -48., 161. + Rise);
		FVector Knee(Hip.X + 39. * Speed * FMath::Sin(Step),Hip.Y,65. + 31. * Lift);
		Knee.Z += Road * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Knee).Y) - Point.Z;
		const FVector Leg = Knee - Hip;
		const FQuat Angle = FQuat::FindBetweenNormals(FVector::DownVector, Leg.GetSafeNormal());
		Thighs[I]->SetRelativeLocationAndRotation(Hip, Angle);
		Hooves[I]->SetRelativeLocationAndRotation(Angle.UnrotateVector(Leg), Angle.Inverse());
	}

	Plate->SetRelativeLocationAndRotation(Mount + FVector(44. * Brace,-21. * Brace,13. * Brace),
		FRotator(0., 42. * Brace, 5. * Swing));
	Corner->SetRelativeRotation(FRotator(-39. * Flinch,0.,20. * Flinch));
	for (int32 I = 0; I < Ribs.Num(); ++I)
	{
		const double End = I < 3 ? 1. : -1.;
		Ribs[I]->SetRelativeRotation(FRotator((I % 3 - 1) * 24. * BreakAway * End,
			End * (76. * BreakAway - 49. * Brace), 0.));
	}
	const FVector Edge = Plate->GetRelativeTransform().TransformPosition({56.,-1.,8.});
	const double Release = FMath::SmoothStep(.16, .94, 1. - Strike);
	Spike->SetRelativeLocation(Edge + FVector(Strike > 0. ? 480. * Release - 18. * Push : 0.,0.,0.));
	Spike->SetRelativeScale3D(FVector(Strike > 0. ? 1. - FMath::SmoothStep(.65, 1., Release) : 1.));
}

void URealmBlackKnightVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		Present(Seconds, Unit->GetShield(), Unit->GuardSteps(), Hit ? Hit->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->Shield, Row->GuardSteps, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmBlackKnightVisual::Wreck()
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
	Shell->Tags.Add(TEXT("BlackKnightRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmBlackKnightVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Drop = FMath::SmoothStep(0., .64, Seconds);
	Body->SetRelativeLocationAndRotation({0.,0.,168. - 93. * Drop}, FRotator(-14. * Drop,0.,-26. * Drop));
	Neck->SetRelativeRotation(FRotator(-52. * Drop,0.,0.));
	Rider->SetRelativeRotation(FRotator(-79. * Drop,0.,48. * Drop));
	Plate->SetRelativeLocationAndRotation(Mount + FVector(0.,-91. * Drop,-91. * Drop), FRotator(0.,0.,-82. * Drop));
	Spike->SetVisibility(false);
	for (int32 I = 0; I < Thighs.Num(); ++I)
	{
		const double End = I < 2 ? 1. : -1.;
		Thighs[I]->SetRelativeLocationAndRotation({End * 102.,I % 2 ? 48. : -48.,161. - 93. * Drop},
			FRotator(-End * 67. * Drop,0.,0.));
		Hooves[I]->SetRelativeRotation(FRotator(End * 116. * Drop,0.,0.));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.42, Seconds)));
}
