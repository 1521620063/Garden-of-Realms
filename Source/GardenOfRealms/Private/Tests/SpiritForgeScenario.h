#pragma once

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Units/RealmUnit.h"

namespace SpiritForgeScenario
{
	inline const FVector Center(-100.,-11400.,0.);

	inline bool Stage(UWorld* World, uint8 Seat, uint32& ForgeId, uint32& GuardId)
	{
		auto* Mode = World->GetAuthGameMode();
		auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
		auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B07")) : nullptr;
		if (!Spec || !Lines || !Harvest || !Harvest->GetEconomy(Seat))
		{
			return false;
		}
		Harvest->GetEconomy(Seat)->Refund(10000);
		auto* Library = World->SpawnActor<ARealmBuilding>(Center + FVector(4100.,0.,0.),FRotator::ZeroRotator);
		const uint32 Lab = Library->Initialize(Seat,TEXT("TAI_B06"));
		Library->SetMaxHealth(1350);
		if (!Lines->Queue(Seat,Lab,TEXT("Age2")))
		{
			return false;
		}
		// Advance production only during setup. Hammer strokes and delivery use the live match clock.
		for (int32 Step = 0; Step < 1300 && !Lines->GetJobs(Lab).IsEmpty(); ++Step)
		{
			Lines->AdvanceOneStep();
		}
		if (Lines->Age(Seat) != 2)
		{
			return false;
		}
		auto* Site = World->SpawnActor<ARealmBuilding>(Center,FRotator::ZeroRotator);
		ForgeId = Site->Initialize(Seat,Spec->Id);
		Site->SetMaxHealth(2100);
		FRealmBlockout::Dress(Site,Data);
		const FVector Exit = FRealmPlacement::ExitPoint(*Spec,Center,false);
		auto* Guard = World->SpawnActor<ARealmUnit>(Exit,FRotator::ZeroRotator);
		GuardId = Guard->Initialize(Seat,TEXT("TAI_U02"));
		Guard->SetMaxHealth(500);
		FRealmBlockout::Dress(Guard,Data);
		if (Seat == 1)
		{
			auto* Observer = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-940.,0.),FRotator::ZeroRotator);
			Observer->Initialize(0,TEXT("FED_U01"));
			Observer->SetMaxHealth(5000);
			FRealmBlockout::Dress(Observer,Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return ForgeId && GuardId;
	}
}
