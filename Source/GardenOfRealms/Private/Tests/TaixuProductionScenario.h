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

namespace TaixuProductionScenario
{
	inline const FVector Center(-100.,-11400.,0.);

	inline bool StageSite(UWorld* World, uint8 Seat, uint32& SiteId, uint32& GuardId, FName SiteType, bool bAir)
	{
		const bool bGrove = SiteType == TEXT("EMR_B11");
		const bool bAdvanced = bGrove || SiteType == TEXT("TAI_B11");
		const bool bEmerald = bGrove || SiteType == TEXT("EMR_B07") || SiteType == TEXT("EMR_B08");
		auto* Mode = World->GetAuthGameMode();
		auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
		auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		const auto* Spec = Data ? Data->GetCatalog().FindBuilding(SiteType) : nullptr;
		if (!Spec || !Lines || !Harvest || !Harvest->GetEconomy(Seat))
		{
			return false;
		}
		Harvest->GetEconomy(Seat)->Refund(bAdvanced ? 20000 : 10000);
		auto* Library = World->SpawnActor<ARealmBuilding>(Center + FVector(4100.,0.,0.),FRotator::ZeroRotator);
		const uint32 Lab = Library->Initialize(Seat,bEmerald ? TEXT("EMR_B06") : TEXT("TAI_B06"));
		Library->SetMaxHealth(1350);
		if (!Lines->Queue(Seat,Lab,TEXT("Age2")))
		{
			return false;
		}
		// Advance production only during setup. Each scenario controls recruitment after staging.
		for (int32 Step = 0; Step < 1300 && !Lines->GetJobs(Lab).IsEmpty(); ++Step)
		{
			Lines->AdvanceOneStep();
		}
		if (Lines->Age(Seat) != 2)
		{
			return false;
		}
		if (bAdvanced)
		{
			auto* Forge = World->SpawnActor<ARealmBuilding>(Center + FVector(4100., 1800., 0.), FRotator::ZeroRotator);
			Forge->Initialize(Seat, bGrove ? TEXT("EMR_B07") : TEXT("TAI_B07"));
			Forge->SetMaxHealth(2100);
			if (!Lines->Queue(Seat, Lab, TEXT("Age3")))
			{
				return false;
			}
			for (int32 Step = 0; Step < 1900 && !Lines->GetJobs(Lab).IsEmpty(); ++Step)
			{
				Lines->AdvanceOneStep();
			}
			if (Lines->Age(Seat) != 3)
			{
				return false;
			}
		}
		auto* Site = World->SpawnActor<ARealmBuilding>(Center,FRotator::ZeroRotator);
		SiteId = Site->Initialize(Seat,Spec->Id);
		Site->SetMaxHealth(Spec->Health);
		if (bAdvanced)
		{
			if (Lines->Queue(Seat, SiteId, bGrove ? TEXT("EMR_U15") : TEXT("TAI_U15")))
			{
				return false;
			}
			auto* Shrine = World->SpawnActor<ARealmBuilding>(Center + FVector(4100., -1800., 0.), FRotator::ZeroRotator);
			Shrine->Initialize(Seat, bGrove ? TEXT("EMR_B12") : TEXT("TAI_B12"));
			Shrine->SetMaxHealth(2500);
		}
		FRealmBlockout::Dress(Site,Data);
		const FVector Exit = FRealmPlacement::ExitPoint(*Spec,Center,bAir);
		auto* Guard = World->SpawnActor<ARealmUnit>(Exit,FRotator::ZeroRotator);
		const FName GroundGuard = bEmerald ? TEXT("EMR_U02") : TEXT("TAI_U02");
		const FName AirGuard = bEmerald ? TEXT("EMR_U11") : TEXT("TAI_U11");
		GuardId = Guard->Initialize(Seat,bAir ? AirGuard : GroundGuard);
		Guard->SetMaxHealth(500);
		FRealmBlockout::Dress(Guard,Data);
		if (Seat == 1)
		{
			auto* Observer = World->SpawnActor<ARealmUnit>(Center + (bGrove ? FVector(750.,360.,0.) : FVector(0.,-940.,0.)),FRotator::ZeroRotator);
			Observer->Initialize(0,TEXT("FED_U01"));
			Observer->SetMaxHealth(5000);
			FRealmBlockout::Dress(Observer,Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return SiteId && GuardId;
	}

	inline bool Stage(UWorld* World, uint8 Seat, uint32& SiteId, uint32& GuardId, bool bAir, bool bAltar = false)
	{
		return StageSite(World, Seat, SiteId, GuardId, bAltar ? TEXT("TAI_B11") : bAir ? TEXT("TAI_B08") : TEXT("TAI_B07"), bAir);
	}

	// Skip the idle part of a long training cycle. Payment, the last five seconds and delivery use the normal line.
	inline uint32 PrepareRecruit(URealmProductionComponent* Lines, uint8 Seat, uint32 Site, FName Type)
	{
		const uint32 Job = Lines->Queue(Seat, Site, Type);
		for (int32 Step = 0; Job && Step < 1800; ++Step)
		{
			const auto& Jobs = Lines->GetJobs(Site);
			if (Jobs.IsEmpty() || Jobs[0].Id != Job)
			{
				return 0;
			}
			if (Jobs[0].Duration - Jobs[0].Steps <= 100)
			{
				return Job;
			}
			Lines->AdvanceOneStep();
		}
		return 0;
	}
}
