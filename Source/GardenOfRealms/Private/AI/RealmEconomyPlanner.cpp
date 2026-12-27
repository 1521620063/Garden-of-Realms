#include "AI/RealmEconomyPlanner.h"

#include "Buildings/RealmPlacement.h"

TArray<FIntPoint> FRealmEconomyPlanner::Sites(FVector Home, FName Definition)
{
	const auto Center = FRealmPlacement::Snap(Home);
	TArray<FIntPoint> Result;
	if (Definition.ToString().EndsWith(TEXT("_B02")))
	{
		Result.Add(Center + FIntPoint(0,7));
	}
	for (int32 Y : {7, -7, 0, 12, -12})
	{
		for (int32 X : {-7, 7, -12, 12, 0})
		{
			Result.AddUnique(Center + FIntPoint(X,Y));
		}
	}
	return Result;
}

TArray<FRealmOrder> FRealmEconomyPlanner::Choose(const FRealmSeatView& View, FVector NearMine, int64 Step)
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
		const FRealmObservedEntity* Closest = nullptr;
		double Best = TNumericLimits<double>::Max();
		for (const auto& Mine : View.Entities)
		{
			const double Distance = FVector::DistSquared2D(Item.Location, Mine.Location);
			if (Mine.Stock > 0 && Distance < Best)
			{
				Best = Distance;
				Closest = &Mine;
			}
		}
		if (Closest)
		{
			Request(K::Interact, Item.Id).TargetEntityId = Closest->Id;
		}
		else if (FVector::DistSquared2D(Item.Location, NearMine) > FMath::Square(600.))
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
	if (Workers < 3 && Station->Producing.IsNone() && View.FreePopulation > 0 && Available >= 250)
	{
		Request(K::Produce, Station->Id, Worker);
		Available -= 250;
	}
	if (bRecovering || Step % 120 != 0)
	{
		return Orders;
	}
	struct FProject
	{
		const TCHAR* Suffix;
		int32 Cost;
		int32 Age;
	};
	for (const auto& Plan : {FProject{TEXT("_B03"),320,1}, FProject{TEXT("_B04"),350,1},
		FProject{TEXT("_B05"),300,1}, FProject{TEXT("_B06"),650,1}, FProject{TEXT("_B07"),800,2}})
	{
		const FName Id = View.Type(Plan.Suffix);
		if (!View.Own(Id))
		{
			if (View.Construction.IsNone() && View.Age >= Plan.Age && Available >= Plan.Cost)
			{
				Request(K::Build, View.Core, Id);
				Available -= Plan.Cost;
			}
			break;
		}
	}
	if (Workers < 3)
	{
		return Orders;
	}
	const auto* Lab = View.Own(View.Type(TEXT("_B06")));
	if (Lab && View.Age == 1 && Lab->Producing.IsNone() && Available >= 900)
	{
		Request(K::Produce, Lab->Id, TEXT("Age2"));
		Available -= 900;
	}
	int32 Slots = View.FreePopulation;
	auto Train = [&](const TCHAR* Source, const TCHAR* Type, int32 Limit, int32 Price)
	{
		const auto* Facility = View.Own(View.Type(Source));
		const auto Unit = View.Type(Type);
		if (Slots > 0 && Facility && Facility->Producing.IsNone() && View.Count(Unit) < Limit && Available >= Price)
		{
			Request(K::Produce, Facility->Id, Unit);
			Available -= Price;
			--Slots;
			return true;
		}
		return false;
	};
	if (!Train(TEXT("_B07"), TEXT("_U08"), 2, 680) && View.Own(View.Type(TEXT("_U08"))))
	{
		Train(TEXT("_B07"), TEXT("_U06"), 2, 470);
	}
	if (!Train(TEXT("_B03"), TEXT("_U03"), 3, 100))
	{
		Train(TEXT("_B03"), TEXT("_U04"), 2, 190);
	}
	if (Available >= 400)
	{
		Train(TEXT("_B01"), TEXT("_U02"), 1, 140);
	}
	return Orders;
}
