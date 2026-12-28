#include "Navigation/RealmTideSubsystem.h"

#include "Core/RealmCatalogAsset.h"
#include "Engine/World.h"
#include "Navigation/RealmNavigationSubsystem.h"

namespace
{
constexpr int32 Period = 180 * 20;
constexpr int32 Warning = 30 * 20;
constexpr int32 Duration = 45 * 20;
}

ERealmTideSignal FRealmTideState::SignalFor(ERealmTidePassage Passage) const
{
	// Cycle is the upcoming opening during a warning and the current one while open.
	const bool bOdd = Cycle % 2 != 0;
	const auto Signal = bOpen ? ERealmTideSignal::Open :
		bWarning ? ERealmTideSignal::Warning : ERealmTideSignal::Closed;
	switch (Passage)
	{
	case ERealmTidePassage::BayOldRoad:
	case ERealmTidePassage::ValleyFord:
	case ERealmTidePassage::SeaShoals:
		return Signal;
	case ERealmTidePassage::SunFirstPair:
	case ERealmTidePassage::StationForward:
		return bOdd ? Signal : ERealmTideSignal::Closed;
	case ERealmTidePassage::SunSecondPair:
	case ERealmTidePassage::StationReverse:
		return bOdd ? ERealmTideSignal::Closed : Signal;
	default:
		return ERealmTideSignal::Closed;
	}
}

FRealmTideState URealmTideSubsystem::Evaluate(int64 Step) const
{
	Step = FMath::Max<int64>(0, Step);
	const int32 Phase = Step % Period;
	const int64 Cycle = Step / Period;
	if (Cycle > 0 && Phase < Duration)
	{
		return {Cycle, Duration - Phase, false, true};
	}
	if (Phase >= Period - Warning)
	{
		return {Cycle + 1, Period - Phase, true, false};
	}
	return {Cycle + 1, Period - Warning - Phase, false, false};
}

bool URealmTideSubsystem::ConsumeStationBell(const FRealmTideState& Tide, bool bRoadOpen)
{
	// A peer can miss the first step or rebuild its widget during the same warning.
	if (!Tide.bWarning || bRoadOpen || Tide.Cycle <= LastBellCycle)
	{
		return false;
	}
	LastBellCycle = Tide.Cycle;
	return true;
}

bool URealmTideSubsystem::CanEnter(uint32 UnitId, uint32 EdgeId) const
{
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Unit = Nav->UnitSpec(UnitId);
	return EdgeId == BayOldRoad && Nav->Bay() && Nav->Bay()->IsOldRoadOpen()
		&& Unit && Unit->Movement != TEXT("大型地面") && Unit->Movement != TEXT("空");
}
