#include "Art/RealmSwordRiderVisual.h"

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

namespace
{
	FVector DaggerRest(bool bAir, double Side)
	{
		return bAir ? FVector(49.,Side * 68.1,184.) : FVector(152.7,-44.,156.4);
	}
}

URealmSwordRiderVisual::URealmSwordRiderVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSwordRiderVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	return Unit->FindComponentByClass<URealmSwordRiderVisual>() ||
		Assemble(Unit,Color,Unit->GetDefinitionId() == TEXT("TAI_U10"));
}

URealmSwordRiderVisual* URealmSwordRiderVisual::Assemble(AActor* Owner, UMaterialInterface* Color, bool bFlying)
{
	const TCHAR* Code = bFlying ? TEXT("TAI_U10") : TEXT("TAI_U07");
	const TCHAR* Folder = bFlying ? TEXT("CloudGuard") : TEXT("SwordRider");
	const auto* Whole = LoadObject<UStaticMesh>(nullptr,
		*FString::Printf(TEXT("/Game/Civilizations/Taixu/%s_Mesh.%s_Mesh"),Code,Code));
	const auto* Root = Whole ? Whole->FindSocket(TEXT("SwordRoot")) : nullptr;
	if (!Root)
	{
		return nullptr;
	}
	TArray<const TCHAR*> Names = {TEXT("Board"),TEXT("Rider"),TEXT("Head"),TEXT("Sleeve"),TEXT("SleeveFar"),TEXT("Dagger")};
	if (bFlying)
	{
		Names.Add(TEXT("Wing"));
		Names.Add(TEXT("Cloud"));
	}
	else
	{
		Names.Add(TEXT("Ribbon"));
	}
	TMap<FName,UStaticMesh*> Assets;
	for (const auto* Name : Names)
	{
		const FString Key = FString(Code) + TEXT("_") + Name;
		auto* Mesh = LoadObject<UStaticMesh>(nullptr,
			*FString::Printf(TEXT("/Game/Civilizations/Taixu/%s/%s.%s"),Folder,*Key,*Key));
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name,Mesh);
	}
	auto* Rig = NewObject<URealmSwordRiderVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Previous = Owner->GetActorLocation();
	Rig->Team = Color;
	Rig->RegisterComponent();
	auto Piece = [&](USceneComponent* Parent, FName Name, FName Tag, FVector Offset)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Name));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(Tag);
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Board = Piece(Rig,TEXT("Board"),TEXT("RiderBoard"),Root->RelativeLocation);
	const FVector Hip(0.,0.,bFlying ? 133. : 106.);
	Rig->Body = Piece(Rig->Board,TEXT("Rider"),TEXT("RiderBody"),Hip - Root->RelativeLocation);
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	const FVector Neck = bFlying ? FVector(5.62,0.,207.85) : FVector(48.35,0.,163.41);
	Rig->Head = Piece(Rig->Body,TEXT("Head"),TEXT("RiderHead"),Neck - Hip);
	for (double Side : {1.,-1.})
	{
		const FVector Shoulder = bFlying ? FVector(2.24,Side * 31.,196.96) : FVector(39.24,Side * 31.,156.56);
		Rig->Sleeves.Add(Piece(Rig->Body,Side > 0. ? TEXT("Sleeve") : TEXT("SleeveFar"),TEXT("RiderSleeve"),Shoulder - Hip));
		if (bFlying)
		{
			auto* Wing = Piece(Rig->Board,TEXT("Wing"),TEXT("RiderWing"),{38.,Side * 17.,1.});
			Wing->SetRelativeScale3D({1.,Side,1.});
			Rig->Wings.Add(Wing);
			Rig->Clouds.Add(Piece(Wing,TEXT("Cloud"),TEXT("RiderCloud"),{-159.,156.,26.}));
		}
		if (bFlying || Side > 0.)
		{
			Rig->Daggers.Add(Piece(Rig->Board,TEXT("Dagger"),TEXT("RiderDagger"),DaggerRest(bFlying,Side)));
		}
	}
	if (!bFlying)
	{
		Rig->Ribbon = Piece(Rig->Board,TEXT("Ribbon"),TEXT("RiderRibbon"),{-213.,0.,0.});
		Rig->Charge = Piece(Rig->Board,TEXT("Dagger"),TEXT("RiderCharge"),{145.,0.,10.});
		Rig->Charge->SetRelativeScale3D({.8,1.45,.8});
		Rig->Charge->SetCastShadow(false);
		for (int32 I = 0; I < Rig->Charge->GetNumMaterials(); ++I)
		{
			Rig->Charge->SetMaterial(I,Color);
		}
		Rig->Charge->SetVisibility(false);
	}
	return Rig;
}

void URealmSwordRiderVisual::Present(float Seconds, bool bArmed, uint8 EvadeSteps, uint32 Target, int32 Health)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const bool bAir = !Wings.IsEmpty();
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	const double Distance = Travel.Size2D();
	const bool bDash = !bAir && bArmed && !Charge->IsVisible() && Distance > .1 && Distance <= 810.;
	const bool bMove = Distance > .1 && (Distance < 300. || bDash);
	Speed = bMove ? 1. : FMath::Max(0.,Speed - Seconds * 4.);
	Surge = bDash ? 1. : FMath::Max(0.,Surge - Seconds * 2.6);
	Flinch = Health < LastHealth && Health > 0 ? 1. : FMath::Max(0.,Flinch - Seconds * 3.6);
	LastHealth = Health;
	Phase = FMath::Fmod(Phase + Seconds * (3.6 + Speed * 3.2), UE_DOUBLE_TWO_PI);
	ShotAge = FMath::Min(1.,ShotAge + Seconds);
	Bank = FMath::FInterpTo(Bank,0.,Seconds,5.);
	const double OldHeading = Heading;
	if (Target && Target != LastTarget)
	{
		if (const auto* Enemy = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Aim = Enemy->GetActorLocation() + FVector(0.,0.,bAir ? 0. : 70.);
			Heading = (Aim - Point).Rotation().Yaw;
			ShotAge = 0.;
		}
	}
	else if (bMove && (ShotAge > .4 || bDash))
	{
		Heading = Travel.Rotation().Yaw;
	}
	LastTarget = Target;
	const double Turn = FMath::FindDeltaAngleDegrees(OldHeading,Heading);
	if (bAir && FMath::Abs(Turn) > 2.)
	{
		Bank = FMath::Clamp(Turn,-29.,29.);
	}
	SetRelativeRotation(FRotator(0.,Heading,0.));
	const double Wave = FMath::Sin(Phase);
	const double Gesture = FMath::SmoothStep(0.,.13,ShotAge) * (1. - FMath::SmoothStep(.32,.57,ShotAge));
	double Tilt = 0.;
	if (bAir)
	{
		// Run the four-second evasion on simulation steps, including late visibility.
		const double Time = (80. - FMath::Min<int32>(80,EvadeSteps)) / 80.;
		const double Evade = FMath::SmoothStep(0.,.12,Time) * (1. - FMath::SmoothStep(.86,1.,Time));
		Tilt = Bank + Evade * 43. * FMath::Sin(2. * UE_DOUBLE_TWO_PI * Time);
		Board->SetRelativeLocationAndRotation({0.,0.,12. + 8. * Wave},
			FRotator(3. * Wave - 5. * Speed,0.,Tilt));
		for (int32 I = 0; I < 2; ++I)
		{
			const double Side = I ? -1. : 1.;
			Wings[I]->SetRelativeRotation(FRotator(0.,0.,Side * (3. * Wave - 12. * Evade - 8. * Gesture)));
			Clouds[I]->SetRelativeRotation(FRotator(14. * FMath::Sin(Phase - .7),-Side * Tilt * .39,0.));
			Clouds[I]->SetRelativeScale3D({1. + .27 * Speed + .76 * Evade,1.,1.});
		}
	}
	else
	{
		// Sample the occupied road only. The lower crossing shares XY with the high deck.
		const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
		const double Along = GetForwardVector().Y * 160.;
		const double Rise = Road * (FRealmRoadGraph::SurfaceZ(Point.Y + Along) - FRealmRoadGraph::SurfaceZ(Point.Y - Along));
		const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Rise,320.));
		Board->SetRelativeRotation(FRotator(Pitch,0.,0.));
		Ribbon->SetRelativeRotation(FRotator(-11. * Speed + 6. * Wave,-17. * Wave,11. * Wave));
		Charge->SetVisibility(bArmed);
		Charge->SetRelativeLocation({145.,0.,10. + 3. * Wave});
		// The boots are part of the rider mesh. Compress about the tread, not the hip.
		const double Height = 1. - .055 * Speed - .105 * Surge;
		Body->SetRelativeScale3D({1.,1.,Height});
		Body->SetRelativeLocation({0.,0.,10. + 84. * Height});
	}
	Body->SetRelativeRotation(FRotator(0.,0.,19. * Flinch));
	Head->SetRelativeRotation(FRotator(6. * Gesture + 5. * Flinch,10. * Wave * (1. - Speed),-Tilt * .35));
	Lag = FMath::FInterpTo(Lag,Tilt,Seconds,6.);
	for (int32 I = 0; I < Sleeves.Num(); ++I)
	{
		const double Side = I ? -1. : 1.;
		Sleeves[I]->SetRelativeRotation(bAir
			? FRotator(-17. * Speed,0.,-Side * (24. * Gesture + 4. * Wave) - Lag * .7)
			: FRotator(I ? 21. * Gesture - 9. * Surge : -17. * Surge,Side * 6. * Wave,0.));
	}
	for (int32 I = 0; I < Daggers.Num(); ++I)
	{
		const double Side = I ? -1. : 1.;
		auto* Dagger = Daggers[I].Get();
		const FVector Rest = DaggerRest(bAir,Side);
		const double T = FMath::Clamp((ShotAge - .04) / .32,0.,1.);
		if (T > 0. && T < 1.)
		{
			const FVector Start = Board->GetComponentTransform().TransformPosition(Rest);
			const FVector Arc = FVector::UpVector * (bAir ? 213. : 46.) + GetRightVector() * (bAir ? Side * 85. : 0.);
			const FVector Offset = FMath::Sin(T * UE_DOUBLE_PI) * Arc;
			const FVector Tangent = Aim - Start + UE_DOUBLE_PI * FMath::Cos(T * UE_DOUBLE_PI) * Arc;
			Dagger->SetWorldLocationAndRotation(FMath::Lerp(Start,Aim,T) + Offset,Tangent.Rotation());
			Dagger->SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.84,1.,T)));
		}
		else
		{
			const double Scale = T == 0. ? 1. : FMath::SmoothStep(.38,.64,ShotAge);
			Dagger->SetRelativeTransform(FTransform(FRotator(3. * Wave,0.,0.),Rest,FVector(Scale)));
		}
	}
}

void URealmSwordRiderVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		Present(Seconds,Unit->SwordArmed(),Unit->MobileSteps(),Shot ? Shot->Target : 0,Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds,Row->bSwordArmed,Row->MobileSteps,Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0],Row->Health);
	}
}

void URealmSwordRiderVisual::Wreck()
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
	auto* Rig = Assemble(Shell,Team,!Wings.IsEmpty());
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("SwordRiderRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Shell->Tags.Add(Unit->GetDefinitionId());
	Rig->ReleaseBoard = Board->GetRelativeTransform();
	Rig->Body->SetRelativeTransform(Body->GetRelativeTransform());
	Rig->Head->SetRelativeTransform(Head->GetRelativeTransform());
	for (int32 I = 0; I < Sleeves.Num(); ++I)
	{
		Rig->Sleeves[I]->SetRelativeTransform(Sleeves[I]->GetRelativeTransform());
	}
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmSwordRiderVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const bool bAir = !Wings.IsEmpty();
	const double T = FMath::Clamp(Seconds / 1.26,0.,1.);
	const double Drop = FMath::SmoothStep(0.,.64,Seconds);
	for (const auto& Dagger : Daggers)
	{
		Dagger->SetVisibility(false);
	}
	if (bAir)
	{
		const FVector Start = ReleaseBoard.GetLocation();
		Board->SetRelativeLocationAndRotation(Start + FVector(172. * T,0.,-1100. * T * T),
			ReleaseBoard.GetRotation() * FRotator(-47. * T,38. * T,104. * T).Quaternion());
		for (int32 I = 0; I < 2; ++I)
		{
			const double Side = I ? -1. : 1.;
			Wings[I]->SetRelativeRotation(FRotator(0.,Side * 21. * Drop,Side * 52. * Drop));
			Clouds[I]->SetRelativeScale3D(FVector(1. - Drop * .85));
		}
	}
	else
	{
		// The nose approaches the deck before the rider tips onto the side.
		const double Nose = FMath::SmoothStep(0.,.18,Seconds);
		const double Tip = FMath::SmoothStep(.18,.7,Seconds);
		const double Pitch = -8. * Nose * (1. - Tip);
		Board->SetRelativeLocationAndRotation(ReleaseBoard.GetLocation() + FVector(0.,0.,-233. * FMath::Sin(FMath::DegreesToRadians(Pitch)) + 32. * Tip),
			ReleaseBoard.GetRotation() * FRotator(Pitch,9. * Tip,76. * Tip).Quaternion());
		Ribbon->SetRelativeRotation(FRotator(12. * Drop,29. * Drop,0.));
	}
	Head->SetRelativeRotation(FRotator(-27. * Drop,0.,0.));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.98,1.43,Seconds)));
}
