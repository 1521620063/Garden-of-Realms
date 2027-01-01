#pragma once

#include "Network/RealmSeatView.h"

namespace RealmReadiness
{
	inline bool Withdrawing(const FRealmObservedEntity& Unit)
	{
		return int64(Unit.Health) * 10 < int64(Unit.MaxHealth) * 3;
	}

	inline bool Available(const FRealmSeatView& View, const FRealmObservedEntity& Unit, FName Type)
	{
		return Unit.Owner == View.Seat && Unit.Definition == Type && !Unit.bRemembered
			&& Unit.Health > 0 && !Withdrawing(Unit);
	}

	inline const FRealmObservedEntity* First(const FRealmSeatView& View, FName Type)
	{
		return View.Entities.FindByPredicate([&](const auto& Unit) { return Available(View, Unit, Type); });
	}

	inline int32 Count(const FRealmSeatView& View, FName Type)
	{
		int32 Total = 0;
		for (const auto& Unit : View.Entities)
		{
			Total += Available(View, Unit, Type);
		}
		return Total;
	}
}
