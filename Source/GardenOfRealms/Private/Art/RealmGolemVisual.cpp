#include "Art/RealmGolemVisual.h"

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

URealmGolemVisual::URealmGolemVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmGolemVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmGolemVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color);
	if (Rig)
	{
		Rig->Present(0.f, false, false, 0, 0);
	}
	return Rig != nullptr;
}

URealmGolemVisual* URealmGolemVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Arcane/ARC_U06_Mesh.ARC_U06_Mesh"));
	const auto* Fist = Hull ? Hull->FindSocket(TEXT("Fist")) : nullptr;
	if (!Fist)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Shoulder"), TEXT("Foot"), TEXT("Fist"), TEXT("Plate"),
		TEXT("Seal"), TEXT("Ring"), TEXT("Wedge"), TEXT("Crack")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Arcane/Golem/ARC_U06_%s.ARC_U06_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmGolemVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Golem")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Socket = Fist->RelativeLocation;
	Rig->Body = Piece(Rig, TEXT("Body"), {0.,0.,250.});
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Seal = Piece(Rig->Body, TEXT("Seal"), {94.,0.,16.});
	Rig->Wedge = Piece(Rig, TEXT("Wedge"), Rig->Socket);
	for (double Side : {-1., 1.})
	{
		auto Bilateral = [&](const TCHAR* Name)
		{
			auto* Mesh = Piece(Rig, Name, FVector::ZeroVector);
			Mesh->SetRelativeScale3D({1.,-Side,1.});
			return Mesh;
		};
		auto* Shoulder = Bilateral(TEXT("Shoulder"));
		Rig->Shoulders.Add(Shoulder);
		auto* Crack = Piece(Shoulder, TEXT("Crack"), FVector::ZeroVector);
		Rig->Cracks.Add(Crack);
		Rig->Feet.Add(Bilateral(TEXT("Foot")));
		Rig->Fists.Add(Bilateral(TEXT("Fist")));
		Rig->Plates.Add(Bilateral(TEXT("Plate")));
		Rig->Rings.Add(Piece(Rig, TEXT("Ring"), Rig->Socket + FVector(53. + Side * 28.,0.,0.)));
	}
	return Rig;
}

void URealmGolemVisual::Present(float Seconds, bool bArmed, bool bActive, uint32 Target, int32 Health)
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
	if (Target && !bShooting)
	{
		FireAge = 0.;
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Heading = (Victim->GetActorLocation() - Point).Rotation().Yaw;
		}
	}
	else
	{
		FireAge += Seconds;
	}
	bShooting = Target != 0;
	SetRelativeRotation(FRotator(0., Heading, 0.));
	Phase = FMath::Fmod(Phase + Seconds * 2., UE_DOUBLE_TWO_PI);
	Hit = Health > 0 && Health < LastHealth ? 1. : FMath::Max(0., Hit - 2.5 * Seconds);
	LastHealth = Health;
	const double Close = FMath::SmoothStep(0., .14, FireAge) * (1. - FMath::SmoothStep(.36, .71, FireAge));
	const double Recoil = FMath::SmoothStep(.17, .24, FireAge) * (1. - FMath::SmoothStep(.24, .53, FireAge));
	const double Shift = Speed * FMath::Sin(Stride);
	const double Sway = -17. * Shift;
	const double Lift = 7. * FMath::Abs(Shift);
	Body->SetRelativeLocationAndRotation({-18. * Recoil,Sway,250. + Lift}, FRotator(-7. * Hit,0.,Shift * 5.));
	Seal->SetVisibility(bArmed || bActive);
	Seal->SetRelativeScale3D(FVector(bActive ? 1.25 : 1.));
	Wedge->SetVisibility(FireAge >= .14 && FireAge <= .38);
	Wedge->SetRelativeLocation(Socket + FVector(FMath::SmoothStep(.14, .38, FireAge) * 166.,0.,0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Swing = FMath::Max(0., Shift * Side);
		FVector Foot(-Side * Speed * 54. * FMath::Cos(Stride), Side * 69., 152.);
		const double Y = Point.Y + GetComponentQuat().RotateVector(Foot).Y;
		Foot.Z += Road * FRealmRoadGraph::SurfaceZ(Y) - Point.Z + 37. * Swing;
		Feet[I]->SetRelativeLocation(Foot);
		const double Offset = Side * (8. * FMath::Sin(Phase) + 23. * Recoil);
		Shoulders[I]->SetRelativeLocationAndRotation({Offset,Sway + Side * (123. + 13. * Hit),309. + Lift},
			FRotator(Offset * .48,0.,Side * 10. * Hit));
		Cracks[I]->SetVisibility(Hit > .05 || (Health > 0 && Health < 280));
		Fists[I]->SetRelativeLocationAndRotation({55. + 38. * Close - 20. * Recoil - .43 * Foot.X,
			Sway + Side * (174. - 112. * Close),194. + Lift + 56. * Close}, FRotator(-24. * (1. - Close), 0., 0.));
		Plates[I]->SetRelativeLocation({bActive ? 65. : 78.,Sway + Side * (bActive ? 54. : 83.),258. + Lift});
		Rings[I]->SetVisibility(FireAge >= .06 && FireAge < .5);
		Rings[I]->SetRelativeRotation(FRotator(0.,0.,Side * FireAge * 340.));
	}
}

void URealmGolemVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		Present(Seconds, Unit->RunesArmed(), Unit->RuneSteps() > 0, Shot ? Shot->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->bRunesArmed, Row->RuneSteps > 0, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmGolemVisual::Wreck()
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
	Shell->Tags.Add(TEXT("GolemRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->Heading = Heading;
	Rig->Present(0.f, false, false, 0, 1);
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmGolemVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Drop = FMath::Square(FMath::Clamp(Seconds / .66, 0., 1.));
	const double Sink = FMath::SmoothStep(.6, 1.45, Seconds);
	Body->SetRelativeLocationAndRotation({-60. * Drop,0.,250. - 151. * Drop}, FRotator(-79. * Drop,0.,0.));
	Body->SetRelativeScale3D(FVector(1. - .4 * Drop));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Shoulders[I]->SetRelativeLocationAndRotation({-25. * Drop,Side * (123. - 55. * Drop),309. - 212. * Drop},
			FRotator(48. * Drop,0.,Side * 64. * Drop));
		Fists[I]->SetRelativeLocationAndRotation({55. + 48. * Drop, Side * (174. - 104. * Drop),194. - 127. * Drop},
			FRotator(-24. - 59. * Drop,0.,0.));
		Plates[I]->SetRelativeLocation({78.,Side * (83. - 47. * Drop),258. - 193. * Drop});
	}
	SetRelativeLocation({0.,0.,-235. * Sink});
}
