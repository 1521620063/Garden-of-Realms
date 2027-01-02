#include "Civilizations/RealmSoulLedger.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmTypes.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

namespace
{
constexpr int32 HarvestPeriod = 40;
constexpr int32 PalaceCharge = 180 * 20;
constexpr double DeliveryRadius = 500.;
}

bool FRealmSoulLedger::EligibleSoul(FName Type)
{
	static const TSet<FName> Types{
		TEXT("NGT_U03"), TEXT("NGT_U04"), TEXT("NGT_U05"), TEXT("NGT_U06"),
		TEXT("NGT_U07"), TEXT("NGT_U08"), TEXT("NGT_U09"), TEXT("NGT_U10"),
		TEXT("NGT_U11"), TEXT("NGT_U12"), TEXT("NGT_U13"), TEXT("NGT_U14")};
	return Types.Contains(Type);
}

namespace
{
// Search one-metre rings in XY. Keep looking until no point on the next ring
// can be closer. The bay's widest gap to shore is 28 m.
TOptional<FRealmRoadHit> Landing(const ARealmUnit& Unit, const FRealmPlacement& Rules, const URealmNavigationSubsystem& Nav)
{
	const uint32 Id = Unit.GetEntityId();
	const FVector Origin = Unit.GetActorLocation();
	const uint8 Layer = Nav.IsAir(Id) ? 0 : Nav.GetLayer(Id);
	// Equal-distance landing candidates must rotate with the battle on opposing halves of OPEN.
	const auto* Terrain = Nav.Bay();
	const bool bRotate = Terrain && Terrain->IsOpenField() && (Origin.Y > 0. || (Origin.Y == 0. && Origin.X < 0.));
	const double Pitch = bRotate ? -100. : 100.;
	double Best = TNumericLimits<double>::Max();
	TOptional<FRealmRoadHit> Result;
	for (int32 Ring = 0; Ring <= 48 && FMath::Square(Ring * 100.) < Best; ++Ring)
	{
		for (int32 X = -Ring; X <= Ring; ++X)
		{
			for (int32 Y = -Ring; Y <= Ring; Y += FMath::Abs(X) == Ring ? 1 : 2 * Ring)
			{
				const double Distance = (X * X + Y * Y) * 10000.;
				if (Distance >= Best)
				{
					continue;
				}
				const FVector Point(Origin.X + X * Pitch, Origin.Y + Y * Pitch, 0.);
				FRealmRoadHit Hit{true, ERealmBayRoute::Shore, Point, Layer};
				if (Terrain)
				{
					Hit = Terrain->TraceLayer(FRay(Point + FVector(0,0,5000), FVector::DownVector), Layer);
				}
				Hit.Layer = FRealmRoadGraph::LayerAt(Hit.Position, Hit.Layer);
				if (Hit.bHit && Rules.CanLand(Id, Hit.Position, Hit.Layer))
				{
					Best = Distance;
					Result = Hit;
				}
			}
		}
	}
	return Result;
}
}

ARealmSoulLamp::ARealmSoulLamp()
{
	PickHeight = 185.;
	PickRadius = 65.;
}

void FRealmSoulLedger::Configure(URealmProductionComponent* Lines)
{
	Production = Lines;
	Registry = Lines->GetWorld()->GetSubsystem<URealmEntityRegistry>();
}

void FRealmSoulLedger::RegisterSite(const ARealmBuilding* Site, bool bBuiltThisStep)
{
	if (!Site || ReadyAt.Contains(Site->GetEntityId()))
	{
		return;
	}
	const uint32 Id = Site->GetEntityId();
	// Construction broadcasts before this step's civilization update.
	const int64 CompletedAt = Clock + (bBuiltThisStep ? 1 : 0);
	if (Site->GetDefinitionId() == TEXT("NGT_B04"))
	{
		Towers.Add(Id);
		Towers.Sort();
		ReadyAt.Add(Id, CompletedAt + HarvestPeriod);
	}
	else if (Site->GetDefinitionId() == TEXT("NGT_B12"))
	{
		ReadyAt.Add(Id, CompletedAt + PalaceCharge);
	}
}

void FRealmSoulLedger::Drop(const ARealmUnit& Unit)
{
	const uint32 DeathId = Unit.GetEntityId();
	const FName Type = Unit.GetDefinitionId();
	if (!EligibleSoul(Type) || Unit.GetHealth() || Records.Contains(DeathId) || Registry->Find(DeathId) != &Unit)
	{
		return;
	}
	auto* World = Unit.GetWorld();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	const auto Hit = Landing(Unit, Rules, *Nav);
	if (!Hit)
	{
		return;
	}
	const uint8 Seat = Unit.GetOwnerSeat();
	auto* Lamp = World->SpawnActor<ARealmSoulLamp>(Hit->Position, FRotator::ZeroRotator);
	if (!Lamp || !Lamp->Initialize(Seat, TEXT("SoulLamp")))
	{
		if (Lamp)
		{
			Lamp->Destroy();
		}
		return;
	}
	Lamp->DeathId = DeathId;
	Lamp->Remaining = Production->HasTechnology(Seat, TEXT("NGT_T10")) ? 800 : 600;
	Lamp->SetActorHiddenInGame(true);
	if (Hit->Layer)
	{
		Nav->Layers.Add(Lamp->GetEntityId(), Hit->Layer);
	}
	Records.Add(DeathId, {Seat, Type, EPhase::Ground, Lamp->GetEntityId()});
	FRealmBlockout::Dress(Lamp, Rules.GetData());
}

void FRealmSoulLedger::Remove(const ARealmEntity& Entity)
{
	const uint32 Id = Entity.GetEntityId();
	Towers.Remove(Id);
	Actions.Remove(Id);
	ReadyAt.Remove(Id);
	if (const auto* Lamp = Cast<ARealmSoulLamp>(&Entity))
	{
		const auto* Record = Records.Find(Lamp->DeathId);
		if (Record && Record->Phase == EPhase::Ground && Record->Holder == Id)
		{
			Records.Remove(Lamp->DeathId);
		}
	}
	if (Entity.GetDefinitionId() == TEXT("NGT_U09"))
	{
		// Interception destroys the cargo. The priest's own death is a separate event.
		for (auto It = Records.CreateIterator(); It; ++It)
		{
			if (It.Value().Phase == EPhase::Carried && It.Value().Holder == Id)
			{
				It.RemoveCurrent();
			}
		}
	}
}

void FRealmSoulLedger::LoseSeat(uint8 Seat)
{
	for (auto It = Records.CreateIterator(); It; ++It)
	{
		if (It.Value().Seat == Seat)
		{
			It.RemoveCurrent();
		}
	}
}

FRealmSoulLedger::FWitnessedAction FRealmSoulLedger::Witnesses(uint32 SiteId, uint8 Duration) const
{
	FWitnessedAction Action;
	if (const auto* Site = Registry->Find(SiteId))
	{
		Action.Until = Clock + Duration;
		for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
		{
			if (Site->IsVisibleTo(Seat))
			{
				Action.Seats |= 1u << Seat;
			}
		}
	}
	return Action;
}

FRealmTowerCue FRealmSoulLedger::TowerCue(uint32 TowerId, uint8 Seat) const
{
	FRealmTowerCue Cue;
	const auto* Recent = Actions.Find(TowerId);
	if (!Recent || Seat >= MaxRealmSeats)
	{
		return Cue;
	}
	// A scout arriving after the event cannot reconstruct a hidden delivery.
	auto Remaining = [this, Seat](const FWitnessedAction& Action) -> uint8
	{
		return (Action.Seats & (1u << Seat)) && Action.Until > Clock ? uint8(Action.Until - Clock) : 0;
	};
	Cue.Lantern = Remaining(Recent->Lantern);
	Cue.Release = Remaining(Recent->Release);
	Cue.bAir = Cue.Release && Recent->bAir;
	Cue.PalaceSteps = Remaining(Recent->Palace);
	// Witnesses may see the book, but only its owner knows how many jobs were admitted.
	Cue.SealCount = Cue.PalaceSteps && Recent->Owner == Seat ? Recent->SealCount : 0;
	return Cue;
}

void FRealmSoulLedger::RecordRelease(uint32 TowerId, bool bAir)
{
	auto& Recent = Actions.FindOrAdd(TowerId);
	Recent.Release = Witnesses(TowerId);
	Recent.bAir = bAir;
}

void FRealmSoulLedger::Store(FRecord& Record, uint32 TowerId)
{
	Actions.FindOrAdd(TowerId).Lantern = Witnesses(TowerId);
	Record.Phase = EPhase::Stored;
	Record.Holder = 0;
	Record.Recovery = NextRecovery++;
}

TArray<FRealmSoulEntry> FRealmSoulLedger::Stored(uint8 Seat) const
{
	TArray<FRealmSoulEntry> Entries;
	for (const auto& Pair : Records)
	{
		if (Pair.Value.Seat == Seat && Pair.Value.Phase == EPhase::Stored)
		{
			Entries.Add({Pair.Key, Pair.Value.Definition});
		}
	}
	Entries.Sort([this](const auto& A, const auto& B)
	{
		return Records.FindChecked(A.DeathId).Recovery < Records.FindChecked(B.DeathId).Recovery;
	});
	return Entries;
}

bool FRealmSoulLedger::Carrying(uint32 Id) const
{
	for (const auto& Pair : Records)
	{
		if (Pair.Value.Phase == EPhase::Carried && Pair.Value.Holder == Id)
		{
			return true;
		}
	}
	return false;
}

int32 FRealmSoulLedger::Cooldown(uint32 Id) const
{
	return FMath::Max<int64>(0, ReadyAt.FindRef(Id) - Clock);
}

uint32 FRealmSoulLedger::NearestTower(const ARealmEntity& Unit) const
{
	double Best = TNumericLimits<double>::Max();
	uint32 Result = 0;
	for (uint32 Id : Towers)
	{
		const auto* Tower = Registry->Find(Id);
		if (Tower && Tower->GetOwnerSeat() == Unit.GetOwnerSeat())
		{
			const double D = FVector::DistSquared2D(Tower->GetActorLocation(), Unit.GetActorLocation());
			if (D < Best)
			{
				Best = D;
				Result = Id;
			}
		}
	}
	return Result;
}

bool FRealmSoulLedger::Collect(uint32 DeathId, uint32 CollectorId)
{
	auto* Record = Records.Find(DeathId);
	auto* Source = Registry->Find(CollectorId);
	auto* Lamp = Record && Record->Phase == EPhase::Ground ? Cast<ARealmSoulLamp>(Registry->Find(Record->Holder)) : nullptr;
	if (!Source || !Lamp || Lamp->Remaining <= 0 || Source->GetOwnerSeat() != Record->Seat || Cooldown(CollectorId))
	{
		return false;
	}
	const auto* Nav = Source->GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const bool bTower = Towers.Contains(CollectorId);
	if (!bTower && (Source->GetDefinitionId() != TEXT("NGT_U09") || Carrying(CollectorId) || !NearestTower(*Source)))
	{
		return false;
	}
	const double Reach = !bTower ? 600. : Production->HasTechnology(Record->Seat, TEXT("NGT_T11")) ? 1800. : 1500.;
	if (Nav->GetLayer(CollectorId) != Nav->GetLayer(Record->Holder)
		|| FVector::DistSquared2D(Source->GetActorLocation(), Lamp->GetActorLocation()) > FMath::Square(Reach))
	{
		return false;
	}
	if (bTower)
	{
		Store(*Record, CollectorId);
	}
	else
	{
		Record->Phase = EPhase::Carried;
		Record->Holder = CollectorId;
	}
	ReadyAt.Add(CollectorId, Clock + HarvestPeriod);
	Lamp->Destroy();
	return true;
}

void FRealmSoulLedger::AdvanceOneStep()
{
	++Clock;
	TArray<uint32> Ground;
	for (auto It = Records.CreateIterator(); It; ++It)
	{
		auto& Record = It.Value();
		if (Record.Phase == EPhase::Ground)
		{
			auto* Lamp = Cast<ARealmSoulLamp>(Registry->Find(Record.Holder));
			if (!Lamp || --Lamp->Remaining <= 0)
			{
				It.RemoveCurrent();
				if (Lamp)
				{
					Lamp->Destroy();
				}
				continue;
			}
			Ground.Add(It.Key());
		}
		else if (Record.Phase == EPhase::Carried)
		{
			const auto* Priest = Registry->Find(Record.Holder);
			const auto* Tower = Priest ? Registry->Find(NearestTower(*Priest)) : nullptr;
			if (!Priest)
			{
				It.RemoveCurrent();
			}
			else if (Tower && !Priest->GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(Record.Holder)
				&& FVector::DistSquared2D(Priest->GetActorLocation(), Tower->GetActorLocation()) <= FMath::Square(DeliveryRadius))
			{
				Store(Record, Tower->GetEntityId());
			}
		}
	}
	Ground.Sort();
	for (uint32 Tower : Towers)
	{
		if (!Cooldown(Tower))
		{
			for (uint32 Death : Ground)
			{
				if (Collect(Death, Tower))
				{
					break;
				}
			}
			ReadyAt.Add(Tower, Clock + HarvestPeriod);
		}
	}
}

bool FRealmSoulLedger::QueueReform(uint32 DeathId, uint32 TowerId)
{
	return Enqueue(DeathId, TowerId, false);
}

bool FRealmSoulLedger::Enqueue(uint32 DeathId, uint32 TowerId, bool bAccelerated)
{
	auto* Record = Records.Find(DeathId);
	if (!Record || Record->Phase != EPhase::Stored || !Towers.Contains(TowerId)
		|| !Production->QueueSoul(TowerId, DeathId, Record->Seat, Record->Definition, bAccelerated))
	{
		return false;
	}
	Record->Phase = EPhase::Queued;
	Record->Holder = TowerId;
	return true;
}

void FRealmSoulLedger::Finish(uint32 DeathId, bool bCancelled)
{
	auto* Record = Records.Find(DeathId);
	if (Record && Record->Phase == EPhase::Queued)
	{
		if (bCancelled)
		{
			Record->Phase = EPhase::Stored;
			Record->Holder = 0;
		}
		else
		{
			Records.Remove(DeathId);
		}
	}
}

ERealmOrderResult FRealmSoulLedger::ApplyOrder(const FRealmOrder& Order, const ARealmEntity& Source)
{
	using R = ERealmOrderResult;
	const FName Type = Source.GetDefinitionId();
	const uint32 Id = Source.GetEntityId();
	const uint8 Seat = Source.GetOwnerSeat();
	const bool bPriest = Order.DefinitionId == TEXT("NGT_A09") && Type == TEXT("NGT_U09");
	const bool bReform = Order.DefinitionId == TEXT("NGT_A16") && Type == TEXT("NGT_B04");
	const bool bPalace = Order.DefinitionId == TEXT("NGT_A17") && Type == TEXT("NGT_B12");
	if ((!bPriest && !bReform && !bPalace) || Order.bRepair || Order.RoadLayer || !Order.Destination.IsZero()
		|| (bPalace && Order.TargetEntityId) || ((bPalace || bReform) && !ReadyAt.Contains(Id)))
	{
		return R::InvalidSource;
	}
	const uint32 Tower = bReform ? Id : NearestTower(Source);
	if (!Tower)
	{
		return R::NoSoulTower;
	}
	if (!bReform && Cooldown(Id))
	{
		return R::Charging;
	}
	if (bPriest)
	{
		const auto* Lamp = Cast<ARealmSoulLamp>(Registry->Find(Order.TargetEntityId));
		if (!Lamp || !Collect(Lamp->DeathId, Id))
		{
			return R::InvalidTarget;
		}
		Source.GetWorld()->GetSubsystem<URealmOrderRouter>()->ReturnToTower(Order, *Registry->Find(Tower));
		return R::Accepted;
	}
	const auto Entries = Stored(Seat);
	if (Entries.IsEmpty() || (bReform && !Entries.ContainsByPredicate([&](const auto& Entry)
		{ return Entry.DeathId == Order.TargetEntityId; })))
	{
		return R::NoStoredSoul;
	}
	const int32 Slots = Production->ReformSlots(Seat);
	if (Slots <= 0)
	{
		return R::NoPopulation;
	}
	if (bReform)
	{
		return QueueReform(Order.TargetEntityId, Id) ? R::Accepted : R::InvalidTarget;
	}
	const int32 Count = FMath::Min3(Slots, 5, Entries.Num());
	int32 Queued = 0;
	for (; Queued < Count; ++Queued)
	{
		if (!Enqueue(Entries[Queued].DeathId, Tower, true))
		{
			break;
		}
	}
	if (!Queued)
	{
		return R::InvalidTarget;
	}
	auto& Recent = Actions.FindOrAdd(Id);
	Recent.Palace = Witnesses(Id, PalaceDuration);
	Recent.Owner = Seat;
	Recent.SealCount = uint8(Queued);
	ReadyAt.Add(Id, Clock + PalaceCharge);
	return R::Accepted;
}
