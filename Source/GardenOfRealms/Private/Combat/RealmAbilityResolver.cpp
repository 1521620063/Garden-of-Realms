#include "Combat/RealmAbilityResolver.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

const FRealmAbilityResolver::FMobileSkill* FRealmAbilityResolver::MobileFor(FName Unit)
{
	static const TMap<FName, FMobileSkill> Skills = {
		{TEXT("FED_U07"), {TEXT("FED_A07"), 100, 0, 35, 0}},
		{TEXT("FED_U10"), {TEXT("FED_A10"), 120, 0, 30, 0}},
		{TEXT("NGT_U10"), {TEXT("NGT_A10"), 100, 0, 35, 0}},
		{TEXT("FED_U14"), {TEXT("FED_A14"), 160, 350, 0, 0}},
		{TEXT("TAI_U06"), {TEXT("TAI_A06"), 120, 180, 0, 0}},
		{TEXT("EMR_U10"), {TEXT("EMR_A10"), 80, 100, 0, 0}},
		{TEXT("TAI_U10"), {TEXT("TAI_A10"), 80, 0, 0, 30}},
		{TEXT("FED_U03"), {TEXT("FED_A03"), 120, 0, 0, 0, 20}},
		{TEXT("TAI_U14"), {TEXT("TAI_A14"), 160, 0, 15, 0, 25}}
	};
	return Skills.Find(Unit);
}

const FRealmAbilityResolver::FFieldSkill* FRealmAbilityResolver::FieldFor(FName Unit)
{
	static const TMap<FName, FFieldSkill> Skills = {
		{TEXT("FED_U13"), {TEXT("FED_A13"), Jam, 800, 120, TEXT("敌军攻击间隔增加 25%")}},
		{TEXT("ARC_U14"), {TEXT("ARC_A14"), Law, 800, 160, TEXT("范围内己方单位减伤 12%")}},
		{TEXT("ARC_U15"), {TEXT("ARC_A15"), Rebuild, 1000, 200, TEXT("敌军减速 30%")}},
		{TEXT("EMR_U06"), {TEXT("EMR_A06"), Roar, 600, 120, TEXT("己方单位减伤 15%")}},
		{TEXT("EMR_U13"), {TEXT("EMR_A13"), Vines, 700, 120, TEXT("地面敌军减速 50%")}},
		{TEXT("NGT_U13"), {TEXT("NGT_A13"), Wither, 700, 160, TEXT("敌军武器伤害降低 20%")}},
		{TEXT("FED_U15"), {TEXT("FED_A15"), Escort, 1200, 200, TEXT("敌方空军每秒受到 45 伤害")}},
		{TEXT("EMR_U15"), {TEXT("EMR_A15"), Shelter, 1200, 200, TEXT("己方单位每秒恢复 22 生命")}}
	};
	return Skills.Find(Unit);
}

uint8 FRealmAbilityResolver::FieldEffects(const ARealmUnit& Unit) const
{
	if (Fields.IsEmpty() || !Production.IsValid())
	{
		return 0;
	}
	const auto* World = Production->GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const uint32 Id = Unit.GetEntityId();
	uint8 Effects = 0;
	for (const auto& Field : Fields)
	{
		if (Field.Effect == Roar || Field.Effect == Jam)
		{
			if (Field.Marked.Contains(Id))
			{
				Effects |= Field.Effect;
			}
			continue;
		}
		const auto* Source = Registry->Find(Field.Source);
		if (!Source || (Source->GetOwnerSeat() == Unit.GetOwnerSeat()) != (Field.Effect == Law || Field.Effect == Shelter)
			|| (Field.Effect == Escort && !Nav->IsAir(Id))
			|| Nav->GetLayer(Field.Source) != Nav->GetLayer(Id) || (Field.Effect == Vines && Nav->IsAir(Id)))
		{
			continue;
		}
		if (FVector::DistSquared2D(Source->GetActorLocation(), Unit.GetActorLocation()) <= FMath::Square(Field.Radius))
		{
			Effects |= Field.Effect;
		}
	}
	return Effects;
}

int32 FRealmAbilityResolver::FieldSteps(uint32 Id) const
{
	const auto* Field = Fields.FindByPredicate([Id](const auto& Entry) { return Entry.Source == Id; });
	return Field ? Field->Steps : 0;
}

void FRealmAbilityResolver::FinishFields()
{
	for (auto& Field : Fields)
	{
		--Field.Steps;
	}
	Fields.RemoveAll([](const auto& Field) { return Field.Steps <= 0; });
}

void FRealmAbilityResolver::Remove(uint32 Id)
{
	Started.Remove(Id);
	Corrosion.Remove(Id);
	Recon.Remove(Id);
	Fields.RemoveAll([Id](const auto& Field)
	{
		return Field.Source == Id && Field.Effect != Roar && Field.Effect != Jam;
	});
}

void FRealmAbilityResolver::LoseSeat(uint8 Seat)
{
	// Hits due this step have resolved. Drop future damage and its warnings together.
	Casts.RemoveAll([Seat](const FCast& Event) { return Event.Owner == Seat; });
	Salvos.RemoveAll([Seat](const FSalvo& Run) { return Run.Owner == Seat; });
	for (auto It = Corrosion.CreateIterator(); It; ++It)
	{
		if (It.Value().Owner == Seat)
		{
			It.RemoveCurrent();
		}
	}
}

FVector FRealmGroundBurst::ImpactPoint(FVector Base, FVector Aim, int32 Index) const
{
	if (Shape == EShape::Rain)
	{
		return Aim;
	}
	Base.Z = 0.;
	return Base + (Aim - Base).GetSafeNormal2D() * ((2 * Index + 1) * Radius);
}

bool FRealmGroundBurst::Contains(FVector Offset, FVector Forward) const
{
	const double Along = FVector::DotProduct(Offset, Forward);
	const double Across = FMath::Abs(Offset.X * Forward.Y - Offset.Y * Forward.X);
	if (Shape == EShape::Line)
	{
		return Along >= 0. && Along <= Radius + UE_KINDA_SMALL_NUMBER && Across <= HalfWidth + UE_KINDA_SMALL_NUMBER;
	}
	// In a 90-degree cone the lateral reach equals the distance along the aim axis.
	return Offset.SizeSquared2D() <= FMath::Square(double(Radius))
		&& (Shape == EShape::Circle || Along + UE_KINDA_SMALL_NUMBER >= Across);
}

const FRealmAbilityResolver::FDash* FRealmAbilityResolver::DashFor(FName Unit)
{
	static const TMap<FName, FDash> Skills = {
		{TEXT("ARC_U07"), {TEXT("ARC_A07"), 600}},
		{TEXT("TAI_U07"), {TEXT("TAI_A07"), 800}},
		{TEXT("NGT_U07"), {TEXT("NGT_A07"), 700}}
	};
	return Skills.Find(Unit);
}

bool FRealmAbilityResolver::IsDirectedSkill(FName Unit, FName Skill)
{
	const auto* Burst = BurstFor(Unit);
	const auto* Dash = DashFor(Unit);
	return (Burst && Burst->Directed() && Burst->Skill == Skill) || (Dash && Dash->Skill == Skill)
		|| (Unit == TEXT("NGT_U11") && Skill == TEXT("NGT_A11"));
}

namespace
{
uint32 FirstChargeContact(const ARealmUnit& Rider, FVector From, const FRealmPath& Path, const URealmCivilizationComponent& Civ)
{
	const auto* Registry = Rider.GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = Rider.GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Fog = Rider.GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	const uint8 Seat = Rider.GetOwnerSeat();
	const auto Visible = Registry->VisibleIds(Seat);
	for (const auto& Point : Path.Points)
	{
		const FVector Direction = (Point.Location - From).GetSafeNormal2D();
		double Nearest = FVector::Dist2D(From, Point.Location);
		uint32 First = 0;
		for (uint32 Id : Visible)
		{
			const auto* Target = Cast<ARealmUnit>(Registry->Find(Id));
			if (!Target || Target->GetOwnerSeat() == Seat || !Target->GetHealth() || Nav->IsAir(Id)
				|| Nav->GetLayer(Id) != Point.Layer || Civ.Cultivation.Retreating(Id) || !Fog->CanObserve(Seat, Id))
			{
				continue;
			}
			// Compare circle entry distances, so a glancing hit can trail a head-on contact.
			const FVector Offset = Target->GetActorLocation() - From;
			const double Along = Offset | Direction;
			const double ChordSquared = FMath::Square(Rider.GetPickRadius() + Target->GetPickRadius())
				- (Offset - Direction * Along).SizeSquared2D();
			if (ChordSquared < 0.)
			{
				continue;
			}
			const double HalfChord = FMath::Sqrt(ChordSquared);
			const double Entry = FMath::Max(0., Along - HalfChord);
			if (Along + HalfChord >= 0. && (Entry < Nearest || (Entry == Nearest && (!First || Id < First))))
			{
				First = Id;
				Nearest = Entry;
			}
		}
		if (First)
		{
			return First;
		}
		From = Point.Location;
	}
	return 0;
}
}

const FRealmGroundBurst* FRealmAbilityResolver::BurstFor(FName Unit)
{
	static const TMap<FName, FRealmGroundBurst> Bursts = {
		{TEXT("TAI_U15"), {TEXT("TAI_A15"), 1600, 240, 0, true, FRealmGroundBurst::EShape::Cone}},
		{TEXT("NGT_U15"), {TEXT("NGT_A15"), 1400, 185, 0, true, FRealmGroundBurst::EShape::Cone}},
		{TEXT("FED_U11"), {TEXT("FED_A11"), 200, 60, 0, true, FRealmGroundBurst::EShape::BombRun}},
		{TEXT("TAI_U08"), {TEXT("TAI_A08"), 500, 55, 0, true, FRealmGroundBurst::EShape::Rain}},
		{TEXT("ARC_U11"), {TEXT("ARC_A11"), 1000, 120, 0, true, FRealmGroundBurst::EShape::Cone}},
		{TEXT("TAI_U11"), {TEXT("TAI_A11"), 1000, 140, 0, true, FRealmGroundBurst::EShape::Line, 100}},
		{TEXT("NGT_U14"), {TEXT("NGT_A14"), 300, 85, 30, false}},
		{TEXT("EMR_U11"), {TEXT("EMR_A11"), 500, 130, 0, true}}
	};
	return Bursts.Find(Unit);
}

FName FRealmAbilityResolver::SelfSkillFor(FName Unit)
{
	if (Unit == TEXT("FED_U08"))
	{
		return TEXT("FED_A08");
	}
	if (const auto* Burst = BurstFor(Unit); Burst && !Burst->Directed())
	{
		return Burst->Skill;
	}
	if (const auto* Field = FieldFor(Unit))
	{
		return Field->Skill;
	}
	if (const auto* Mobile = MobileFor(Unit))
	{
		return Mobile->Skill;
	}
	const auto* Scout = ReconFor(Unit);
	return Scout ? Scout->Skill : NAME_None;
}

const FRealmAbilityResolver::FRecon* FRealmAbilityResolver::ReconFor(FName Unit)
{
	// A zero radius denotes personal concealment. Durations use the 20 Hz clock.
	static const TMap<FName, FRecon> Specs = {
		{TEXT("FED_U02"), {TEXT("FED_A02"), 1400, 120}},
		{TEXT("ARC_U02"), {TEXT("ARC_A02"), 1200, 160}},
		{TEXT("TAI_U02"), {TEXT("TAI_A02"), 1300, 140}},
		{TEXT("EMR_U02"), {TEXT("EMR_A02"), 1300, 160}},
		{TEXT("NGT_U02"), {TEXT("NGT_A02"), 1200, 180}},
		{TEXT("FED_U12"), {TEXT("FED_A12"), 0, 160}},
		{TEXT("TAI_U12"), {TEXT("TAI_A12"), 0, 200}},
		{TEXT("NGT_U12"), {TEXT("NGT_A12"), 0, 180}}
	};
	return Specs.Find(Unit);
}

int32 FRealmAbilityResolver::ReconSteps(uint32 Id) const
{
	const auto* State = Recon.Find(Id);
	return State ? FMath::Max<int64>(0, State->Until - Clock) : 0;
}

int32 FRealmAbilityResolver::ReconCooldown(uint32 Id) const
{
	const auto* State = Recon.Find(Id);
	return State ? FMath::Max<int64>(0, State->Ready - Clock) : 0;
}

int32 FRealmAbilityResolver::DetectionRadius(uint32 Id) const
{
	const auto* State = Recon.Find(Id);
	return State && State->Until > Clock ? State->Radius : 0;
}

void FRealmAbilityResolver::OnFire(uint32 Id)
{
	if (auto* State = Recon.Find(Id); State && !State->Radius)
	{
		State->Until = Clock;
	}
}

ERealmOrderResult FRealmAbilityResolver::TryActivate(FName AbilityId, const FRealmOrder& Order)
{
	using R = ERealmOrderResult;
	if (!Production.IsValid() || Order.UnitIds.Num() != 1 || Order.Kind != ERealmOrderKind::Ability
		|| AbilityId != Order.DefinitionId || Order.bAppend || Order.JobId || Order.bRepair)
	{
		return R::InvalidKind;
	}
	auto* World = Production->GetWorld();
	const uint32 Id = Order.UnitIds[0];
	auto* Unit = Cast<ARealmUnit>(World->GetSubsystem<URealmEntityRegistry>()->Find(Id));
	const auto* Spec = Unit ? ReconFor(Unit->GetDefinitionId()) : nullptr;
	const auto* Mobile = Unit ? MobileFor(Unit->GetDefinitionId()) : nullptr;
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Skill = Data ? Data->GetCatalog().GetAbilities().Find(AbilityId) : nullptr;
	const bool bEnemySkill = TargetsEnemyUnit(AbilityId);
	const bool bDirected = Unit && IsDirectedSkill(Unit->GetDefinitionId(), AbilityId);
	if (!Unit || !Skill || Skill->OwnerId != Unit->GetDefinitionId() || Unit->CombatSkillCooldown()
		|| (!bEnemySkill && !bDirected && SelfSkillFor(Unit->GetDefinitionId()) != AbilityId)
		|| Unit->StunSteps() || Unit->MobileCooldown() || ReconCooldown(Id) || !Unit->IsVisibleTo(Unit->GetOwnerSeat()))
	{
		return R::InvalidSource;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	if ((!bEnemySkill && Order.TargetEntityId) || (!bDirected && !Order.Destination.IsZero()) || Order.RoadLayer != Nav->GetLayer(Id))
	{
		return R::InvalidTarget;
	}
	const int32 Cooldown = FMath::RoundToInt(Skill->CooldownS * 20.f);
	if (AbilityId == TEXT("NGT_A11"))
	{
		const FVector Point = Order.Destination;
		const uint8 Seat = Unit->GetOwnerSeat();
		const auto* Beast = Data->GetCatalog().FindUnit(Unit->GetDefinitionId());
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		if (!Beast || Point.ContainsNaN() || !FMath::IsNearlyZero(Point.Z, .01)
			|| FVector::DistSquared2D(Point, Unit->GetActorLocation()) > FMath::Square(Beast->RangeCm)
			|| !Fog->Visible(Seat, Point, Order.RoadLayer))
		{
			return R::InvalidDestination;
		}
		if (const auto* Bay = Nav->Bay())
		{
			const auto Hit = Bay->TraceLayer(FRay(Point + FVector(0,0,2000), FVector::DownVector), Order.RoadLayer);
			if (!Hit.bHit || FRealmRoadGraph::LayerAt(Hit.Position, Hit.Layer) != Order.RoadLayer)
			{
				return R::InvalidDestination;
			}
		}
		if (const auto* Civ = Production->Civilization.Get(); Civ && Civ->Combat.IsValid())
		{
			// Capture witnesses before Nightfall reduces sight at the impact point.
			Civ->Combat->RecordCastHeading(*Unit, Point - Unit->GetActorLocation());
		}
		Nightfalls.Add({Point, Seat, Order.RoadLayer, Clock + NightfallDuration});
		Unit->StartCombatCooldown(Cooldown);
		Fog->RefreshCurrent();
		return R::Accepted;
	}
	if (const auto* Dash = DashFor(Unit->GetDefinitionId()))
	{
		const auto* Civ = Production->Civilization.Get();
		if (!Civ || !Civ->Combat.IsValid() || Unit->BindSteps())
		{
			return R::InvalidSource;
		}
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		const FVector Start = Unit->GetActorLocation();
		FVector Goal = Order.Destination;
		if (Goal.ContainsNaN() || !FMath::IsNearlyZero(Goal.Z, .01) || !Dash->InRange(Start, Goal))
		{
			return R::InvalidDestination;
		}
		if (const auto* Bay = Nav->Bay())
		{
			const auto Hit = Bay->TraceLayer(FRay(Goal + FVector(0,0,2000), FVector::DownVector), Order.RoadLayer);
			if (!Hit.bHit || FRealmRoadGraph::LayerAt(Hit.Position, Hit.Layer) != Order.RoadLayer)
			{
				return R::InvalidDestination;
			}
			Goal = Hit.Position;
		}
		FRealmPath Path;
		const uint8 Seat = Unit->GetOwnerSeat();
		if (!Fog->Visible(Seat, Goal, Order.RoadLayer) || !Nav->Blink(Id, Goal, Order.RoadLayer, Dash->RangeCm, &Path))
		{
			return R::InvalidDestination;
		}
		if (AbilityId == TEXT("TAI_A07"))
		{
			Unit->ArmSword();
		}
		else if (AbilityId == TEXT("NGT_A07"))
		{
			// Capture the witnesses before the landing refresh reveals the rider to new observers.
			Civ->Combat->RecordCastHeading(*Unit, Goal - Start);
			if (const uint32 First = FirstChargeContact(*Unit, Start, Path, *Civ))
			{
				Civ->Combat->ScheduleImpact(Seat, First, 45, Clock + 1);
			}
		}
		Unit->StartCombatCooldown(Cooldown);
		Fog->RefreshCurrent();
		return R::Accepted;
	}
	if (AbilityId == TEXT("FED_A08"))
	{
		if (!Unit->SiegeLocked())
		{
			World->GetSubsystem<URealmOrderRouter>()->Retire(Id);
		}
		Unit->ToggleSiege();
		Unit->StartCombatCooldown(Cooldown);
		return R::Accepted;
	}
	if (const auto* Burst = BurstFor(Unit->GetDefinitionId()))
	{
		FVector Forward = FVector::ZeroVector;
		if (bDirected)
		{
			const FVector Point = Order.Destination;
			if (Point.ContainsNaN() || !FMath::IsNearlyZero(Point.Z, .01)
				|| !World->GetSubsystem<URealmFogOfWarSubsystem>()->Visible(Unit->GetOwnerSeat(), Point, Order.RoadLayer))
			{
				return R::InvalidDestination;
			}
			if (const auto* Bay = Nav->Bay())
			{
				const auto Hit = Bay->TraceLayer(FRay(Point + FVector(0,0,2000), FVector::DownVector), Order.RoadLayer);
				if (!Hit.bHit || FRealmRoadGraph::LayerAt(Hit.Position, Hit.Layer) != Order.RoadLayer)
				{
					return R::InvalidDestination;
				}
			}
			Forward = (Point - Unit->GetActorLocation()).GetSafeNormal2D();
			if (Burst->Shape == FRealmGroundBurst::EShape::Rain)
			{
				const auto* Cannon = Data->GetCatalog().FindUnit(Unit->GetDefinitionId());
				if (!Cannon || !FRealmGroundBurst::InRainRange(Unit->GetActorLocation(), Point, Cannon->RangeCm))
				{
					return R::InvalidDestination;
				}
			}
			else if (Forward.IsZero())
			{
				return R::InvalidDestination;
			}
		}
		const auto* Civ = Production->Civilization.Get();
		if (!Civ || !Civ->Combat.IsValid())
		{
			return R::InvalidSource;
		}
		if (Burst->IsSalvo())
		{
			const FVector Base = Unit->GetActorLocation();
			auto& Run = Salvos.AddDefaulted_GetRef();
			Run.Area.Ability = AbilityId;
			Run.Area.Radius = Burst->Radius;
			Run.Area.Pulses = FRealmGroundBurst::SalvoCount;
			Run.Area.Center = Burst->ImpactPoint(Base, Order.Destination, 0);
			Run.Stride = Burst->ImpactPoint(Base, Order.Destination, 1) - Run.Area.Center;
			Run.Next = Clock + 1;
			Run.Damage = Burst->Damage;
			Run.Owner = Unit->GetOwnerSeat();
			Run.Layer = Order.RoadLayer;
		}
		else if (!Civ->Combat->GroundBurst(*Unit, *Burst, Forward))
		{
			return R::InvalidSource;
		}
		else if (AbilityId == TEXT("NGT_A15"))
		{
			auto& Ash = Salvos.AddDefaulted_GetRef();
			Ash.Area.Ability = AbilityId;
			Ash.Area.Center = Unit->GetActorLocation();
			Ash.Area.Center.Z = 0.;
			Ash.Area.Forward = Forward;
			Ash.Area.Radius = Burst->Radius;
			Ash.Area.Pulses = 5;
			Ash.Stride = FVector::ZeroVector;
			Ash.Interval = 20;
			Ash.Next = Clock + Ash.Interval;
			Ash.Damage = 20;
			Ash.Owner = Unit->GetOwnerSeat();
			Ash.Layer = Order.RoadLayer;
		}
		Unit->StartCombatCooldown(Cooldown);
		return R::Accepted;
	}
	if (const auto* Area = FieldFor(Unit->GetDefinitionId()))
	{
		FField Field{Id, Area->Effect, Area->Radius, Area->Duration, {}};
		// The roar and the electromagnetic pulse mark recipients at cast time.
		if (Area->Effect == Roar || Area->Effect == Jam)
		{
			const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
			const auto* Civ = Production->Civilization.Get();
			for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
			{
				if ((Seat == Unit->GetOwnerSeat()) != (Area->Effect == Roar))
				{
					continue;
				}
				for (uint32 Other : Registry->OwnedIds(Seat))
				{
					const auto* Target = Cast<ARealmUnit>(Registry->Find(Other));
					if (Target && Nav->GetLayer(Other) == Order.RoadLayer && !(Civ && Civ->Cultivation.Retreating(Other))
						&& FVector::DistSquared2D(Target->GetActorLocation(), Unit->GetActorLocation()) <= FMath::Square(Area->Radius))
					{
						Field.Marked.Add(Other);
					}
				}
			}
		}
		Fields.Add(MoveTemp(Field));
		Unit->StartCombatCooldown(Cooldown);
		return R::Accepted;
	}
	if (IsVolley(AbilityId))
	{
		const auto* Civ = Production->Civilization.Get();
		if (!Civ || !Civ->Combat.IsValid() || !Civ->Combat->StartVolley(*Unit, Order.TargetEntityId))
		{
			return R::InvalidTarget;
		}
		Unit->StartCombatCooldown(Cooldown);
		return R::Accepted;
	}
	if (bEnemySkill)
	{
		const uint32 Other = Order.TargetEntityId;
		auto* Target = Cast<ARealmUnit>(World->GetSubsystem<URealmEntityRegistry>()->Find(Other));
		const auto* Source = Data->GetCatalog().FindUnit(Unit->GetDefinitionId());
		const auto* Victim = Target ? Data->GetCatalog().FindUnit(Target->GetDefinitionId()) : nullptr;
		const bool bShatter = AbilityId == TEXT("NGT_A04");
		if (!Source || !Victim || Target->GetOwnerSeat() == Unit->GetOwnerSeat()
			|| (bShatter ? Victim->Armor != TEXT("重甲") || Nav->IsAir(Other) : !Nav->IsAir(Other))
			|| !World->GetSubsystem<URealmFogOfWarSubsystem>()->CanObserve(Unit->GetOwnerSeat(), Other)
			|| Nav->GetLayer(Other) != Order.RoadLayer
			|| FVector::DistSquared2D(Unit->GetActorLocation(), Target->GetActorLocation()) > FMath::Square(Source->RangeCm))
		{
			return R::InvalidTarget;
		}
		if (bShatter)
		{
			Target->ShatterArmor();
		}
		else
		{
			Target->SlowFlight(AbilityId == TEXT("TAI_A05"));
		}
		const auto* Civ = Production->Civilization.Get();
		if (Civ && Civ->Combat.IsValid())
		{
			Civ->Combat->RecordCastHeading(*Unit, Target->GetActorLocation() - Unit->GetActorLocation());
		}
		Unit->StartCombatCooldown(Cooldown);
		return R::Accepted;
	}
	if (Mobile)
	{
		Unit->StartMobileSkill(Mobile->Duration, Cooldown, Mobile->Shield);
		return R::Accepted;
	}
	if (!Spec)
	{
		return R::InvalidSource;
	}
	Recon.Add(Id, FReconState{Clock + Spec->Duration, Clock + Cooldown, Spec->Radius});
	// Recompute current contacts before the next targeting decision, without advancing time.
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	return R::Accepted;
}

FRealmAbilityResolver::FAreaUltimate FRealmAbilityResolver::AreaUltimate(FName Skill, const URealmProductionComponent& Lines, uint8 Seat)
{
	if (Skill == TEXT("FED_A17"))
	{
		return {1000, 1, 1800, false};
	}
	if (Skill == TEXT("ARC_A17"))
	{
		return {1200, Lines.HasTechnology(Seat, TEXT("ARC_T12")) ? 6 : 5, 320, false};
	}
	if (Skill == TEXT("TAI_A17"))
	{
		return {1000, 4, 380, true};
	}
	if (Skill == TEXT("EMR_A17"))
	{
		return {1500, Lines.HasTechnology(Seat, TEXT("EMR_T12")) ? 15 : 12, 0, false};
	}
	return {};
}

FName FRealmAbilityResolver::UltimateFor(FName Building)
{
	static const TMap<FName, FName> Skills = {
		{TEXT("FED_B12"), TEXT("FED_A17")}, {TEXT("ARC_B12"), TEXT("ARC_A17")},
		{TEXT("TAI_B12"), TEXT("TAI_A17")}, {TEXT("EMR_B12"), TEXT("EMR_A17")}
	};
	return Skills.FindRef(Building);
}

void FRealmAbilityResolver::Configure(URealmProductionComponent* Lines)
{
	Production = Lines;
	Started.Reset();
	Recon.Reset();
	Fields.Reset();
	Corrosion.Reset();
	Casts.Reset();
	Salvos.Reset();
	Nightfalls.Reset();
	Wards.Reset();
	Clock = 0;
}

void FRealmAbilityResolver::Register(ARealmBuilding* Site, bool bNew)
{
	if (Site && !UltimateFor(Site->GetDefinitionId()).IsNone())
	{
		// Construction broadcasts before the combat clock advances on this step.
		Started.FindOrAdd(Site->GetEntityId(), Clock + (bNew ? 1 : 0));
	}
}

int32 FRealmAbilityResolver::Remaining(uint32 Id) const
{
	const auto* Start = Started.Find(Id);
	if (!Start || !Production.IsValid())
	{
		return 0;
	}
	auto* World = Production->GetWorld();
	const auto* Site = World->GetSubsystem<URealmEntityRegistry>()->Find(Id);
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Skill = Data && Site ? Data->GetCatalog().GetAbilities().Find(UltimateFor(Site->GetDefinitionId())) : nullptr;
	if (!Skill)
	{
		return 0;
	}
	const int32 Duration = Skill->Id == TEXT("FED_A17") && Production->HasTechnology(Site->GetOwnerSeat(), TEXT("FED_T12"))
		? 3300 : FMath::RoundToInt(Skill->CooldownS * 20.f);
	return FMath::Clamp<int64>(*Start + Duration - Clock, 0, Duration);
}

ERealmOrderResult FRealmAbilityResolver::Launch(const FRealmOrder& Order, const ARealmBuilding& Source)
{
	using R = ERealmOrderResult;
	const uint32 Id = Source.GetEntityId();
	const uint8 Seat = Source.GetOwnerSeat();
	auto* World = Source.GetWorld();
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Skill = Data ? Data->GetCatalog().GetAbilities().Find(Order.DefinitionId) : nullptr;
	if (!Production.IsValid() || !Skill || Skill->OwnerId != Source.GetDefinitionId() || !Started.Contains(Id) || Remaining(Id))
	{
		return R::InvalidSource;
	}
	FVector Center = Order.Destination;
	if (Order.TargetEntityId || Order.bRepair || Order.JobId || Order.RoadLayer || Center.ContainsNaN() || !FMath::IsNearlyZero(Center.Z, .01))
	{
		return R::InvalidDestination;
	}
	if (const auto* Bay = World->GetSubsystem<URealmNavigationSubsystem>()->Bay())
	{
		const auto Hit = Bay->TraceLayer(FRay(Center + FVector(0,0,2000), FVector::DownVector), 0);
		if (!Hit.bHit || FRealmRoadGraph::LayerAt(Hit.Position, Hit.Layer) != 0)
		{
			return R::InvalidDestination;
		}
		Center = Hit.Position;
	}
	if (!World->GetSubsystem<URealmFogOfWarSubsystem>()->Visible(Seat, Center, 0))
	{
		return R::InvalidDestination;
	}
	const auto Effect = AreaUltimate(Skill->Id, *Production.Get(), Seat);
	if (!Effect.Pulses)
	{
		return R::InvalidSource;
	}
	const bool bHeal = Skill->Id == TEXT("EMR_A17");
	auto& Cast = Casts.AddDefaulted_GetRef();
	Cast.Area.Ability = Skill->Id;
	Cast.Area.Center = Center;
	Cast.Area.Radius = Effect.RadiusCm;
	Cast.Area.Pulses = Effect.Pulses;
	Cast.Damage = Effect.Damage;
	Cast.bHitsAir = Effect.bHitsAir;
	Cast.Owner = Seat;
	Cast.Next = Clock + (bHeal ? 20 : FMath::RoundToInt(Skill->TelegraphS * 20.f));
	Started.Add(Id, Clock);
	return R::Accepted;
}

bool FRealmAbilityResolver::InNightfall(uint8 Seat, FVector Position, uint8 Layer) const
{
	return Nightfalls.ContainsByPredicate([&](const FNightfall& Zone)
	{
		return Zone.Owner != Seat && Zone.Layer == Layer && Zone.Until > Clock
			&& FVector::DistSquared2D(Position, Zone.Center) <= FMath::Square(NightfallRadius);
	});
}

void FRealmAbilityResolver::AppendCues(uint8 Seat, TArray<FRealmAreaCue>& Out) const
{
	if ((!Nightfalls.IsEmpty() || !Salvos.IsEmpty()) && Production.IsValid())
	{
		const auto* Fog = Production->GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		for (const auto& Zone : Nightfalls)
		{
			if (Fog->Visible(Seat, Zone.Center, Zone.Layer))
			{
				auto& Cue = Out.AddDefaulted_GetRef();
				Cue.Ability = TEXT("NGT_A11");
				Cue.Center = Zone.Center;
				Cue.Radius = NightfallRadius;
				Cue.Steps = int32(Zone.Until - Clock);
			}
		}
		for (const auto& Run : Salvos)
		{
			if (Seat == Run.Owner || Fog->Visible(Seat, Run.Area.Center, Run.Layer))
			{
				auto& Cue = Out.Add_GetRef(Run.Area);
				Cue.Steps = int32(Run.Next - Clock) + (Cue.Pulses - 1) * Run.Interval;
			}
		}
	}
	for (const auto& Cast : Casts)
	{
		const bool bHeal = Cast.Area.Ability == TEXT("EMR_A17");
		if (!bHeal || Seat == Cast.Owner)
		{
			auto& Cue = Out.Add_GetRef(Cast.Area);
			Cue.Steps = int32(Cast.Next - Clock) + (bHeal ? (Cue.Pulses - 1) * 20 : 0);
		}
	}
}

void FRealmAbilityResolver::AdvanceSalvos(URealmCombatComponent& Combat, int64 Step)
{
	if (Salvos.IsEmpty() || !Production.IsValid())
	{
		return;
	}
	const auto* World = Production->GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Civ = Production->Civilization.Get();
	for (auto& Run : Salvos)
	{
		if (Step < Run.Next)
		{
			continue;
		}
		// The strike path is locked at launch. Resolve occupants again at each impact.
		const auto Shape = Run.Area.Forward.IsZero() ? FRealmGroundBurst::EShape::Circle : FRealmGroundBurst::EShape::Cone;
		const FRealmGroundBurst Region{Run.Area.Ability, Run.Area.Radius, Run.Damage, 0, true, Shape};
		for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
		{
			if (Seat == Run.Owner)
			{
				continue;
			}
			for (uint32 Id : Registry->OwnedIds(Seat))
			{
				const auto* Target = Registry->Find(Id);
				if (!Target || (!Target->IsA<ARealmUnit>() && !Target->IsA<ARealmBuilding>())
					|| Nav->IsAir(Id) || Nav->GetLayer(Id) != Run.Layer || (Civ && Civ->Cultivation.Retreating(Id))
					|| !Region.Contains(Target->GetActorLocation() - Run.Area.Center, Run.Area.Forward))
				{
					continue;
				}
				Combat.ScheduleImpact(Run.Owner, Id, Run.Damage, Step);
			}
		}
		--Run.Area.Pulses;
		Run.Area.Center += Run.Stride;
		Run.Next += Run.Interval;
	}
	Salvos.RemoveAll([](const FSalvo& Run) { return !Run.Area.Pulses; });
}

void FRealmAbilityResolver::AdvancePeriodic(URealmCombatComponent& Combat, int64 Step)
{
	if (!Production.IsValid() || (Fields.IsEmpty() && Corrosion.IsEmpty()))
	{
		return;
	}
	const auto* World = Production->GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Civ = Production->Civilization.Get();
	for (auto It = Corrosion.CreateIterator(); It; ++It)
	{
		auto& Status = It.Value();
		if (Step >= Status.Next)
		{
			Combat.ScheduleImpact(Status.Owner, It.Key(), 22, Step);
			Status.Next += 20;
		}
		if (Step >= Status.Until)
		{
			It.RemoveCurrent();
		}
	}
	for (const auto& Field : Fields)
	{
		if ((Field.Effect != Shelter && Field.Effect != Escort) || Field.Steps % 20 != 1)
		{
			continue;
		}
		const auto* Source = Registry->Find(Field.Source);
		if (!Source)
		{
			continue;
		}
		const bool bHeal = Field.Effect == Shelter;
		const uint8 Owner = Source->GetOwnerSeat();
		for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
		{
			if ((Seat == Owner) != bHeal)
			{
				continue;
			}
			for (uint32 Id : Registry->OwnedIds(Seat))
			{
				auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
				if (!Unit || (!bHeal && !Nav->IsAir(Id)) || Nav->GetLayer(Id) != Nav->GetLayer(Field.Source)
					|| (Civ && Civ->Cultivation.Retreating(Id))
					|| FVector::DistSquared2D(Source->GetActorLocation(), Unit->GetActorLocation()) > FMath::Square(Field.Radius))
				{
					continue;
				}
				if (bHeal)
				{
					Unit->RestoreHealth(22);
				}
				else
				{
					Combat.ScheduleImpact(Owner, Id, 45, Step);
				}
			}
		}
	}
}

void FRealmAbilityResolver::Corrode(uint32 Target, uint8 Owner)
{
	auto& Status = Corrosion.FindOrAdd(Target);
	Status.Owner = Owner;
	if (Status.Next <= Clock)
	{
		Status.Next = Clock + 20;
	}
	Status.Until = Clock + 120;
}

int32 FRealmAbilityResolver::CorrosionSteps(uint32 Target) const
{
	const auto* Status = Corrosion.Find(Target);
	return Status ? int32(Status->Until - Clock) : 0;
}

void FRealmAbilityResolver::Advance(URealmCombatComponent& Combat, int64 Step)
{
	Clock = Step;
	if (Nightfalls.RemoveAll([Step](const FNightfall& Zone) { return Zone.Until <= Step; }))
	{
		Combat.GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	}
	AdvancePeriodic(Combat, Step);
	AdvanceSalvos(Combat, Step);
	Wards.Reset();
	if (Casts.IsEmpty() || !Production.IsValid())
	{
		return;
	}
	auto* World = Production->GetWorld();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Civ = Production->Civilization.Get();
	for (auto& Event : Casts)
	{
		auto& Area = Event.Area;
		const bool bHeal = Area.Ability == TEXT("EMR_A17");
		if (!bHeal && Step < Event.Next)
		{
			continue;
		}
		for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
		{
			if ((Seat == Event.Owner) != bHeal)
			{
				continue;
			}
			for (uint32 Id : Registry->OwnedIds(Seat))
			{
				auto* Entity = Registry->Find(Id);
				auto* Unit = Cast<ARealmUnit>(Entity);
				auto* Site = Cast<ARealmBuilding>(Entity);
				if ((!Unit && !Site) || Nav->GetLayer(Id) != 0 || (Civ && Civ->Cultivation.Retreating(Id))
					|| FVector::DistSquared2D(Entity->GetActorLocation(), Area.Center) > FMath::Square(Area.Radius))
				{
					continue;
				}
				if (bHeal)
				{
					if (Unit)
					{
						Wards.Add(Id);
						if (Step == Event.Next)
						{
							Unit->RestoreHealth(60);
						}
					}
					continue;
				}
				if (!Event.bHitsAir && Nav->IsAir(Id))
				{
					continue;
				}
				int32 Damage = Event.Damage;
				if (Site && Site->GetDefinitionId().ToString().EndsWith(TEXT("_B01")))
				{
					auto& Used = Event.Spent.FindOrAdd(Id);
					Damage = FMath::Min(Damage, Site->GetMaxHealth() / 4 - Used);
					Used += Damage;
				}
				if (Damage > 0)
				{
					Combat.ScheduleImpact(Event.Owner, Id, Damage, Step);
				}
			}
		}
		if (Step == Event.Next)
		{
			--Area.Pulses;
			Event.Next += 20;
		}
	}
	Casts.RemoveAll([](const FCast& Item) { return Item.Area.Pulses == 0; });
}
