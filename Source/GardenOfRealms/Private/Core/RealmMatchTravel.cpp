#include "Core/RealmMatchTravel.h"
#include "Core/RealmMatchRules.h"
#include "Core/RealmLayout.h"
#include "Misc/PackageName.h"

#include "Kismet/GameplayStatics.h"

FRealmMatchConfig URealmMatchTravel::Skirmish(FName MapId, int32 Count, FName Civilization, int32 Spawn, int32 Seed)
{
	FRealmMatchConfig Config;
	Config.Seed = Seed;
	Config.MapId = MapId;
	if (Count < 2 || Count > MaxRealmSeats || !IsRealmCivilization(Civilization))
	{
		Config.Seats.Reset();
		return Config;
	}
	Config.LayoutId = FName(*FString::Printf(TEXT("%s_%d"), *MapId.ToString().ToUpper(), Count));
	Config.Seats.SetNum(Count);
	TArray<FName> Roster{TEXT("FED"), TEXT("EMR"), TEXT("ARC"), TEXT("TAI"), TEXT("NGT")};
	Roster.Swap(0, Roster.IndexOfByKey(Civilization));
	FRandomStream Random(Seed);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		auto& Seat = Config.Seats[Index];
		Seat.CivilizationId = Roster[Index];
		Seat.ControllerKind = Index == 0 ? ERealmControllerKind::Human : ERealmControllerKind::AI;
		Seat.bReady = true;
		const int32 Other = Index == 0 && Spawn != INDEX_NONE ? Spawn : Random.RandRange(Index, Count - 1);
		if (!Config.Seats.IsValidIndex(Other))
		{
			Seat.SpawnIndex = MAX_uint8;
			continue;
		}
		Swap(Seat.SpawnIndex, Config.Seats[Other].SpawnIndex);
	}
	return Config;
}

FRealmMatchConfig URealmMatchTravel::Duel(bool bEmerald, int32 Spawn, int32 Seed)
{
	return Skirmish(DefaultMap(), 2, bEmerald ? TEXT("EMR") : TEXT("FED"), Spawn, Seed);
}

bool URealmMatchTravel::LaunchDuel(bool bEmerald, int32 Spawn)
{
	return LaunchSkirmish(DefaultMap(), 2, bEmerald ? TEXT("EMR") : TEXT("FED"), Spawn);
}

bool URealmMatchTravel::LaunchSkirmish(FName MapId, int32 Count, FName Civilization, int32 Spawn)
{
	return LaunchConfigured(Skirmish(MapId, Count, Civilization, Spawn, FMath::Rand()));
}

bool URealmMatchTravel::LaunchConfigured(const FRealmMatchConfig& Config)
{
	if (!GetWorld() || GetWorld()->GetNetMode() != NM_Standalone || Pending
		|| UGameplayStatics::GetCurrentLevelName(this) != TEXT("L_Boot"))
	{
		return false;
	}
	FRealmLayoutData Sites;
	const FString Path = TEXT("/Game/Maps/L_") + Config.MapId.ToString().ToUpper();
	if (!URealmLayout::LoadForMatch(Config, Sites) || !FPackageName::DoesPackageExist(Path))
	{
		return false;
	}
	PrepareDuel(Config);
	UGameplayStatics::OpenLevel(this, FName(*Path));
	return true;
}

bool URealmMatchTravel::LaunchBayPreview(int32 Count, bool bWorkshop)
{
#if !UE_BUILD_SHIPPING
	if ((Count >= 2 && Count <= MaxRealmSeats) && GetWorld() && GetWorld()->GetNetMode() == NM_Standalone
		&& UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_Boot"))
	{
		FRealmMatchConfig Config;
		Config.MapId = TEXT("BAY");
		Config.LayoutId = FName(*FString::Printf(TEXT("BAY_%d"), Count));
		Config.Seats.SetNum(Count);
		const FName Civs[] = {TEXT("FED"), TEXT("EMR"), TEXT("ARC"), TEXT("TAI"), TEXT("NGT")};
		for (auto& Seat : Config.Seats)
		{
			Seat.CivilizationId = Civs[Seat.SeatId];
			Seat.ControllerKind = Seat.SeatId == 0 ? ERealmControllerKind::Human : ERealmControllerKind::AI;
			Seat.bReady = true;
		}
		if (bWorkshop)
		{
			Swap(Config.Seats[0].CivilizationId, Config.Seats[1].CivilizationId);
		}
		Prepare(Config);
		bWorkshopPreview = bWorkshop;
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_BAY"));
		return true;
	}
#endif
	return false;
}

TOptional<FRealmMatchConfig> URealmMatchTravel::Consume(const FString& LevelName, bool bCatalogValid)
{
	TOptional<FRealmMatchConfig> Candidate = MoveTemp(Pending);
	Pending.Reset();
	bDuel = false;
	bWorkshopPreview = false;
	if (!bCatalogValid || !Candidate || FRealmMatchRules::Validate(*Candidate) != ERealmConfigResult::Valid
		|| !LevelName.Equals(TEXT("L_") + Candidate->MapId.ToString(), ESearchCase::IgnoreCase))
	{
		return {};
	}
	return Candidate;
}
