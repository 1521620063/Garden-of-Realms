#include "Civilizations/RealmElementField.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmTypes.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

namespace
{
const FName Rain(TEXT("ARC_A03"));
const FName Frost(TEXT("ARC_A04"));
const FName Bolt(TEXT("ARC_A05"));
const FName Fire(TEXT("ARC_A08"));
const FName Blink(TEXT("ARC_A12"));
const FName RuneArmor(TEXT("ARC_A06"));
const FName ElementBind(TEXT("ARC_A13"));
}

bool FRealmElementZone::Contains(FVector Point, uint8 Layer) const
{
	return Cell.Layer == Layer && FVector::DistSquared2D(Cell.Center, Point) <= Radius * Radius;
}

void FRealmElementField::Configure(URealmProductionComponent* Lines)
{
	Production = Lines;
}

void FRealmElementField::BindCombat(URealmCombatComponent* InCombat)
{
	Combat = InCombat;
}

void FRealmElementField::RegisterTower(ARealmBuilding* Site)
{
	if (Site && Site->GetDefinitionId() == TEXT("ARC_B04") && !Towers.Contains(Site->GetEntityId()))
	{
		const uint8 Seat = Site->GetOwnerSeat();
		Towers.Add(Site->GetEntityId(), FTower{Seat, 0});
		Limits.FindOrAdd(Seat) += 30;
	}
}

void FRealmElementField::Remove(uint32 Id)
{
	Ready.Remove(Id);
	FTower Tower;
	if (Towers.RemoveAndCopyValue(Id, Tower))
	{
		const int32 Limit = Limits.FindChecked(Tower.Seat) -= 30;
		Stored.Add(Tower.Seat, FMath::Min(Energy(Tower.Seat), Limit));
	}
}

void FRealmElementField::LoseSeat(uint8 Seat)
{
	Active.RemoveAll([Seat](const FRealmElementZone& Zone) { return Zone.Cell.Seat == Seat; });
	Last.Remove(Seat);
}

int32 FRealmElementField::CostOf(FName Id)
{
	return Id == Rain ? 4 : Id == Frost ? 5 : Id == Bolt ? 6 : 0;
}

int32 FRealmElementField::Cooldown(uint32 Id) const
{
	return FMath::Max<int64>(0, Ready.FindRef(Id) - Clock);
}

void FRealmElementField::AdvanceOneStep()
{
	++Clock;
	if (!Production.IsValid())
	{
		return;
	}
	const auto* Registry = Production->GetWorld()->GetSubsystem<URealmEntityRegistry>();
	TArray<uint32> Missing;
	for (auto& Pair : Towers)
	{
		if (!Registry->Find(Pair.Key))
		{
			Missing.Add(Pair.Key);
			continue;
		}
		auto& Tower = Pair.Value;
		const int32 Period = Production->HasTechnology(Tower.Seat, TEXT("ARC_T10")) ? 50 : 60;
		if (++Tower.Progress >= Period)
		{
			Tower.Progress = 0;
			Stored.Add(Tower.Seat, FMath::Min(Energy(Tower.Seat) + 1, Capacity(Tower.Seat)));
		}
	}
	for (uint32 Id : Missing)
	{
		Remove(Id);
	}
	Burn();
	Active.RemoveAll([this](const auto& Zone) { return Zone.End <= Clock; });
}

void FRealmElementField::Burn()
{
	if (!Combat.IsValid())
	{
		return;
	}
	auto* World = Combat->GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	TSet<uint32> Burned;
	for (const auto& Zone : Active)
	{
		if (Zone.Effect != Fire || (Zone.End - Clock) % 20 != 0)
		{
			continue;
		}
		// Each enemy owns its own units even if they have moved out of the caster's vision.
		for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
		{
			if (Seat == Zone.Cell.Seat)
			{
				continue;
			}
			for (uint32 Id : Registry->VisibleIds(Seat))
			{
				const auto* Entity = Registry->Find(Id);
				if (Entity && Entity->GetOwnerSeat() == Seat && !Burned.Contains(Id) && !Nav->IsAir(Id)
					&& Zone.Contains(Entity->GetActorLocation(), Nav->GetLayer(Id)))
				{
					Combat->ScheduleImpact(Zone.Cell.Seat, Id, 25, Clock);
					Burned.Add(Id);
				}
			}
		}
	}
}

double FRealmElementField::MovementRate(const ARealmEntity& Entity) const
{
	if (Active.IsEmpty())
	{
		return 1.;
	}
	const auto* Nav = Entity.GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	double Rate = 1.;
	for (const auto& Zone : Active)
	{
		if (Zone.Effect == Frost && Zone.Cell.Seat != Entity.GetOwnerSeat()
			&& Zone.Contains(Entity.GetActorLocation(), Nav->GetLayer(Entity.GetEntityId())) && !Nav->IsAir(Entity.GetEntityId()))
		{
			Rate = FMath::Min(Rate, Zone.bFrozen ? .65 : .85);
		}
	}
	return Rate;
}

FRealmReaction FRealmElementField::React(FName AbilityId, const FRealmSurfaceCell& Cell, int64 Step)
{
	FRealmReaction Result;
	if (AbilityId == Bolt || AbilityId == Frost)
	{
		const int32 Index = Active.IndexOfByPredicate([&](const FRealmElementZone& Zone)
		{
			return Zone.Effect == Rain && Step < Zone.End && Zone.Contains(Cell.Center, Cell.Layer);
		});
		if (Index != INDEX_NONE)
		{
			// Claim the entire footprint synchronously, before another order on this step.
			Result.Wet = Active[Index];
			Active.RemoveAt(Index);
		}
		if (AbilityId == Frost)
		{
			Active.Add({Result.Wet ? Result.Wet->Cell : Cell, Frost, Result.Wet ? Result.Wet->Radius : 800.,
				Step + 120, Result.Wet.IsSet()});
		}
	}
	else if (AbilityId == Rain || AbilityId == Fire)
	{
		const bool bRain = AbilityId == Rain;
		const double Radius = bRain ? (Production.IsValid() && Production->HasTechnology(Cell.Seat, TEXT("ARC_T04"))
			? 1000. : 800.) : 500.;
		const int32 Cancelled = Active.RemoveAll([&](const FRealmElementZone& Zone)
		{
			return Zone.Effect == (bRain ? Fire : Rain) && Zone.Cell.Layer == Cell.Layer
				&& FVector::DistSquared2D(Zone.Cell.Center, Cell.Center) <= FMath::Square(Radius + Zone.Radius);
		});
		if (!Cancelled)
		{
			Active.Add({Cell, AbilityId, Radius, Step + (bRain ? 200 : 120)});
		}
	}
	return Result;
}

void FRealmElementField::Chain(const FRealmElementZone& Wet, const ARealmEntity& Target)
{
	auto* World = Combat->GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const uint8 Seat = Wet.Cell.Seat;
	TArray<uint32> Candidates;
	for (uint32 Id : Registry->VisibleIds(Seat))
	{
		const auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
		if (Unit && Unit != &Target && Unit->GetOwnerSeat() != Seat && Fog->CanObserve(Seat, Id)
			&& !Nav->IsAir(Id) && Wet.Contains(Unit->GetActorLocation(), Nav->GetLayer(Id)))
		{
			Candidates.Add(Id);
		}
	}
	Candidates.Sort([&](uint32 A, uint32 B)
	{
		const double DA = FVector::DistSquared2D(Target.GetActorLocation(), Registry->Find(A)->GetActorLocation());
		const double DB = FVector::DistSquared2D(Target.GetActorLocation(), Registry->Find(B)->GetActorLocation());
		return DA == DB ? A < B : DA < DB;
	});
	const int32 Limit = Production->HasTechnology(Seat, TEXT("ARC_T11")) ? 4 : 3;
	for (int32 I = 0; I < Limit && I < Candidates.Num(); ++I)
	{
		Combat->ScheduleImpact(Seat, Candidates[I], 33, Clock + 1);
	}
}

ERealmOrderResult FRealmElementField::CastOrder(const FRealmOrder& Order, ARealmEntity& Source)
{
	using R = ERealmOrderResult;
	const FName Id = Order.DefinitionId;
	const uint32 Unit = Source.GetEntityId();
	const uint8 Seat = Source.GetOwnerSeat();
	auto* World = Source.GetWorld();
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Spec = Data ? Data->GetCatalog().GetAbilities().Find(Id) : nullptr;
	const auto* Caster = Data ? Data->GetCatalog().GetUnits().Find(Source.GetDefinitionId()) : nullptr;
	if (!Combat.IsValid() || !Production.IsValid() || !Spec || !Caster || !Source.IsA<ARealmUnit>()
		|| Spec->OwnerId != Caster->Id || Cooldown(Unit) || Order.bRepair)
	{
		return R::InvalidSource;
	}
	const int32 Cost = CostOf(Id);
	if (Energy(Seat) < Cost)
	{
		return R::InsufficientElements;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const uint8 Layer = Nav->GetLayer(Unit);
	if (Order.RoadLayer != Layer || !Fog->CanObserve(Seat, Unit))
	{
		return R::InvalidDestination;
	}
	auto& Actor = *CastChecked<ARealmUnit>(&Source);
	if (Id == RuneArmor)
	{
		if (Order.TargetEntityId || !Order.Destination.IsZero() || Actor.RunesArmed() || Actor.RuneSteps())
		{
			return R::InvalidTarget;
		}
		Actor.ArmRunes();
		Ready.Add(Unit, Clock + FMath::RoundToInt(Spec->CooldownS * 20.f));
		return R::Accepted;
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Target = Registry->Find(Order.TargetEntityId);
	FVector Point = Order.Destination;
	if (Id == Bolt)
	{
		if (!Target || !Target->IsA<ARealmUnit>() || Target->GetOwnerSeat() == Seat
			|| !Fog->CanObserve(Seat, Order.TargetEntityId) || Nav->GetLayer(Order.TargetEntityId) != Layer)
		{
			return R::InvalidTarget;
		}
		Point = Target->GetActorLocation();
	}
	else if (Order.TargetEntityId || Point.ContainsNaN() || !FMath::IsNearlyZero(Point.Z, .01))
	{
		return R::InvalidDestination;
	}
	else if (const auto* Bay = Nav->Bay())
	{
		const auto Hit = Bay->TraceLayer(FRay(Point + FVector(0,0,2000), FVector::DownVector), Layer);
		if (!Hit.bHit || FRealmRoadGraph::LayerAt(Hit.Position, Hit.Layer) != Layer)
		{
			return R::InvalidDestination;
		}
		Point = Hit.Position;
	}
	const double Reach = Id == Blink ? 1200. : Caster->RangeCm;
	if (!Fog->Visible(Seat, Point, Layer) || FVector::DistSquared2D(Source.GetActorLocation(), Point) > Reach * Reach)
	{
		return R::InvalidDestination;
	}
	if (Id == Blink)
	{
		if (Actor.BindSteps() || !Nav->Blink(Unit, Point, Layer))
		{
			return R::InvalidDestination;
		}
	}
	else if (Id == ElementBind)
	{
		const double Radius = Production->HasTechnology(Seat, TEXT("ARC_T06")) ? 800. : 600.;
		for (uint32 Other : Registry->VisibleIds(Seat))
		{
			auto* Enemy = Cast<ARealmUnit>(Registry->Find(Other));
			if (Enemy && Enemy->GetOwnerSeat() != Seat && Fog->CanObserve(Seat, Other)
				&& !Nav->IsAir(Other) && Nav->GetLayer(Other) == Layer
				&& FVector::DistSquared2D(Enemy->GetActorLocation(), Point) <= Radius * Radius)
			{
				Enemy->BindGround();
			}
		}
	}
	else
	{
		if (Id == Bolt && !Combat->ScheduleImpact(Seat, Order.TargetEntityId, 65, Clock + 1))
		{
			return R::InvalidTarget;
		}
		if (Id != Bolt || !Nav->IsAir(Order.TargetEntityId))
		{
			const auto Reaction = React(Id, {Point, Layer, Seat}, Clock);
			if (Id == Bolt && Reaction.Wet)
			{
				Chain(*Reaction.Wet, *Target);
			}
		}
	}
	if (Cost)
	{
		CastChecked<ARealmUnit>(&Source)->RecordCombat();
		Stored.Add(Seat, Energy(Seat) - Cost);
		Last.Add(Seat, Id);
	}
	Ready.Add(Unit, Clock + FMath::RoundToInt(Spec->CooldownS * 20.f));
	return R::Accepted;
}
