#include "Art/RealmResearchLabVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmResearchLabVisual::URealmResearchLabVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmResearchLabVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmResearchLabVisual>() || Assemble(Site, Color));
}

URealmResearchLabVisual* URealmResearchLabVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Key : {TEXT("Base"), TEXT("Hall"), TEXT("Glass"), TEXT("Scanner"), TEXT("Gauge"), TEXT("Cracks")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Federation/ResearchLab/FED_B06_%s.FED_B06_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Key, Mesh);
	}
	auto* Rig = NewObject<URealmResearchLabVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name, double Z)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation({0.,0.,Z});
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("ResearchLab")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), 0.);
	Rig->Hall = Piece(TEXT("Hall"), 54.);
	Rig->Glass = Piece(TEXT("Glass"), 54.);
	Rig->Scanner = Piece(TEXT("Scanner"), 383.);
	Rig->Gauge = Piece(TEXT("Gauge"), 106.);
	Rig->Gauge->SetRelativeLocation({338.,276.,106.});
	Rig->Gauge->SetRelativeScale3D({1.,1.,.25});
	Rig->Cracks = Piece(TEXT("Cracks"), 54.);
	Rig->Cracks->SetVisibility(false);
	return Rig;
}

void URealmResearchLabVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (bFalling)
	{
		Clock += Seconds;
		const double Drop = FMath::SmoothStep(0.,.65,Clock);
		Gauge->SetRelativeScale3D({1.,1.,InitialHeight * (1. - Drop)});
		Gauge->SetVisibility(Drop < 1.);
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95,1.55,Clock)));
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	const uint32 Id = Site->GetEntityId();
	const FRealmProductionJob* Job = nullptr;
	int32 Health = Site->GetHealth();
	int32 MaxHealth = Site->GetMaxHealth();
	int32 Age = 0;
	bool bLearned = false;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		if (Lines)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
			Age = Lines->Age(Seat);
			bLearned = ActiveJob && Lines->HasTechnology(Seat, Study);
		}
	}
	else
	{
		const auto& View = Player->BattleView();
		const auto* Row = View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			return;
		}
		Health = Row->Health;
		MaxHealth = Row->MaxHealth;
		if (bOwner)
		{
			Job = Row->Jobs.IsEmpty() ? nullptr : &Row->Jobs[0];
			Age = View.Age;
			bLearned = ActiveJob && View.Technologies.Contains(Study);
		}
	}
	// A cancelled job leaves the queue too. Confirm the result on the seat before raising the gauge.
	Signal = FMath::Max(0., Signal - Seconds);
	if (ActiveJob && (!Job || ActiveJob != Job->Id))
	{
		const bool bUpgrade = Study == TEXT("Age2") || Study == TEXT("Age3");
		if (bOwner && (bUpgrade ? Age > PreviousAge : bLearned))
		{
			Signal = 2.5;
		}
	}
	ActiveJob = Job ? Job->Id : 0;
	Study = Job ? Job->Definition : NAME_None;
	PreviousAge = Age;
	Clock = bOwner ? Clock + Seconds : 1.5;
	const double Lift = FMath::SmoothStep(0.,1.25,Clock);
	Hall->SetRelativeScale3D({1.,1.,.08 + .92 * Lift});
	Glass->SetRelativeScale3D({1.,1.,FMath::SmoothStep(.35,1.25,Clock)});
	Cracks->SetVisibility(Health < MaxHealth && Lift >= 1.);
	Scanner->SetVisibility(Lift > .65);
	if (Job && Job->Duration > 0)
	{
		ScanAngle = 16. * UE_DOUBLE_PI * Job->Steps / Job->Duration;
	}
	else
	{
		ScanAngle += Seconds * .65;
	}
	Scanner->SetRelativeLocation({220. * FMath::Sin(ScanAngle),0.,54. + 329. * Lift});
	const double Extension = FMath::SmoothStep(0.,.5,Signal) * FMath::SmoothStep(0.,.5,2.5 - Signal);
	Gauge->SetRelativeScale3D({1.,1.,.25 + .75 * Extension});
}

void URealmResearchLabVisual::Wreck()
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
	Rig->Cracks->SetVisibility(true);
	Rig->InitialHeight = Gauge->GetRelativeScale3D().Z;
	Rig->Gauge->SetRelativeScale3D(Gauge->GetRelativeScale3D());
	Rig->Scanner->SetRelativeLocation(Scanner->GetRelativeLocation());
	Shell->Tags.Add(TEXT("ResearchLabRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
