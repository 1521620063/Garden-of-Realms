#include "AI/RealmEconomyPlanner.h"

#include "AI/RealmDifficulties.h"
#include "AI/RealmReadiness.h"
#include "AI/RealmRecovery.h"
#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalog.h"
#include "Technology/RealmResearch.h"

TArray<FIntPoint> FRealmEconomyPlanner::Sites(FVector Home, FName Definition, int32 MineSide, FIntPoint Grid)
{
	if (MineSide < 0 && Grid.X > 0 && Grid.Y > 0)
	{
		// Rotate the whole footprint. Even widths put the anchor half a cell above its centre.
		auto Rotated = Sites(-Home, Definition, 1);
		const FIntPoint Bias(Grid.X % 2 == 0 ? 1 : 0, Grid.Y % 2 == 0 ? 1 : 0);
		for (auto& Cell : Rotated)
		{
			Cell = Bias - Cell;
		}
		return Rotated;
	}
	const auto Center = FRealmPlacement::Snap(Home);
	TArray<FIntPoint> Result;
	if (Definition.ToString().EndsWith(TEXT("_B02")))
	{
		// Even footprints are centred on the lower grid corner. Snap the pad, not the core.
		Result.Add(FRealmPlacement::Snap(Home + FVector(100., 1300. * MineSide + 100., 0.)));
	}
	for (int32 Y : {7, -7, 0, 12, -12})
	{
		for (int32 X : {-7, 7, -12, 12, 0})
		{
			Result.AddUnique(Center + FIntPoint(X, Y * MineSide));
		}
	}
	// A producer's protected exit can block a whole row of otherwise usable plots.
	// Keep the original opening, then try one grid step beside each preferred anchor.
	const int32 Preferred = Result.Num();
	Result.Reserve(Preferred * 5);
	for (FIntPoint Offset : {FIntPoint(0,1), FIntPoint(0,-1), FIntPoint(-1,0), FIntPoint(1,0)})
	{
		for (int32 I = 0; I < Preferred; ++I)
		{
			Result.Add(Result[I] + FIntPoint(Offset.X, Offset.Y * MineSide));
		}
	}
	return Result;
}

TArray<FRealmOrder> FRealmEconomyPlanner::Choose(const FRealmSeatView& View, FVector NearMine, int64 Step,
	const FRealmAIProfile& Profile, const FRealmCatalog& Catalog, bool bWorkshopPaused, TOptional<FVector> Expansion,
	TOptional<FVector> RichMine)
{
	using K = ERealmOrderKind;
	TArray<FRealmOrder> Orders;
	const auto* Home = View.Own(View.Type(TEXT("_B01")));
	if (!Home || View.Core != Home->Id)
	{
		return Orders;
	}
	auto Request = [&](K Kind, uint32 Id, FName Definition = NAME_None) -> FRealmOrder&
	{
		auto& Order = Orders.AddDefaulted_GetRef();
		Order.Kind = Kind;
		Order.UnitIds = {Id};
		Order.DefinitionId = Definition;
		return Order;
	};
	const FName Worker = View.Type(TEXT("_U01"));
	const FName Refinery = View.Type(TEXT("_B02"));
	const auto* Station = View.Own(Refinery);
	const int32 Workers = View.Count(Worker);
	const bool bRecovering = !Station || !Workers;
	// A missing contact is not evidence of depletion. Keep one worker scouting by
	// position until a deposit can be targeted through the seat's own vision.
	bool bNearEmpty = false;
	bool bExpansionEmpty = false;
	bool bRichEmpty = false;
	bool bExploring = false;
	const FRealmObservedEntity* Probe = nullptr;
	if (Expansion && Station)
	{
		for (const auto& Contact : View.Entities)
		{
			if (!Contact.bRemembered && Contact.Definition == TEXT("CrystalDeposit") && Contact.Stock == 0)
			{
				bNearEmpty |= FVector::DistSquared2D(Contact.Location, NearMine) <= 1.;
				bExpansionEmpty |= FVector::DistSquared2D(Contact.Location, *Expansion) <= 1.;
				bRichEmpty |= RichMine && FVector::DistSquared2D(Contact.Location, *RichMine) <= 1.;
			}
			if (Contact.Owner != View.Seat || Contact.Definition != Worker)
			{
				continue;
			}
			if (Contact.OrderKind == K::Move && (FVector::DistSquared2D(Contact.Goal, *Expansion) <= FMath::Square(600.)
				|| (RichMine && FVector::DistSquared2D(Contact.Goal, *RichMine) <= FMath::Square(600.))))
			{
				bExploring = true;
			}
			// Prefer a free hauler at home so the worker at the expansion keeps it in sight.
			if (RichMine && Contact.bIdle && !Contact.CarriedCrystals && (!Probe
				|| FVector::DistSquared2D(Contact.Location, Station->Location) < FVector::DistSquared2D(Probe->Location, Station->Location)))
			{
				Probe = &Contact;
			}
		}
	}
	int32 Available = View.Balance - View.ConstructionDue;
	for (const auto& Item : View.Entities)
	{
		if (Item.Owner != View.Seat)
		{
			continue;
		}
		if (!Item.Producing.IsNone())
		{
			const bool bPause = bRecovering && Item.Producing != Worker;
			if (bPause != Item.bPaused)
			{
				Request(bPause ? K::PauseProduction : K::ResumeProduction, Item.Id);
			}
			if (!bPause)
			{
				Available -= Item.Unpaid;
			}
		}
		if (Item.Definition != Worker || !Item.bIdle || !Station)
		{
			continue;
		}
		if (Item.CarriedCrystals)
		{
			Request(K::Interact, Item.Id).TargetEntityId = Station->Id;
			continue;
		}
		const FRealmObservedEntity* Closest = nullptr;
		double Best = TNumericLimits<double>::Max();
		for (const auto& Mine : View.Entities)
		{
			const double Distance = FVector::DistSquared2D(Item.Location, Mine.Location);
			if (!Mine.bRemembered && Mine.Stock > 0 && Distance < Best)
			{
				Best = Distance;
				Closest = &Mine;
			}
		}
		if (Closest)
		{
			Request(K::Interact, Item.Id).TargetEntityId = Closest->Id;
		}
		else if (Expansion && bNearEmpty)
		{
			if (!bExpansionEmpty && !bExploring && FVector::DistSquared2D(Item.Location, *Expansion) > FMath::Square(600.))
			{
				Request(K::Move, Item.Id).Destination = *Expansion - (*Expansion - Home->Location).GetSafeNormal2D() * 500.;
				bExploring = true;
			}
			else if (bExpansionEmpty && RichMine && !bRichEmpty && !bExploring && Probe == &Item
				&& FVector::DistSquared2D(Item.Location, *RichMine) > FMath::Square(600.))
			{
				Request(K::Move, Item.Id).Destination = *RichMine - (*RichMine - Home->Location).GetSafeNormal2D() * 500.;
				bExploring = true;
			}
		}
		else if (FVector::DistSquared2D(Item.Location, NearMine) > FMath::Square(600.)
			&& !(Expansion && bExpansionEmpty && FVector::DistSquared2D(Item.Location, *Expansion) <= FMath::Square(600.)))
		{
			Request(K::Move, Item.Id).Destination = NearMine - (NearMine - Home->Location).GetSafeNormal2D() * 500.;
		}
	}
	if (bRecovering && !View.Construction.IsNone() && View.Construction != Refinery)
	{
		Request(K::CancelConstruction, View.Core);
		return Orders;
	}
	if (!Station)
	{
		if (View.Construction.IsNone() && Available >= 400)
		{
			Request(K::Build, View.Core, Refinery);
		}
		return Orders;
	}
	int32 Slots = View.FreePopulation;
	bool bPendingWorker = Station->Producing == Worker;
	if (bPendingWorker && !Station->Jobs.IsEmpty() && !Station->Jobs[0].bReserved)
	{
		// The seat view already deducts reserved slots, but a waiting job has not claimed its slot yet.
		Slots -= Station->Jobs[0].Population;
	}
	const auto* WorkerSpec = Catalog.FindUnit(Worker);
	if (Workers < 3 && Station->Producing.IsNone() && WorkerSpec
		&& Slots >= WorkerSpec->Population && Available >= WorkerSpec->Cost)
	{
		Request(K::Produce, Station->Id, Worker);
		Available -= WorkerSpec->Cost;
		Slots -= WorkerSpec->Population;
		bPendingWorker = true;
	}
	if (bRecovering || Step % Profile.StrategySteps != 0)
	{
		return Orders;
	}
	struct FProject
	{
		const TCHAR* Suffix;
		int32 Cost;
		int32 Age;
	};
	auto Missing = [&](FName Id)
	{
		if (View.Own(Id))
		{
			return false;
		}
		return Id != TEXT("EMR_B03") || !View.Entities.ContainsByPredicate([&](const auto& Item)
		{
			return Item.Owner == View.Seat && Item.Definition == TEXT("EMR_U09") && Item.CampPhase != MAX_uint8;
		});
	};
	// Completion rechecks prerequisites. A blocked job occupies the only slot needed to replace them.
	if (const auto* Current = Catalog.FindBuilding(View.Construction);
		Current && Current->Prerequisites.ContainsByPredicate(Missing))
	{
		Request(K::CancelConstruction, View.Core);
		return Orders;
	}
	for (const auto& Plan : {FProject{TEXT("_B03"),320,1}, FProject{TEXT("_B04"),350,1},
		FProject{TEXT("_B05"),300,1}, FProject{TEXT("_B06"),650,1}, FProject{TEXT("_B07"),800,2}})
	{
		const FName Id = View.Type(Plan.Suffix);
		if (Missing(Id))
		{
			if (View.Construction.IsNone() && View.Age >= Plan.Age && Available >= Plan.Cost)
			{
				Request(K::Build, View.Core, Id);
				Available -= Plan.Cost;
			}
			break;
		}
	}
	if (Workers + int32(bPendingWorker) < 3)
	{
		return Orders;
	}
	const auto* Lab = View.Own(View.Type(TEXT("_B06")));
	if (Lab && View.Age == 1 && Lab->Producing.IsNone() && Available >= 900)
	{
		Request(K::Produce, Lab->Id, TEXT("Age2"));
		Available -= 900;
	}
	auto Train = [&](const TCHAR* Type, int32 Limit, bool bSupportUnit = false)
	{
		const auto Unit = View.Type(Type);
		const auto* Spec = Catalog.FindUnit(Unit);
		const auto* Facility = Spec ? View.Own(Spec->ProducerId) : nullptr;
		if (Facility && Spec->Tier <= View.Age && Slots >= Spec->Population && Facility->Producing.IsNone()
			&& Available >= Spec->Cost && !(bWorkshopPaused && Facility->Definition == TEXT("EMR_B03"))
			&& (bSupportUnit ? View.Count(Unit) : RealmReadiness::Count(View, Unit)) < Limit)
		{
			Request(K::Produce, Facility->Id, Unit);
			Available -= Spec->Cost;
			Slots -= Spec->Population;
			return true;
		}
		return false;
	};
	bool bAir = false;
	bool bArmor = false;
	bool bMine = false;
	if (Profile.Fronts >= 2)
	{
		for (const auto& Enemy : View.Entities)
		{
			if (Enemy.Owner == View.Seat || Enemy.Owner >= MaxRealmSeats || Enemy.bRemembered || Enemy.Health <= 0)
			{
				continue;
			}
			if (const auto* Spec = Catalog.FindUnit(Enemy.Definition))
			{
				bAir |= Enemy.bAir;
				bArmor |= Spec->Armor == TEXT("重甲") && !Enemy.bAir;
				bMine |= Enemy.Definition.ToString().EndsWith(TEXT("_U01"));
			}
		}
	}
	const bool bHasSiege = RealmReadiness::First(View, View.Type(TEXT("_U08"))) != nullptr;
	if (!Train(TEXT("_U08"), 1))
	{
		const bool bNeedsSupport = View.Civilization == TEXT("EMR") || View.Civilization == TEXT("NGT")
			? bHasSiege : RealmRecovery::Patient(View, Catalog, *Home) != nullptr;
		if (!(bNeedsSupport && Train(TEXT("_U09"), 1, true)) && bHasSiege
			&& !(bMine && Train(TEXT("_U07"), 1)) && !Train(TEXT("_U08"), 2))
		{
			Train(TEXT("_U06"), 2);
		}
	}
	if (!(bAir && Train(TEXT("_U05"), 2)) && !(bArmor && Train(TEXT("_U04"), 3))
		&& !Train(TEXT("_U03"), 3) && !Train(TEXT("_U04"), 2) && View.Civilization == TEXT("ARC"))
	{
		Train(TEXT("_U05"), 1);
	}
	if (Available >= 400)
	{
		Train(TEXT("_U02"), 1);
	}

	// Fund logistics only from the balance left after construction, replacements and training.
	if (bHasSiege && View.Age >= 2 && Lab && Lab->Producing.IsNone() && Available > 0)
	{
		FRealmResearch Research;
		if (Research.Restore(Catalog, View.Civilization, View.Age, View.Technologies))
		{
			for (const TCHAR* Suffix : {TEXT("_T01"), TEXT("_T02")})
			{
				const auto* Tech = Catalog.GetTechnologies().Find(View.Type(Suffix));
				if (Tech && Tech->LabId == Lab->Definition && Research.Eligible(*Tech) && Available >= Tech->Cost)
				{
					Request(K::Produce, Lab->Id, Tech->Id);
					break;
				}
			}
		}
	}
	return Orders;
}
