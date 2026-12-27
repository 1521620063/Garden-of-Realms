#include "Core/RealmMatchTravel.h"
#include "Core/RealmMatchRules.h"

#include "Kismet/GameplayStatics.h"

FRealmMatchConfig URealmMatchTravel::Duel(bool bEmerald, int32 Spawn, int32 Seed)
{
	FRealmMatchConfig Config;
	Config.MapId = TEXT("BAY");
	Config.LayoutId = TEXT("BAY_2");
	Config.Seats.SetNum(2);
	Config.Seed = Seed;
	Config.Seats[0].CivilizationId = TEXT("FED");
	Config.Seats[1].CivilizationId = TEXT("EMR");
	Config.Seats[0].ControllerKind = ERealmControllerKind::Human;
	Config.Seats[1].ControllerKind = ERealmControllerKind::AI;
	if (bEmerald)
	{
		Swap(Config.Seats[0].CivilizationId, Config.Seats[1].CivilizationId);
	}
	if (Spawn == INDEX_NONE)
	{
		Spawn = FRandomStream(Seed).RandRange(0, 1);
	}
	Config.Seats[0].SpawnIndex = Spawn == 0 || Spawn == 1 ? Spawn : MAX_uint8;
	Config.Seats[1].SpawnIndex = Spawn == 0 ? 1 : 0;
	Config.Seats[0].bReady = Config.Seats[1].bReady = true;
	return Config;
}

bool URealmMatchTravel::LaunchDuel(bool bEmerald, int32 Spawn)
{
	if (!GetWorld() || GetWorld()->GetNetMode() != NM_Standalone || Pending
		|| UGameplayStatics::GetCurrentLevelName(this) != TEXT("L_Boot"))
	{
		return false;
	}
	const auto Config = Duel(bEmerald, Spawn, FMath::Rand());
	if (FRealmMatchRules::Validate(Config) != ERealmConfigResult::Valid)
	{
		return false;
	}
	PrepareDuel(Config);
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_BAY"));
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
