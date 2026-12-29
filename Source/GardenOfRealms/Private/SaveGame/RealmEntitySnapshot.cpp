#include "SaveGame/RealmEntitySnapshot.h"

#include "Buildings/RealmBuilding.h"
#include "Civilizations/RealmSoulLedger.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmMatchRules.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Units/RealmUnit.h"

namespace
{
constexpr uint32 RosterVersion = 1;

bool Offline(const URealmHarvestComponent& Harvest, const FRealmMatchConfig& Config)
{
	if (!Harvest.GetWorld() || Harvest.GetWorld()->GetNetMode() != NM_Standalone || !Harvest.GetOwner()
		|| !Harvest.GetOwner()->HasAuthority() || FRealmMatchRules::Validate(Config) != ERealmConfigResult::Valid)
	{
		return false;
	}
	for (int32 I = 0; I < Config.Seats.Num(); ++I)
	{
		const auto& Seat = Config.Seats[I];
		if (Seat.SeatId != I || Seat.ControllerKind != (I ? ERealmControllerKind::AI : ERealmControllerKind::Human))
		{
			return false;
		}
	}
	return true;
}

struct FRecord
{
	uint32 Id = 0;
	uint8 Owner = MAX_uint8;
	uint8 Visible = 0;
	uint8 Hidden = 0;
	uint8 Layer = 0;
	FName Type;
	FVector Point = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;

	UClass* Transfer(FArchive& Ar, const FRealmMatchConfig& Config, const FRealmCatalog& Catalog)
	{
		Ar << Id << Owner << Visible << Hidden << Layer;
		Ar << Point.X << Point.Y << Point.Z << Rotation.Pitch << Rotation.Yaw << Rotation.Roll;
		ANSICHAR Name[24] = {};
		if (Ar.IsSaving())
		{
			const FString Text = Type.ToString();
			if (Text.Len() >= UE_ARRAY_COUNT(Name))
			{
				return nullptr;
			}
			FCStringAnsi::Strncpy(Name, TCHAR_TO_ANSI(*Text), UE_ARRAY_COUNT(Name));
		}
		Ar.Serialize(Name, sizeof(Name));
		if (Ar.IsError() || !Id || Name[23] || !Name[0] || Hidden > 1 || Layer > 1
			|| Visible >= (1 << Config.Seats.Num()) || Point.ContainsNaN() || Rotation.ContainsNaN()
			|| Point.GetAbsMax() > 26000. + 6000. * (Config.Seats.Num() - 2))
		{
			return nullptr;
		}
		if (FCStringAnsi::Strcmp(Name, "CrystalDeposit") == 0)
		{
			Type = TEXT("CrystalDeposit");
			return Owner == MAX_uint8 && !Layer ? ARealmDeposit::StaticClass() : nullptr;
		}
		if (!Config.Seats.IsValidIndex(Owner))
		{
			return nullptr;
		}
		const auto Code = Config.Seats[Owner].CivilizationId;
		if (FCStringAnsi::Strcmp(Name, "SoulLamp") == 0)
		{
			Type = TEXT("SoulLamp");
			return Code == TEXT("NGT") ? ARealmSoulLamp::StaticClass() : nullptr;
		}
		Type = FName(Name, FNAME_Find);
		if (const auto* Unit = Catalog.GetUnits().Find(Type))
		{
			return !Layer && Unit->CivilizationId == Code ? ARealmUnit::StaticClass() : nullptr;
		}
		const auto* Site = Catalog.GetBuildings().Find(Type);
		return !Layer && Site && Site->CivilizationId == Code ? ARealmBuilding::StaticClass() : nullptr;
	}
};
}

bool FRealmEntitySnapshot::State(FArchive& Ar, ARealmEntity& Entity, const URealmCatalogAsset& Data)
{
	if (auto* Mine = Cast<ARealmDeposit>(&Entity))
	{
		Ar << Mine->Remaining;
		return !Ar.IsError() && Mine->Remaining >= 0;
	}
	if (auto* Lamp = Cast<ARealmSoulLamp>(&Entity))
	{
		Ar << Lamp->DeathId << Lamp->Remaining;
		return !Ar.IsError() && Lamp->DeathId && Lamp->Remaining > 0 && Lamp->Remaining <= 800;
	}
	const auto& Catalog = Data.GetCatalog();
	if (auto* B = Cast<ARealmBuilding>(&Entity))
	{
		const auto& Spec = Catalog.GetBuildings().FindChecked(B->GetDefinitionId());
		Ar << B->BaseHealth << B->MaxHealth << B->Health << B->LockSteps << B->CanopySteps;
		return !Ar.IsError() && B->BaseHealth == Spec.Health && B->MaxHealth >= B->BaseHealth
			&& B->MaxHealth <= 2 * Spec.Health && B->Health > 0 && B->Health <= B->MaxHealth
			&& B->LockSteps >= 0 && B->LockSteps <= 100 && B->CanopySteps <= 100;
	}
	auto& U = *CastChecked<ARealmUnit>(&Entity);
	const auto& Spec = Catalog.GetUnits().FindChecked(U.GetDefinitionId());
	Ar << U.BaseHealth << U.MaxHealth << U.Health << U.Shield << U.ShieldCapacity;
	Ar << U.LockOrigin.X << U.LockOrigin.Y << U.LockOrigin.Z << U.LockTarget << U.LockRemaining;
	Ar << U.RuneRemaining << U.BindRemaining << U.ArmorBreakRemaining << U.ShatterRemaining
		<< U.StunRemaining << U.CloudRemaining << U.DeployRemaining << U.RushRemaining
		<< U.BeastRemaining << U.MobileRemaining << U.MobileReadyIn << U.BarrierRecovery
		<< U.BlackGuardSteps << U.BlackGuardCooldown << U.StarSlowSteps << U.ThunderSteps
		<< U.WingLockSteps << U.CombatSkillReadyIn << U.StationarySteps;
	Ar << U.LastChargePosition.X << U.LastChargePosition.Y << U.LastChargePosition.Z;
	uint8 Flags = uint8(U.bRunesArmed) | (U.bSiegeLocked << 1) | (U.bRushArmed << 2)
		| (U.bSwordArmed << 3) | (U.bInShieldWall << 4) | (U.bTrackingCharge << 5);
	Ar << Flags;
	if (Ar.IsLoading())
	{
		U.bRunesArmed = (Flags & 1) != 0;
		U.bSiegeLocked = (Flags & 2) != 0;
		U.bRushArmed = (Flags & 4) != 0;
		U.bSwordArmed = (Flags & 8) != 0;
		U.bInShieldWall = (Flags & 16) != 0;
		U.bTrackingCharge = (Flags & 32) != 0;
	}
	return !Ar.IsError() && Flags < 64 && U.BaseHealth == Spec.Health && U.MaxHealth >= U.BaseHealth
		&& U.MaxHealth <= Spec.Health * 2 && U.Health > 0 && U.Health <= U.MaxHealth
		&& U.Shield >= 0 && U.Shield <= U.ShieldCapacity && U.ShieldCapacity <= 10000
		&& !U.LockOrigin.ContainsNaN() && !U.LastChargePosition.ContainsNaN()
		&& U.LockRemaining <= U.LockDuration && (!U.LockRemaining || U.LockTarget)
		&& U.RuneRemaining <= 141 && U.BindRemaining <= 40 && U.ArmorBreakRemaining <= 140
		&& U.ShatterRemaining <= 100 && U.CloudRemaining <= 100 && U.DeployRemaining <= 60
		&& (!U.DeployRemaining || U.bSiegeLocked) && U.RushRemaining <= 120 && U.BeastRemaining >= 0
		&& U.MobileReadyIn >= 0 && U.BarrierRecovery >= 0 && U.BarrierRecovery <= 200
		&& U.BlackGuardSteps >= 0 && U.BlackGuardSteps <= 140 && U.BlackGuardCooldown >= 0
		&& U.StarSlowSteps >= 0 && U.StarSlowSteps <= 40 && U.ThunderSteps <= 80
		&& U.WingLockSteps <= 100 && U.CombatSkillReadyIn >= 0 && U.StationarySteps <= 60;
}

bool FRealmEntitySnapshot::Capture(const URealmHarvestComponent& Harvest, const URealmCatalogAsset& Data,
	const FRealmMatchConfig& Config, TArray<uint8>& Out)
{
	if (!Offline(Harvest, Config) || Harvest.Fleets.Num() != Config.Seats.Num())
	{
		return false;
	}
	const auto* Registry = Harvest.GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = Harvest.GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	TArray<uint32> Ids;
	Registry->Entities.GenerateKeyArray(Ids);
	Ids.RemoveAll([Registry](uint32 Id) { return !Registry->Find(Id); });
	Ids.Sort();
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	uint32 Version = RosterVersion;
	uint32 Next = Registry->NextId;
	int32 Count = Ids.Num();
	Writer << Version << Next << Count;
	for (const auto& Seat : Config.Seats)
	{
		uint32 Core = Harvest.GetCore(Seat.SeatId);
		Writer << Core;
	}
	for (uint32 Id : Ids)
	{
		auto* Entity = Registry->Find(Id);
		FRecord Record;
		Record.Id = Id;
		Record.Owner = Entity->OwnerSeat;
		Record.Visible = Entity->VisibleSeats;
		Record.Hidden = Entity->IsHidden();
		Record.Type = Entity->DefinitionId;
		Record.Point = Entity->GetActorLocation();
		Record.Rotation = Entity->GetActorRotation();
		Record.Layer = Entity->IsA<ARealmSoulLamp>() ? Nav->GetLayer(Id) : 0;
		if (Record.Transfer(Writer, Config, Data.GetCatalog()) != Entity->GetClass() || !State(Writer, *Entity, Data))
		{
			return false;
		}
	}
	if (!Next || Writer.IsError())
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool FRealmEntitySnapshot::Restore(URealmHarvestComponent& Harvest, const URealmCatalogAsset& Data,
	const FRealmMatchConfig& Config, const TArray<uint8>& Bytes)
{
	if (!Offline(Harvest, Config) || !Harvest.Fleets.IsEmpty() || !Harvest.Wallets.IsEmpty())
	{
		return false;
	}
	auto* World = Harvest.GetWorld();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Registry->NextId != 1 || !Registry->Entities.IsEmpty())
	{
		return false;
	}
	FMemoryReader Reader(Bytes, true);
	uint32 Version = 0;
	uint32 Next = 0;
	int32 Count = 0;
	Reader << Version << Next << Count;
	if (Reader.IsError() || Version != RosterVersion || !Next || Count <= 0 || Count > Bytes.Num() / 80)
	{
		return false;
	}
	TMap<uint8, FRealmConvoy> Fleets;
	TSet<uint32> Cores;
	for (const auto& Seat : Config.Seats)
	{
		auto& Fleet = Fleets.Add(Seat.SeatId);
		Fleet.Civilization = Seat.CivilizationId;
		Reader << Fleet.Core;
		if (Reader.IsError() || !Fleet.Core || Fleet.Core >= Next || Cores.Contains(Fleet.Core))
		{
			return false;
		}
		Cores.Add(Fleet.Core);
	}
	// Stage actors without registry IDs so even late failures cannot retire existing orders.
	TArray<ARealmEntity*> Pending;
	ON_SCOPE_EXIT
	{
		for (auto* Entity : Pending)
		{
			Entity->Destroy();
		}
	};
	TMap<uint32, uint8> LampLayers;
	TSet<uint32> Deaths;
	TSet<uint32> Live;
	uint32 Previous = 0;
	int32 Alive = 0;
	int32 Population[MaxRealmSeats] = {};
	for (int32 I = 0; I < Count; ++I)
	{
		FRecord Record;
		auto* Class = Record.Transfer(Reader, Config, Data.GetCatalog());
		if (!Class || Record.Id <= Previous || Record.Id >= Next)
		{
			return false;
		}
		const bool bCore = Record.Type.ToString().EndsWith(TEXT("_B01"));
		if (Cores.Contains(Record.Id) != bCore || (bCore && Fleets.FindChecked(Record.Owner).Core != Record.Id))
		{
			return false;
		}
		Alive += bCore;
		auto* Entity = World->SpawnActor<ARealmEntity>(Class, Record.Point, Record.Rotation);
		if (!Entity)
		{
			return false;
		}
		Pending.Add(Entity);
		Entity->OwnerSeat = Record.Owner;
		Entity->DefinitionId = Record.Type;
		Entity->VisibleSeats = Record.Visible;
		Entity->SetActorHiddenInGame(Record.Hidden != 0);
		if (!State(Reader, *Entity, Data))
		{
			return false;
		}
		if (auto* Lamp = Cast<ARealmSoulLamp>(Entity))
		{
			if (Lamp->DeathId >= Record.Id || Deaths.Contains(Lamp->DeathId) || Live.Contains(Lamp->DeathId))
			{
				return false;
			}
			Deaths.Add(Lamp->DeathId);
			if (Record.Layer)
			{
				LampLayers.Add(Record.Id, Record.Layer);
			}
		}
		if (Entity->IsA<ARealmUnit>() && ++Population[Record.Owner] > 80)
		{
			return false;
		}
		Previous = Record.Id;
		Live.Add(Record.Id);
	}
	if (Reader.IsError() || !Reader.AtEnd() || Alive < 2)
	{
		return false;
	}
	TArray<uint32> Ids = Live.Array();
	Ids.Sort();
	Registry->NextId = Next;
	Harvest.Fleets = MoveTemp(Fleets);
	for (const auto& Seat : Config.Seats)
	{
		Harvest.Wallets.Add(Seat.SeatId, NewObject<URealmEconomyComponent>(Harvest.GetOwner()));
	}
	for (int32 I = 0; I < Pending.Num(); ++I)
	{
		auto* Entity = Pending[I];
		Entity->EntityId = Ids[I];
		Registry->Entities.Add(Ids[I], Entity);
		if (Entity->IsA<ARealmDeposit>())
		{
			Entity->PickHeight = 365.;
			Entity->PickRadius = 340.;
			Harvest.Deposits.Add(Ids[I]);
		}
		else
		{
			Harvest.RegisterStation(Ids[I]);
			Harvest.RegisterWorker(Ids[I]);
		}
	}
	World->GetSubsystem<URealmNavigationSubsystem>()->Layers.Append(LampLayers);
	Pending.Reset();
	return true;
}
