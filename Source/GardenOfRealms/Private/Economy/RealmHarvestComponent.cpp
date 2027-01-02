#include "Economy/RealmHarvestComponent.h"
#include "Core/RealmLayout.h"
#include "Art/RealmHaulerVisual.h"
#include "Art/RealmCollectorVisual.h"
#include "Art/RealmPuppetVisual.h"
#include "Art/RealmPackTrainVisual.h"
#include "Art/RealmSoulCartVisual.h"
#include "Commands/RealmPlayerController.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Economy/RealmEconomyComponent.h"
#include "Engine/World.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

namespace
{
int32 LoadingSide(const FRealmRoadGraph& Field, const FVector& Site)
{
	const auto Starts = Field.PublicStarts();
	const auto Expansions = Field.PublicExpansions();
	for (int32 I = 0; I < Expansions.Num(); ++I)
	{
		if (Starts.IsValidIndex(I) && Expansions[I].Equals(Site, 1.))
		{
			// Face this expansion's loading lane toward its local base.
			return Expansions[I].Y < Starts[I].Y ? -1 : 1;
		}
	}
	for (const auto& Rich : Field.PublicRichMines())
	{
		if (Rich.Equals(Site, 1.))
		{
			return Rich.Y < 0. || (Rich.Y == 0. && Rich.X < 0.) ? -1 : 1;
		}
	}
	return Field.MineSide(Site);
}

FName Definition(FName Civilization, const TCHAR* Suffix)
{
	return FName(*(Civilization.ToString() + Suffix));
}
}

uint32 ARealmDeposit::Open(int32 Amount)
{
	if (Amount <= 0 || !RegisterEntity(MAX_uint8, TEXT("CrystalDeposit")))
	{
		return 0;
	}
	Remaining = Amount;
	PickHeight = 365.;
	PickRadius = 340.;
	return GetEntityId();
}

void URealmHarvestComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority())
	{
		GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->AfterMovement.AddUObject(this, &URealmHarvestComponent::AdvanceOneStep);
	}
}

bool URealmHarvestComponent::CanHarvest(FName Id)
{
	static const TSet<FName> Collectors{TEXT("FED_U01"), TEXT("ARC_U01"), TEXT("TAI_U01"), TEXT("EMR_U01"), TEXT("NGT_U01")};
	return Collectors.Contains(Id);
}

bool URealmHarvestComponent::OpenSeat(const FRealmSeat& Seat, FVector Origin)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Seat.SeatId >= MaxRealmSeats || Fleets.Contains(Seat.SeatId)
		|| !IsRealmCivilization(Seat.CivilizationId) || Seat.ControllerKind == ERealmControllerKind::Empty || Origin.ContainsNaN())
	{
		return false;
	}
	const auto* Bay = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	const int32 Side = Bay ? Bay->MineSide(Origin) : 1;
	const double Across = Bay && Bay->IsOpenField() ? Side : 1.;
	// Use the exit facing this spawn's expansion. The refinery can be on either side of the core.
	double ScoutExit = Across;
	if (Bay && Bay->IsOpenField() && Bay->PublicExpansions().IsValidIndex(Seat.SpawnIndex))
	{
		const double DeltaX = Bay->PublicExpansions()[Seat.SpawnIndex].X - Origin.X;
		if (!FMath::IsNearlyZero(DeltaX))
		{
			ScoutExit = FMath::Sign(DeltaX);
		}
	}
	TArray<ARealmEntity*> Roster;
	auto Spawn = [&](UClass* Class, const TCHAR* Suffix, FVector Offset)
	{
		auto* Entity = GetWorld()->SpawnActor<ARealmEntity>(Class, Origin + Offset, FRotator::ZeroRotator);
		if (!Entity)
		{
			return false;
		}
		Roster.Add(Entity);
		return Entity->Initialize(Seat.SeatId, Definition(Seat.CivilizationId, Suffix)) != 0;
	};
	if (!Spawn(ARealmBuilding::StaticClass(), TEXT("_B01"), {0,0,0})
		|| !Spawn(ARealmBuilding::StaticClass(), TEXT("_B02"), {0,Side * FRealmLayoutData::RefineryOffset,0})
		// Both starting workers can see their local deposit from the opening positions.
		|| !Spawn(ARealmUnit::StaticClass(), TEXT("_U01"), {-300. * Across,Side * 2850.,0})
		|| !Spawn(ARealmUnit::StaticClass(), TEXT("_U01"), {300. * Across,Side * 2850.,0})
		|| !Spawn(ARealmUnit::StaticClass(), TEXT("_U02"), {1050. * ScoutExit,0,0}))
	{
		for (auto* Entity : Roster)
		{
			Entity->Destroy();
		}
		return false;
	}
	FRealmConvoy& Fleet = Fleets.Add(Seat.SeatId);
	Fleet.Civilization = Seat.CivilizationId;
	Fleet.Core = Roster[0]->GetEntityId();
	Fleet.Stations.Add(Roster[1]->GetEntityId());
	Fleet.Workers = {Roster[2]->GetEntityId(), Roster[3]->GetEntityId()};
	Wallets.Add(Seat.SeatId, NewObject<URealmEconomyComponent>(GetOwner()));
	return true;
}

URealmEconomyComponent* URealmHarvestComponent::GetEconomy(uint8 Seat) const
{
	return Wallets.FindRef(Seat);
}

uint32 URealmHarvestComponent::GetCore(uint8 Seat) const
{
	const auto* Fleet = Fleets.Find(Seat);
	return Fleet ? Fleet->Core : 0;
}

uint32 URealmHarvestComponent::GetStation(uint8 Seat) const
{
	if (const auto* Fleet = Fleets.Find(Seat))
	{
		for (uint32 Id : Fleet->Stations)
		{
			if (GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id))
			{
				return Id;
			}
		}
	}
	return 0;
}

TArray<uint32> URealmHarvestComponent::GetWorkers(uint8 Seat) const
{
	const auto* Fleet = Fleets.Find(Seat);
	return Fleet ? Fleet->Workers : TArray<uint32>{};
}

uint32 URealmHarvestComponent::AddDeposit(FVector Position, int32 Amount, uint8 KnownTo)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Amount <= 0 || Position.ContainsNaN())
	{
		return 0;
	}
	auto* Deposit = GetWorld()->SpawnActor<ARealmDeposit>(Position, FRotator::ZeroRotator);
	if (!Deposit || !Deposit->Open(Amount))
	{
		if (Deposit)
		{
			Deposit->Destroy();
		}
		return 0;
	}
	Deposits.Add(Deposit->GetEntityId());
	Deposit->SetVisibleTo(KnownTo, true);
	return Deposit->GetEntityId();
}

void URealmHarvestComponent::RegisterWorker(uint32 Id)
{
	const auto* Worker = Cast<ARealmUnit>(GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id));
	auto* Fleet = Worker ? Fleets.Find(Worker->GetOwnerSeat()) : nullptr;
	if (Fleet && Worker->GetDefinitionId() == Definition(Fleet->Civilization, TEXT("_U01")))
	{
		Fleet->Workers.AddUnique(Id);
	}
}

void URealmHarvestComponent::RegisterStation(uint32 Id)
{
	const auto* Station = Cast<ARealmBuilding>(GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id));
	auto* Fleet = Station ? Fleets.Find(Station->GetOwnerSeat()) : nullptr;
	if (Fleet && Station->GetDefinitionId() == Definition(Fleet->Civilization, TEXT("_B02")))
	{
		Fleet->Stations.AddUnique(Id);
	}
}

int32 URealmHarvestComponent::Cargo(uint32 Worker) const
{
	const auto* Job = Jobs.Find(Worker);
	return Job ? Job->Amount : 0;
}

bool URealmHarvestComponent::FullLoad(uint32 Worker) const
{
	const auto* Job = Jobs.Find(Worker);
	return Job && Job->Amount > 0 && Job->bFullAtLoading;
}

int32 URealmHarvestComponent::Stock(uint32 Mine) const
{
	const auto* Deposit = Cast<ARealmDeposit>(GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Mine));
	return Deposit ? Deposit->Remaining : 0;
}

bool URealmHarvestComponent::NeedsStation(uint8 Seat) const
{
	return Fleets.Contains(Seat) && GetStation(Seat) == 0;
}

uint32 URealmHarvestComponent::Nearest(uint32 Worker, const TArray<uint32>& Choices, bool bMine) const
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Unit = Registry->Find(Worker);
	double Best = TNumericLimits<double>::Max();
	uint32 Result = 0;
	for (uint32 Id : Choices)
	{
		const auto* Target = Registry->Find(Id);
		if (!Target || !Target->IsVisibleTo(Unit->GetOwnerSeat()) || (bMine && Stock(Id) == 0))
		{
			continue;
		}
		const double Distance = FVector::DistSquared2D(Target->GetActorLocation(), Unit->GetActorLocation());
		if (Distance < Best)
		{
			Best = Distance;
			Result = Id;
		}
	}
	return Result;
}

void URealmHarvestComponent::Release(uint32 Worker, FRealmHaul& Job)
{
	if (auto* Line = Lines.Find(Job.Target))
	{
		Line->Remove(Worker);
		if (Line->IsEmpty())
		{
			Lines.Remove(Job.Target);
		}
	}
	Job.Target = 0;
	Job.Elapsed = 0;
	GetWorld()->GetSubsystem<URealmOrderRouter>()->ClearApproach(Worker);
}

void URealmHarvestComponent::AdvanceWorker(uint32 Worker, FRealmConvoy& Fleet)
{
	auto* Router = GetWorld()->GetSubsystem<URealmOrderRouter>();
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Unit = Registry->Find(Worker);
	auto& Job = Jobs.FindOrAdd(Worker);
	const auto& Queue = Router->GetQueue(Worker);
	if (!Unit || Queue.IsEmpty() || Queue[0].Kind != ERealmOrderKind::Interact)
	{
		if (Job.Target)
		{
			Release(Worker, Job);
		}
		if (!Unit)
		{
			Jobs.Remove(Worker);
		}
		return;
	}
	const auto& Order = Queue[0];
	const bool bLoading = Job.Amount == 0;
	const bool bGather = Deposits.Contains(Order.TargetEntityId);
	if (Job.Sequence != Order.Sequence)
	{
		Release(Worker, Job);
		Job.Sequence = Order.Sequence;
		Job.LastMine = bGather ? Order.TargetEntityId : 0;
		Job.LastMinePosition = Order.Destination;
		if (!bGather && (!Fleet.Stations.Contains(Order.TargetEntityId) || bLoading))
		{
			Router->Complete(Worker);
			return;
		}
	}
	const auto* Target = Registry->Find(Job.Target);
	if (!Target || !Target->IsVisibleTo(Unit->GetOwnerSeat()) || (bLoading && !Stock(Job.Target)))
	{
		Release(Worker, Job);
		const uint32 Preferred = bLoading ? Job.LastMine : Order.TargetEntityId;
		const auto* Requested = Registry->Find(Preferred);
		const bool bVisible = Requested && Requested->IsVisibleTo(Unit->GetOwnerSeat());
		// A convoy can lose sight of its own deposit while unloading. Revisit the observed
		// location before switching to a distant deposit revealed by another scout.
		if (bLoading && Preferred && !bVisible
			&& FVector::DistSquared2D(Unit->GetActorLocation(), Job.LastMinePosition) > FMath::Square(600.))
		{
			Router->SetApproach(Worker, Job.LastMinePosition);
			return;
		}
		const bool bUseRequested = bVisible && (bLoading ? Stock(Preferred) > 0 : Fleet.Stations.Contains(Preferred));
		Job.Target = bUseRequested ? Preferred : Nearest(Worker, bLoading ? Deposits : Fleet.Stations, bLoading);
		Target = Registry->Find(Job.Target);
		if (!Target)
		{
			if (bLoading)
			{
				Router->Complete(Worker);
			}
			return; // Keep a loaded trip intact until a station is rebuilt.
		}
		if (bLoading)
		{
			Job.LastMine = Job.Target;
			Job.LastMinePosition = Target->GetActorLocation();
		}
		Lines.FindOrAdd(Job.Target).Add(Worker);
	}

	const int32 Position = Lines.FindChecked(Job.Target).IndexOfByKey(Worker);
	const int32 Bays = bLoading ? 3 : 1;
	const auto* Bay = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	const bool bField = Bay && Bay->IsOpenField();
	// A deposit has one shared queue, so its dock must depend on the field, not the arriving player.
	const int32 Side = bField && bLoading ? LoadingSide(*Bay, Target->GetActorLocation())
		: Bay ? Bay->MineSide(Target->GetActorLocation()) : 1;
	const double X = bLoading ? (Position % Bays - 1) * 300. * (bField ? Side : 1) : 0.;
	const double Y = (bLoading ? -Side : Side) * (550. + 300. * (Position / Bays));
	const FVector Dock = Target->GetActorLocation() + FVector(X, Y, 0.);
	Router->SetApproach(Worker, Dock);
	if (Position >= Bays || !Unit->GetActorLocation().Equals(Dock, 1.))
	{
		return;
	}
	const uint8 Seat = Unit->GetOwnerSeat();
	const auto* LinesComponent = Router->Production.Get();
	const auto* Research = LinesComponent ? LinesComponent->ResearchFor(Seat) : nullptr;
	static const FRealmResearch Baseline;
	const auto& Rules = Research ? *Research : Baseline;
	const bool bBySpring = bLoading && Rules.HasCompleted(TEXT("EMR_T03")) && Router->Civilization.IsValid()
		&& Router->Civilization->Support.CoversDeposit(Seat, *Target);
	if (++Job.Elapsed < (bLoading ? Rules.LoadSteps(bBySpring) : Rules.UnloadSteps(Fleet.Civilization)))
	{
		return;
	}
	if (bLoading)
	{
		auto* Deposit = CastChecked<ARealmDeposit>(Registry->Find(Job.Target));
		const int32 Capacity = Rules.CargoLimit();
		Job.Amount = FMath::Min(Capacity, Deposit->Remaining);
		Job.bFullAtLoading = Job.Amount == Capacity;
		Deposit->Remaining -= Job.Amount;
		Job.Trip = Fleet.NextTrip++;
	}
	else
	{
		if (!GetEconomy(Seat)->DeliverCargo(Job.Trip, Job.Amount, Rules))
		{
			return;
		}
		Job.Trip = 0;
		Job.Amount = 0;
		Job.bFullAtLoading = false;
		if (!bGather || Queue.Num() > 1)
		{
			Router->Complete(Worker);
		}
	}
	Release(Worker, Job);
}

uint8 URealmHarvestComponent::HaulProgress(uint32 Worker) const
{
	const auto* Job = Jobs.Find(Worker);
	if (!Job || !Job->Elapsed)
	{
		return 0;
	}
	const auto* Production = GetWorld()->GetSubsystem<URealmOrderRouter>()->Production.Get();
	const auto* Truck = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Worker);
	const auto* Fleet = Truck ? Fleets.Find(Truck->GetOwnerSeat()) : nullptr;
	if (!Fleet)
	{
		return 0;
	}
	const auto* Research = Production ? Production->ResearchFor(Truck->GetOwnerSeat()) : nullptr;
	static const FRealmResearch Base;
	const auto& Rules = Research ? *Research : Base;
	const int32 Duration = Job->Amount ? Rules.UnloadSteps(Fleet->Civilization) : Rules.LoadSteps(false);
	return FMath::Clamp(Job->Elapsed * 100 / Duration, 1, 100);
}

void URealmHarvestComponent::AdvanceOneStep()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		auto* Fleet = Fleets.Find(Seat);
		if (!Fleet)
		{
			continue;
		}
		const bool bAlive = Registry->Find(Fleet->Core) != nullptr;
		const auto* Production = GetWorld()->GetSubsystem<URealmOrderRouter>()->Production.Get();
		GetEconomy(Seat)->AdvanceOneStep(bAlive, Production ? Production->ResearchFor(Seat) : nullptr);
		for (uint32 Worker : Fleet->Workers)
		{
			if (bAlive)
			{
				AdvanceWorker(Worker, *Fleet);
				auto* Actor = Cast<ARealmUnit>(Registry->Find(Worker));
				if (Actor)
				{
					const auto* Local = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
					const bool bOwn = Local ? Local->GetSeatId() == Seat : Seat == 0;
					const int32 Amount = bOwn ? Cargo(Worker) : 0;
					const int32 Progress = bOwn ? HaulProgress(Worker) : 0;
					if (auto* Visual = Actor->FindComponentByClass<URealmHaulerVisual>())
					{
						Visual->UpdateHaul(Amount, Amount && FullLoad(Worker), Amount ? 0 : Progress, Amount ? Progress : 0);
					}
					else if (auto* Train = Actor->FindComponentByClass<URealmPackTrainVisual>())
					{
						Train->Present(Actor->GetHealth(), Amount, Amount && FullLoad(Worker), Progress);
					}
					else if (auto* Cart = Actor->FindComponentByClass<URealmSoulCartVisual>())
					{
						Cart->Present(Actor->GetHealth(), Amount, Amount && FullLoad(Worker), Progress);
					}
					else if (auto* Puppet = Actor->FindComponentByClass<URealmPuppetVisual>())
					{
						Puppet->Present(Actor->GetHealth(), Amount, Amount && FullLoad(Worker), Progress);
					}
					else if (auto* Collector = Actor->FindComponentByClass<URealmCollectorVisual>())
					{
						Collector->Present(Actor->GetHealth(), Amount, Amount && FullLoad(Worker), Progress);
					}
				}
			}
			else if (auto* Job = Jobs.Find(Worker))
			{
				Release(Worker, *Job);
			}
		}
	}
}
