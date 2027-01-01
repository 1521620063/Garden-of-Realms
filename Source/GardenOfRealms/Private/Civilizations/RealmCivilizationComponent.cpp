#include "Civilizations/RealmCivilizationComponent.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmFactionProfile.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmHarvestComponent.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Units/RealmUnit.h"

URealmCivilizationComponent::URealmCivilizationComponent()
{
	static ConstructorHelpers::FObjectFinder<URealmFactionProfile> Profile(TEXT("/Game/Civilizations/Federation/DA_FED.DA_FED"));
	Federation = Profile.Object;
	static ConstructorHelpers::FObjectFinder<URealmFactionProfile> Court(TEXT("/Game/Civilizations/Emerald/DA_EMR.DA_EMR"));
	Emerald = Court.Object;
	static ConstructorHelpers::FObjectFinder<URealmFactionProfile> Council(TEXT("/Game/Civilizations/Arcane/DA_ARC.DA_ARC"));
	Arcane = Council.Object;
	static ConstructorHelpers::FObjectFinder<URealmFactionProfile> Alliance(TEXT("/Game/Civilizations/Taixu/DA_TAI.DA_TAI"));
	Taixu = Alliance.Object;
	static ConstructorHelpers::FObjectFinder<URealmFactionProfile> Empire(TEXT("/Game/Civilizations/EternalNight/DA_NGT.DA_NGT"));
	EternalNight = Empire.Object;
}

void URealmCivilizationComponent::Configure(URealmHarvestComponent* Economy, URealmProductionComponent* Lines)
{
	if (bConfigured || !Economy || !Lines || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	bConfigured = true;
	Harvest = Economy;
	Production = Lines;
	Abilities.Configure(Lines);
	Support.Configure(Economy);
	Elements.Configure(Lines);
	Souls.Configure(Lines);
	Cultivation.Configure(Lines, nullptr);
	GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.AddWeakLambda(this,
		[this](ARealmBuilding* Site)
		{
			Support.RegisterSpring(Site);
			Elements.RegisterTower(Site);
			Souls.RegisterSite(Site, true);
			Abilities.Register(Site, true);
		});
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		for (uint32 Id : Registry->VisibleIds(Seat))
		{
			WatchHunter(Cast<ARealmUnit>(Registry->Find(Id)));
			auto* Site = Cast<ARealmBuilding>(Registry->Find(Id));
			Support.RegisterSpring(Site);
			Elements.RegisterTower(Site);
			Souls.RegisterSite(Site, false);
			Abilities.Register(Site, false);
		}
	}
	Lines->OnProduced.AddUObject(this, &URealmCivilizationComponent::WatchHunter);
	Power.Configure(Economy, Lines);
	Workshops.Configure(Economy, Lines);
	GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization = this;
	GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->BeforeProduction.AddUObject(this, &URealmCivilizationComponent::AdvanceOneStep);
	Lines->Civilization = this;
	GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.Civilization = this;
}

void URealmCivilizationComponent::AdvanceOneStep()
{
	Support.AdvanceOneStep();
	Power.AdvanceOneStep();
	Souls.AdvanceOneStep();
	Cultivation.AdvanceOneStep();
	Elements.AdvanceOneStep();
	Workshops.AdvanceOneStep();
	UpdateAmbushes();
}

void URealmCivilizationComponent::AddWoodland(FVector Center, FVector Direction)
{
	if (!Direction.IsNearlyZero() && !Center.ContainsNaN() && !Direction.ContainsNaN())
	{
		Woods.Add({Center, Direction.GetSafeNormal2D()});
	}
}

double URealmCivilizationComponent::MovementRate(const ARealmEntity& Unit) const
{
	const auto* Actor = Cast<ARealmUnit>(&Unit);
	if (RootSteps(Unit.GetEntityId()) > 0 || (Actor && (Actor->BindSteps() || Actor->StunSteps() || Actor->SiegeLocked())))
	{
		return 0.;
	}
	const uint8 Fields = Actor ? Abilities.FieldEffects(*Actor) : 0;
	const double Surface = Elements.MovementRate(Unit) * (Actor ? 1. - Actor->AirSlowPercent() * .01 : 1.)
		* (Actor && Actor->CloudSteps() ? .8 : 1.)
		* (Fields & FRealmAbilityResolver::Vines ? .5 : 1.) * (Fields & FRealmAbilityResolver::Rebuild ? .7 : 1.);
	if (Actor && Actor->MobileSteps())
	{
		if (const auto* Mobile = FRealmAbilityResolver::MobileFor(Unit.GetDefinitionId()))
		{
			return Surface * (1. + Mobile->SpeedBonus * .01);
		}
	}
	if (Actor && Actor->RushSteps())
	{
		return Surface * 1.3;
	}
	if (Workshops.Find(Unit.GetEntityId()))
	{
		return .8 * Surface;
	}
	if (!URealmHarvestComponent::CanHarvest(Unit.GetDefinitionId()) || !Harvest.IsValid() || !Production.IsValid())
	{
		return Surface;
	}
	const uint8 Seat = Unit.GetOwnerSeat();
	const int32 Cargo = Harvest->Cargo(Unit.GetEntityId());
	const auto* Research = Production->ResearchFor(Seat);
	if (!Cargo && Production->HasTechnology(Seat, TEXT("FED_T01")))
	{
		return Surface * 1.15;
	}
	if (Cargo && Unit.GetDefinitionId() == TEXT("TAI_U01"))
	{
		const auto& Queue = GetWorld()->GetSubsystem<URealmOrderRouter>()->GetQueue(Unit.GetEntityId());
		if (!Queue.IsEmpty() && Queue[0].Kind == ERealmOrderKind::Interact)
		{
			return Surface * (Production->HasTechnology(Seat, TEXT("TAI_T01")) ? 1.2 : 1.1);
		}
	}
	if (Research && Research->HasCompleted(TEXT("ARC_T02")) && Harvest->FullLoad(Unit.GetEntityId()))
	{
		return Surface * 1.2;
	}
	if (Unit.GetDefinitionId() == TEXT("EMR_U01"))
	{
		for (const auto& Zone : Woods)
		{
			const FVector D = Unit.GetActorLocation() - Zone.Center;
			if (FMath::Abs(D.Z) < 1. && FMath::Abs(D | Zone.Direction) <= 2000.
				&& FMath::Abs((D ^ Zone.Direction).Z) <= 400.)
			{
				return Surface * (Production->HasTechnology(Unit.GetOwnerSeat(), TEXT("EMR_T01")) ? 1.25 : 1.15);
			}
		}
	}
	return Surface;
}

void URealmCivilizationComponent::WatchHunter(ARealmUnit* Unit)
{
	if (Unit && Unit->GetDefinitionId() == TEXT("EMR_U12"))
	{
		Hunters.Add(Unit->GetEntityId(), FAmbush{Unit->GetActorLocation()});
	}
}

void URealmCivilizationComponent::OnFire(uint32 Id)
{
	Abilities.OnFire(Id);
	if (auto* Hunter = Hunters.Find(Id))
	{
		Hunter->Cooldown = 160;
		Hunter->Still = 0;
		GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->SetConcealed(Id, false);
	}
}

bool URealmCivilizationComponent::InWoodland(FVector Point, uint8 Layer) const
{
	return Layer == 0 && Woods.ContainsByPredicate([Point](const FWoodland& Zone)
	{
		return FMath::Abs(Point.Z - Zone.Center.Z) < 1. && FVector::DistSquared2D(Point, Zone.Center) <= FMath::Square(750.);
	});
}

void URealmCivilizationComponent::UpdateAmbushes()
{
	auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (auto It = Hunters.CreateIterator(); It; ++It)
	{
		const auto* Unit = Registry->Find(It.Key());
		if (!Unit)
		{
			Fog->SetConcealed(It.Key(), false);
			It.RemoveCurrent();
			continue;
		}
		auto& Hunter = It.Value();
		const FVector Point = Unit->GetActorLocation();
		const bool bStill = Point.Equals(Hunter.Previous, .01)
			&& InWoodland(Point, GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(It.Key()));
		Hunter.Previous = Point;
		Hunter.Cooldown = FMath::Max(0, Hunter.Cooldown - 1);
		Hunter.Still = bStill ? FMath::Min(60, Hunter.Still + 1) : 0;
		Fog->SetConcealed(It.Key(), Hunter.Still == 60 && Hunter.Cooldown == 0);
	}
}

int32 URealmCivilizationComponent::RootSteps(uint32 Id) const
{
	const auto* Root = Roots.Find(Id);
	return Root ? Root->Remaining : 0;
}

bool URealmCivilizationComponent::HasAbilityOrder(FName Skill) const
{
	for (const auto* Profile : {Federation.Get(), Arcane.Get(), Taixu.Get(), Emerald.Get(), EternalNight.Get()})
	{
		if (Profile && Profile->Orders.Contains(Skill))
		{
			return true;
		}
	}
	return false;
}

int32 URealmCivilizationComponent::AbilityCooldown(const ARealmEntity& Source) const
{
	const FName Type = Source.GetDefinitionId();
	const uint32 Id = Source.GetEntityId();
	if (Type == TEXT("FED_B04"))
	{
		return Power.Cooldown(Id);
	}
	if (Type == TEXT("FED_B07"))
	{
		return Power.Switching(Id);
	}
	if (Type == TEXT("NGT_B12") || Type == TEXT("NGT_U09") || Type == TEXT("NGT_B04"))
	{
		return Souls.Cooldown(Id);
	}
	if (const auto* Unit = Cast<ARealmUnit>(&Source))
	{
		if (Type == TEXT("EMR_U04"))
		{
			return RootCooldown(Id);
		}
		if (Type == TEXT("EMR_U07") || Type == TEXT("EMR_U14"))
		{
			return Unit->BeastCooldown();
		}
		if (Type == TEXT("NGT_U06"))
		{
			return Unit->GuardCooldown();
		}
		if (Type == TEXT("TAI_U09"))
		{
			return Support.Cooldown(Id);
		}
		if (Type == TEXT("TAI_U03") || Type == TEXT("TAI_U04") || Type == TEXT("TAI_U13"))
		{
			return Cultivation.Cooldown(Id);
		}
		if (FRealmAbilityResolver::ReconFor(Type))
		{
			return Abilities.ReconCooldown(Id);
		}
		return FMath::Max3<int32>(Unit->CombatSkillCooldown(), Unit->MobileCooldown(), Elements.Cooldown(Id));
	}
	return FRealmAbilityResolver::UltimateFor(Type).IsNone() ? 0 : Abilities.Remaining(Id);
}

int32 URealmCivilizationComponent::RootCooldown(uint32 Id) const
{
	const auto* Root = Roots.Find(Id);
	return Root ? Root->Cooldown : 0;
}

void URealmCivilizationComponent::AdvanceRoots(const TSet<uint32>& Dead)
{
	// Both movement and damage must see all 120 protected steps.
	for (auto It = Roots.CreateIterator(); It; ++It)
	{
		auto& Root = It.Value();
		Root.Remaining = FMath::Max(0, Root.Remaining - 1);
		if (Dead.Contains(It.Key()) || --Root.Cooldown <= 0)
		{
			It.RemoveCurrent();
		}
	}
}

ERealmOrderResult URealmCivilizationComponent::ApplyOrder(const FRealmOrder& Order)
{
	using R = ERealmOrderResult;
	if (!bConfigured || Order.UnitIds.Num() != 1 || Order.Kind != ERealmOrderKind::Ability || Order.bAppend)
	{
		return R::InvalidKind;
	}
	const uint32 Id = Order.UnitIds[0];
	auto* Source = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id);
	auto* Caster = Cast<ARealmUnit>(Source);
	if (Caster && Caster->StunSteps())
	{
		return R::InvalidSource;
	}
	if (Caster && !Order.DefinitionId.IsNone() && (FRealmAbilityResolver::TargetsEnemyUnit(Order.DefinitionId)
		|| FRealmAbilityResolver::IsDirectedSkill(Caster->GetDefinitionId(), Order.DefinitionId)
		|| FRealmAbilityResolver::SelfSkillFor(Caster->GetDefinitionId()) == Order.DefinitionId))
	{
		return HasAbilityOrder(Order.DefinitionId) && Combat.IsValid() && !Cultivation.Retreating(Id)
			? Abilities.TryActivate(Order.DefinitionId, Order) : R::InvalidSource;
	}
	if (Source && FRealmFieldSupport::AbilityFor(Source->GetDefinitionId()) == Order.DefinitionId && !Order.DefinitionId.IsNone())
	{
		const auto* Profile = Order.DefinitionId == TEXT("FED_A09") ? Federation.Get() :
			Order.DefinitionId == TEXT("ARC_A09") ? Arcane.Get() : Taixu.Get();
		return Profile && Profile->Orders.Contains(Order.DefinitionId) ? Support.ApplyOrder(Order, *Source) : R::InvalidSource;
	}
	if (Source && !Order.DefinitionId.IsNone() && Order.DefinitionId == FRealmAbilityResolver::UltimateFor(Source->GetDefinitionId()))
	{
		const auto* Site = Cast<ARealmBuilding>(Source);
		const auto* Profile = Order.DefinitionId == TEXT("FED_A17") ? Federation.Get() : Order.DefinitionId == TEXT("ARC_A17")
			? Arcane.Get() : Order.DefinitionId == TEXT("TAI_A17") ? Taixu.Get() : Emerald.Get();
		return Site && Combat.IsValid() && Profile && Profile->Orders.Contains(Order.DefinitionId)
			? Abilities.Launch(Order, *Site) : R::InvalidSource;
	}
	if (Source && EternalNight && EternalNight->Orders.Contains(Order.DefinitionId))
	{
		if (Order.DefinitionId == TEXT("NGT_A06"))
		{
			const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
			const auto* Skill = Data ? Data->GetCatalog().GetAbilities().Find(Order.DefinitionId) : nullptr;
			auto* Knight = Cast<ARealmUnit>(Source);
			if (!Skill || !Knight || Knight->GetDefinitionId() != Skill->OwnerId || Knight->GuardCooldown())
			{
				return R::InvalidSource;
			}
			if (Order.TargetEntityId || Order.bRepair || Order.JobId || !Order.Destination.IsZero()
				|| Order.RoadLayer != GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(Id))
			{
				return R::InvalidTarget;
			}
			Knight->StartBlackGuard(Production->HasTechnology(Knight->GetOwnerSeat(), TEXT("NGT_T05")), FMath::RoundToInt(Skill->CooldownS * 20.f));
			return R::Accepted;
		}
		if (Order.DefinitionId == TEXT("NGT_A09"))
		{
			// Collection destroys the ground lamp. Remember its bearing but publish it only after acceptance.
			const auto* Lamp = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Order.TargetEntityId);
			const FVector Direction = Lamp ? Lamp->GetActorLocation() - Source->GetActorLocation() : FVector::ZeroVector;
			const auto Result = Souls.ApplyOrder(Order, *Source);
			if (Result == R::Accepted && Combat.IsValid())
			{
				Combat->RecordCastHeading(*Source, Direction);
			}
			return Result;
		}
		return Souls.ApplyOrder(Order, *Source);
	}
	if (Source && Arcane && Arcane->Orders.Contains(Order.DefinitionId))
	{
		return Elements.CastOrder(Order, *Source);
	}
	if (Source && Taixu && Taixu->Orders.Contains(Order.DefinitionId))
	{
		return Cultivation.ApplyOrder(Order, *Source);
	}
	if (Caster && Emerald && Emerald->Orders.Contains(Order.DefinitionId)
		&& (Order.DefinitionId == TEXT("EMR_A07") || Order.DefinitionId == TEXT("EMR_A14")))
	{
		const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		const auto* Skill = Data ? Data->GetCatalog().GetAbilities().Find(Order.DefinitionId) : nullptr;
		if (!Skill || Caster->GetDefinitionId() != Skill->OwnerId || Caster->BeastCooldown() || !Combat.IsValid())
		{
			return R::InvalidSource;
		}
		if (Order.TargetEntityId || Order.bRepair || Order.JobId || !Order.Destination.IsZero()
			|| Order.RoadLayer != GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(Id))
		{
			return R::InvalidTarget;
		}
		const uint8 Seat = Caster->GetOwnerSeat();
		const bool bRush = Order.DefinitionId == TEXT("EMR_A07");
		if (!bRush && !Combat->GroundBurst(*Caster, {Order.DefinitionId,
			Production->HasTechnology(Seat, TEXT("EMR_T06")) ? 800 : 600, 110, 20, false}))
		{
			return R::InvalidSource;
		}
		const int32 Cooldown = bRush && Production->HasTechnology(Seat, TEXT("EMR_T05")) ? 320 : FMath::RoundToInt(Skill->CooldownS * 20.f);
		Caster->StartBeastSkill(Cooldown, bRush);
		return R::Accepted;
	}
	if (Source && Emerald && Emerald->Orders.Contains(Order.DefinitionId) && Order.DefinitionId == TEXT("EMR_A04"))
	{
		const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		const auto* Skill = Data ? Data->GetCatalog().GetAbilities().Find(Order.DefinitionId) : nullptr;
		if (!Skill || Source->GetDefinitionId() != Skill->OwnerId || !Source->IsA<ARealmUnit>() || RootCooldown(Id))
		{
			return R::InvalidSource;
		}
		if (Order.TargetEntityId || Order.bRepair || Order.JobId || !Order.Destination.IsZero()
			|| Order.RoadLayer != GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(Id))
		{
			return R::InvalidTarget;
		}
		Roots.Add(Id).Cooldown = FMath::RoundToInt(Skill->CooldownS * 20.f);
		GetWorld()->GetSubsystem<URealmOrderRouter>()->Retire(Id);
		return R::Accepted;
	}
	if (Source && Emerald && Emerald->Orders.Contains(Order.DefinitionId) && Order.DefinitionId == TEXT("EMR_A09")
		&& !Order.bRepair && Order.RoadLayer == 0)
	{
		if (Order.TargetEntityId)
		{
			return Workshops.Pack(Id, Order.TargetEntityId) ? R::Accepted : R::InvalidTarget;
		}
		if (Order.Destination.ContainsNaN() || !FMath::IsNearlyZero(Order.Destination.Z, .01)
			|| FVector::DistSquared2D(Source->GetActorLocation(), Order.Destination) > FMath::Square(1200.))
		{
			return R::InvalidDestination;
		}
		return Workshops.Deploy(Id, FRealmPlacement::Snap(Order.Destination)) ? R::Accepted : R::InvalidDestination;
	}
	if (!Source || !Federation || !Federation->Orders.Contains(Order.DefinitionId))
	{
		return R::InvalidSource;
	}
	if ((Order.DefinitionId == TEXT("FED_A16") || Order.DefinitionId == TEXT("FED_A18"))
		&& (Order.RoadLayer || !Order.Destination.IsZero()))
	{
		return R::InvalidDestination;
	}
	if (Order.DefinitionId == TEXT("FED_A16"))
	{
		return Power.Assign(Id, Order.TargetEntityId, Order.bRepair) ? R::Accepted : R::InvalidTarget;
	}
	if (Order.DefinitionId == TEXT("FED_A18") && !Order.TargetEntityId && !Order.bRepair)
	{
		return Power.Switch(Id) ? R::Accepted : R::InvalidSource;
	}
	return R::InvalidKind;
}
