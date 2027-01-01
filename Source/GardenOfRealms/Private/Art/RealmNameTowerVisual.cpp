#include "Art/RealmNameTowerVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmNameTowerVisual::URealmNameTowerVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmNameTowerVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmNameTowerVisual>() || Assemble(Site, Color));
}

URealmNameTowerVisual* URealmNameTowerVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Tower"), TEXT("Spire"), TEXT("Lantern"), TEXT("Wick"), TEXT("Desk"), TEXT("Book"), TEXT("Cover"),
		TEXT("Page"), TEXT("Ink"), TEXT("ArmorL"), TEXT("ArmorR"), TEXT("Gate"), TEXT("AirGate")
	};
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/NameTower/NGT_B04_%s.NGT_B04_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (!Meshes.IsEmpty() && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name)))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmNameTowerVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Mount = [&](const TCHAR* Name)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		if (Rig->Base)
		{
			Part->SetRelativeLocation(Rig->Base->GetSocketTransform(Name, RTS_Component).GetLocation());
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("NameTower")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Mount(TEXT("Base"));
	Rig->Tower = Mount(TEXT("Tower"));
	Rig->Spire = Mount(TEXT("Spire"));
	Rig->Lantern = Mount(TEXT("Lantern"));
	Rig->Wick = Mount(TEXT("Wick"));
	Rig->Desk = Mount(TEXT("Desk"));
	Rig->Book = Mount(TEXT("Book"));
	Rig->Cover = Mount(TEXT("Cover"));
	Rig->Page = Mount(TEXT("Page"));
	Rig->Ink = Mount(TEXT("Ink"));
	Rig->ArmorL = Mount(TEXT("ArmorL"));
	Rig->ArmorR = Mount(TEXT("ArmorR"));
	Rig->Gate = Mount(TEXT("Gate"));
	Rig->AirGate = Mount(TEXT("AirGate"));
	Rig->SpireRest = Rig->Spire->GetRelativeLocation();
	Rig->SpineRest = Rig->Book->GetRelativeLocation();
	Rig->LanternRest = Rig->Lantern->GetRelativeLocation();
	Rig->Ink->SetVisibility(false);
	return Rig;
}

void URealmNameTowerVisual::Pose(double Seconds, int32 Health, const FRealmTowerCue& Cue, const FRealmProductionJob* Job)
{
	Clock += Seconds;
	Shake = Health < LastHealth ? .55 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	const double Impact = Shake * FMath::Cos(Clock * 36.);
	const double Rise = FMath::SmoothStep(0., .84, Clock);
	const double Stand = FMath::SmoothStep(.56, 1.22, Clock);
	const double Rack = FMath::SmoothStep(.78, 1.39, Clock);
	Tower->SetRelativeScale3D({1., 1., FMath::Max(.001, Rise)});
	FVector Peak = SpireRest;
	Peak.Z = FMath::Lerp(24., SpireRest.Z, Rise);
	Spire->SetRelativeLocationAndRotation(Peak, FRotator(13. * Impact, 0., -9. * Impact));
	Spire->SetRelativeScale3D(FVector(FMath::Max(.001, Rise)));
	Desk->SetRelativeScale3D({1., 1., FMath::Max(.001, Stand)});
	FVector Spine = SpineRest;
	Spine.Z = FMath::Lerp(24., SpineRest.Z, Stand);
	for (auto* Leaf : {Book.Get(), Cover.Get(), Page.Get(), Ink.Get()})
	{
		Leaf->SetRelativeLocation(Spine);
		Leaf->SetVisibility(Stand > .6);
	}

	// The public cues count down in simulation steps, even if several frames were skipped.
	const double Glow = FMath::SmoothStep(0., 13., double(Cue.Lantern));
	Lantern->SetVisibility(Rise >= 1.);
	Wick->SetVisibility(Rise >= 1.);
	const double Swing = 4. * FMath::Sin(Clock * 2.6) + Glow * 15. * FMath::Sin(Clock * 9.);
	Lantern->SetRelativeRotation(FRotator(Swing, 0., 0.));
	Wick->SetRelativeRotation(Lantern->GetRelativeRotation());
	Wick->SetRelativeScale3D(FVector(.78 + .07 * FMath::Sin(Clock * 3.) + .83 * Glow));

	// Only the owner's queue drives the quill. The page freezes when work is paused.
	const bool bWriting = Job && Job->DeathId;
	const double Turn = bWriting ? (Job->Steps % 22) / 22. : FMath::Fmod(Clock, 3.) / 3.;
	const double Flip = FMath::SmoothStep(.12, .67, Turn) * (1. - FMath::SmoothStep(.72, .97, Turn));
	Page->SetRelativeRotation(FRotator(165. * Flip, 0., 0.));
	Ink->SetVisibility(Stand >= 1. && bWriting);
	if (bWriting)
	{
		const double Progress = double(Job->Steps) / FMath::Max(1, Job->Duration);
		Ink->SetRelativeScale3D({.35 + .65 * Progress, 1., 1.});
	}

	const double Close = FMath::SmoothStep(0., 4., 20. - Cue.Release) * FMath::SmoothStep(0., 9., double(Cue.Release));
	const double Lift = Cue.bAir ? Close : 0.;
	const double Open = Cue.bAir ? 0. : Close;
	ArmorL->SetRelativeLocation({-125. + 82. * Close, 171., 24.});
	ArmorR->SetRelativeLocation({125. - 82. * Close, 171., 24.});
	ArmorL->SetRelativeScale3D({1., 1., FMath::Max(.001, Rack)});
	ArmorR->SetRelativeScale3D(ArmorL->GetRelativeScale3D());
	Gate->SetRelativeScale3D({1., 1., FMath::Max(.001, Rack * (1. - .96 * Open))});
	AirGate->SetRelativeLocationAndRotation({0., 172., 24. + 234. * Rack + 158. * Lift}, FRotator(0., 120. * Lift, 0.));
	AirGate->SetRelativeScale3D(FVector(FMath::Max(.001, Rack + .23 * Lift)));
}

void URealmNameTowerVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Player || !Site || Site->IsHidden() || bReleased)
	{
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const uint32 Id = Site->GetEntityId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	if (!bOwner)
	{
		// Discovering an existing enemy tower must not replay its construction.
		Clock = FMath::Max(Clock, 1.5);
	}
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		const auto* Job = Lines && !Lines->GetJobs(Id).IsEmpty() ? &Lines->GetJobs(Id)[0] : nullptr;
		Pose(Seconds, Site->GetHealth(), Civ ? Civ->Souls.TowerCue(Id, Seat) : FRealmTowerCue{}, Job);
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item)
	{
		return Item.Id == Id && !Item.bRemembered;
	});
	if (Row)
	{
		Pose(Seconds, Row->Health, Row->TowerCue, bOwner && !Row->Jobs.IsEmpty() ? &Row->Jobs[0] : nullptr);
	}
}

void URealmNameTowerVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Site || !Player || bReleased || Site->IsHidden() || !Site->IsVisibleTo(Player->GetSeatId()))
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
	Rig->Fall = 0.;
	Rig->Wick->SetVisibility(false);
	Rig->AirGate->SetVisibility(false);
	Shell->Tags.Add(TEXT("NameTowerRemnant"));
	Shell->SetLifeSpan(1.85f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmNameTowerVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Fold = FMath::SmoothStep(0., .64, Fall);
	const double Sink = FMath::SmoothStep(.12, 1.14, Fall);
	Book->SetRelativeRotation(FRotator(-88. * Fold, 0., 0.));
	Cover->SetRelativeRotation(FRotator(88. * Fold, 0., 0.));
	Page->SetRelativeRotation(Cover->GetRelativeRotation());
	Tower->SetRelativeScale3D({1., 1., 1. - .87 * Sink});
	Lantern->SetRelativeLocationAndRotation(LanternRest - FVector::UpVector * (303. * Sink), FRotator(0., 0., 73. * Sink));
	const double Drop = FMath::Min(475., 490. * FMath::Square(FMath::Max(0., Fall - .13)));
	Spire->SetRelativeLocationAndRotation(SpireRest - FVector(75. * Sink, 51. * Sink, Drop),
		FRotator(-51. * Sink, 27. * Sink, 32. * Sink));
	Gate->SetRelativeRotation(FRotator(0., 0., 84. * Fold));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.22, 1.75, Fall)));
}
