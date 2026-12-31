#include "Art/RealmRefineryVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"

URealmRefineryVisual::URealmRefineryVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmRefineryVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmRefineryVisual>() || Assemble(Site, Color, Site->GetDefinitionId() == TEXT("TAI_B02")));
}

URealmRefineryVisual* URealmRefineryVisual::Assemble(AActor* Owner, UMaterialInterface* Color, bool bKiln)
{
	TMap<FName, UStaticMesh*> Meshes;
	const TArray<const TCHAR*> Parts = bKiln
		? TArray<const TCHAR*>{TEXT("Base"), TEXT("Frame"), TEXT("Roof"), TEXT("Furnace"), TEXT("Bricks"),
			TEXT("Lid"), TEXT("Bucket"), TEXT("Cable"), TEXT("Crystals"), TEXT("Door")}
		: TArray<const TCHAR*>{TEXT("Base"), TEXT("Ramp"), TEXT("Hopper"), TEXT("Hook"), TEXT("Gate"), TEXT("Garage"), TEXT("Vent")};
	for (const TCHAR* Name : Parts)
	{
		const auto Path = bKiln
			? FString::Printf(TEXT("/Game/Civilizations/Taixu/CrystalKiln/TAI_B02_%s.TAI_B02_%s"), Name, Name)
			: FString::Printf(TEXT("/Game/Civilizations/Federation/Refinery/FED_B02_%s.FED_B02_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmRefineryVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name, FVector Pivot)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation(Pivot);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(bKiln ? TEXT("Kiln") : TEXT("Refinery")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), FVector::ZeroVector);
	if (bKiln)
	{
		Rig->Frame = Piece(TEXT("Frame"), {0.,0.,38.});
		Rig->Roof = Piece(TEXT("Roof"), {0.,-182.,410.});
		Rig->Furnace = Piece(TEXT("Furnace"), {-174.,173.,38.});
		Rig->Bricks = Piece(TEXT("Bricks"), {-174.,173.,38.});
		Rig->Lid = Piece(TEXT("Lid"), {-174.,63.,337.});
		Rig->Garage = Piece(TEXT("Door"), {134.,4.,165.});
		Rig->Cable = Piece(TEXT("Cable"), {0.,349.,509.});
		Rig->Bucket = Piece(TEXT("Bucket"), {0.,349.,175.});
		Rig->Crystals = Piece(TEXT("Crystals"), {0.,349.,153.});
		Rig->Crystals->SetVisibility(false);
		return Rig;
	}
	Rig->Hopper = Piece(TEXT("Hopper"), {-80.,-152.,318.});
	Rig->Ramp = Piece(TEXT("Ramp"), {0.,88.,271.});
	Rig->Hook = Piece(TEXT("Hook"), {0.,352.,402.});
	Rig->Gate = Piece(TEXT("Gate"), {0.,335.,254.});
	Rig->Garage = Piece(TEXT("Garage"), {0.,267.,121.});
	Rig->Vent = Piece(TEXT("Vent"), {248.,-175.,501.});
	return Rig;
}

void URealmRefineryVisual::PositionBucket(FVector Pivot, double Tip)
{
	Bucket->SetRelativeLocationAndRotation(Pivot, FRotator(-Tip,0.,0.));
	const FVector Span = Pivot - Cable->GetRelativeLocation();
	Cable->SetRelativeRotation(FQuat::FindBetweenNormals(FVector::DownVector, Span.GetSafeNormal()));
	Cable->SetRelativeScale3D({1.,1.,Span.Size() / 334.});
}

void URealmRefineryVisual::AnimateKiln(int32 Unload)
{
	const double Timber = FMath::SmoothStep(0.,.43,Clock);
	const double Stove = FMath::SmoothStep(.38,.87,Clock);
	const double Tile = FMath::SmoothStep(.85,1.31,Clock);
	Frame->SetRelativeScale3D({1.,1.,FMath::Max(.001, Timber)});
	Furnace->SetRelativeScale3D({1.,1.,FMath::Max(.001, Stove)});
	Bricks->SetRelativeScale3D(Furnace->GetRelativeScale3D());
	Roof->SetRelativeScale3D(FVector(FMath::Max(.001, Tile)));
	Garage->SetRelativeLocation({134.,4.,38. + Timber * (127. + 117. * Opening)});
	Garage->SetRelativeScale3D({1.,1.,FMath::Max(.001, Timber * (1. - .95 * Opening))});
	Bricks->SetRelativeRotation(FRotator(Shake * 8. * FMath::Sin(Clock * 39.),0.,0.));
	Lid->SetRelativeLocation({-174.,63.,38. + Stove * 299.});
	Lid->SetRelativeRotation(FRotator(0.,0.,-9. - 3. * FMath::Sin(Clock * 2.7)
		- 68. * FMath::SmoothStep(.12,.55,HoistPhase)));
	Cable->SetVisibility(Timber >= 1.);
	Bucket->SetVisibility(Timber >= 1.);
	Lid->SetVisibility(Stove > .95);

	// Receive at the basket, clear the rim vertically, then swing across and pour.
	const double T = HoistPhase;
	const double Reach = Unload ? FMath::SmoothStep(0.,.19,T) * (1. - FMath::SmoothStep(.38,.59,T)) : 0.;
	const double Lift = FMath::SmoothStep(.37,.64,T);
	const double Swing = FMath::SmoothStep(.61,.81,T);
	const double Pour = FMath::SmoothStep(.79,.96,T);
	const FVector Pivot(-102. * Swing,349. + 53. * Reach - 148. * Swing,175. + 24. * Reach + 283. * Lift);
	PositionBucket(Pivot, 110. * Pour);
	Crystals->SetVisibility(Unload && T > .22 && T < .96);
	Crystals->SetRelativeScale3D(FVector(FMath::Max(.001, FMath::SmoothStep(.22,.39,T) * (1. - Pour))));
	Crystals->SetRelativeLocation(FMath::Lerp(Pivot - FVector(0.,0.,22.), FVector(-174.,173.,324.), Pour));
}

void URealmRefineryVisual::Animate(double Seconds, int32 Health, int32 Unload, int32 StepsLeft)
{
	Clock += Seconds;
	Shake = Health < LastHealth ? .55 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	Opening = StepsLeft <= 36 ? FMath::SmoothStep(0.,24.,36. - StepsLeft) : FMath::Max(0., Opening - Seconds * 1.65);
	if (Furnace)
	{
		// The job disappears on delivery. Reverse the empty hoist independently of the economy.
		HoistPhase = Unload ? Unload / 100. : FMath::Max(0., HoistPhase - Seconds * 1.4);
		AnimateKiln(Unload);
		return;
	}
	const double Receive = FMath::Sin(UE_DOUBLE_PI * Unload / 100.);
	Exhaust = Unload > 65 ? .85 : FMath::Max(0., Exhaust - Seconds);
	const double Rise = FMath::SmoothStep(.35,1.24,Clock);
	Ramp->SetRelativeScale3D({1.,FMath::Max(.01, FMath::SmoothStep(0.,.48,Clock)),1.});
	Hopper->SetRelativeScale3D({1.,1.,FMath::Max(.01, Rise)});
	Hopper->SetRelativeRotation(FRotator(Shake * 9. * FMath::Sin(Clock * 37.),0.,Shake * 7. * FMath::Cos(Clock * 29.)));
	Hook->SetRelativeLocation({0.,352. + Receive * 49.,402. + 7. * FMath::Sin(Clock * 2.7) - Receive * 56.});
	Gate->SetRelativeLocation({0.,335.,254. - 69. * Receive});
	Vent->SetRelativeLocation({248.,-175.,501. + 46. * FMath::Sin(UE_DOUBLE_PI * Exhaust)});
	Garage->SetRelativeLocation({0.,267.,121. + 100. * Opening});
	Garage->SetRelativeScale3D({1.,1.,1. - .95 * Opening});
}

void URealmRefineryVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		const double T = FMath::SmoothStep(0.,1.3,Fall);
		if (Furnace)
		{
			Bricks->SetRelativeLocationAndRotation({-174.,173. + 68. * T,38.}, FRotator(9. * T,0.,-61. * T));
			Frame->SetRelativeScale3D({1.,1.,1. - .28 * T});
			Cable->SetRelativeLocation({0.,349.,509. - 131.88 * T});
			Roof->SetRelativeLocation({0.,-182.,410. - 104.16 * T});
			Lid->SetRelativeRotation(FRotator(0.,0.,-88. * T));
			PositionBucket({0.,349.,175. - 46. * T}, 56. * T);
		}
		else
		{
			Ramp->SetRelativeRotation(FRotator(0.,0.,-142. * T));
			Hopper->SetRelativeLocationAndRotation({-80.,-152.,318. - 247. * T}, FRotator(26. * T,0.,11. * T));
			Hook->SetRelativeLocation({0.,352.,402. - 274. * T});
		}
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95,1.55,Fall)));
		return;
	}
	auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const uint32 Id = Site->GetEntityId();
	const bool bOwner = Site->GetOwnerSeat() == Player->GetSeatId();
	const FVector Dock = Base->GetSocketLocation(TEXT("Dock"));
	int32 Health = Site->GetHealth();
	int32 Progress = 0;
	const FRealmProductionJob* Job = nullptr;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Harvest = Mode && bOwner ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
		const auto* Lines = Mode && bOwner ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
		if (Lines && !Lines->GetJobs(Id).IsEmpty())
		{
			Job = &Lines->GetJobs(Id)[0];
		}
		if (Harvest)
		{
			const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
			for (uint32 Worker : Harvest->GetWorkers(Site->GetOwnerSeat()))
			{
				const auto* Truck = Registry->Find(Worker);
				if (Truck && Truck->GetActorLocation().Equals(Dock, 1.) && Harvest->Cargo(Worker) > 0)
				{
					Progress = Harvest->HaulProgress(Worker);
					break;
				}
			}
		}
	}
	else
	{
		for (const auto& Row : Player->BattleView().Entities)
		{
			if (Row.bRemembered)
			{
				continue;
			}
			if (Row.Id == Id)
			{
				Health = Row.Health;
				Job = bOwner && !Row.Jobs.IsEmpty() ? &Row.Jobs[0] : nullptr;
			}
			if (bOwner && Row.Owner == Site->GetOwnerSeat() && Row.CarriedCrystals && Row.Location.Equals(Dock, 1.))
			{
				Progress = Row.HaulProgress;
			}
		}
	}
	const FName WorkerId = Furnace ? TEXT("TAI_U01") : TEXT("FED_U01");
	Animate(Seconds, Health, Progress, Job && Job->Definition == WorkerId ? Job->Duration - Job->Steps : 100);
}

void URealmRefineryVisual::Wreck()
{
	auto* Site = Cast<ARealmBuilding>(GetOwner());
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
	auto* Dark = Furnace ? Furnace->GetMaterial(Furnace->GetMaterialIndex(TEXT("graphite")))
		: Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite")));
	auto* Rig = Assemble(Shell, Dark, Furnace != nullptr);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Fall = 0.;
	Shell->Tags.Add(Furnace ? TEXT("KilnRemnant") : TEXT("RefineryRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
