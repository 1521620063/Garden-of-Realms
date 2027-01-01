#include "Art/RealmSoulSpireVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmSoulSpireVisual::URealmSoulSpireVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSoulSpireVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmSoulSpireVisual>() || Assemble(Site, Color));
}

URealmSoulSpireVisual* URealmSoulSpireVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Tower"), TEXT("Crown"), TEXT("FinL"), TEXT("FinR"),
		TEXT("Prism"), TEXT("Tip"), TEXT("Flare"), TEXT("Ray")
	};
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/SoulSpire/NGT_B09_%s.NGT_B09_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (!Meshes.IsEmpty() && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name)))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmSoulSpireVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Mount = [&](const TCHAR* Name, UStaticMeshComponent* Parent = nullptr)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent ? static_cast<USceneComponent*>(Parent) : Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		if (Rig->Base)
		{
			const FVector Pivot = Rig->Base->GetSocketTransform(Name, RTS_Component).GetLocation();
			Part->SetRelativeLocation(Parent ? Parent->GetComponentTransform().InverseTransformPosition(
				Rig->Base->GetSocketLocation(Name)) : Pivot);
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("SoulSpire")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Mount(TEXT("Base"));
	Rig->Base->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Tower = Mount(TEXT("Tower"));
	Rig->Crown = Mount(TEXT("Crown"));
	Rig->FinL = Mount(TEXT("FinL"), Rig->Crown);
	Rig->FinR = Mount(TEXT("FinR"), Rig->Crown);
	Rig->Prism = Mount(TEXT("Prism"), Rig->Crown);
	Rig->Tip = Mount(TEXT("Tip"), Rig->Prism);
	Rig->Flare = Mount(TEXT("Flare"), Rig->Prism);
	Rig->Ray = Mount(TEXT("Ray"), Rig->Prism);
	Rig->Dock();
	return Rig;
}

void URealmSoulSpireVisual::Dock()
{
	Follow = 0;
	PreviousShot = 0;
	SinceShot = 2.;
	Flare->SetVisibility(false);
	Ray->SetVisibility(false);
	FinL->SetRelativeRotation(FRotator::ZeroRotator);
	FinR->SetRelativeRotation(FRotator::ZeroRotator);
	Crown->SetRelativeRotation(FRotator::ZeroRotator);
	Prism->SetRelativeRotation(FRotator::ZeroRotator);
}

void URealmSoulSpireVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
	bool bCanopy = false;
	TOptional<FVector> Point;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const uint8 Seat = Player->GetSeatId();
		bCanopy = Site->GetOwnerSeat() == Seat && Site->GetCanopySteps() > 0;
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
		bCanopy = Row->CanopySteps > 0;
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

	// Ignore stale shot history when the target disappears or crosses the edge of the air defense footprint.
	const FVector Origin = Site->GetActorLocation();
	if (!Point || Point.GetValue().Z <= Origin.Z || FVector::DistSquared2D(Origin, Point.GetValue()) > FMath::Square(2300.))
	{
		ShotTarget = 0;
		Follow = 0;
		SinceShot = 2.;
	}
	if (ShotTarget && ShotTarget != PreviousShot)
	{
		Follow = ShotTarget;
		SinceShot = 0.;
	}
	else
	{
		// Only the owner receives the canopy timer. Combat owns the actual 20/15 step cadence.
		SinceShot += Seconds * (bCanopy ? 4. / 3. : 1.);
	}
	PreviousShot = ShotTarget;
	if (SinceShot >= .84)
	{
		Follow = 0;
	}

	Age = FMath::Max(Age + Seconds, Follow || Site->GetOwnerSeat() != Player->GetSeatId() ? 1.25 : 0.);
	const double Rise = .04 + .96 * FMath::SmoothStep(0., 1.25, Age);
	Shake = Health < LastHealth ? .50 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	Tower->SetRelativeScale3D({1., 1., Rise});
	Tower->SetRelativeRotation(FRotator(0., 0., 7. * Shake * FMath::Sin(36. * Shake)));
	Crown->SetRelativeLocation({0., 0., 21. + 502. * Rise});
	Crown->SetRelativeScale3D(FVector(.04 + .96 * FMath::SmoothStep(.32, 1.25, Age)));

	// The crystal's long axis is local +Z. Pitch the crystal independently of the crown's vertical fins.
	LastHeading = 52. * FMath::Sin(Age * 1.3);
	LastPitch = -12. + 4. * FMath::Sin(Age * 2.1);
	if (Follow)
	{
		const FVector Aim = Site->GetActorTransform().InverseTransformVector(Point.GetValue() - Prism->GetComponentLocation());
		const FRotator Bearing = Aim.Rotation();
		LastHeading = Bearing.Yaw;
		LastPitch = Bearing.Pitch - 90.;
	}
	Crown->SetRelativeRotation(FRotator(0., LastHeading, 0.));
	Prism->SetRelativeRotation(FRotator(LastPitch, 0., 0.));
	const double Spread = 14. * (FMath::SmoothStep(0., .08, SinceShot) - FMath::SmoothStep(.24, .72, SinceShot));
	FinL->SetRelativeRotation(FRotator(0., 0., -Spread));
	FinR->SetRelativeRotation(FRotator(0., 0., Spread));

	const bool bFiring = Follow && SinceShot < .22;
	Flare->SetVisibility(bFiring);
	Ray->SetVisibility(bFiring);
	if (bFiring)
	{
		const FVector End = Prism->GetComponentTransform().InverseTransformPosition(Point.GetValue());
		const double Length = End.Z - Prism->GetSocketTransform(TEXT("Muzzle"), RTS_Component).GetLocation().Z;
		Ray->SetRelativeScale3D({1., 1., FMath::Max(0., Length) / 100.});
		Flare->SetRelativeScale3D(FVector(1.45 - .85 * SinceShot / .22));
	}
}

void URealmSoulSpireVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Split = FMath::SmoothStep(0., .36, Fall);
	const double Fold = FMath::SmoothStep(.32, .98, Fall);
	const double Drop = FMath::SmoothStep(.42, 1.27, Fall);
	Crown->SetRelativeLocationAndRotation({0., 0., 523. - 476. * Drop}, FRotator(0., LastHeading, 0.));
	Tower->SetRelativeScale3D({1., 1., 1. - .95 * Drop});
	// Break the crystal clear of the hinge before the two pointed fins close in.
	Prism->SetRelativeRotation(FRotator(LastPitch - 37. * Split, 0., 0.));
	Prism->SetVisibility(Fall < .31);
	Tip->SetRelativeLocationAndRotation({127. * Split, 0., 144. + 65. * Split}, FRotator(-86. * Split, 0., 0.));
	Tip->SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.22, .57, Fall)));
	FinL->SetRelativeRotation(FRotator(0., 0., 65. * Fold));
	FinR->SetRelativeRotation(FRotator(0., 0., -65. * Fold));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.28, 1.76, Fall)));
}

void URealmSoulSpireVisual::Wreck()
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
	Rig->LastPitch = LastPitch;
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("SoulSpireRemnant"));
	Shell->SetLifeSpan(1.85f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
