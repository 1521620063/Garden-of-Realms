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
	if (bRecovering || Step % 120 != 0 || !View.Construction.IsNone())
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
			if (View.Age >= Plan.Age && Available >= Plan.Cost)
			{
				Request(K::Build, View.Core, Id);
			}
			return Orders;
		}
	}
	return Orders;
}
