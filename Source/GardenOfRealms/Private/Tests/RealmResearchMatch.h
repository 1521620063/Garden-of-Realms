#pragma once

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Network/RealmSeatView.h"
#include "Units/RealmUnit.h"

struct FResearchMatch
{
	UWorld* World;
	ARealmGameState* State;
	URealmHarvestComponent* Harvest;
	URealmProductionComponent* Lines;
	URealmCivilizationComponent* Civ;
	URealmCombatComponent* Combat;
	URealmNavigationSubsystem* Nav;
	URealmOrderRouter* Router;
	URealmEntityRegistry* Registry;
	URealmEconomyComponent* Wallet;
	FString Code;
	uint32 Lab;

	FName Type(const TCHAR* Suffix) const { return FName(*(Code + Suffix)); }

	uint32 Building(const TCHAR* Suffix, FVector Point)
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Point, FRotator::ZeroRotator);
		return Site->Initialize(0, Type(Suffix));
	}

	FResearchMatch(const URealmCatalogAsset* Data, const TCHAR* Faction, FName Third = NAME_None,
		const TCHAR* MirrorFaction = nullptr) : Code(Faction)
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		State = World->SpawnActor<ARealmGameState>();
		Harvest = NewObject<URealmHarvestComponent>(State);
		Lines = NewObject<URealmProductionComponent>(State);
		Civ = NewObject<URealmCivilizationComponent>(State);
		Combat = NewObject<URealmCombatComponent>(State);
		Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		Router = World->GetSubsystem<URealmOrderRouter>();
		Registry = World->GetSubsystem<URealmEntityRegistry>();
		Nav->Configure(Data, false);
		const int32 Seats = Third.IsNone() ? 2 : 3;
		Router->Start(Seats, 26000.);
		FRealmSeat Seat;
		Seat.ControllerKind = ERealmControllerKind::Human;
		Seat.CivilizationId = FName(Faction);
		Harvest->OpenSeat(Seat, FVector::ZeroVector);
		Seat.SeatId = 1;
		Seat.CivilizationId = MirrorFaction ? MirrorFaction : (Code == TEXT("FED") ? TEXT("ARC") : TEXT("FED"));
		Harvest->OpenSeat(Seat, FVector(14000,0,0));
		if (!Third.IsNone())
		{
			Seat.SeatId = 2;
			Seat.CivilizationId = Third;
			Harvest->OpenSeat(Seat, FVector(-14000,0,0));
		}
		Wallet = Harvest->GetEconomy(0);
		Wallet->Refund(50000);
		Lab = Building(TEXT("_B06"), FVector(2400,0,0));
		Building(TEXT("_B07"), FVector(-2400,0,0));
		Building(TEXT("_B04"), FVector(900,3800,0));
		if (MirrorFaction)
		{
			Harvest->GetEconomy(1)->Refund(50000);
			auto Mirror = [&](const TCHAR* Suffix, FVector Point)
			{
				auto* Site = World->SpawnActor<ARealmBuilding>(Point, FRotator::ZeroRotator);
				Site->Initialize(1, FName(*(FString(MirrorFaction) + Suffix)));
			};
			Mirror(TEXT("_B06"), FVector(11600,0,0));
			Mirror(TEXT("_B07"), FVector(16400,0,0));
			Mirror(TEXT("_B04"), FVector(13100,3800,0));
		}
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Civ->Configure(Harvest, Lines);
		Combat->Configure(Data, Harvest, Lines, State);
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Configure(Data, Seats);
		Fog->Advance();
	}

	~FResearchMatch() { World->DestroyWorld(false); }

	void Work(int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Lines->AdvanceOneStep();
		}
	}

	uint32 Queue(FName Id) { return Lines->Queue(0, Lab, Id); }
};
