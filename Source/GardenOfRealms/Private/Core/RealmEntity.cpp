#include "Core/RealmEntity.h"
#include "Art/RealmWorkshopVisual.h"
#include "Art/RealmLifeSpringVisual.h"
#include "Art/RealmCouncilVisual.h"
#include "Art/RealmStationVisual.h"
#include "Art/RealmRefineryVisual.h"
#include "Art/RealmBarracksVisual.h"
#include "Art/RealmSpiritCircleVisual.h"
#include "Art/RealmBranchSanctumVisual.h"
#include "Art/RealmSwordWardVisual.h"
#include "Art/RealmVineTowerVisual.h"
#include "Art/RealmThunderArrayVisual.h"
#include "Art/RealmScriptureHallVisual.h"
#include "Art/RealmElderCouncilVisual.h"
#include "Art/RealmBeastPenVisual.h"
#include "Art/RealmEagleNestVisual.h"
#include "Art/RealmWindTreeVisual.h"
#include "Art/RealmMigrationCampVisual.h"
#include "Art/RealmAncientGroveVisual.h"
#include "Art/RealmWorldBloomVisual.h"
#include "Art/RealmSpiritForgeVisual.h"
#include "Art/RealmSwordPeakVisual.h"
#include "Art/RealmTribulationAltarVisual.h"
#include "Art/RealmHeavenShrineVisual.h"
#include "Art/RealmCampusVisual.h"
#include "Art/RealmArcaneTowerVisual.h"
#include "Art/RealmArcaneIndustryVisual.h"
#include "Art/RealmArcaneSkyVisual.h"
#include "Art/RealmArcaneGateVisual.h"
#include "Art/RealmObservatoryVisual.h"
#include "Art/RealmFusionVisual.h"
#include "Art/RealmSentryVisual.h"
#include "Art/RealmOutpostVisual.h"
#include "Art/RealmQuantumVisual.h"
#include "Art/RealmRelayVisual.h"
#include "Art/RealmSkyShieldVisual.h"
#include "Art/RealmAirbaseVisual.h"
#include "Art/RealmResearchLabVisual.h"
#include "Art/RealmSanctumVisual.h"
#include "Art/RealmScoutVisual.h"
#include "Art/RealmTrackedVisual.h"
#include "Art/RealmHaulerVisual.h"
#include "Art/RealmCollectorVisual.h"
#include "Art/RealmPuppetVisual.h"
#include "Art/RealmPackTrainVisual.h"
#include "Art/RealmSoulCartVisual.h"
#include "Art/RealmFamiliarVisual.h"
#include "Art/RealmDiscipleVisual.h"
#include "Art/RealmTaixuInfantryVisual.h"
#include "Art/RealmSwordRiderVisual.h"
#include "Art/RealmSkyJunkVisual.h"
#include "Art/RealmSkyDragonVisual.h"
#include "Art/RealmRiflemanVisual.h"
#include "Art/RealmAerieVisual.h"
#include "Art/RealmColossusVisual.h"
#include "Art/RealmFixedWingVisual.h"
#include "Art/RealmOpticalMech.h"
#include "Art/RealmJammer.h"
#include "Art/RealmTaiyue.h"
#include "Art/RealmSkyCarrier.h"
#include "Art/RealmElfScoutVisual.h"
#include "Art/RealmEmeraldInfantryVisual.h"
#include "Art/RealmNightInfantryVisual.h"
#include "Art/RealmEmeraldMountVisual.h"
#include "Art/RealmEmeraldEliteVisual.h"
#include "Art/RealmWraithScoutVisual.h"
#include "Art/RealmArmoredBearVisual.h"
#include "Art/RealmTimberBeastVisual.h"
#include "Art/RealmSwordmasterVisual.h"
#include "Art/RealmBlackKnightVisual.h"
#include "Art/RealmNightmareVisual.h"
#include "Art/RealmNamePriestVisual.h"
#include "Art/RealmNameTowerVisual.h"
#include "Art/RealmMemoryGalleryVisual.h"
#include "Art/RealmBlackIronFoundryVisual.h"
#include "Art/RealmNightWingNestVisual.h"
#include "Art/RealmSoulSpireVisual.h"
#include "Art/RealmNetherSteleVisual.h"
#include "Art/RealmAncientTombVisual.h"
#include "Art/RealmSoulPalaceVisual.h"
#include "Art/RealmBoneWatchVisual.h"
#include "Art/RealmNightWingsVisual.h"
#include "Art/RealmNightVeilVisual.h"
#include "Art/RealmNightBoneVisual.h"
#include "Art/RealmCorrosionCartVisual.h"
#include "Art/RealmSwordCannonVisual.h"
#include "Art/RealmGolemVisual.h"
#include "Art/RealmPyromancerVisual.h"
#include "Art/RealmScholarVisual.h"
#include "Art/RealmFactoryVisual.h"

#include "Core/RealmTypes.h"
#include "Commands/RealmOrderRouter.h"
#include "Buildings/RealmBuilding.h"
#include "Core/RealmBlockout.h"
#include "Economy/RealmHarvestComponent.h"
#include "Network/RealmSeatView.h"
#include "Units/RealmUnit.h"

ARealmEntity::ARealmEntity()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));
}

uint32 ARealmEntity::Initialize(uint8 Seat, FName Definition)
{
	return Seat < MaxRealmSeats ? RegisterEntity(Seat, Definition) : 0;
}

uint32 ARealmEntity::RegisterEntity(uint8 Seat, FName Definition)
{
	auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	if (!Registry || !HasAuthority() || IsActorBeingDestroyed() || EntityId != 0
		|| Definition.IsNone() || Registry->NextId == 0)
	{
		return 0;
	}
	OwnerSeat = Seat;
	DefinitionId = Definition;
	EntityId = Registry->NextId++;
	Registry->Entities.Add(EntityId, this);
	SetVisibleTo(Seat, true);
	return EntityId;
}

void ARealmEntity::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>())
	{
		Registry->Entities.Remove(EntityId);
	}
	if (auto* Router = GetWorld()->GetSubsystem<URealmOrderRouter>())
	{
		Router->Retire(EntityId);
	}
	Super::EndPlay(Reason);
}

void ARealmEntity::SetVisibleTo(uint8 Seat, bool bVisible)
{
	if (Seat < MaxRealmSeats)
	{
		const uint8 Flag = 1 << Seat;
		VisibleSeats = bVisible ? VisibleSeats | Flag : VisibleSeats & ~Flag;
	}
}

bool ARealmEntity::IsVisibleTo(uint8 Seat) const
{
	return Seat < MaxRealmSeats && (VisibleSeats & (1 << Seat)) != 0;
}

ARealmEntity* URealmEntityRegistry::Find(uint32 Id) const
{
	ARealmEntity* Entity = Entities.FindRef(Id).Get();
	return Entity && !Entity->IsActorBeingDestroyed() ? Entity : nullptr;
}

TArray<uint32> URealmEntityRegistry::VisibleIds(uint8 Seat) const
{
	TArray<uint32> Ids;
	for (const auto& Pair : Entities)
	{
		const ARealmEntity* Entity = Pair.Value.Get();
		if (Entity && !Entity->IsActorBeingDestroyed() && Entity->IsVisibleTo(Seat))
		{
			Ids.Add(Pair.Key);
		}
	}
	return Ids;
}

TArray<uint32> URealmEntityRegistry::OwnedIds(uint8 Seat) const
{
	TArray<uint32> Ids;
	for (const auto& Pair : Entities)
	{
		const ARealmEntity* Entity = Pair.Value.Get();
		if (Entity && !Entity->IsActorBeingDestroyed() && Entity->GetOwnerSeat() == Seat)
		{
			Ids.Add(Pair.Key);
		}
	}
	return Ids;
}

void URealmEntityRegistry::ApplyView(const FRealmSeatView& View, const URealmCatalogAsset* Data)
{
	if (GetWorld()->GetNetMode() != NM_Client || !Data)
	{
		return;
	}
	TArray<uint32> Previous;
	Entities.GetKeys(Previous);
	TSet<uint32> Live;
	for (const auto& Item : View.Entities)
	{
		if (Item.bRemembered)
		{
			continue;
		}
		Live.Add(Item.Id);
		auto* Actor = Find(Item.Id);
		if (!Actor)
		{
			UClass* Class = Item.bBuilding ? ARealmBuilding::StaticClass() :
				Item.Definition == TEXT("SoulLamp") ? ARealmSoulLamp::StaticClass() :
				Item.Definition == TEXT("CrystalDeposit") ? ARealmDeposit::StaticClass() : ARealmUnit::StaticClass();
			Actor = GetWorld()->SpawnActor<ARealmEntity>(Class, Item.Location, FRotator::ZeroRotator);
			if (!Actor)
			{
				continue;
			}
			Actor->EntityId = Item.Id;
			Actor->DefinitionId = Item.Definition;
			Actor->OwnerSeat = Item.Owner;
			Actor->SetVisibleTo(View.Seat, true);
			Entities.Add(Item.Id, Actor);
			FRealmBlockout::Dress(Actor, Data);
			// A newly detected enemy has already finished activating its cloak.
			if (Item.bConcealed && Item.Owner != View.Seat)
			{
				if (auto* Mech = Actor->FindComponentByClass<URealmOpticalMech>())
				{
					Mech->ShowDetected();
				}
				if (auto* Infantry = Actor->FindComponentByClass<URealmTaixuInfantryVisual>())
				{
					Infantry->SetShadeConcealed(true);
				}
			}
		}
		Actor->SetActorLocation(Item.Location);
		if (Item.Definition == TEXT("ARC_B01") || Item.Definition == TEXT("TAI_B01") || Item.Definition == TEXT("NGT_B01"))
		{
			if (auto* Visual = Actor->FindComponentByClass<URealmSanctumVisual>())
			{
				Visual->Present(Item.Health, Item.MaxHealth, Item.Jobs);
			}
		}
		if (Item.Definition == TEXT("FED_B01"))
		{
			if (auto* Visual = Actor->FindComponentByClass<URealmStationVisual>())
			{
				Visual->Present(Item.Health, Item.MaxHealth, Item.Jobs);
			}
		}
		if (Item.Definition == TEXT("EMR_B01"))
		{
			if (auto* Visual = Actor->FindComponentByClass<URealmCouncilVisual>())
			{
				Visual->Present(Item.Health, Item.MaxHealth);
			}
		}
		if (Item.Definition == TEXT("EMR_B04"))
		{
			if (auto* Spring = Actor->FindComponentByClass<URealmLifeSpringVisual>())
			{
				Spring->ObserveHealth(Item.Health);
			}
		}
		if (Item.Definition == TEXT("EMR_B03"))
		{
			if (auto* Visual = Actor->FindComponentByClass<URealmWorkshopVisual>())
			{
				Visual->ObserveHealth(Item.Health);
				Visual->PresentProduction(Item.Jobs);
			}
		}
		if (Item.Definition == TEXT("FED_B07") && Item.Owner == View.Seat)
		{
			if (auto* Visual = Actor->FindComponentByClass<URealmFactoryVisual>())
			{
				Visual->Present(Item.bHeavyLine, Item.bPowered, Item.AbilityCooldown, View.Technologies.Contains(TEXT("FED_T11")), Item.Jobs);
			}
		}
		if (Item.Definition == TEXT("EMR_U01"))
		{
			if (auto* Visual = Actor->FindComponentByClass<URealmPackTrainVisual>())
			{
				Visual->Present(Item.Health, Item.CarriedCrystals, Item.bFullAtLoading, Item.HaulProgress);
			}
		}
		if (Item.Definition == TEXT("NGT_U01"))
		{
			if (auto* Visual = Actor->FindComponentByClass<URealmSoulCartVisual>())
			{
				Visual->Present(Item.Health, Item.CarriedCrystals, Item.bFullAtLoading, Item.HaulProgress);
			}
		}
		if (Item.Definition == TEXT("TAI_U01"))
		{
			if (auto* Visual = Actor->FindComponentByClass<URealmPuppetVisual>())
			{
				Visual->Present(Item.Health, Item.CarriedCrystals, Item.bFullAtLoading, Item.HaulProgress);
			}
		}
		if (Item.Definition == TEXT("ARC_U01"))
		{
			if (auto* Visual = Actor->FindComponentByClass<URealmCollectorVisual>())
			{
				Visual->Present(Item.Health, Item.CarriedCrystals, Item.bFullAtLoading, Item.HaulProgress);
			}
		}
		if (Item.Definition == TEXT("FED_U01"))
		{
			if (auto* Visual = Actor->FindComponentByClass<URealmHaulerVisual>())
			{
				Visual->UpdateHaul(Item.CarriedCrystals, Item.bFullAtLoading,
					Item.CarriedCrystals ? 0 : Item.HaulProgress, Item.CarriedCrystals ? Item.HaulProgress : 0);
			}
		}
		if (auto* Lamp = Cast<ARealmSoulLamp>(Actor))
		{
			Lamp->Remaining = Item.LampSteps;
		}
		if (auto* Mine = Cast<ARealmDeposit>(Actor))
		{
			Mine->Remaining = Item.Stock;
			Actor->PickHeight = 365.;
			Actor->PickRadius = 340.;
		}
	}
	for (uint32 Id : Previous)
	{
		if (!Live.Contains(Id))
		{
			if (auto* Actor = Find(Id))
			{
				if (View.DestroyedVehicles.Contains(Id))
				{
				if (auto* Mage = Actor->FindComponentByClass<URealmPyromancerVisual>())
				{
					Mage->Wreck();
				}
					if (auto* Scholar = Actor->FindComponentByClass<URealmScholarVisual>())
					{
						Scholar->Wreck();
					}
					if (auto* Golem = Actor->FindComponentByClass<URealmGolemVisual>())
					{
						Golem->Wreck();
					}
					if (auto* Cannon = Actor->FindComponentByClass<URealmSwordCannonVisual>())
					{
						Cannon->Wreck();
					}
					if (auto* Swordmaster = Actor->FindComponentByClass<URealmSwordmasterVisual>())
					{
						Swordmaster->Wreck();
					}
					if (auto* Nightmare = Actor->FindComponentByClass<URealmNightmareVisual>())
					{
						Nightmare->Wreck();
					}
					if (auto* NamePriest = Actor->FindComponentByClass<URealmNamePriestVisual>())
					{
						NamePriest->Wreck();
					}
					if (auto* NightWings = Actor->FindComponentByClass<URealmNightWingsVisual>())
					{
						NightWings->Wreck();
					}
					if (auto* NightVeil = Actor->FindComponentByClass<URealmNightVeilVisual>())
					{
						NightVeil->Wreck();
					}
					if (auto* NightBone = Actor->FindComponentByClass<URealmNightBoneVisual>())
					{
						NightBone->Wreck();
					}
					if (auto* BlackKnight = Actor->FindComponentByClass<URealmBlackKnightVisual>())
					{
						BlackKnight->Wreck();
					}
					if (auto* CorrosionCart = Actor->FindComponentByClass<URealmCorrosionCartVisual>())
					{
						CorrosionCart->Wreck();
					}
					if (auto* Scout = Actor->FindComponentByClass<URealmElfScoutVisual>())
					{
						Scout->Wreck();
					}
					if (auto* Infantry = Actor->FindComponentByClass<URealmNightInfantryVisual>())
					{
						Infantry->Wreck();
					}
					if (auto* Infantry = Actor->FindComponentByClass<URealmEmeraldInfantryVisual>())
					{
						Infantry->Wreck();
					}
					if (auto* Mount = Actor->FindComponentByClass<URealmEmeraldMountVisual>())
					{
						Mount->Wreck();
					}
					if (auto* Elite = Actor->FindComponentByClass<URealmEmeraldEliteVisual>())
					{
						Elite->Wreck();
					}
					if (auto* Scout = Actor->FindComponentByClass<URealmWraithScoutVisual>())
					{
						Scout->Wreck();
					}
					if (auto* Bear = Actor->FindComponentByClass<URealmArmoredBearVisual>())
					{
						Bear->Wreck();
					}
					if (auto* Beast = Actor->FindComponentByClass<URealmTimberBeastVisual>())
					{
						Beast->Wreck();
					}
					if (auto* ResearchLab = Actor->FindComponentByClass<URealmResearchLabVisual>())
					{
						ResearchLab->Wreck();
					}
					if (auto* Airbase = Actor->FindComponentByClass<URealmAirbaseVisual>())
					{
						Airbase->Wreck();
					}
					if (auto* SkyShield = Actor->FindComponentByClass<URealmSkyShieldVisual>())
					{
						SkyShield->Wreck();
					}
					if (auto* Outpost = Actor->FindComponentByClass<URealmOutpostVisual>())
					{
						Outpost->Wreck();
					}
					if (auto* Quantum = Actor->FindComponentByClass<URealmQuantumVisual>())
					{
						Quantum->Wreck();
					}
					if (auto* Relay = Actor->FindComponentByClass<URealmRelayVisual>())
					{
						Relay->Wreck();
					}
					if (auto* Sentry = Actor->FindComponentByClass<URealmSentryVisual>())
					{
						Sentry->Wreck();
					}
					if (auto* Fusion = Actor->FindComponentByClass<URealmFusionVisual>())
					{
						Fusion->Wreck();
					}
					if (auto* Sky = Actor->FindComponentByClass<URealmArcaneSkyVisual>())
					{
						Sky->Wreck();
					}
					if (auto* Observatory = Actor->FindComponentByClass<URealmObservatoryVisual>())
					{
						Observatory->Wreck();
					}
					if (auto* Gate = Actor->FindComponentByClass<URealmArcaneGateVisual>())
					{
						Gate->Wreck();
					}
					if (auto* Industry = Actor->FindComponentByClass<URealmArcaneIndustryVisual>())
					{
						Industry->Wreck();
					}
					if (auto* Tower = Actor->FindComponentByClass<URealmArcaneTowerVisual>())
					{
						Tower->Wreck();
					}
					if (auto* Campus = Actor->FindComponentByClass<URealmCampusVisual>())
					{
						Campus->Wreck();
					}
					if (auto* Circle = Actor->FindComponentByClass<URealmSpiritCircleVisual>())
					{
						Circle->Wreck();
					}
					if (auto* Branch = Actor->FindComponentByClass<URealmBranchSanctumVisual>())
					{
						Branch->Wreck();
					}
					if (auto* Ward = Actor->FindComponentByClass<URealmSwordWardVisual>())
					{
						Ward->Wreck();
					}
					if (auto* Tower = Actor->FindComponentByClass<URealmVineTowerVisual>())
					{
						Tower->Wreck();
					}
					if (auto* Thunder = Actor->FindComponentByClass<URealmThunderArrayVisual>())
					{
						Thunder->Wreck();
					}
					if (auto* Hall = Actor->FindComponentByClass<URealmScriptureHallVisual>())
					{
						Hall->Wreck();
					}
					if (auto* Elders = Actor->FindComponentByClass<URealmElderCouncilVisual>())
					{
						Elders->Wreck();
					}
					if (auto* Pen = Actor->FindComponentByClass<URealmBeastPenVisual>())
					{
						Pen->Wreck();
					}
					if (auto* Nest = Actor->FindComponentByClass<URealmEagleNestVisual>())
					{
						Nest->Wreck();
					}
					if (auto* Wind = Actor->FindComponentByClass<URealmWindTreeVisual>())
					{
						Wind->Wreck();
					}
					if (auto* Camp = Actor->FindComponentByClass<URealmMigrationCampVisual>())
					{
						Camp->Wreck();
					}
					if (auto* Grove = Actor->FindComponentByClass<URealmAncientGroveVisual>())
					{
						Grove->Wreck();
					}
					if (auto* Bloom = Actor->FindComponentByClass<URealmWorldBloomVisual>())
					{
						Bloom->Wreck();
					}
					if (auto* Forge = Actor->FindComponentByClass<URealmSpiritForgeVisual>())
					{
						Forge->Wreck();
					}
					if (auto* Peak = Actor->FindComponentByClass<URealmSwordPeakVisual>())
					{
						Peak->Wreck();
					}
					if (auto* Altar = Actor->FindComponentByClass<URealmTribulationAltarVisual>())
					{
						Altar->Wreck();
					}
					if (auto* Shrine = Actor->FindComponentByClass<URealmHeavenShrineVisual>())
					{
						Shrine->Wreck();
					}
					if (auto* NameTower = Actor->FindComponentByClass<URealmNameTowerVisual>())
					{
						NameTower->Wreck();
					}
					if (auto* MemoryGallery = Actor->FindComponentByClass<URealmMemoryGalleryVisual>())
					{
						MemoryGallery->Wreck();
					}
					if (auto* BlackIronFoundry = Actor->FindComponentByClass<URealmBlackIronFoundryVisual>())
					{
						BlackIronFoundry->Wreck();
					}
					if (auto* NightWingNest = Actor->FindComponentByClass<URealmNightWingNestVisual>())
					{
						NightWingNest->Wreck();
					}
					if (auto* SoulSpire = Actor->FindComponentByClass<URealmSoulSpireVisual>())
					{
						SoulSpire->Wreck();
					}
					if (auto* NetherStele = Actor->FindComponentByClass<URealmNetherSteleVisual>())
					{
						NetherStele->Wreck();
					}
					if (auto* AncientTomb = Actor->FindComponentByClass<URealmAncientTombVisual>())
					{
						AncientTomb->Wreck();
					}
					if (auto* SoulPalace = Actor->FindComponentByClass<URealmSoulPalaceVisual>())
					{
						SoulPalace->Wreck();
					}
					if (auto* BoneWatch = Actor->FindComponentByClass<URealmBoneWatchVisual>())
					{
						BoneWatch->Wreck();
					}
					if (auto* Barracks = Actor->FindComponentByClass<URealmBarracksVisual>())
					{
						Barracks->Wreck();
					}
					if (auto* Refinery = Actor->FindComponentByClass<URealmRefineryVisual>())
					{
						Refinery->Wreck();
					}
					if (auto* Workshop = Actor->FindComponentByClass<URealmWorkshopVisual>())
					{
						Workshop->Wreck();
					}
					if (auto* LifeSpring = Actor->FindComponentByClass<URealmLifeSpringVisual>())
					{
						LifeSpring->Wreck();
					}
					if (auto* Ship = Actor->FindComponentByClass<URealmSkyCarrier>())
					{
						Ship->Wreck();
					}
					if (auto* Taiyue = Actor->FindComponentByClass<URealmTaiyue>())
					{
						Taiyue->Wreck();
					}
					if (auto* Jammer = Actor->FindComponentByClass<URealmJammer>())
					{
						Jammer->Wreck();
					}
					if (auto* Mech = Actor->FindComponentByClass<URealmOpticalMech>())
					{
						Mech->Wreck();
					}
					if (auto* Aerie = Actor->FindComponentByClass<URealmAerieVisual>())
					{
						Aerie->Wreck();
					}
					if (auto* Colossus = Actor->FindComponentByClass<URealmColossusVisual>())
					{
						Colossus->Wreck();
					}
					if (auto* Wing = Actor->FindComponentByClass<URealmFixedWingVisual>())
					{
						Wing->Wreck();
					}
					if (auto* Drone = Actor->FindComponentByClass<URealmDroneHull>())
					{
						Drone->Wreck();
					}
					if (auto* Rifleman = Actor->FindComponentByClass<URealmRiflemanVisual>())
					{
						Rifleman->Wreck();
					}
					if (auto* Ship = Actor->FindComponentByClass<URealmSkyJunkVisual>())
					{
						Ship->Wreck();
					}
					if (auto* Dragon = Actor->FindComponentByClass<URealmSkyDragonVisual>())
					{
						Dragon->Wreck();
					}
					if (auto* Rider = Actor->FindComponentByClass<URealmSwordRiderVisual>())
					{
						Rider->Wreck();
					}
					if (auto* Infantry = Actor->FindComponentByClass<URealmTaixuInfantryVisual>())
					{
						Infantry->Wreck();
					}
					if (auto* Disciple = Actor->FindComponentByClass<URealmDiscipleVisual>())
					{
						Disciple->Wreck();
					}
					if (auto* Familiar = Actor->FindComponentByClass<URealmFamiliarVisual>())
					{
						Familiar->Wreck();
					}
					if (auto* Train = Actor->FindComponentByClass<URealmPackTrainVisual>())
					{
						Train->Wreck();
					}
					if (auto* Cart = Actor->FindComponentByClass<URealmSoulCartVisual>())
					{
						Cart->Wreck();
					}
					if (auto* Puppet = Actor->FindComponentByClass<URealmPuppetVisual>())
					{
						Puppet->Wreck();
					}
					if (auto* Collector = Actor->FindComponentByClass<URealmCollectorVisual>())
					{
						Collector->Wreck();
					}
					if (auto* Scout = Actor->FindComponentByClass<URealmScoutVisual>())
					{
						Scout->Wreck();
					}
					if (auto* Tank = Actor->FindComponentByClass<URealmTrackedVisual>())
					{
						Tank->Wreck();
					}
				}
				// Losing sight preserves a remembered building. Clearing a defeated player's
				// entire view must not play the deaths of the other seats' cores.
				if (Actor->GetOwnerSeat() == View.Seat || (View.Core != 0
					&& !View.Entities.ContainsByPredicate([Id](const auto& Item) { return Item.Id == Id; })))
				{
					if (auto* Council = Actor->FindComponentByClass<URealmCouncilVisual>())
					{
						Council->Extinguish();
					}
					if (auto* Sanctum = Actor->FindComponentByClass<URealmSanctumVisual>())
					{
						Sanctum->Extinguish();
					}
					if (auto* Station = Actor->FindComponentByClass<URealmStationVisual>())
					{
						Station->Extinguish();
					}
				}
				Actor->Destroy();
			}
			Entities.Remove(Id);
		}
	}
	// A workshop may follow its carrier in the same snapshot.
	for (const auto& Item : View.Entities)
	{
		if (!Item.bRemembered && Item.Definition == TEXT("EMR_U09"))
		{
			auto* Beast = Find(Item.Id);
			if (auto* Visual = Beast ? Beast->FindComponentByClass<URealmWorkshopVisual>() : nullptr)
			{
				Visual->Present(Item.CampPhase, Item.CampSteps, Item.CampWorkshop, Item.CampCell,
					View.Technologies.Contains(TEXT("EMR_T11")), Item.bCampBlocked);
			}
		}
	}
}
