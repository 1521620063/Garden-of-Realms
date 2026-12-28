#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "RealmTideSubsystem.generated.h"

enum class ERealmTidePassage : uint8
{
	Invalid,
	BayOldRoad,
	ValleyFord,
	SeaShoals,
	SunFirstPair,
	SunSecondPair,
	StationForward,
	StationReverse
};

enum class ERealmTideSignal : uint8
{
	Closed,
	Warning,
	Open
};

struct FRealmTideState
{
	int64 Cycle = 0;
	int32 StepsLeft = 0;
	bool bWarning = false;
	bool bOpen = false;

	ERealmTideSignal SignalFor(ERealmTidePassage Passage) const;
	bool AllowsEntry(ERealmTidePassage Passage) const { return SignalFor(Passage) == ERealmTideSignal::Open; }
};

UCLASS()
class GARDENOFREALMS_API URealmTideSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	FRealmTideState Evaluate(int64 Step) const;
	bool ConsumeStationBell(const FRealmTideState& Tide, bool bRoadOpen);
	bool CanEnter(uint32 UnitId, uint32 EdgeId) const;
	static constexpr uint32 BayOldRoad = 1;

private:
	int64 LastBellCycle = 0;
};
