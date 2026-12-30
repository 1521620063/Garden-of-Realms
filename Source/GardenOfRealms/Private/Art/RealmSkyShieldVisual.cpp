#include "Art/RealmSkyShieldVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmSkyShieldVisual::URealmSkyShieldVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSkyShieldVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmSkyShieldVisual>() || Assemble(Site, Color));
}

URealmSkyShieldVisual* URealmSkyShieldVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Key : {TEXT("Base"), TEXT("Mount"), TEXT("Radar"), TEXT("RackL"), TEXT("RackR"), TEXT("Bolt")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Federation/SkyShield/FED_B09_%s.FED_B09_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Key, Mesh);
	}
	auto* Rig = NewObject<URealmSkyShieldVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name, USceneComponent* Parent, FVector Offset)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation(Offset);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("SkyShield")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), Rig, FVector::ZeroVector);
	Rig->Mount = Piece(TEXT("Mount"), Rig, {0.,0.,64.});
	Rig->Radar = Piece(TEXT("Radar"), Rig->Mount, {0.,0.,120.});
	Rig->Racks.Add(Piece(TEXT("RackL"), Rig->Mount, {0.,-117.,101.}));
	Rig->Racks.Add(Piece(TEXT("RackR"), Rig->Mount, {0.,117.,101.}));
	Rig->Bolt = Piece(TEXT("Bolt"), Rig, FVector::ZeroVector);
	Rig->Bolt->SetVisibility(false);
	return Rig;
}

void URealmSkyShieldVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (bFalling)
	{
		Clock += Seconds;
		const double Drop = FMath::SmoothStep(0.,.92,Clock);
		Mount->SetRelativeLocation({0.,0.,64. - 57. * Drop});
		for (int32 I = 0; I < 2; ++I)
		{
			Racks[I]->SetRelativeLocationAndRotation({0.,I ? 117. : -117.,101. - 41. * Drop},
				FRotator(FMath::Lerp(Pitch,-35.,Drop),0.,(I ? -1. : 1.) * (Tilt + 18. * Drop)));
		}
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.05,1.54,Clock)));
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const uint32 Id = Site->GetEntityId();
	int32 Health = Site->GetHealth();
	uint32 ShotTarget = 0;
	TOptional<FVector> Point;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const uint8 Seat = Player->GetSeatId();
		const auto* Shot = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Event)
		{
			return Event.Source == Id && Fog->CanObserve(Seat, Event.Target);
		}) : nullptr;
		ShotTarget = Shot ? Shot->Target : 0;
		const uint32 Follow = ShotTarget ? ShotTarget : LastTarget;
		if (Follow && Fog->CanObserve(Seat, Follow))
		{
			if (const auto* Target = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Follow))
			{
				Point = Target->GetActorLocation();
			}
		}
	}
	else
	{
		const auto& Rows = Player->BattleView().Entities;
		const auto* Row = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			Bolt->SetVisibility(false);
			LastTarget = 0;
			bFiring = false;
			AfterShot = 2.;
			return;
		}
		Health = Row->Health;
		ShotTarget = Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0];
		const uint32 Follow = ShotTarget ? ShotTarget : LastTarget;
		if (Follow)
		{
			if (const auto* Target = Rows.FindByPredicate([Follow](const auto& Item)
				{ return Item.Id == Follow && !Item.bRemembered; }))
			{
				Point = Target->Location;
			}
		}
	}

	Clock += Seconds;
	const bool bShot = ShotTarget && Point.IsSet();
	// A newly observed enemy is already deployed. A shot also ends the local lift.
	if (Site->GetOwnerSeat() != Player->GetSeatId() || bShot)
	{
		Clock = FMath::Max(Clock, .85);
	}
	const bool bNewShot = bShot && (!bFiring || LastTarget != ShotTarget);
	AfterShot = bNewShot ? 0. : AfterShot + Seconds;
	bFiring = bShot;
	if (bShot)
	{
		LastTarget = ShotTarget;
	}
	// Track only the last visible shot. The combat system owns range and research bonuses.
	if (!Point.IsSet() || AfterShot > 1.05)
	{
		LastTarget = 0;
	}
	const double Rise = FMath::SmoothStep(0.,.85,Clock);
	const FVector Axis = Site->GetActorLocation() + FVector(0.,0.,165.);
	const FRotator Aim = LastTarget ? (Point.GetValue() - Axis).Rotation() : FRotator::ZeroRotator;
	const double Yaw = bNewShot ? Aim.Yaw : FMath::FixedTurn(Mount->GetRelativeRotation().Yaw, Aim.Yaw, 195. * Seconds);
	Mount->SetRelativeLocationAndRotation({0.,0.,7. + 57. * Rise}, FRotator(0.,Yaw,0.));
	Radar->SetRelativeRotation(LastTarget ? FRotator(Aim.Pitch,0.,0.)
		: FRotator(26. + 16. * FMath::Sin(Clock * 2.),60. * FMath::Sin(Clock * 1.35),0.));
	// The exported rails have a 3:4 slope at rest.
	const double Elevation = LastTarget ? FMath::Clamp(Aim.Pitch - 36.87,-24.,38.) : 0.;
	Pitch = bNewShot ? Elevation : FMath::FInterpConstantTo(Pitch,Elevation,Seconds,105.);
	Tilt = FMath::FInterpConstantTo(Tilt,Health < 750 ? 14. : 0.,Seconds,85.);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Racks[I]->SetRelativeLocationAndRotation({0.,Side * 117.,62. + 39. * Rise},
			FRotator(Pitch - 35. * (1. - Rise),0.,-Side * Tilt));
	}
	if (bNewShot)
	{
		Start = Racks[NextRack]->GetSocketLocation(NextRack ? TEXT("Rail_R") : TEXT("Rail_L"));
		End = Point.GetValue();
		NextRack = 1 - NextRack;
	}
	const bool bInFlight = LastTarget && AfterShot < .42;
	Bolt->SetVisibility(bInFlight);
	if (bInFlight)
	{
		const double T = AfterShot / .42;
		const FVector Offset = End - Start;
		const FVector Up(0.,0.,240.);
		Bolt->SetWorldLocationAndRotation(Start + Offset * T + Up * T * (1. - T),
			(Offset + Up * (1. - 2. * T)).Rotation());
	}
}

void URealmSkyShieldVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Site || Site->IsHidden() || !Player || !Site->IsVisibleTo(Player->GetSeatId()))
	{
		return;
	}
	auto* Shell = GetWorld()->SpawnActor<AActor>();
	if (!Shell)
	{
		return;
	}
	auto* Root = NewObject<USceneComponent>(Shell);
	Shell->SetRootComponent(Root);
	Root->RegisterComponent();
	Shell->SetActorLocation(Site->GetActorLocation());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->bFalling = true;
	Rig->Pitch = Pitch;
	Rig->Tilt = Tilt;
	Rig->Radar->SetRelativeRotation(Radar->GetRelativeRotation());
	Rig->Mount->SetRelativeRotation(FRotator(0.,Mount->GetRelativeRotation().Yaw,0.));
	Shell->Tags.Add(TEXT("SkyShieldRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
