#pragma once

#include "AI/RealmAIStrategyComponent.h"
#include "Core/RealmLayout.h"
#include "SaveGame/RealmMatchSnapshot.h"
#include "Tests/RealmResearchMatch.h"

struct FOfflineWorld
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ARealmGameState* State = World->SpawnActor<ARealmGameState>();
	URealmNavigationSubsystem* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	FRealmMatchSnapshot Match;

	explicit FOfflineWorld(const URealmCatalogAsset& Data)
		: Match{Data, *State, *NewObject<URealmHarvestComponent>(State), *NewObject<URealmProductionComponent>(State),
			*NewObject<URealmCivilizationComponent>(State), *NewObject<URealmCombatComponent>(State), {}}
	{
		Nav->AfterMovement.AddUObject(&Match.Harvest, &URealmHarvestComponent::AdvanceOneStep);
		Nav->CombatPhase.AddUObject(&Match.Combat, &URealmCombatComponent::ResolveStep);
	}

	~FOfflineWorld() { World->DestroyWorld(false); }

	bool Start(const FRealmMatchConfig& Config)
	{
		FRealmLayoutData Layout;
		if (!URealmLayout::LoadForMatch(Config, Layout))
		{
			return false;
		}
		auto& Harvest = Match.Harvest;
		const int32 Seats = Config.Seats.Num();
		World->GetSubsystem<URealmOrderRouter>()->Start(Seats, Layout.HalfExtent);
		Nav->Configure(&Match.Data, false);
		if (Layout.bOpenField)
		{
			Nav->ConfigureOpenField(Layout);
		}
		else
		{
			Nav->ConfigureBay(Seats);
			Nav->Bay()->ConfigureLayout(Layout);
		}
		for (const auto& Seat : Config.Seats)
		{
			if (!Harvest.OpenSeat(Seat, Layout.Starts[Seat.SpawnIndex])
				|| !Harvest.AddDeposit(Layout.NearMines[Seat.SpawnIndex], 12000, Seat.SeatId))
			{
				return false;
			}
		}
		auto* Sites = World->GetSubsystem<URealmConstructionSubsystem>();
		Sites->Start(&Match.Data, &Harvest, Layout.HalfExtent);
		Sites->Rules.ApplyLayout(Config.MapId, Layout);
		for (const auto& Woods : Layout.Woodlands)
		{
			Match.Civ.AddWoodland(Woods.Center, Woods.Direction);
		}
		for (const auto& Point : Layout.Expansions)
		{
			Harvest.AddDeposit(Point, 9000, MAX_uint8);
		}
		for (const auto& Point : Layout.RichMines)
		{
			Harvest.AddDeposit(Point, 18000, MAX_uint8);
		}
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Configure(&Match.Data, Seats);
		Fog->Advance();
		Match.Production.Configure(&Match.Data, &Harvest);
		Match.Civ.Configure(&Harvest, &Match.Production);
		Match.Combat.Configure(&Match.Data, &Harvest, &Match.Production, State);
		for (const auto& Seat : Config.Seats)
		{
			if (Seat.ControllerKind == ERealmControllerKind::AI)
			{
				auto* AI = NewObject<URealmAIStrategyComponent>(State);
				AI->Configure(Seat, Layout.NearMines[Seat.SpawnIndex], &Harvest, &Match.Production, Config.Seed);
				Match.Strategies.Add(AI);
			}
		}
		return true;
	}
};
