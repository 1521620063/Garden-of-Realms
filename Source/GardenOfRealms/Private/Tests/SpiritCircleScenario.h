#pragma once

#include "Buildings/RealmBuilding.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmCatalogAsset.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Units/RealmUnit.h"

namespace SpiritCircleScenario
{
	inline const FVector Center(-100.,-11400.,0.);

	inline bool Stage(UWorld* World, uint8 Seat, uint32& SiteId, uint32& PupilId, bool bBranch = false)
	{
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data || !Router->Civilization.IsValid())
		{
			return false;
		}
		auto* Site = World->SpawnActor<ARealmBuilding>(Center,FRotator::ZeroRotator);
		SiteId = Site->Initialize(Seat,bBranch ? TEXT("TAI_B10") : TEXT("TAI_B04"));
		Site->SetMaxHealth(bBranch ? 1450 : 950);
		FRealmBlockout::Dress(Site,Data);
		const FVector Points[] = {{-650.,0.,0.},{560.,400.,0.},{560.,-400.,0.}};
		for (int32 I = 0; I < 3; ++I)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Center + Points[I],FRotator::ZeroRotator);
			const uint32 Id = Unit->Initialize(Seat,TEXT("TAI_U03"));
			Unit->SetMaxHealth(155);
			FRealmBlockout::Dress(Unit,Data);
			if (!I)
			{
				PupilId = Id;
			}
		}
		// Seed only the training clock. All orders, timers and exits afterwards run in the match.
		auto& Rules = Router->Civilization->Cultivation;
		for (int32 I = 0; I < 10000; ++I)
		{
			Rules.AdvanceOneStep();
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return SiteId && PupilId && Rules.Points(PupilId) >= 100;
	}

	inline bool Submit(UWorld* World, uint8 Seat, uint32 Source, uint32 Target = 0, bool bStop = false)
	{
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		FRealmOrder Order;
		Order.Kind = bStop ? ERealmOrderKind::Stop : ERealmOrderKind::Ability;
		Order.Sequence = Router->LastConsumed(Seat) + 1;
		Order.UnitIds = {Source};
		Order.TargetEntityId = Target;
		if (!bStop)
		{
			Order.DefinitionId = TEXT("TAI_A16");
		}
		return Router->Submit(Seat,Order) == ERealmOrderResult::Accepted;
	}
}
