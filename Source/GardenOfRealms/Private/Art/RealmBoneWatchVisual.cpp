#include "Art/RealmBoneWatchVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmBoneWatchVisual::URealmBoneWatchVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmBoneWatchVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmBoneWatchVisual>() || Assemble(Site, Color));
}

URealmBoneWatchVisual* URealmBoneWatchVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("RibL"), TEXT("RibR"), TEXT("Rack"),
		TEXT("JawL"), TEXT("JawR"), TEXT("Heart"), TEXT("Spike")
	};
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/BoneWatch/NGT_B05_%s.NGT_B05_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (!Meshes.IsEmpty() && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name)))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmBoneWatchVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Mount = [&](const TCHAR* Name, bool bRotating = false)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(bRotating ? static_cast<USceneComponent*>(Rig->Rack.Get()) : Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		if (Rig->Base)
		{
			const FVector Pivot = Rig->Base->GetSocketTransform(Name, RTS_Component).GetLocation();
			Part->SetRelativeLocation(bRotating ? Pivot - Rig->Rack->GetRelativeLocation() : Pivot);
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("BoneWatch")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Mount(TEXT("Base"));
	Rig->Base->SetMaterialByName(TEXT("lamp"), Color);
	Rig->RibL = Mount(TEXT("RibL"));
	Rig->RibR = Mount(TEXT("RibR"));
	Rig->Rack = Mount(TEXT("Rack"));
	Rig->JawL = Mount(TEXT("JawL"), true);
	Rig->JawR = Mount(TEXT("JawR"), true);
	Rig->Spike = Mount(TEXT("Spike"), true);
	Rig->Heart = Mount(TEXT("Heart"), true);
	return Rig;
}

void URealmBoneWatchVisual::Dock()
{
	Follow = 0;
	PreviousShot = 0;
	SinceShot = 2.;
	Spike->SetRelativeLocation({55., 0., 50.});
	Spike->SetVisibility(true);
	Rack->SetRelativeRotation(FRotator::ZeroRotator);
	JawL->SetRelativeLocation({0., -76., 50.});
	JawR->SetRelativeLocation({0., 76., 50.});
	Heart->SetRelativeScale3D(FVector::OneVector);
}

void URealmBoneWatchVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || !Site->IsVisibleTo(Player->GetSeatId()) || bReleased)
	{
		Dock();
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
		const uint32 VisibleId = ShotTarget ? ShotTarget : Follow;
		if (VisibleId && Fog->CanObserve(Seat, VisibleId))
		{
			if (const auto* Target = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(VisibleId))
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
			Dock();
			return;
		}
		Health = Row->Health;
		ShotTarget = Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0];
		const uint32 VisibleId = ShotTarget ? ShotTarget : Follow;
		if (VisibleId)
		{
			if (const auto* Target = Rows.FindByPredicate([VisibleId](const auto& Item)
				{ return Item.Id == VisibleId && !Item.bRemembered; }))
			{
				Point = Target->Location;
			}
		}
	}

	Age += Seconds;
	Shake = Health < LastHealth ? .53 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	const bool bObserved = ShotTarget && Point.IsSet();
	if (Site->GetOwnerSeat() != Player->GetSeatId() || bObserved)
	{
		Age = FMath::Max(1.2, Age);
	}
	SinceShot = bObserved && ShotTarget != PreviousShot ? 0. : SinceShot + Seconds;
	PreviousShot = bObserved ? ShotTarget : 0;
	if (bObserved)
	{
		Follow = ShotTarget;
	}
	if (!Point.IsSet() || SinceShot > 1.08 || FVector::DistSquared2D(Point.GetValue(), Site->GetActorLocation()) > FMath::Square(1700.))
	{
		Follow = 0;
		SinceShot = 2.;
	}

	const double Rise = FMath::SmoothStep(0., 1.10, Age);
	const double Kick = 12. * Shake * FMath::Sin(Shake * 34.);
	RibL->SetRelativeScale3D({1., 1., .05 + .95 * Rise});
	RibR->SetRelativeScale3D(RibL->GetRelativeScale3D());
	RibL->SetRelativeRotation(FRotator(0., 0., Kick));
	RibR->SetRelativeRotation(FRotator(0., 0., -Kick));

	// The bearing turns in the ground plane. A remembered contact never steers the rack.
	const FVector Aim = Follow ? Site->GetActorTransform().InverseTransformPosition(Point.GetValue()) : FVector::ZeroVector;
	LastHeading = Follow ? Aim.Rotation().Yaw : 25. * FMath::Sin(1.82 * Age);
	Rack->SetRelativeLocationAndRotation({0., 0., 18. + 106. * Rise}, FRotator(0., LastHeading, 0.));

	const double Clamp = FMath::SmoothStep(0., .06, SinceShot) - FMath::SmoothStep(.32, .65, SinceShot);
	const double Gap = 76. - 36. * Clamp;
	JawL->SetRelativeLocation({0., -Gap, 50.});
	JawR->SetRelativeLocation({0., Gap, 50.});
	Heart->SetRelativeScale3D(FVector(1. + .12 * Clamp));

	// The tip starts on Muzzle. Only the combat component resolves damage.
	const double Flight = FMath::Clamp((SinceShot - .10) / .22, 0., 1.);
	const double Travel = FMath::Max(0., Aim.Size2D() - 168.);
	Spike->SetRelativeLocation({55. + (SinceShot < .39 ? Flight * Travel : 0.), 0., 50.});
	Spike->SetVisibility(SinceShot < .39 || SinceShot >= .65);
}

void URealmBoneWatchVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Crack = FMath::SmoothStep(0., .36, Fall);
	const double Drop = FMath::SmoothStep(.13, .96, Fall);
	Spike->SetVisibility(false);
	Heart->SetVisibility(false);
	RibL->SetRelativeLocationAndRotation({0., -110. - 51. * Crack, 18.}, FRotator(0., -15. * Crack, 72. * Drop));
	RibR->SetRelativeLocationAndRotation({0., 110. + 51. * Crack, 18.}, FRotator(0., 15. * Crack, -72. * Drop));
	Rack->SetRelativeLocationAndRotation({-49. * Drop, 27. * Drop, 124. - 84. * Drop},
		FRotator(-19. * Drop, LastHeading + 32. * Drop, 18. * Drop));
	JawL->SetRelativeLocationAndRotation({0., -76. - 73. * Crack, 50. - 56. * Drop}, FRotator(0., -27. * Crack, -42. * Drop));
	JawR->SetRelativeLocationAndRotation({0., 76. + 73. * Crack, 50. - 56. * Drop}, FRotator(0., 27. * Crack, 42. * Drop));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.14, 1.73, Fall)));
}

void URealmBoneWatchVisual::Wreck()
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
	Shell->SetActorTransform(Site->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->LastHeading = LastHeading;
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("BoneWatchRemnant"));
	Shell->SetLifeSpan(1.85f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
