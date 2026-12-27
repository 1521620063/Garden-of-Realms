#include "Network/RealmTravelCoordinator.h"

#include "Core/RealmMatchRules.h"

bool FRealmLoadGate::Begin(const FRealmMatchConfig& Config, double Now)
{
	if (FRealmMatchRules::Validate(Config) != ERealmConfigResult::Valid || Config.MapId != TEXT("BAY"))
	{
		return false;
	}
	TSet<uint8> Humans;
	for (const auto& Seat : Config.Seats)
	{
		if (Seat.ControllerKind == ERealmControllerKind::Human)
		{
			if (!Seat.bReady)
			{
				return false;
			}
			Humans.Add(Seat.SeatId);
		}
	}
	if (Humans.IsEmpty())
	{
		return false;
	}
	Waiting = MoveTemp(Humans);
	Timeout = Now + 60.;
	Launch = 0.;
	return true;
}

bool FRealmLoadGate::Acknowledge(uint8 Seat, double Now)
{
	if (Phase(Now) != ERealmLoadPhase::Loading || !Waiting.Remove(Seat))
	{
		return false;
	}
	if (Waiting.IsEmpty())
	{
		Launch = Now + 3.;
	}
	return true;
}

ERealmLoadPhase FRealmLoadGate::Phase(double Now) const
{
	if (Timeout == 0.)
	{
		return ERealmLoadPhase::Idle;
	}
	if (Waiting.IsEmpty())
	{
		return Now >= Launch ? ERealmLoadPhase::Playing : ERealmLoadPhase::Countdown;
	}
	return Now >= Timeout ? ERealmLoadPhase::Failed : ERealmLoadPhase::Loading;
}

bool URealmTravelCoordinator::ConfirmLoad(uint32 Id, uint8 Seat, bool bValid, double Now)
{
	if (Id != Round || bReturning || !Gate.Acknowledge(Seat, Now))
	{
		return false;
	}
	bLoadFailed |= !bValid;
	return true;
}

void URealmTravelCoordinator::ReturnToLobby()
{
	if (bReturning || !Saved.Snapshot().bLocked)
	{
		return;
	}
	bReturning = true;
	Saved.Unlock();
	Gate = FRealmLoadGate();
}
