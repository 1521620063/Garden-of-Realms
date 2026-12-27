#include "Core/RealmMatchRules.h"

ERealmConfigResult FRealmMatchRules::Validate(const FRealmMatchConfig& Config)
{
	using EResult = ERealmConfigResult;
	const int32 Count = Config.Seats.Num();
	if (Count < 2 || Count > MaxRealmSeats)
	{
		return EResult::InvalidSeatCount;
	}
	if (Config.RulesVersion != RealmRulesVersion)
	{
		return EResult::RulesMismatch;
	}
	if (Config.ContentRevision != RealmContentRevision)
	{
		return EResult::ContentMismatch;
	}
	static const TSet<FName> Maps{TEXT("BAY"), TEXT("VAL"), TEXT("SEA"), TEXT("SUN"), TEXT("STA")};
	if (!Maps.Contains(Config.MapId))
	{
		return EResult::InvalidMap;
	}
	const FName Layout(*FString::Printf(TEXT("%s_%d"), *Config.MapId.ToString(), Count));
	if (Config.LayoutId != Layout)
	{
		return EResult::InvalidLayout;
	}

	bool UsedSeats[MaxRealmSeats] = {};
	bool UsedSpawns[MaxRealmSeats] = {};
	TSet<FName> Civilizations;
	for (const FRealmSeat& Seat : Config.Seats)
	{
		if (Seat.SeatId >= Count || UsedSeats[Seat.SeatId])
		{
			return EResult::InvalidSeatId;
		}
		if (Seat.ControllerKind != ERealmControllerKind::Human && Seat.ControllerKind != ERealmControllerKind::AI)
		{
			return EResult::InvalidController;
		}
		if (!IsRealmCivilization(Seat.CivilizationId))
		{
			return EResult::InvalidCivilization;
		}
		if (Civilizations.Contains(Seat.CivilizationId))
		{
			return EResult::DuplicateCivilization;
		}
		if (Seat.SpawnIndex >= Count)
		{
			return EResult::InvalidSpawn;
		}
		if (UsedSpawns[Seat.SpawnIndex])
		{
			return EResult::DuplicateSpawn;
		}
		UsedSeats[Seat.SeatId] = true;
		UsedSpawns[Seat.SpawnIndex] = true;
		Civilizations.Add(Seat.CivilizationId);
	}
	return EResult::Valid;
}
