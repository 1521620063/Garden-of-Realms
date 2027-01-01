#include "Combat/RealmCombatComponent.h"
#include "Art/RealmCouncilVisual.h"
#include "Art/RealmCollectorVisual.h"
#include "Art/RealmPuppetVisual.h"
#include "Art/RealmPackTrainVisual.h"
#include "Art/RealmSoulCartVisual.h"
#include "Art/RealmFamiliarVisual.h"
#include "Art/RealmDiscipleVisual.h"
#include "Art/RealmTaixuInfantryVisual.h"
#include "Art/RealmSwordRiderVisual.h"
#include "Art/RealmSkyJunkVisual.h"
#include "Art/RealmSkyDragonVisual.h"
#include "Art/RealmRiflemanVisual.h"
#include "Art/RealmFactoryVisual.h"
#include "Art/RealmAerieVisual.h"
#include "Art/RealmColossusVisual.h"
#include "Art/RealmFixedWingVisual.h"
#include "Art/RealmOpticalMech.h"
#include "Art/RealmJammer.h"
#include "Art/RealmTaiyue.h"
#include "Art/RealmSkyCarrier.h"
#include "Art/RealmElfScoutVisual.h"
#include "Art/RealmEmeraldInfantryVisual.h"
#include "Art/RealmNightInfantryVisual.h"
#include "Art/RealmEmeraldMountVisual.h"
#include "Art/RealmEmeraldEliteVisual.h"
#include "Art/RealmWraithScoutVisual.h"
#include "Art/RealmArmoredBearVisual.h"
#include "Art/RealmTimberBeastVisual.h"
#include "Art/RealmSwordmasterVisual.h"
#include "Art/RealmBlackKnightVisual.h"
#include "Art/RealmNightmareVisual.h"
#include "Art/RealmNamePriestVisual.h"
#include "Art/RealmNameTowerVisual.h"
#include "Art/RealmMemoryGalleryVisual.h"
#include "Art/RealmBlackIronFoundryVisual.h"
#include "Art/RealmNightWingNestVisual.h"
#include "Art/RealmSoulSpireVisual.h"
#include "Art/RealmNetherSteleVisual.h"
#include "Art/RealmAncientTombVisual.h"
#include "Art/RealmSoulPalaceVisual.h"
#include "Art/RealmBoneWatchVisual.h"
#include "Art/RealmNightWingsVisual.h"
#include "Art/RealmNightVeilVisual.h"
#include "Art/RealmNightBoneVisual.h"
#include "Art/RealmCorrosionCartVisual.h"
#include "Art/RealmSwordCannonVisual.h"
#include "Art/RealmGolemVisual.h"
#include "Art/RealmPyromancerVisual.h"
#include "Art/RealmScholarVisual.h"
#include "Art/RealmStationVisual.h"
#include "Art/RealmRefineryVisual.h"
#include "Art/RealmWorkshopVisual.h"
#include "Art/RealmLifeSpringVisual.h"
#include "Art/RealmBarracksVisual.h"
#include "Art/RealmSpiritCircleVisual.h"
#include "Art/RealmBranchSanctumVisual.h"
#include "Art/RealmSwordWardVisual.h"
#include "Art/RealmVineTowerVisual.h"
#include "Art/RealmThunderArrayVisual.h"
#include "Art/RealmScriptureHallVisual.h"
#include "Art/RealmElderCouncilVisual.h"
#include "Art/RealmBeastPenVisual.h"
#include "Art/RealmEagleNestVisual.h"
#include "Art/RealmWindTreeVisual.h"
#include "Art/RealmMigrationCampVisual.h"
#include "Art/RealmAncientGroveVisual.h"
#include "Art/RealmWorldBloomVisual.h"
#include "Art/RealmSpiritForgeVisual.h"
#include "Art/RealmSwordPeakVisual.h"
#include "Art/RealmTribulationAltarVisual.h"
#include "Art/RealmHeavenShrineVisual.h"
#include "Art/RealmCampusVisual.h"
#include "Art/RealmArcaneTowerVisual.h"
#include "Art/RealmArcaneIndustryVisual.h"
#include "Art/RealmArcaneSkyVisual.h"
#include "Art/RealmArcaneGateVisual.h"
#include "Art/RealmObservatoryVisual.h"
#include "Art/RealmFusionVisual.h"
#include "Art/RealmSentryVisual.h"
#include "Art/RealmOutpostVisual.h"
#include "Art/RealmQuantumVisual.h"
#include "Art/RealmRelayVisual.h"
#include "Art/RealmSkyShieldVisual.h"
#include "Art/RealmAirbaseVisual.h"
#include "Art/RealmResearchLabVisual.h"
#include "Art/RealmSanctumVisual.h"
#include "Art/RealmScoutVisual.h"
#include "Art/RealmTrackedVisual.h"
#include "Commands/RealmPlayerController.h"

#include "Buildings/RealmBuilding.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmDamage.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmHarvestComponent.h"
#include "Economy/RealmEconomyComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

namespace
{
constexpr int32 AirDefenseInterval = 20;
constexpr int32 CanopyInterval = AirDefenseInterval * 3 / 4;

struct FWeapon
{
	FName Kind;
	FName Targets;
	int32 Damage = 0;
	int32 Cooldown = 0;
	double Range = 0.;
};

FWeapon WeaponFor(const FRealmCatalog& Data, FName Id)
{
	if (const auto* Unit = Data.GetUnits().Find(Id))
	{
		return {Unit->Weapon, Unit->Targets, Unit->Damage, FMath::RoundToInt(Unit->IntervalS * 20.f), Unit->RangeCm};
	}
	// B05 and B09 share the same profiles across all five civilizations.
	const FString Name = Id.ToString();
	if (Name.EndsWith(TEXT("_B05")))
	{
		return {TEXT("轻武"), TEXT("地"), 35, 20, 1700.};
	}
	if (Name.EndsWith(TEXT("_B09")))
	{
		return {TEXT("对空"), TEXT("空"), 55, AirDefenseInterval, 2300.};
	}
	return {};
}
}

void URealmCombatComponent::Configure(const URealmCatalogAsset* Data, URealmHarvestComponent* Seats,
	URealmProductionComponent* Lines, ARealmGameState* PublicState)
{
	if (State || !Data || !Seats || !Lines || !PublicState || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	Catalog = Data;
	Harvest = Seats;
	Production = Lines;
	State = PublicState;
	if (auto* Civ = Lines->Civilization.Get())
	{
		Civ->Combat = this;
		Civ->Elements.BindCombat(this);
		Civ->Cultivation.BindCombat(this);
	}
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		if (Registry->Find(Harvest->GetCore(Seat)))
		{
			State->Alive.Add(Seat);
			Reports.Add(Seat);
			for (uint32 Id : Registry->VisibleIds(Seat))
			{
				Arm(Registry->Find(Id));
			}
		}
	}
	Production->OnProduced.AddWeakLambda(this, [this](ARealmUnit* Recruit)
	{
		Arm(Recruit);
		++Reports.FindOrAdd(Recruit->GetOwnerSeat()).Produced;
	});
}

const FRealmBattleReport* URealmCombatComponent::Report(uint8 Seat) const
{
	return State && State->IsFinished() ? Reports.Find(Seat) : nullptr;
}

void URealmCombatComponent::Arm(ARealmEntity* Entity)
{
	const auto& Data = Catalog->GetCatalog();
	if (auto* Unit = Cast<ARealmUnit>(Entity))
	{
		if (const auto* Spec = Data.GetUnits().Find(Unit->GetDefinitionId()))
		{
			Unit->SetMaxHealth(Spec->Health);
		}
	}
	else if (auto* Building = Cast<ARealmBuilding>(Entity))
	{
		if (const auto* Spec = Data.GetBuildings().Find(Building->GetDefinitionId()))
		{
			Building->SetMaxHealth(Spec->Health);
		}
	}
}

bool URealmCombatComponent::ScheduleImpact(uint8 Seat, uint32 Target, int32 Damage, int64 Due)
{
	return QueueHit(Seat, Target, {Damage, NAME_None, NAME_None, 1., 0., true}, Due);
}

bool URealmCombatComponent::QueueHit(uint8 Seat, uint32 Target, const FRealmHit& Hit, int64 Due, uint32 Source, bool bStarSlow)
{
	if (!State || State->IsFinished() || !State->IsAlive(Seat) || Hit.Base <= 0 || Due <= State->Step())
	{
		return false;
	}
	const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target);
	if (!Victim || Victim->GetOwnerSeat() == Seat || !State->IsAlive(Victim->GetOwnerSeat()))
	{
		return false;
	}
	Impacts.Add({Seat, Source, Target, Hit, Due, bStarSlow});
	return true;
}

void URealmCombatComponent::RecordCastHeading(const ARealmEntity& Source, FVector Direction)
{
	if (!State || State->IsFinished())
	{
		return;
	}
	const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	uint8 Witnesses = 0;
	for (uint8 Viewer = 0; Viewer < MaxRealmSeats; ++Viewer)
	{
		if (State->IsAlive(Viewer) && Fog->CanObserve(Viewer, Source.GetEntityId()))
		{
			Witnesses |= 1u << Viewer;
		}
	}
	const auto Yaw = FRotator::ClampAxis(Direction.Rotation().Yaw);
	CastCues.Add({Source.GetEntityId(), State->Step(), uint16(FMath::RoundToInt(Yaw * 100.) % 36000 + 1), Witnesses});
}

uint16 URealmCombatComponent::VisibleCastHeading(uint32 Source, uint8 Seat) const
{
	const auto* Cue = CastCues.FindByPredicate([Source](const auto& Event) { return Event.Source == Source; });
	return Cue && Seat < MaxRealmSeats && (Cue->Witnesses & (1u << Seat)) ? Cue->Heading : 0;
}

bool URealmCombatComponent::GroundBurst(const ARealmEntity& Source, const FRealmGroundBurst& Burst, FVector Forward)
{
	const uint8 Seat = Source.GetOwnerSeat();
	if (!State || State->IsFinished() || !State->IsAlive(Seat))
	{
		return false;
	}
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const uint8 Layer = Nav->GetLayer(Source.GetEntityId());
	if ((Burst.Skill == TEXT("ARC_A11") && Source.GetDefinitionId() == TEXT("ARC_U11"))
		|| (Burst.Skill == TEXT("TAI_A11") && Source.GetDefinitionId() == TEXT("TAI_U11"))
		|| (Burst.Skill == TEXT("EMR_A11") && Source.GetDefinitionId() == TEXT("EMR_U11"))
		|| (Burst.Skill == TEXT("EMR_A14") && Source.GetDefinitionId() == TEXT("EMR_U14"))
		|| (Burst.Skill == TEXT("NGT_A14") && Source.GetDefinitionId() == TEXT("NGT_U14"))
		|| (Burst.Skill == TEXT("NGT_A15") && Source.GetDefinitionId() == TEXT("NGT_U15"))
		|| (Burst.Skill == TEXT("TAI_A15") && Source.GetDefinitionId() == TEXT("TAI_U15")))
	{
		RecordCastHeading(Source, Forward);
	}
	for (uint32 Id : Registry->VisibleIds(Seat))
	{
		auto* Target = Registry->Find(Id);
		auto* Unit = Cast<ARealmUnit>(Target);
		if (!Target || Target->GetOwnerSeat() == Seat || (!Unit && !(Burst.bHitBuildings && Target->IsA<ARealmBuilding>()))
			|| (!Burst.IsBreath() && Nav->IsAir(Id)) || Nav->GetLayer(Id) != Layer || !Fog->CanObserve(Seat, Id)
			|| (Production->Civilization.IsValid() && Production->Civilization->Cultivation.Retreating(Id))
			|| !Burst.Contains(Target->GetActorLocation() - Source.GetActorLocation(), Forward))
		{
			continue;
		}
		if (ScheduleImpact(Seat, Id, Burst.Damage, State->Step() + 1) && Unit)
		{
			if (Burst.StunSteps)
			{
				Unit->Stun(Burst.StunSteps);
			}
			if (Burst.Skill == TEXT("TAI_A15"))
			{
				Unit->ApplyCloudSlow();
			}
		}
	}
	return true;
}

bool URealmCombatComponent::Surrender(uint8 Seat)
{
	if (!State || State->IsFinished() || !State->IsAlive(Seat) || Surrenders.Contains(Seat))
	{
		return false;
	}
	Surrenders.Add(Seat);
	return true;
}

double URealmCombatComponent::WeaponReach(const ARealmEntity& Source, double Base) const
{
	const FName Definition = Source.GetDefinitionId();
	const auto* Research = Production->ResearchFor(Source.GetOwnerSeat());
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const bool bWoodland = Definition == TEXT("EMR_U03") && Production->Civilization.IsValid()
		&& Production->Civilization->InWoodland(Source.GetActorLocation(), Nav->GetLayer(Source.GetEntityId()));
	const auto* Unit = Cast<ARealmUnit>(&Source);
	return (Research ? Research->WeaponRange(Definition, Base, bWoodland) : Base)
		+ (Unit && Unit->Braced() ? ARealmUnit::SiegeBonusCm : 0.);
}

bool URealmCombatComponent::VolleyTarget(const ARealmUnit& Source, const ARealmEntity* Target, double Range) const
{
	const uint8 Seat = Source.GetOwnerSeat();
	if (!Target || Target->GetOwnerSeat() == Seat || !State->IsAlive(Target->GetOwnerSeat())
		|| (!Target->IsA<ARealmUnit>() && !Target->IsA<ARealmBuilding>()))
	{
		return false;
	}
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const uint32 Id = Target->GetEntityId();
	const auto* Civ = Production->Civilization.Get();
	return !Nav->IsAir(Id) && Nav->GetLayer(Id) == Nav->GetLayer(Source.GetEntityId())
		&& GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->CanObserve(Seat, Id)
		&& !(Civ && Civ->Cultivation.Retreating(Id))
		&& FVector::DistSquared2D(Source.GetActorLocation(), Target->GetActorLocation()) <= FMath::Square(Range);
}

bool URealmCombatComponent::StartVolley(ARealmUnit& Source, uint32 Target)
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Main = Registry->Find(Target);
	const uint32 Id = Source.GetEntityId();
	const uint8 Seat = Source.GetOwnerSeat();
	const auto Weapon = WeaponFor(Catalog->GetCatalog(), Source.GetDefinitionId());
	const double Range = WeaponReach(Source, Weapon.Range);
	if (!VolleyTarget(Source, Main, Range))
	{
		return false;
	}
	if (Source.GetDefinitionId() == TEXT("FED_U04"))
	{
		GetWorld()->GetSubsystem<URealmOrderRouter>()->Retire(Id);
		Source.BeginLock(Target);
		return true;
	}
	if (Source.GetDefinitionId() != TEXT("EMR_U03"))
	{
		return false;
	}
	uint32 Second = 0;
	double Best = FMath::Square(300.);
	for (uint32 Other : Registry->VisibleIds(Seat))
	{
		const auto* Candidate = Registry->Find(Other);
		if (Other == Target || !VolleyTarget(Source, Candidate, Range))
		{
			continue;
		}
		const double Distance = FVector::DistSquared2D(Main->GetActorLocation(), Candidate->GetActorLocation());
		if (Distance < Best || (Distance == Best && (!Second || Other < Second)))
		{
			Second = Other;
			Best = Distance;
		}
	}
	const FRealmHit Arrow{20, NAME_None, NAME_None, 1., 0., true};
	const int64 Due = State->Step() + 1;
	if (!QueueHit(Seat, Target, Arrow, Due, Id))
	{
		return false;
	}
	Shots.Add({Id, Target, Due});
	if (Second && QueueHit(Seat, Second, Arrow, Due, Id))
	{
		Shots.Add({Id, Second, Due});
	}
	Source.RecordCombat();
	return true;
}

void URealmCombatComponent::AdvanceLock(ARealmUnit& Source, int64 Step)
{
	const auto* Target = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Source.LockTarget);
	const auto Weapon = WeaponFor(Catalog->GetCatalog(), Source.GetDefinitionId());
	if (Source.StunSteps() || !Source.GetActorLocation().Equals(Source.LockOrigin, .01)
		|| !VolleyTarget(Source, Target, WeaponReach(Source, Weapon.Range)))
	{
		Source.CancelLock();
		return;
	}
	if (--Source.LockRemaining)
	{
		return;
	}
	const auto* Victim = Catalog->GetCatalog().FindUnit(Target->GetDefinitionId());
	const auto* Civ = Production->Civilization.Get();
	const bool bWeakened = Civ && (Civ->Abilities.FieldEffects(Source) & FRealmAbilityResolver::Wither);
	const FRealmHit Round{Weapon.Damage, Weapon.Kind, Victim ? Victim->Armor : FName(TEXT("建筑")), bWeakened ? .8 : 1.};
	const uint32 Id = Source.GetEntityId();
	if (QueueHit(Source.GetOwnerSeat(), Source.LockTarget, Round, Step, Id))
	{
		Shots.Add({Id, Source.LockTarget, Step});
		Source.RecordCombat();
	}
}

void URealmCombatComponent::Aim(ARealmEntity* Source, int64 Step, const TArray<ARealmEntity*>& Seen)
{
	using K = ERealmOrderKind;
	const auto& Data = Catalog->GetCatalog();
	const uint32 Id = Source->GetEntityId();
	auto* Shooter = Cast<ARealmUnit>(Source);
	if (Shooter && Shooter->StunSteps())
	{
		return;
	}
	const FName Definition = Source->GetDefinitionId();
	const auto Weapon = WeaponFor(Data, Definition);
	auto* Router = GetWorld()->GetSubsystem<URealmOrderRouter>();
	const auto& Queue = Router->GetQueue(Id);
	const K Kind = Queue.IsEmpty() ? K::Guard : Queue[0].Kind;
	if (Weapon.Damage <= 0 || Weapon.Cooldown <= 0)
	{
		if (Kind == K::Attack)
		{
			Router->Complete(Id);
		}
		return;
	}
	if (Kind == K::Move || Kind == K::Interact)
	{
		PulseTargets.Remove(Id);
		return;
	}
	const uint8 Seat = Source->GetOwnerSeat();
	const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const auto& Contacts = Fog->Contacts(Seat);
	const auto* Origin = Contacts.Find(Id);
	const uint8 SourceLayer = Origin ? Origin->Layer : Nav->GetLayer(Id);
	const uint32 Requested = Kind == K::Attack ? Queue[0].TargetEntityId : 0;
	ARealmEntity* Best = nullptr;
	const auto* Research = Production->ResearchFor(Seat);
	const double MaxDistance = FMath::Square(WeaponReach(*Source, Weapon.Range));
	double Distance = MaxDistance;
	const bool bDual = Shooter && Definition == TEXT("FED_U05") && !Shooter->CombatSkillCooldown();
	ARealmEntity* OtherAir = nullptr;
	double OtherDistance = MaxDistance;
	FName Armor;
	for (auto* Entity : Seen)
	{
		if ((!bDual && Requested && Requested != Entity->GetEntityId()) || Entity->GetOwnerSeat() == Seat
			|| !State->IsAlive(Entity->GetOwnerSeat()) || (!Requested && Entity->IsA<ARealmSoulLamp>()))
		{
			continue;
		}
		// A friendly spotter can see a different level without granting a shot through the deck.
		const uint32 TargetId = Entity->GetEntityId();
		const auto* Contact = Contacts.Find(TargetId);
		if ((Fog->Active() && (!Contact || Contact->bRemembered || Contact->Layer != SourceLayer))
			|| !FRealmRoadGraph::CanStrike(Nav->GetLayer(Id), Nav->GetLayer(TargetId)))
		{
			continue;
		}
		const auto* Unit = Data.GetUnits().Find(Entity->GetDefinitionId());
		const bool bAir = Unit && Unit->Movement == TEXT("空");
		if (bDual && Requested && TargetId != Requested && !bAir)
		{
			continue;
		}
		if (Weapon.Targets != TEXT("地空") && Weapon.Targets != (bAir ? TEXT("空") : TEXT("地")))
		{
			if (Requested)
			{
				PulseTargets.Remove(Id);
				Router->Complete(Id);
				return;
			}
			continue;
		}
		const double Range = FVector::DistSquared2D(Source->GetActorLocation(), Entity->GetActorLocation());
		if (bDual && Range <= MaxDistance && ((Requested && TargetId != Requested)
			|| (!Requested && Best && (Range > Distance || (Range == Distance && TargetId > Best->GetEntityId())))))
		{
			if (!OtherAir || Range < OtherDistance || (Range == OtherDistance && TargetId < OtherAir->GetEntityId()))
			{
				OtherAir = Entity;
				OtherDistance = Range;
			}
			continue;
		}
		if (Requested && TargetId != Requested)
		{
			continue;
		}
		if (Range > Distance)
		{
			if (Requested)
			{
				PulseTargets.Remove(Id);
				// Movement ran after the last fog sample. Never write an unobserved position into the order.
				Router->TrackAttack(Id, Contact ? Contact->Position : Entity->GetActorLocation(), false);
				return;
			}
			continue;
		}
		if (!Best || Range < Distance || Entity->GetEntityId() < Best->GetEntityId())
		{
			if (bDual && Best)
			{
				OtherAir = Best;
				OtherDistance = Distance;
			}
			Distance = Range;
			Best = Entity;
			Armor = Unit ? Unit->Armor : FName(TEXT("建筑"));
		}
	}
	if (Requested)
	{
		if (Best)
		{
			const auto* Contact = Contacts.Find(Best->GetEntityId());
			Router->TrackAttack(Id, Contact ? Contact->Position : Best->GetActorLocation(), true);
		}
		else
		{
			Router->TrackAttack(Id, {}, false);
		}
	}
	if (Kind == K::AttackMove)
	{
		Router->SetEngaged(Id, Best != nullptr);
	}
	if (Best && Production->Civilization.IsValid())
	{
		Production->Civilization->Cultivation.RecordEngagement(Id);
	}
	const bool bPulse = Definition == TEXT("FED_U03") && Research && Research->HasCompleted(TEXT("FED_T04"));
	const bool bFeather = Definition == TEXT("EMR_U05");
	if ((bPulse || bFeather) && (!Best || PulseTargets.FindRef(Id) != Best->GetEntityId()))
	{
		PulseTargets.Remove(Id);
	}
	if (!Best || Step < ReadyAt.FindRef(Id))
	{
		return;
	}
	uint8 Fields = 0;
	double Bonus = 1.;
	if (auto* Civ = Production->Civilization.Get())
	{
		Bonus = Civ->Cultivation.DamageFactor(Id);
		Fields = Shooter ? Civ->Abilities.FieldEffects(*Shooter) : 0;
		if (Fields & FRealmAbilityResolver::Wither)
		{
			Bonus *= .8;
		}
		if (Definition == TEXT("TAI_B05") && Research && Research->HasCompleted(TEXT("TAI_T08"))
			&& Civ->Cultivation.Formation(Id) != ERealmFormationKind::None)
		{
			Bonus *= 1.2;
		}
		if (Definition == TEXT("TAI_B09") && Research && Research->HasCompleted(TEXT("TAI_T09"))
			&& Civ->MovementRate(*Best) < 1.)
		{
			Bonus *= 1.25;
		}
	}
	if (bPulse && PulseTargets.Contains(Id))
	{
		Bonus *= 1.12;
	}
	if (Definition == TEXT("FED_U06") && Armor == TEXT("重甲") && Research && Research->HasCompleted(TEXT("FED_T05")))
	{
		Bonus *= 1.15;
	}
	if (Definition == TEXT("NGT_U03") && CastChecked<ARealmUnit>(Source)->InShieldWall()
		&& Research && Research->HasCompleted(TEXT("NGT_T04")))
	{
		Bonus *= 1.12;
	}
	if (Definition == TEXT("NGT_U14") && Best->IsA<ARealmBuilding>() && Research && Research->HasCompleted(TEXT("NGT_T06")))
	{
		Bonus *= 1.25;
	}
	const bool bStarSlow = Definition == TEXT("ARC_B09") && Research && Research->HasCompleted(TEXT("ARC_T09"));
	FRealmHit Hit{Weapon.Damage, Weapon.Kind, Armor, Bonus};
	if (Shooter && Shooter->SwordArmed())
	{
		Hit.Bonus *= 2.;
	}
	if (Shooter && Shooter->RushArmed())
	{
		Hit.ExtraDamage = 35;
	}
	const auto* Spec = Shooter && !Shooter->CombatSkillCooldown() ? Data.FindUnit(Definition) : nullptr;
	const auto* Passive = Spec ? Data.GetAbilities().Find(Spec->AbilityId) : nullptr;
	const int32 Cooldown = Passive && Passive->OwnerId == Definition ? FMath::RoundToInt(Passive->CooldownS * 20.f) : 0;
	const bool bCharged = Cooldown && Definition == TEXT("FED_U06") && Shooter->ChargeSteps() >= 60;
	const bool bPierce = Cooldown && bFeather && PulseTargets.Contains(Id);
	const bool bSplinter = Cooldown && Definition == TEXT("EMR_U08") && Best->IsA<ARealmBuilding>();
	if (bCharged)
	{
		Hit.Bonus *= 1.25;
	}
	if (bPierce || bSplinter)
	{
		Hit.ExtraDamage = bPierce ? 24 : 95;
	}
	if (QueueHit(Seat, Best->GetEntityId(), Hit, Step, Id, bStarSlow))
	{
		if (Shooter)
		{
			if (bCharged || bPierce || bSplinter)
			{
				Shooter->StartCombatCooldown(Cooldown);
				if (bCharged)
				{
					Shooter->Discharge();
				}
			}
			if (Shooter->RushArmed())
			{
				Shooter->SpendRush();
			}
			if (Shooter->SwordArmed())
			{
				Shooter->SpendSword();
			}
			Shooter->RecordCombat();
		}
		if (bPulse || bFeather)
		{
			PulseTargets.Add(Id, Best->GetEntityId());
		}
		auto* Civ = Production->Civilization.Get();
		if (Civ)
		{
			Civ->OnFire(Id);
		}
		const auto* Site = Cast<ARealmBuilding>(Source);
		int32 Interval = Civ && Site ? Civ->Power.ShotInterval(Id, Weapon.Cooldown) : Weapon.Cooldown;
		if (Site && Site->GetCanopySteps())
		{
			Interval = CanopyInterval;
		}
		if (Shooter && Shooter->MobileSteps())
		{
			if (const auto* Skill = FRealmAbilityResolver::MobileFor(Definition); Skill && Skill->IntervalReduction)
			{
				Interval = FMath::Max(1, FMath::RoundToInt(Interval * (100 - Skill->IntervalReduction) / 100.f));
			}
		}
		if (Fields & FRealmAbilityResolver::Jam)
		{
			Interval = FMath::RoundToInt(Interval * 1.25);
		}
		ReadyAt.Add(Id, Step + Interval);
		Shots.Add({Id, Best->GetEntityId(), Step});
		if (bDual && OtherAir && Cooldown)
		{
			const FRealmHit Secondary{Weapon.Damage, Weapon.Kind, TEXT("航空"), Bonus * .5};
			if (QueueHit(Seat, OtherAir->GetEntityId(), Secondary, Step, Id))
			{
				Shots.Add({Id, OtherAir->GetEntityId(), Step});
				Shooter->StartCombatCooldown(Cooldown);
			}
		}
	}
}

void URealmCombatComponent::RemoveEntity(ARealmEntity* Entity)
{
	if (auto* Visual = Entity->FindComponentByClass<URealmSanctumVisual>())
	{
		Visual->Extinguish();
	}
	if (auto* Visual = Entity->FindComponentByClass<URealmStationVisual>())
	{
		Visual->Extinguish();
	}
	if (auto* Visual = Entity->FindComponentByClass<URealmCouncilVisual>())
	{
		Visual->Extinguish();
	}
	const uint32 Id = Entity->GetEntityId();
	ReadyAt.Remove(Id);
	PulseTargets.Remove(Id);
	GetWorld()->GetSubsystem<URealmOrderRouter>()->Retire(Id);
	Production->LoseFacility(Id);
	if (auto* Civ = Production->Civilization.Get())
	{
		Civ->Abilities.Remove(Id);
		Civ->Power.Remove(Id);
		Civ->Elements.Remove(Id);
		Civ->Cultivation.OnEntityRemoved(Id);
		Civ->Workshops.Remove(Id);
		Civ->Support.Remove(Id);
		Civ->Souls.Remove(*Entity);
	}
	Entity->Destroy();
}

void URealmCombatComponent::ResolveStep(int64 Step)
{
	if (!State || State->IsFinished() || Step != State->Step() + 1)
	{
		return;
	}
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	Shots.RemoveAll([Step](const auto& Shot) { return Step - Shot.Step >= 4; });
	CastCues.RemoveAll([Step](const auto& Cue) { return Step - Cue.Step >= 6; });
	if (auto* Civ = Production->Civilization.Get())
	{
		Civ->Abilities.Advance(*this, Step);
	}
	// Expire effects for every seat before any weapon checks the target's status.
	TArray<uint32> Owned[MaxRealmSeats];
	TArray<ARealmUnit*> Soldiers[MaxRealmSeats];
	TArray<ARealmUnit*> Guards;
	TArray<ARealmUnit*> EffectTimers;
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	for (uint8 Seat : State->Alive)
	{
		Owned[Seat] = Registry->OwnedIds(Seat);
		for (uint32 Id : Owned[Seat])
		{
			auto* Entity = Registry->Find(Id);
			if (auto* Unit = Cast<ARealmUnit>(Entity))
			{
				Unit->AdvanceDefenses();
				if (Unit->LockSteps())
				{
					AdvanceLock(*Unit, Step);
				}
				if (Unit->BindSteps() || Unit->RuneSteps() || Unit->RunesArmed() || Unit->ArmorBreakSteps() || Unit->ShatterSteps()
					|| Unit->BeastCooldown() || Unit->StunSteps() || Unit->MobileCooldown())
				{
					EffectTimers.Add(Unit);
				}
				if (Unit->GetDefinitionId() == TEXT("NGT_U03"))
				{
					Soldiers[Seat].Add(Unit);
				}
				if (Unit->GuardCooldown())
				{
					Guards.Add(Unit);
				}
			}
			else if (auto* Site = Cast<ARealmBuilding>(Entity))
			{
				Site->AdvanceCanopy();
			}
		}
		for (auto* Soldier : Soldiers[Seat])
		{
			Soldier->UpdateShieldWall(Soldiers[Seat], *Nav);
		}
	}
	for (uint8 Seat : State->Alive)
	{
		TArray<ARealmEntity*> Seen;
		for (uint32 Id : Registry->VisibleIds(Seat))
		{
			if (ARealmEntity* Entity = Registry->Find(Id))
			{
				Seen.Add(Entity);
			}
		}
		// Include concealed shooters and settle simultaneous shots in stable ID order,
		// independent of slots reused by the registry. Earlier scheduled impacts stay first.
		Owned[Seat].Sort();
		for (uint32 Id : Owned[Seat])
		{
			auto* Entity = Registry->Find(Id);
			if (Entity && (!Production->Civilization.IsValid() || !Production->Civilization->Cultivation.Retreating(Id)))
			{
				const auto* Spec = Catalog->GetCatalog().FindUnit(Entity->GetDefinitionId());
				if (Spec ? Spec->HasWeapon() : Entity->IsA<ARealmBuilding>())
				{
					Aim(Entity, Step, Seen);
				}
			}
		}
	}

	// Collect all confirmed hits before retiring any source or changing an active seat.
	TMap<uint32, int32> Damage;
	TMap<uint32, uint8> Lethal;
	for (const auto& Impact : Impacts)
	{
		if (Impact.Due == Step)
		{
			FRealmHit Hit = Impact.Hit;
			auto* Target = Registry->Find(Impact.Target);
			auto* Unit = Cast<ARealmUnit>(Target);
			if (const auto* Victim = Target)
			{
				const auto* Research = Production->ResearchFor(Victim->GetOwnerSeat());
				if (Victim->GetDefinitionId() == TEXT("ARC_B04") && Hit.Weapon == TEXT("攻城")
					&& Research && Research->HasCompleted(TEXT("ARC_T08")))
				{
					Hit.Reduction = .2;
				}
				if (Victim->GetDefinitionId() == TEXT("NGT_U01") && Research && Harvest->FullLoad(Impact.Target))
				{
					Hit.Reduction = Research->HasCompleted(TEXT("NGT_T01")) ? .2 : .1;
				}
				if (auto* Civ = Production->Civilization.Get())
				{
					if (Civ->Cultivation.Retreating(Impact.Target))
					{
						continue;
					}
					if (Civ->RootSteps(Impact.Target))
					{
						Hit.Reduction = Research && Research->HasCompleted(TEXT("EMR_T07")) ? .45 : .35;
					}
					if (Civ->Abilities.Protected(Impact.Target))
					{
						Hit.Bonus *= .8;
					}
					Civ->Cultivation.RecordEngagement(Impact.Target);
					Hit.Bonus *= 1. - Civ->Cultivation.Reduction(Impact.Target);
					if (Unit)
					{
						const uint8 Effects = Civ->Abilities.FieldEffects(*Unit);
						Hit.Bonus *= Effects & FRealmAbilityResolver::Law ? .88 : 1.;
						Hit.Bonus *= Effects & FRealmAbilityResolver::Roar ? .85 : 1.;
					}
				}
			}
			if (Unit && Unit->InShieldWall())
			{
				Hit.Reduction = .1;
			}
			if (Unit && Unit->RuneSteps())
			{
				Hit.Reduction = .2;
			}
			if (Unit && Unit->MobileSteps())
			{
				if (const auto* Mobile = FRealmAbilityResolver::MobileFor(Unit->GetDefinitionId()))
				{
					Hit.Bonus *= 1. - Mobile->Reduction * .01;
				}
			}
			if (Unit && Unit->ArmorBreakSteps())
			{
				Hit.Bonus *= 1.15;
			}
			if (Unit && Unit->ShatterSteps() && !Hit.bFixed && Hit.Weapon == TEXT("穿甲"))
			{
				Hit.Bonus *= 1.2;
			}
			const int32 Applied = FRealmDamage::Resolve(Hit);
			if (!Applied)
			{
				continue;
			}
#if WITH_DEV_AUTOMATION_TESTS
			if (Target && Target->GetOwnerSeat() != Impact.Seat)
			{
				OnTestHit.Broadcast(Step, Impact.Seat, *Target, Applied);
			}
#endif
			if (Impact.Source && Target && Target->IsA<ARealmBuilding>() && Production->Civilization.IsValid())
			{
				auto* Catapult = Cast<ARealmUnit>(Registry->Find(Impact.Source));
				if (Catapult && Catapult->GetDefinitionId() == TEXT("NGT_U08") && !Catapult->CombatSkillCooldown())
				{
					const auto* Skill = Catalog->GetCatalog().GetAbilities().Find(TEXT("NGT_A08"));
					if (Skill && Skill->OwnerId == Catapult->GetDefinitionId())
					{
						Production->Civilization->Abilities.Corrode(Impact.Target, Impact.Seat);
						Catapult->StartCombatCooldown(FMath::RoundToInt(Skill->CooldownS * 20.f));
					}
				}
			}
			if (Unit && Unit->RunesArmed())
			{
				Unit->TriggerRunes(Production->HasTechnology(Unit->GetOwnerSeat(), TEXT("ARC_T05")));
			}
			if (Unit && Impact.Source && Nav->IsAir(Impact.Target))
			{
				auto* Archer = Cast<ARealmUnit>(Registry->Find(Impact.Source));
				if (Archer && Archer->GetDefinitionId() == TEXT("ARC_U10") && !Archer->CombatSkillCooldown())
				{
					const auto* Gust = Catalog->GetCatalog().GetAbilities().Find(TEXT("ARC_A10"));
					if (Gust && Gust->OwnerId == Archer->GetDefinitionId())
					{
						Unit->ApplyStarSlow();
						Archer->StartCombatCooldown(FMath::RoundToInt(Gust->CooldownS * 20.f));
					}
				}
			}
			if (Unit && Impact.bStarSlow)
			{
				Unit->ApplyStarSlow();
			}
			auto& Total = Damage.FindOrAdd(Impact.Target);
			Total = FMath::Min(Total, MAX_int32 - Applied) + Applied;
			// Credit the first confirmed hit that takes cumulative damage across remaining HP.
			if (!Lethal.Contains(Impact.Target))
			{
				const auto* Site = Cast<ARealmBuilding>(Target);
				if ((Unit && Total >= int64(Unit->GetHealth()) + Unit->GetShield()) || (Site && Total >= Site->GetHealth()))
				{
					Lethal.Add(Impact.Target, Impact.Seat);
					// Only direct attacks carry a source. A spire can target aircraft only.
					auto* Spire = Impact.Source && Unit ? Cast<ARealmBuilding>(Registry->Find(Impact.Source)) : nullptr;
					if (Spire && Spire->GetDefinitionId() == TEXT("NGT_B09") && Production->HasTechnology(Impact.Seat, TEXT("NGT_T09")))
					{
						Spire->RefreshCanopy();
						ReadyAt.Add(Impact.Source, Step + CanopyInterval);
					}
				}
			}
		}
	}
	TSet<uint32> Dead;
	for (const auto& Pair : Damage)
	{
		auto* Entity = Registry->Find(Pair.Key);
		if (auto* Unit = Cast<ARealmUnit>(Entity))
		{
			Unit->ApplyDamagePoints(Pair.Value);
			if (Unit->GetHealth() == 0)
			{
				Dead.Add(Pair.Key);
			}
		}
		else if (Entity && Entity->IsA<ARealmSoulLamp>() && Pair.Value > 0)
		{
			Dead.Add(Pair.Key);
		}
		else if (auto* Building = Cast<ARealmBuilding>(Entity))
		{
			Building->ApplyDamagePoints(Pair.Value);
			if (Building->GetHealth() == 0)
			{
				Dead.Add(Pair.Key);
			}
		}
	}
	for (auto* Unit : EffectTimers)
	{
		Unit->FinishEffectStep();
	}
	if (auto* Civ = Production->Civilization.Get())
	{
		Civ->Abilities.FinishFields();
	}
	for (auto* Unit : Guards)
	{
		Unit->AdvanceBlackGuard();
	}
	// Damage uses the wall at the start of the volley. Observers see survivors only.
	for (uint8 Seat : State->Alive)
	{
		if (Soldiers[Seat].ContainsByPredicate([](const auto* Soldier) { return !Soldier->GetHealth(); }))
		{
			for (auto* Soldier : Soldiers[Seat])
			{
				Soldier->UpdateShieldWall(Soldiers[Seat], *Nav);
			}
		}
	}
	// Elimination cleanup is not a combat kill.
	for (uint32 Id : Dead)
	{
		const auto* Victim = Registry->Find(Id);
		if (Victim->IsA<ARealmSoulLamp>())
		{
			continue;
		}
		auto& Attacker = Reports.FindChecked(Lethal.FindChecked(Id));
		auto& Defender = Reports.FindChecked(Victim->GetOwnerSeat());
		if (Victim->IsA<ARealmUnit>())
		{
			++Attacker.UnitsDestroyed;
			++Defender.UnitsLost;
		}
		else
		{
			++Attacker.BuildingsDestroyed;
			++Defender.BuildingsLost;
		}
	}
	TSet<uint8> Lost = MoveTemp(Surrenders);
	for (uint8 Seat : State->Alive)
	{
		const uint32 Core = Harvest->GetCore(Seat);
		if (!Registry->Find(Core) || Dead.Contains(Core))
		{
			Lost.Add(Seat);
		}
	}
	auto& Construction = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	for (uint8 Seat : Lost)
	{
		Construction.LoseSeat(Seat);
		if (auto* Civ = Production->Civilization.Get())
		{
			Civ->Elements.LoseSeat(Seat);
			Civ->Souls.LoseSeat(Seat);
			Civ->Abilities.LoseSeat(Seat);
		}
		for (uint32 Id : Registry->OwnedIds(Seat))
		{
			if (Registry->Find(Id)->GetOwnerSeat() == Seat)
			{
				Dead.Add(Id);
			}
		}
	}
	if (auto* Civ = Production->Civilization.Get())
	{
		Civ->AdvanceRoots(Dead);
		auto Casualties = Dead.Array();
		Casualties.Sort();
		for (uint32 Id : Casualties)
		{
			const auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
			if (Unit && !Lost.Contains(Unit->GetOwnerSeat()))
			{
				Civ->Souls.Drop(*Unit);
			}
		}
	}
	// Only witnesses can finish their attack order on a kill. Other seats retain the last sighting.
	if (!Dead.IsEmpty())
	{
		auto* Router = GetWorld()->GetSubsystem<URealmOrderRouter>();
		for (uint32 Id : Router->ActiveIds())
		{
			const auto& Orders = Router->GetQueue(Id);
			if (!Orders.IsEmpty() && Orders[0].Kind == ERealmOrderKind::Attack && Dead.Contains(Orders[0].TargetEntityId))
			{
				const auto* Victim = Registry->Find(Orders[0].TargetEntityId);
				if (Victim && Victim->IsVisibleTo(Registry->Find(Id)->GetOwnerSeat()))
				{
					Router->Complete(Id);
				}
			}
		}
	}
	for (uint32 Id : Dead)
	{
		if (auto* Entity = Registry->Find(Id))
		{
			const FName Definition = Entity->GetDefinitionId();
			if (Lethal.Contains(Id) && (Definition == TEXT("FED_U02") || Definition == TEXT("FED_U03") || Definition == TEXT("FED_U06")
				|| Definition == TEXT("FED_U04") || Definition == TEXT("FED_U05") || Definition == TEXT("FED_U07")
				|| Definition == TEXT("FED_U09") || Definition == TEXT("FED_U10") || Definition == TEXT("FED_U11")
				|| Definition == TEXT("FED_U12") || Definition == TEXT("FED_U13") || Definition == TEXT("FED_U14")
				|| Definition == TEXT("FED_U15") || Definition == TEXT("FED_B02") || Definition == TEXT("FED_B03") || Definition == TEXT("FED_B04") || Definition == TEXT("FED_B05") || Definition == TEXT("FED_B11") || Definition == TEXT("FED_B12")
				|| Definition == TEXT("FED_B10") || Definition == TEXT("FED_B09") || Definition == TEXT("FED_B08") || Definition == TEXT("FED_B06")
				|| Definition == TEXT("NGT_U01") || Definition == TEXT("NGT_U02") || Definition == TEXT("NGT_U03") || Definition == TEXT("NGT_U04")
				|| Definition == TEXT("NGT_U05") || Definition == TEXT("NGT_U06") || Definition == TEXT("NGT_U07") || Definition == TEXT("NGT_U08")
				|| Definition == TEXT("NGT_U09") || Definition == TEXT("NGT_U10") || Definition == TEXT("NGT_U11")
				|| Definition == TEXT("NGT_U12") || Definition == TEXT("NGT_U13") || Definition == TEXT("NGT_U14") || Definition == TEXT("NGT_U15")
				|| Definition == TEXT("NGT_B02") || Definition == TEXT("NGT_B03") || Definition == TEXT("NGT_B04") || Definition == TEXT("NGT_B05") || Definition == TEXT("NGT_B06") || Definition == TEXT("NGT_B07") || Definition == TEXT("NGT_B08") || Definition == TEXT("NGT_B09")
				|| Definition == TEXT("NGT_B10")
				|| Definition == TEXT("NGT_B11")
				|| Definition == TEXT("NGT_B12")
				|| Definition == TEXT("EMR_B02") || Definition == TEXT("EMR_B03") || Definition == TEXT("EMR_B04") || Definition == TEXT("EMR_B05") || Definition == TEXT("EMR_B06")
				|| Definition == TEXT("EMR_B07") || Definition == TEXT("EMR_B08") || Definition == TEXT("EMR_B09") || Definition == TEXT("EMR_B10") || Definition == TEXT("EMR_B11") || Definition == TEXT("EMR_B12")
				|| Definition == TEXT("EMR_U01") || Definition == TEXT("EMR_U02") || Definition == TEXT("EMR_U06") || Definition == TEXT("EMR_U08")
				|| Definition == TEXT("EMR_U03") || Definition == TEXT("EMR_U04") || Definition == TEXT("EMR_U05")
				|| Definition == TEXT("EMR_U07") || Definition == TEXT("EMR_U10") || Definition == TEXT("EMR_U11")
				|| Definition == TEXT("EMR_U12") || Definition == TEXT("EMR_U13") || Definition == TEXT("EMR_U14") || Definition == TEXT("EMR_U15")
				|| Definition == TEXT("TAI_U01") || Definition == TEXT("TAI_U02")
				|| Definition == TEXT("TAI_U03") || Definition == TEXT("TAI_U04") || Definition == TEXT("TAI_U05")
				|| Definition == TEXT("TAI_U06") || Definition == TEXT("TAI_U08") || Definition == TEXT("TAI_U11") || Definition == TEXT("TAI_U15")
				|| Definition == TEXT("TAI_U07") || Definition == TEXT("TAI_U10") || Definition == TEXT("TAI_U09")
				|| Definition == TEXT("TAI_U12") || Definition == TEXT("TAI_U13") || Definition == TEXT("TAI_U14")
				|| Definition == TEXT("TAI_B02") || Definition == TEXT("TAI_B03") || Definition == TEXT("TAI_B04") || Definition == TEXT("TAI_B05")
				|| Definition == TEXT("TAI_B06") || Definition == TEXT("TAI_B07") || Definition == TEXT("TAI_B08") || Definition == TEXT("TAI_B09")
				|| Definition == TEXT("TAI_B10") || Definition == TEXT("TAI_B11") || Definition == TEXT("TAI_B12")
				|| Definition == TEXT("FED_U08") || Definition == TEXT("ARC_U01") || Definition == TEXT("ARC_U02")
				|| Definition == TEXT("ARC_U03") || Definition == TEXT("ARC_U04") || Definition == TEXT("ARC_U05")
				|| Definition == TEXT("ARC_U06") || Definition == TEXT("ARC_U07")
				|| Definition == TEXT("ARC_U08") || Definition == TEXT("ARC_U09")
				|| Definition == TEXT("ARC_U10") || Definition == TEXT("ARC_U11")
				|| Definition == TEXT("ARC_U12") || Definition == TEXT("ARC_U13")
				|| Definition == TEXT("ARC_B02") || Definition == TEXT("ARC_B03")
				|| Definition == TEXT("ARC_B04") || Definition == TEXT("ARC_B05")
				|| Definition == TEXT("ARC_B06") || Definition == TEXT("ARC_B07")
				|| Definition == TEXT("ARC_B08") || Definition == TEXT("ARC_B09")
				|| Definition == TEXT("ARC_B10") || Definition == TEXT("ARC_B11") || Definition == TEXT("ARC_B12")
				|| Definition == TEXT("ARC_U14") || Definition == TEXT("ARC_U15")))
			{
				for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
				{
					auto* Player = Cast<ARealmPlayerController>(It->Get());
					if (Player && !Player->IsLocalController() && Entity->IsVisibleTo(Player->GetSeatId()))
					{
						Player->RecordVehicleLoss(Id);
					}
				}
				if (auto* Scholar = Entity->FindComponentByClass<URealmScholarVisual>())
				{
					Scholar->Wreck();
				}
				if (auto* Mage = Entity->FindComponentByClass<URealmPyromancerVisual>())
				{
					Mage->Wreck();
				}
				if (auto* Golem = Entity->FindComponentByClass<URealmGolemVisual>())
				{
					Golem->Wreck();
				}
				if (auto* Cannon = Entity->FindComponentByClass<URealmSwordCannonVisual>())
				{
					Cannon->Wreck();
				}
				if (auto* Swordmaster = Entity->FindComponentByClass<URealmSwordmasterVisual>())
				{
					Swordmaster->Wreck();
				}
				if (auto* Nightmare = Entity->FindComponentByClass<URealmNightmareVisual>())
				{
					Nightmare->Wreck();
				}
				if (auto* NamePriest = Entity->FindComponentByClass<URealmNamePriestVisual>())
				{
					NamePriest->Wreck();
				}
				if (auto* NightWings = Entity->FindComponentByClass<URealmNightWingsVisual>())
				{
					NightWings->Wreck();
				}
				if (auto* NightVeil = Entity->FindComponentByClass<URealmNightVeilVisual>())
				{
					NightVeil->Wreck();
				}
				if (auto* NightBone = Entity->FindComponentByClass<URealmNightBoneVisual>())
				{
					NightBone->Wreck();
				}
				if (auto* BlackKnight = Entity->FindComponentByClass<URealmBlackKnightVisual>())
				{
					BlackKnight->Wreck();
				}
				if (auto* CorrosionCart = Entity->FindComponentByClass<URealmCorrosionCartVisual>())
				{
					CorrosionCart->Wreck();
				}
				if (auto* Scout = Entity->FindComponentByClass<URealmElfScoutVisual>())
				{
					Scout->Wreck();
				}
				if (auto* Infantry = Entity->FindComponentByClass<URealmNightInfantryVisual>())
				{
					Infantry->Wreck();
				}
				if (auto* Infantry = Entity->FindComponentByClass<URealmEmeraldInfantryVisual>())
				{
					Infantry->Wreck();
				}
				if (auto* Mount = Entity->FindComponentByClass<URealmEmeraldMountVisual>())
				{
					Mount->Wreck();
				}
				if (auto* Elite = Entity->FindComponentByClass<URealmEmeraldEliteVisual>())
				{
					Elite->Wreck();
				}
				if (auto* Scout = Entity->FindComponentByClass<URealmWraithScoutVisual>())
				{
					Scout->Wreck();
				}
				if (auto* Bear = Entity->FindComponentByClass<URealmArmoredBearVisual>())
				{
					Bear->Wreck();
				}
				if (auto* Beast = Entity->FindComponentByClass<URealmTimberBeastVisual>())
				{
					Beast->Wreck();
				}
				if (auto* ResearchLab = Entity->FindComponentByClass<URealmResearchLabVisual>())
				{
					ResearchLab->Wreck();
				}
				if (auto* Airbase = Entity->FindComponentByClass<URealmAirbaseVisual>())
				{
					Airbase->Wreck();
				}
				if (auto* SkyShield = Entity->FindComponentByClass<URealmSkyShieldVisual>())
				{
					SkyShield->Wreck();
				}
				if (auto* Outpost = Entity->FindComponentByClass<URealmOutpostVisual>())
				{
					Outpost->Wreck();
				}
				if (auto* Quantum = Entity->FindComponentByClass<URealmQuantumVisual>())
				{
					Quantum->Wreck();
				}
				if (auto* Relay = Entity->FindComponentByClass<URealmRelayVisual>())
				{
					Relay->Wreck();
				}
				if (auto* Sentry = Entity->FindComponentByClass<URealmSentryVisual>())
				{
					Sentry->Wreck();
				}
				if (auto* Fusion = Entity->FindComponentByClass<URealmFusionVisual>())
				{
					Fusion->Wreck();
				}
				if (auto* Sky = Entity->FindComponentByClass<URealmArcaneSkyVisual>())
				{
					Sky->Wreck();
				}
				if (auto* Observatory = Entity->FindComponentByClass<URealmObservatoryVisual>())
				{
					Observatory->Wreck();
				}
				if (auto* Gate = Entity->FindComponentByClass<URealmArcaneGateVisual>())
				{
					Gate->Wreck();
				}
				if (auto* Industry = Entity->FindComponentByClass<URealmArcaneIndustryVisual>())
				{
					Industry->Wreck();
				}
				if (auto* Tower = Entity->FindComponentByClass<URealmArcaneTowerVisual>())
				{
					Tower->Wreck();
				}
				if (auto* Campus = Entity->FindComponentByClass<URealmCampusVisual>())
				{
					Campus->Wreck();
				}
				if (auto* Circle = Entity->FindComponentByClass<URealmSpiritCircleVisual>())
				{
					Circle->Wreck();
				}
				if (auto* Branch = Entity->FindComponentByClass<URealmBranchSanctumVisual>())
				{
					Branch->Wreck();
				}
				if (auto* Ward = Entity->FindComponentByClass<URealmSwordWardVisual>())
				{
					Ward->Wreck();
				}
				if (auto* Tower = Entity->FindComponentByClass<URealmVineTowerVisual>())
				{
					Tower->Wreck();
				}
				if (auto* Thunder = Entity->FindComponentByClass<URealmThunderArrayVisual>())
				{
					Thunder->Wreck();
				}
				if (auto* Hall = Entity->FindComponentByClass<URealmScriptureHallVisual>())
				{
					Hall->Wreck();
				}
				if (auto* Elders = Entity->FindComponentByClass<URealmElderCouncilVisual>())
				{
					Elders->Wreck();
				}
				if (auto* Pen = Entity->FindComponentByClass<URealmBeastPenVisual>())
				{
					Pen->Wreck();
				}
				if (auto* Nest = Entity->FindComponentByClass<URealmEagleNestVisual>())
				{
					Nest->Wreck();
				}
				if (auto* Wind = Entity->FindComponentByClass<URealmWindTreeVisual>())
				{
					Wind->Wreck();
				}
				if (auto* Camp = Entity->FindComponentByClass<URealmMigrationCampVisual>())
				{
					Camp->Wreck();
				}
				if (auto* Grove = Entity->FindComponentByClass<URealmAncientGroveVisual>())
				{
					Grove->Wreck();
				}
				if (auto* Bloom = Entity->FindComponentByClass<URealmWorldBloomVisual>())
				{
					Bloom->Wreck();
				}
				if (auto* Forge = Entity->FindComponentByClass<URealmSpiritForgeVisual>())
				{
					Forge->Wreck();
				}
				if (auto* Peak = Entity->FindComponentByClass<URealmSwordPeakVisual>())
				{
					Peak->Wreck();
				}
				if (auto* Altar = Entity->FindComponentByClass<URealmTribulationAltarVisual>())
				{
					Altar->Wreck();
				}
				if (auto* Shrine = Entity->FindComponentByClass<URealmHeavenShrineVisual>())
				{
					Shrine->Wreck();
				}
				if (auto* NameTower = Entity->FindComponentByClass<URealmNameTowerVisual>())
				{
					NameTower->Wreck();
				}
				if (auto* MemoryGallery = Entity->FindComponentByClass<URealmMemoryGalleryVisual>())
				{
					MemoryGallery->Wreck();
				}
				if (auto* BlackIronFoundry = Entity->FindComponentByClass<URealmBlackIronFoundryVisual>())
				{
					BlackIronFoundry->Wreck();
				}
				if (auto* NightWingNest = Entity->FindComponentByClass<URealmNightWingNestVisual>())
				{
					NightWingNest->Wreck();
				}
				if (auto* SoulSpire = Entity->FindComponentByClass<URealmSoulSpireVisual>())
				{
					SoulSpire->Wreck();
				}
				if (auto* NetherStele = Entity->FindComponentByClass<URealmNetherSteleVisual>())
				{
					NetherStele->Wreck();
				}
				if (auto* AncientTomb = Entity->FindComponentByClass<URealmAncientTombVisual>())
				{
					AncientTomb->Wreck();
				}
				if (auto* SoulPalace = Entity->FindComponentByClass<URealmSoulPalaceVisual>())
				{
					SoulPalace->Wreck();
				}
				if (auto* BoneWatch = Entity->FindComponentByClass<URealmBoneWatchVisual>())
				{
					BoneWatch->Wreck();
				}
				if (auto* Barracks = Entity->FindComponentByClass<URealmBarracksVisual>())
				{
					Barracks->Wreck();
				}
				if (auto* Refinery = Entity->FindComponentByClass<URealmRefineryVisual>())
				{
					Refinery->Wreck();
				}
				if (auto* Workshop = Entity->FindComponentByClass<URealmWorkshopVisual>())
				{
					Workshop->Wreck();
				}
				if (auto* LifeSpring = Entity->FindComponentByClass<URealmLifeSpringVisual>())
				{
					LifeSpring->Wreck();
				}
				if (auto* Ship = Entity->FindComponentByClass<URealmSkyCarrier>())
				{
					Ship->Wreck();
				}
				if (auto* Taiyue = Entity->FindComponentByClass<URealmTaiyue>())
				{
					Taiyue->Wreck();
				}
				if (auto* Jammer = Entity->FindComponentByClass<URealmJammer>())
				{
					Jammer->Wreck();
				}
				if (auto* Mech = Entity->FindComponentByClass<URealmOpticalMech>())
				{
					Mech->Wreck();
				}
				if (auto* Aerie = Entity->FindComponentByClass<URealmAerieVisual>())
				{
					Aerie->Wreck();
				}
				if (auto* Colossus = Entity->FindComponentByClass<URealmColossusVisual>())
				{
					Colossus->Wreck();
				}
				if (auto* Wing = Entity->FindComponentByClass<URealmFixedWingVisual>())
				{
					Wing->Wreck();
				}
				if (auto* Drone = Entity->FindComponentByClass<URealmDroneHull>())
				{
					Drone->Wreck();
				}
				if (auto* Rifleman = Entity->FindComponentByClass<URealmRiflemanVisual>())
				{
					Rifleman->Wreck();
				}
				if (auto* Ship = Entity->FindComponentByClass<URealmSkyJunkVisual>())
				{
					Ship->Wreck();
				}
				if (auto* Dragon = Entity->FindComponentByClass<URealmSkyDragonVisual>())
				{
					Dragon->Wreck();
				}
				if (auto* Rider = Entity->FindComponentByClass<URealmSwordRiderVisual>())
				{
					Rider->Wreck();
				}
				if (auto* Infantry = Entity->FindComponentByClass<URealmTaixuInfantryVisual>())
				{
					Infantry->Wreck();
				}
				if (auto* Disciple = Entity->FindComponentByClass<URealmDiscipleVisual>())
				{
					Disciple->Wreck();
				}
				if (auto* Familiar = Entity->FindComponentByClass<URealmFamiliarVisual>())
				{
					Familiar->Wreck();
				}
				if (auto* Train = Entity->FindComponentByClass<URealmPackTrainVisual>())
				{
					Train->Wreck();
				}
				if (auto* Cart = Entity->FindComponentByClass<URealmSoulCartVisual>())
				{
					Cart->Wreck();
				}
				if (auto* Puppet = Entity->FindComponentByClass<URealmPuppetVisual>())
				{
					Puppet->Wreck();
				}
				if (auto* Collector = Entity->FindComponentByClass<URealmCollectorVisual>())
				{
					Collector->Wreck();
				}
				if (auto* Scout = Entity->FindComponentByClass<URealmScoutVisual>())
				{
					Scout->Wreck();
				}
				if (auto* Tank = Entity->FindComponentByClass<URealmTrackedVisual>())
				{
					Tank->Wreck();
				}
			}
			RemoveEntity(Entity);
		}
	}
	Impacts.RemoveAll([&](const auto& Hit) { return Hit.Due <= Step || Lost.Contains(Hit.Seat) || Dead.Contains(Hit.Target); });
	State->FinalizeStep(Step, Lost);
	if (State->IsFinished())
	{
		for (auto& Pair : Reports)
		{
			const auto* Wallet = Harvest->GetEconomy(Pair.Key);
			Pair.Value.Income = Wallet->GetIncome();
			Pair.Value.Collected = Wallet->GetCollected();
			Pair.Value.CoreIncome = Wallet->GetCoreIncome();
			Pair.Value.Refunded = Wallet->GetRefunded();
			Pair.Value.bFullHistory = Wallet->HasFullHistory();
			Pair.Value.Age = Production->Age(Pair.Key);
			Pair.Value.Studies = Production->Studies(Pair.Key);
		}
		Impacts.Reset();
		Shots.Reset();
		CastCues.Reset();
		Production->EndMatch();
		Construction.EndMatch();
		GetWorld()->GetSubsystem<URealmOrderRouter>()->EndMatch();
		GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Freeze();
	}
}
