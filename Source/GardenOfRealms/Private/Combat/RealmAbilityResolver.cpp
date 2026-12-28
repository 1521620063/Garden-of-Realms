#include "Combat/RealmAbilityResolver.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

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
	Casts.Reset();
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
	const bool bStars = Skill->Id == TEXT("ARC_A17");
	const bool bHeal = Skill->Id == TEXT("EMR_A17");
	auto& Cast = Casts.AddDefaulted_GetRef();
	Cast.Area.Ability = Skill->Id;
	Cast.Area.Center = Center;
	Cast.Area.Radius = bStars ? 1200 : bHeal ? 1500 : 1000;
	Cast.Area.Pulses = bStars ? (Production->HasTechnology(Seat, TEXT("ARC_T12")) ? 6 : 5)
		: bHeal ? (Production->HasTechnology(Seat, TEXT("EMR_T12")) ? 15 : 12) : Skill->Id == TEXT("TAI_A17") ? 4 : 1;
	Cast.Owner = Seat;
	Cast.Next = Clock + (bHeal ? 20 : FMath::RoundToInt(Skill->TelegraphS * 20.f));
	Started.Add(Id, Clock);
	return R::Accepted;
}

void FRealmAbilityResolver::AppendCues(uint8 Seat, TArray<FRealmAreaCue>& Out) const
{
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

void FRealmAbilityResolver::Advance(URealmCombatComponent& Combat, int64 Step)
{
	Clock = Step;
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
		const bool bLightning = Area.Ability == TEXT("TAI_A17");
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
				if (!bLightning && Nav->IsAir(Id))
				{
					continue;
				}
				int32 Damage = bLightning ? 380 : Area.Ability == TEXT("ARC_A17") ? 320 : 1800;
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
