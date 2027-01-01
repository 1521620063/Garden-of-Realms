#pragma once

#include "AI/RealmReadiness.h"
#include "Core/RealmCatalog.h"

namespace RealmRecovery
{
	// Only treat troops that have finished withdrawing to the home rally.
	inline const FRealmObservedEntity* Patient(const FRealmSeatView& View, const FRealmCatalog& Catalog,
		const FRealmObservedEntity& Home)
	{
		const FName Siege = View.Type(TEXT("_U08"));
		const FName Worker = View.Type(TEXT("_U01"));
		const FName Support = View.Type(TEXT("_U09"));
		const FRealmObservedEntity* Best = nullptr;
		for (const auto& Unit : View.Entities)
		{
			if (Unit.Owner != View.Seat || Unit.bRemembered || Unit.bBuilding || !Unit.bIdle || Unit.Health <= 0
				|| Unit.RetreatSteps || Unit.Layer != Home.Layer || Unit.Definition == Worker || Unit.Definition == Support
				|| !RealmReadiness::Withdrawing(Unit) || FVector::DistSquared2D(Home.Location, Unit.Location) >= FMath::Square(1250.))
			{
				continue;
			}
			const auto* Spec = Catalog.FindUnit(Unit.Definition);
			if (!Spec || Spec->CivilizationId != View.Civilization || (View.Civilization == TEXT("FED") && Spec->Armor == TEXT("步兵")))
			{
				continue;
			}
			if (Unit.Definition == Siege)
			{
				return &Unit;
			}
			if (!Best)
			{
				Best = &Unit;
			}
		}
		return Best;
	}
}
