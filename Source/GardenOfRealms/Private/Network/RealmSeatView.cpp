#include "Network/RealmSeatView.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Units/RealmUnit.h"
#include "Navigation/RealmNavigationSubsystem.h"

void FRealmSeatView::RefreshEffects(const URealmCivilizationComponent* Civ, const URealmFogOfWarSubsystem& Fog)
{
	Areas.Reset();
	Surfaces.Reset();
	if (!Civ || Seat >= MaxRealmSeats)
	{
		return;
	}
	Civ->Abilities.AppendCues(Seat, Areas);
	for (const auto& Zone : Civ->Elements.Zones())
	{
		if (Fog.Visible(Seat, Zone.Cell.Center, Zone.Cell.Layer))
		{
			auto& Surface = Surfaces.AddDefaulted_GetRef();
			Surface.Center = Zone.Cell.Center;
			Surface.Layer = Zone.Cell.Layer;
			Surface.Radius = FMath::RoundToInt(Zone.Radius);
			Surface.Effect = Zone.Effect;
			Surface.bFrozen = Zone.bFrozen;
		}
	}
}

FRealmSeatView FRealmSeatView::Build(uint8 SeatId, const URealmHarvestComponent& Economy, const URealmProductionComponent& Lines)
{
	FRealmSeatView View;
	auto* World = Economy.GetWorld();
	const auto* Wallet = Economy.GetEconomy(SeatId);
	if (!World || !Wallet || World->GetNetMode() == NM_Client)
	{
		return View;
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Hub = Registry->Find(Economy.GetCore(SeatId));
	const auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	if (!Hub || !Rules.GetData())
	{
		return View;
	}
	const auto& Data = Rules.GetData()->GetCatalog();
	View.Seat = SeatId;
	View.Civilization = Data.GetBuildings().FindChecked(Hub->GetDefinitionId()).CivilizationId;
	View.Core = Hub->GetEntityId();
	View.Balance = Wallet->GetBalance();
	View.Age = Lines.Age(SeatId);
	View.bNeedsStation = Economy.NeedsStation(SeatId);
	for (const auto Id : Economy.GetWorkers(SeatId))
	{
		View.Cargo += Economy.Cargo(Id);
	}
	for (const auto& Tech : Data.GetTechnologies())
	{
		if (Lines.HasTechnology(SeatId, Tech.Key))
		{
			View.Technologies.Add(Tech.Key);
		}
	}
	View.FreePopulation = Lines.Capacity(SeatId) - Lines.Population(SeatId) - Lines.Reserved(SeatId);
	if (const auto* Job = Rules.Current(SeatId))
	{
		View.Construction = Job->Definition;
		View.BuildCell = Job->Cell;
		View.BuildSteps = Job->Steps;
		View.BuildPaid = Job->Paid;
		View.ConstructionDue = Data.GetBuildings().FindChecked(Job->Definition).Cost - Job->Paid;
	}
	const auto* Router = World->GetSubsystem<URealmOrderRouter>();
	const auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Civ = Lines.Civilization.Get();
	View.bOldRoadOpen = Nav->Bay() && !Nav->Bay()->IsOpenField() && Nav->Bay()->IsOldRoadOpen();
	View.RefreshEffects(Civ, *Fog);
	if (Civ)
	{
		View.Elements = Civ->Elements.Energy(SeatId);
		View.Souls = Civ->Souls.Stored(SeatId);
		View.ElementCapacity = Civ->Elements.Capacity(SeatId);
	}
	for (const auto& Pair : Fog->Contacts(SeatId))
	{
		const auto& Marker = Pair.Value;
		const auto* Entity = Marker.bRemembered ? nullptr : Registry->Find(Pair.Key);
		if (!Marker.bRemembered && (!Entity || !Entity->IsVisibleTo(SeatId)))
		{
			continue;
		}
		auto& Item = View.Entities.AddDefaulted_GetRef();
		Item.Id = Pair.Key;
		Item.Location = Marker.Position;
		Item.Layer = Marker.Layer;
		Item.bBuilding = Marker.bBuilding;
		Item.ObservedAt = Marker.Step;
		Item.bRemembered = Marker.bRemembered;
		if (!Entity)
		{
			continue;
		}
		Item.Definition = Entity->GetDefinitionId();
		Item.Owner = Entity->GetOwnerSeat();
		Item.bConcealed = Marker.bConcealed;
		// Only the posture is public. The radius and timers stay in the owner's view.
		Item.bIlluminating = Civ && (Item.Definition == TEXT("ARC_U02") || Item.Definition == TEXT("TAI_U02")
			|| Item.Definition == TEXT("EMR_U02") || Item.Definition == TEXT("NGT_U02"))
			&& Civ->Abilities.DetectionRadius(Item.Id) > 0;
		Item.bInNightfall = Civ && (Entity->IsA<ARealmUnit>() || Item.bBuilding)
			&& Civ->Abilities.InNightfall(Item.Owner, Item.Location, Item.Layer);
		if (Civ && Item.Definition == TEXT("ARC_B04"))
		{
			Item.TowerElement = Civ->Elements.LastElement(Item.Owner);
		}
		if (const auto* Lamp = Cast<ARealmSoulLamp>(Entity))
		{
			Item.LampSteps = Lamp->Remaining;
		}
		if (Civ && (Item.Definition == TEXT("NGT_B04") || Item.Definition == TEXT("NGT_B12")))
		{
			Item.TowerCue = Civ->Souls.TowerCue(Item.Id, SeatId);
		}
		if (Civ && Item.Definition == TEXT("NGT_U09"))
		{
			Item.bCarryingSoul = Civ->Souls.Carrying(Item.Id);
		}
		if (Civ && Item.Definition == TEXT("EMR_U04"))
		{
			Item.RootSteps = Civ->RootSteps(Item.Id);
		}
		if (Item.Owner == SeatId && !Item.bBuilding)
		{
			Item.CarriedCrystals = Economy.Cargo(Item.Id);
			if (Item.Definition == TEXT("FED_U01") || Item.Definition == TEXT("ARC_U01")
				|| Item.Definition == TEXT("TAI_U01") || Item.Definition == TEXT("EMR_U01")
				|| Item.Definition == TEXT("NGT_U01"))
			{
				Item.HaulProgress = Economy.HaulProgress(Item.Id);
			}
			Item.bFullAtLoading = Item.CarriedCrystals > 0 && Economy.FullLoad(Item.Id);
		}
		if (Civ && Item.Owner == SeatId)
		{
			Item.bInWoodland = Item.Definition == TEXT("EMR_U03") && Civ->InWoodland(Entity->GetActorLocation(), Item.Layer);
			const auto& Training = Civ->Cultivation;
			Item.AbilityCooldown = Civ->AbilityCooldown(*Entity);
			if (Item.Definition == TEXT("FED_B04"))
			{
				Item.PowerTarget = Civ->Power.Links().FindRef(Item.Id);
				Item.bPowerRepair = Item.PowerTarget && Civ->Power.IsRepairing(Item.PowerTarget);
			}
			if (Item.bBuilding)
			{
				Item.bHeavyLine = Civ->Power.IsHeavy(Item.Id);
				Item.bPowered = Civ->Power.Rate(Item.Id) > 1.f;
			}
			if (Item.Definition == TEXT("EMR_U09"))
			{
				if (const auto* Camp = Civ->Workshops.Find(Item.Id))
				{
					Item.CampPhase = static_cast<uint8>(Camp->Phase);
					Item.CampSteps = Camp->Phase == ERealmCampPhase::Travelling ? 0 : Camp->Remaining;
					Item.CampWorkshop = Camp->Id;
					Item.CampCell = Camp->Cell;
					Item.bCampBlocked = Camp->Phase == ERealmCampPhase::Deploying && !Civ->Workshops.CanDeploy(Item.Id, Camp->Cell);
				}
			}
			if (FRealmAbilityResolver::ReconFor(Item.Definition))
			{
				Item.ReconSteps = Civ->Abilities.ReconSteps(Item.Id);
				Item.ScanRadius = Civ->Abilities.DetectionRadius(Item.Id);
			}
			Item.Cultivation = Training.Points(Item.Id);
			Item.Rank = Training.Rank(Item.Id);
			Item.Formation = static_cast<uint8>(Training.Formation(Item.Id));
			if (FRealmCultivation::IsAnchor(Item.Definition))
			{
				Item.RetreatSteps = Training.Remaining(Item.Id);
			}
		}
		if (const auto* Site = Cast<ARealmBuilding>(Entity))
		{
			Item.Health = Site->GetHealth();
			// Public only to seats present at deployment. The order itself remains private.
			Item.ExitSteps = Site->GetExitSteps(SeatId);
			Item.bAirExit = Site->HasAirExit(SeatId);
			Item.MaxHealth = Site->GetMaxHealth();
			Item.CanopySteps = Item.Owner == SeatId ? Site->GetCanopySteps() : 0;
			Item.CorrosionSteps = Civ ? Civ->Abilities.CorrosionSteps(Item.Id) : 0;
		}
		else if (const auto* Unit = Cast<ARealmUnit>(Entity))
		{
			Item.Health = Unit->GetHealth();
			Item.Shield = Unit->GetShield();
			Item.ShieldCapacity = Unit->GetShieldCapacity();
			Item.StarSlowSteps = Unit->GetStarSlowSteps();
			Item.AirSlowSteps = Unit->AirSlowSteps();
			Item.CloudSteps = Unit->CloudSteps();
			Item.bSiegeLocked = Unit->SiegeLocked();
			Item.DeploySteps = Unit->DeploySteps();
			Item.LockSteps = Unit->LockSteps();
			Item.AirSlowPercent = Unit->AirSlowPercent();
			Item.bShieldWall = Unit->InShieldWall();
			Item.bRestorationWard = Item.Owner == SeatId && Civ && Civ->Abilities.Protected(Item.Id);
			Item.bRunesArmed = Unit->RunesArmed();
			Item.RuneSteps = Unit->RuneSteps();
			Item.BindSteps = Unit->BindSteps();
			Item.ArmorBreakSteps = Unit->ArmorBreakSteps();
			Item.ShatterSteps = Unit->ShatterSteps();
			if (Civ)
			{
				Item.FieldEffects = Civ->Abilities.FieldEffects(*Unit);
				const int32 Steps = Civ->Abilities.FieldSteps(Item.Id);
				Item.bRoaring = Item.Definition == TEXT("EMR_U06") && Steps > 0;
				Item.bJamming = Item.Definition == TEXT("FED_U13") && Steps > 0;
				Item.bEscorting = Item.Definition == TEXT("FED_U15") && Steps > 0;
				Item.bFieldPose = Steps > 0 && (Item.Definition == TEXT("ARC_U14") || Item.Definition == TEXT("ARC_U15")
					|| Item.Definition == TEXT("EMR_U13") || Item.Definition == TEXT("EMR_U15") || Item.Definition == TEXT("NGT_U13"));
				if (Item.Owner == SeatId)
				{
					Item.FieldSteps = Steps;
				}
			}
			if (Item.Owner == SeatId)
			{
				Item.ChargeSteps = Unit->ChargeSteps();
			}
			Item.StunSteps = Unit->StunSteps();
			Item.MobileSteps = Unit->MobileSteps();
			Item.RushSteps = Unit->RushSteps();
			Item.bRushArmed = Unit->RushArmed();
			Item.bSwordArmed = Unit->SwordArmed();
			if (Civ && Item.Definition == TEXT("TAI_U09"))
			{
				Item.PillTarget = Civ->Support.VisiblePillTarget(Item.Id, SeatId);
			}
			if (Item.Owner == SeatId && Item.Definition == TEXT("NGT_U06"))
			{
				Item.GuardSteps = Unit->GuardSteps();
			}
			const auto& Spec = Data.GetUnits().FindChecked(Item.Definition);
			Item.MaxHealth = Unit->GetMaxHealth() ? Unit->GetMaxHealth() : Spec.Health;
			Item.bAir = Spec.Movement == TEXT("空");
			Item.Targets = Spec.Targets;
		}
		else if (const auto* Mine = Cast<ARealmDeposit>(Entity))
		{
			Item.Stock = Mine->Remaining;
		}
		if (Item.Owner == SeatId)
		{
			const auto& Queue = Router->GetQueue(Item.Id);
			// Do not include tracking information after a target drops out of sight.
			Item.bIdle = Queue.IsEmpty();
			if (!Item.bIdle && (!Queue[0].TargetEntityId || Fog->CanObserve(SeatId, Queue[0].TargetEntityId)))
			{
				Item.OrderKind = Queue[0].Kind;
				Item.OrderSequence = Queue[0].Sequence;
				if (Civ && Item.OrderKind == ERealmOrderKind::Ability)
				{
					Item.SupportState = static_cast<uint8>(Civ->Support.State(Item.Id));
				}
				Item.Target = Queue[0].TargetEntityId;
				Item.bEngaged = Router->IsEngaged(Item.Id)
					|| (Item.OrderKind == ERealmOrderKind::Attack && !Router->GetApproach(Item.Id));
				Item.Goal = Queue[0].Destination;
				Item.GoalLayer = Queue[0].RoadLayer;
				Nav->AppendRoute(Item.Id, Queue[0].Sequence, Item.Waypoints);
				for (const auto& Order : Queue)
				{
					if (Order.TargetEntityId && !Fog->CanObserve(SeatId, Order.TargetEntityId))
					{
						break;
					}
					if (Order.Kind != ERealmOrderKind::Guard && Order.Kind != ERealmOrderKind::Ability)
					{
						const auto* Approach = &Order == &Queue[0] ? Router->GetApproach(Item.Id) : nullptr;
						Item.Waypoints.Add(Approach ? *Approach : Order.Destination);
					}
				}
			}
			const auto& Jobs = Lines.GetJobs(Item.Id);
			if (!Jobs.IsEmpty())
			{
				Item.Jobs = Jobs;
				Item.Producing = Jobs[0].Definition;
				Item.bPaused = Jobs[0].bPaused;
				for (const auto& Job : Jobs)
				{
					Item.Unpaid += Job.Cost - Job.Paid;
				}
			}
		}
	}
	View.Entities.Sort([](const auto& A, const auto& B) { return A.Id < B.Id; });
	return View;
}

const FRealmObservedEntity* FRealmSeatView::Own(FName Definition) const
{
	return Entities.FindByPredicate([&](const auto& Item) { return Item.Owner == Seat && Item.Definition == Definition; });
}

int32 FRealmSeatView::Count(FName Definition) const
{
	int32 Total = 0;
	for (const auto& Item : Entities)
	{
		Total += Item.Owner == Seat && Item.Definition == Definition;
	}
	return Total;
}

FName FRealmSeatView::Type(const TCHAR* Suffix) const
{
	return FName(*(Civilization.ToString() + Suffix));
}
