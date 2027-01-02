#include "Civilizations/RealmCultivation.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

namespace
{
using EKind = ERealmFormationKind;
const FName MasterId(TEXT("TAI_U13"));
const FName StormId(TEXT("TAI_A13"));

const TArray<FVector>& ExitOffsets()
{
	// Try the doorway first, then nearby points in stable distance order.
	static const TArray<FVector> Offsets = []
	{
		TArray<FVector> Result;
		for (int32 X = -12; X <= 12; ++X)
		{
			for (int32 Y = -12; Y <= 12; ++Y)
			{
				Result.Emplace(X * 100., Y * 100., 0.);
			}
		}
		Result.StableSort([](const FVector& A, const FVector& B) { return A.SizeSquared() < B.SizeSquared(); });
		return Result;
	}();
	return Offsets;
}
}

bool FRealmCultivation::IsDisciple(FName Id)
{
	return Id == TEXT("TAI_U03") || Id == TEXT("TAI_U04") || Id == TEXT("TAI_U05")
		|| Id == TEXT("TAI_U06") || Id == TEXT("TAI_U07") || Id == TEXT("TAI_U10") || Id == TEXT("TAI_U12");
}

bool FRealmCultivation::IsAnchor(FName Id)
{
	return Id == TEXT("TAI_B04") || Id == TEXT("TAI_B10");
}

void FRealmCultivation::Configure(URealmProductionComponent* Lines, URealmCombatComponent* InCombat)
{
	Production = Lines;
	Combat = InCombat;
	Clock = 0;
	Disciples.Reset();
	Modes.Reset();
	Active.Reset();
	Guarding.Reset();
	AbilityReady.Reset();
}

void FRealmCultivation::BindCombat(URealmCombatComponent* InCombat)
{
	Combat = InCombat;
}

bool FRealmCultivation::Retreating(uint32 Id) const
{
	const auto* State = Disciples.Find(Id);
	return State && State->RetreatSite != 0;
}

int32 FRealmCultivation::Points(uint32 Id) const
{
	const auto* State = Disciples.Find(Id);
	return State ? State->Points : 0;
}

int32 FRealmCultivation::Rank(uint32 Id) const
{
	const auto* State = Disciples.Find(Id);
	return State ? State->Rank : 0;
}

int32 FRealmCultivation::Remaining(uint32 Anchor) const
{
	for (const auto& Pair : Disciples)
	{
		if (Pair.Value.RetreatSite == Anchor && Anchor)
		{
			return Pair.Value.bInterrupted || Pair.Value.ReadyAt <= Clock ? -1 : int32(Pair.Value.ReadyAt - Clock);
		}
	}
	return 0;
}

int32 FRealmCultivation::Cooldown(uint32 Id) const
{
	return FMath::Max<int64>(0, AbilityReady.FindRef(Id) - Clock);
}

ERealmFormationKind FRealmCultivation::Formation(uint32 Id) const
{
	return Active.FindRef(Id);
}

double FRealmCultivation::DamageFactor(uint32 Id) const
{
	double Factor = Disciples.Contains(Id) ? (1. + .1 * Rank(Id)) * (InSwordFormation(Id) ? 1.15 : 1.) : 1.;
	if (Active.Contains(Id) && Production.IsValid())
	{
		const auto* Unit = Production->GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id);
		if (Unit && (Unit->GetDefinitionId() == TEXT("TAI_U10") || Unit->GetDefinitionId() == TEXT("TAI_U14"))
			&& Production->HasTechnology(Unit->GetOwnerSeat(), TEXT("TAI_T06")))
		{
			Factor *= 1.12;
		}
	}
	return Factor;
}

double FRealmCultivation::Reduction(uint32 Id) const
{
	return Disciples.Contains(Id) && Formation(Id) == EKind::Defense ? .15 : 0.;
}

bool FRealmCultivation::InSwordFormation(uint32 Id) const
{
	return Formation(Id) == EKind::Sword;
}

bool FRealmCultivation::InRange(const ARealmEntity& Unit, const ARealmEntity& Site) const
{
	const auto* Nav = Production->GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const double Radius = Production->HasTechnology(Unit.GetOwnerSeat(), TEXT("TAI_T11")) ? 1200. : 1000.;
	return Unit.GetOwnerSeat() == Site.GetOwnerSeat() && Nav->GetLayer(Unit.GetEntityId()) == Nav->GetLayer(Site.GetEntityId())
		&& FVector::DistSquared2D(Unit.GetActorLocation(), Site.GetActorLocation()) <= Radius * Radius;
}

void FRealmCultivation::OnProductionCompleted(FName Definition)
{
	// Production finishes after cultivation but before weapons fire. Do not advance the clock twice.
	if (!Modes.IsEmpty() && (Definition == TEXT("TAI_T11") || Definition == MasterId
		|| Definition == TEXT("TAI_U14") || IsDisciple(Definition)))
	{
		UpdateFormations();
	}
}

void FRealmCultivation::UpdateFormations(uint32 Removed)
{
	const auto* Registry = Production->GetWorld()->GetSubsystem<URealmEntityRegistry>();
	Active.Reset();
	Guarding.Reset();
	TArray<uint32> Sites;
	TArray<uint32> Candidates;
	TArray<uint32> Beneficiaries;
	for (const auto& Pair : Registry->Entities)
	{
		const auto* Entity = Registry->Find(Pair.Key);
		if (!Entity || Pair.Key == Removed)
		{
			continue;
		}
		const FName Id = Entity->GetDefinitionId();
		if (IsAnchor(Id))
		{
			Sites.Add(Pair.Key);
		}
		else if (Id == TEXT("TAI_B05") || Id == TEXT("TAI_U14"))
		{
			Beneficiaries.Add(Pair.Key);
		}
		else if (IsDisciple(Id) || Id == MasterId)
		{
			if (Id != MasterId)
			{
				Disciples.FindOrAdd(Pair.Key);
			}
			if (!Retreating(Pair.Key))
			{
				Candidates.Add(Pair.Key);
			}
		}
	}

	// Older running sites have priority. A master may cast inside a formation
	// but cannot substitute for any of the three trained disciples.
	Sites.Sort();
	for (uint32 SiteId : Sites)
	{
		const auto* Site = Registry->Find(SiteId);
		TArray<uint32> Members;
		int32 Count = 0;
		for (uint32 Id : Candidates)
		{
			const auto* Unit = Registry->Find(Id);
			if (!Active.Contains(Id) && InRange(*Unit, *Site))
			{
				Guarding.Add(Id);
				Members.Add(Id);
				Count += Unit->GetDefinitionId() != MasterId;
			}
		}
		if (Count >= 3 && Modes.Contains(SiteId))
		{
			const auto Mode = Modes.FindChecked(SiteId);
			Active.Add(SiteId, Mode);
			// Towers and sword lords benefit without filling a disciple slot.
			for (uint32 Id : Beneficiaries)
			{
				if (!Active.Contains(Id) && InRange(*Registry->Find(Id), *Site))
				{
					Active.Add(Id, Mode);
				}
			}
			for (uint32 Id : Members)
			{
				Active.Add(Id, Mode);
			}
		}
	}
}

bool FRealmCultivation::ToggleFormation(uint32 Anchor)
{
	const EKind Old = Modes.FindRef(Anchor);
	Modes.Add(Anchor, Old == EKind::Sword ? EKind::Defense : Old == EKind::Defense ? EKind::Gathering : EKind::Sword);
	UpdateFormations();
	if (Active.Contains(Anchor))
	{
		return true;
	}
	if (Old == EKind::None)
	{
		Modes.Remove(Anchor);
	}
	else
	{
		Modes.Add(Anchor, Old);
	}
	return false;
}

bool FRealmCultivation::BeginRetreat(uint32 Id, uint32 Anchor)
{
	auto* World = Production->GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Unit = Registry->Find(Id);
	const auto* Site = Cast<ARealmBuilding>(Registry->Find(Anchor));
	auto* State = Disciples.Find(Id);
	if (!State || State->Points < 100 || State->Rank >= 2 || State->RetreatSite || !Unit
		|| !Site || !IsAnchor(Site->GetDefinitionId()) || !InRange(*Unit, *Site) || Remaining(Anchor))
	{
		return false;
	}
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	if (!Data)
	{
		return false;
	}
	const auto& Spec = Data->GetCatalog().GetBuildings().FindChecked(Site->GetDefinitionId());
	const auto* Terrain = Site->GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	State->Exit = FRealmPlacement::ExitPoint(Spec, Site->GetActorLocation(), false, Terrain);
	if (World->GetSubsystem<URealmNavigationSubsystem>()->IsAir(Id))
	{
		State->Exit.Z = Unit->GetActorLocation().Z;
	}
	State->RetreatSite = Anchor;
	State->ReadyAt = Clock + (Production->HasTechnology(Unit->GetOwnerSeat(), TEXT("TAI_T10")) ? 340 : 400);
	State->GuardSteps = State->CombatSteps = 0;
	State->EngagedUntil = 0;
	State->bInterrupted = false;
	World->GetSubsystem<URealmOrderRouter>()->Retire(Id);
	UpdateFormations();
	return true;
}

bool FRealmCultivation::TryExit(uint32 Id, FDisciple& State)
{
	auto* World = Production->GetWorld();
	auto* Unit = Cast<ARealmUnit>(World->GetSubsystem<URealmEntityRegistry>()->Find(Id));
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	if (!Unit)
	{
		return false;
	}
	const bool bReverse = Nav->Bay() && Nav->Bay()->IsOpenField() && State.Exit.Y < 0.;
	for (const FVector& Offset : ExitOffsets())
	{
		if (Nav->Blink(Id, State.Exit + (bReverse ? -Offset : Offset), 0))
		{
			if (!State.bInterrupted)
			{
				State.Points -= 100;
				++State.Rank;
				if (const auto* Research = Production->ResearchFor(Unit->GetOwnerSeat()))
				{
					Unit->ApplyResearch(*Research, State.Rank);
				}
			}
			State.RetreatSite = 0;
			// The next fog refresh decides whether the local listener can see this unit.
			Unit->SetVisibleTo(Unit->GetOwnerSeat(), true);
			return true;
		}
	}
	return false;
}

bool FRealmCultivation::InterruptRetreat(uint32 Id)
{
	auto* State = Disciples.Find(Id);
	if (!State || !State->RetreatSite || State->bInterrupted)
	{
		return false;
	}
	State->bInterrupted = true;
	TryExit(Id, *State);
	UpdateFormations();
	return true;
}

void FRealmCultivation::OnEntityRemoved(uint32 Id)
{
	const bool bMember = Disciples.Remove(Id) || Active.Contains(Id);
	Modes.Remove(Id);
	AbilityReady.Remove(Id);
	bool bReleased = false;
	for (auto& Pair : Disciples)
	{
		if (Pair.Value.RetreatSite == Id)
		{
			Pair.Value.bInterrupted = true;
			TryExit(Pair.Key, Pair.Value);
			bReleased = true;
		}
	}
	if (bMember || bReleased)
	{
		UpdateFormations(Id);
	}
}

bool FRealmCultivation::CastSwordSkill(const FRealmOrder& Order, ARealmEntity& Source)
{
	const uint32 Id = Source.GetEntityId();
	const uint8 Seat = Source.GetOwnerSeat();
	auto* World = Source.GetWorld();
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Skill = Data ? Data->GetCatalog().GetAbilities().Find(Order.DefinitionId) : nullptr;
	const auto* Caster = Data ? Data->GetCatalog().FindUnit(Source.GetDefinitionId()) : nullptr;
	const auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	if (!Skill || !Caster || Skill->OwnerId != Caster->Id || !Source.IsA<ARealmUnit>() || Order.JobId
		|| !Combat.IsValid() || Cooldown(Id) || Retreating(Id) || !Fog->CanObserve(Seat, Id))
	{
		return false;
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const FVector Origin = Source.GetActorLocation();
	auto Enemy = [&](uint32 Other) -> ARealmUnit*
	{
		auto* Unit = Cast<ARealmUnit>(Registry->Find(Other));
		return Unit && Unit->GetOwnerSeat() != Seat && Fog->CanObserve(Seat, Other)
			&& Nav->GetLayer(Other) == Order.RoadLayer && !Nav->IsAir(Other) ? Unit : nullptr;
	};
	if (Order.DefinitionId == TEXT("TAI_A04"))
	{
		auto* Target = Enemy(Order.TargetEntityId);
		const auto* Spec = Target ? Data->GetCatalog().FindUnit(Target->GetDefinitionId()) : nullptr;
		if (!Spec || Spec->Armor != TEXT("重甲") || !Order.Destination.IsZero()
			|| FVector::DistSquared2D(Origin, Target->GetActorLocation()) > FMath::Square(Caster->RangeCm))
		{
			return false;
		}
		Target->BreakArmor(Production->HasTechnology(Seat, TEXT("TAI_T05")));
		Combat->RecordCastHeading(Source, Target->GetActorLocation() - Origin);
	}
	else
	{
		const FVector Direction = (Order.Destination - Origin).GetSafeNormal2D();
		if (Order.TargetEntityId || Direction.IsZero() || !FMath::IsNearlyZero(Order.Destination.Z, .01)
			|| !Fog->Visible(Seat, Order.Destination, Order.RoadLayer))
		{
			return false;
		}
		Combat->RecordCastHeading(Source, Direction);
		// The click sets direction. Resolve the entire eight-metre path in stable order.
		struct FContact
		{
			double Along;
			uint32 Target;
		};
		TArray<FContact> Contacts;
		for (uint32 Other : Registry->VisibleIds(Seat))
		{
			if (const auto* Target = Enemy(Other))
			{
				const FVector Offset = Target->GetActorLocation() - Origin;
				const double Along = FVector::DotProduct(Offset, Direction);
				const double Across = Offset.X * Direction.Y - Offset.Y * Direction.X;
				if (Along > 0. && Along <= 800. && FMath::Abs(Across) <= Target->GetPickRadius())
				{
					Contacts.Add({Along, Other});
				}
			}
		}
		Contacts.Sort([](const FContact& A, const FContact& B)
		{
			return A.Along == B.Along ? A.Target < B.Target : A.Along < B.Along;
		});
		const int32 Limit = Production->HasTechnology(Seat, TEXT("TAI_T04")) ? 4 : 3;
		for (int32 I = 0; I < FMath::Min(Limit, Contacts.Num()); ++I)
		{
			Combat->ScheduleImpact(Seat, Contacts[I].Target, 20, Clock + 1);
		}
	}
	AbilityReady.Add(Id, Clock + FMath::RoundToInt(Skill->CooldownS * 20.f));
	return true;
}

bool FRealmCultivation::CastStorm(uint32 Source)
{
	if (!Combat.IsValid() || Cooldown(Source))
	{
		return false;
	}
	UpdateFormations();
	auto* World = Production->GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Caster = Registry->Find(Source);
	if (!Caster || Caster->GetDefinitionId() != MasterId || !InSwordFormation(Source))
	{
		return false;
	}
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const uint8 Seat = Caster->GetOwnerSeat();
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Skill = Data ? Data->GetCatalog().GetAbilities().Find(StormId) : nullptr;
	if (!Skill)
	{
		return false;
	}
	for (uint32 Id : Registry->VisibleIds(Seat))
	{
		const auto* Target = Registry->Find(Id);
		if (Target && Target->GetOwnerSeat() != Seat && Nav->GetLayer(Id) == Nav->GetLayer(Source)
			&& FVector::DistSquared2D(Target->GetActorLocation(), Caster->GetActorLocation()) <= FMath::Square(800.))
		{
			Combat->ScheduleImpact(Seat, Id, 210, Clock + 1);
		}
	}
	// A radial storm has no aim. Only the witnesses of the cast may show the raised disk.
	Combat->RecordCastHeading(*Caster, FVector::ForwardVector);
	AbilityReady.Add(Source, Clock + (Production->HasTechnology(Seat, TEXT("TAI_T12")) ? 800 : FMath::RoundToInt(Skill->CooldownS * 20.f)));
	return true;
}

ERealmOrderResult FRealmCultivation::ApplyOrder(const FRealmOrder& Order, ARealmEntity& Source)
{
	using R = ERealmOrderResult;
	const uint32 Id = Source.GetEntityId();
	if (!Production.IsValid() || Order.bRepair || Order.RoadLayer != Production->GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(Id))
	{
		return R::InvalidSource;
	}
	if (Order.DefinitionId == TEXT("TAI_A03") || Order.DefinitionId == TEXT("TAI_A04"))
	{
		return CastSwordSkill(Order, Source) ? R::Accepted : R::InvalidTarget;
	}
	if (Order.DefinitionId == StormId)
	{
		return !Order.TargetEntityId && CastStorm(Id) ? R::Accepted : R::InvalidTarget;
	}
	if (Order.DefinitionId != TEXT("TAI_A16"))
	{
		return R::InvalidKind;
	}
	if (IsAnchor(Source.GetDefinitionId()))
	{
		if (!Order.TargetEntityId)
		{
			return ToggleFormation(Id) ? R::Accepted : R::InvalidTarget;
		}
		if (Order.TargetEntityId == Id)
		{
			for (const auto& Pair : Disciples)
			{
				if (Pair.Value.RetreatSite == Id)
				{
					return InterruptRetreat(Pair.Key) ? R::Accepted : R::InvalidTarget;
				}
			}
		}
		return R::InvalidTarget;
	}
	return BeginRetreat(Id, Order.TargetEntityId) ? R::Accepted : R::InvalidTarget;
}

void FRealmCultivation::RecordEngagement(uint32 Id)
{
	if (auto* State = Disciples.Find(Id); State && !State->RetreatSite)
	{
		State->EngagedUntil = Clock + 20;
	}
}

void FRealmCultivation::AdvanceOneStep()
{
	if (!Production.IsValid())
	{
		return;
	}
	++Clock;
	UpdateFormations();
	bool bExited = false;
	const auto* Registry = Production->GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (auto It = Disciples.CreateIterator(); It; ++It)
	{
		const uint32 Id = It.Key();
		if (!Registry->Find(Id))
		{
			It.RemoveCurrent();
			continue;
		}
		auto& State = It.Value();
		if (State.RetreatSite)
		{
			State.bInterrupted |= !Registry->Find(State.RetreatSite);
			if (State.bInterrupted || State.ReadyAt <= Clock)
			{
				bExited |= TryExit(Id, State);
			}
			continue;
		}
		if (State.Rank == 2)
		{
			continue;
		}
		int32 Gain = 0;
		if (State.EngagedUntil >= Clock)
		{
			if (++State.CombatSteps == 20)
			{
				State.CombatSteps = 0;
				Gain = 2;
			}
		}
		else if (Guarding.Contains(Id) && ++State.GuardSteps == 100)
		{
			State.GuardSteps = 0;
			Gain = 1;
		}
		State.Fraction += Gain * (Formation(Id) == EKind::Gathering ? 115 : 100);
		State.Points += State.Fraction / 100;
		State.Fraction %= 100;
	}
	if (bExited)
	{
		UpdateFormations();
	}
}
