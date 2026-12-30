#include "Art/RealmSentryVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmSentryVisual::URealmSentryVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSentryVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmSentryVisual>() || Assemble(Site, Color));
}

URealmSentryVisual* URealmSentryVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Key : {TEXT("Base"), TEXT("Mount"), TEXT("Head"), TEXT("Barrel")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Sentry/FED_B05_%s.FED_B05_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Key, Mesh);
	}
	auto* Rig = NewObject<URealmSentryVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("Sentry")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), Rig, FVector::ZeroVector);
	Rig->Mount = Piece(TEXT("Mount"), Rig, {0.,0.,64.});
	Rig->Head = Piece(TEXT("Head"), Rig->Mount, {0.,0.,105.});
	Rig->Barrel = Piece(TEXT("Barrel"), Rig->Head, {52.,0.,0.});
	return Rig;
}

void URealmSentryVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (bFalling)
	{
		Clock += Seconds;
		const double Drop = FMath::SmoothStep(0.,.92,Clock);
		Head->SetRelativeRotation(FRotator(-37. * Drop,0.,0.));
		Mount->SetRelativeLocation({0.,0.,64. - 28. * Drop});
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
	if (!Point.IsSet() || AfterShot > 1.1 || FVector::DistSquared2D(Point.GetValue(), Site->GetActorLocation()) > FMath::Square(1700.))
	{
		LastTarget = 0;
	}
	const double Scan = 58. * FMath::Sin(Clock * 1.35);
	const double Aim = LastTarget ? (Point.GetValue() - Site->GetActorLocation()).Rotation().Yaw : Scan;
	const double Yaw = bNewShot ? Aim : FMath::FixedTurn(Mount->GetRelativeRotation().Yaw, Aim, 225. * Seconds);
	const double Rise = FMath::SmoothStep(0.,.85,Clock);
	Shake = Health < LastHealth ? .46 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	const double Roll = 8. * Shake * FMath::Sin(Shake * 40.);
	Mount->SetRelativeLocationAndRotation({0.,0.,64. - 59. * (1. - Rise)}, FRotator(0.,Yaw,Roll));
	Head->SetRelativeLocation({0.,0.,45. + 60. * Rise});
	Barrel->SetRelativeLocation({52. - 23. * (1. - FMath::SmoothStep(.045,.29,AfterShot)),0.,0.});
}

void URealmSentryVisual::Wreck()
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
	Rig->Mount->SetRelativeRotation(FRotator(0.,Mount->GetRelativeRotation().Yaw,0.));
	Shell->Tags.Add(TEXT("SentryRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
