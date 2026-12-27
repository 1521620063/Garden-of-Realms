#include "Network/RealmLobbyState.h"

using ELobby = ERealmLobbyResult;
using EKind = ERealmControllerKind;

void FRealmLobbyState::Open(int32 Count, int32 Seed)
{
	View = {};
	if (Count < 2 || Count > MaxRealmSeats)
	{
		return;
	}
	Random.Initialize(Seed);
	View.Seats = FRealmMatchConfig().Seats;
	View.Seats.SetNum(Count);
	View.Seats[0].ControllerKind = EKind::Human;
	Changed();
}

void FRealmLobbyState::Changed()
{
	++View.Revision;
	for (auto& Seat : View.Seats)
	{
		Seat.bReady = Seat.ControllerKind == EKind::AI;
	}
}

bool FRealmLobbyState::HasVacancy() const
{
	return View.Seats.ContainsByPredicate([](const FRealmSeat& Seat) { return Seat.ControllerKind == EKind::Empty; });
}

uint8 FRealmLobbyState::JoinHuman()
{
	for (auto& Seat : View.Seats)
	{
		if (Seat.ControllerKind == EKind::Empty)
		{
			Seat.ControllerKind = EKind::Human;
			Changed();
			return Seat.SeatId;
		}
	}
	return MAX_uint8;
}

void FRealmLobbyState::Leave(uint8 SeatId)
{
	if (SeatId && View.Seats.IsValidIndex(SeatId) && View.Seats[SeatId].ControllerKind == EKind::Human)
	{
		View.Seats[SeatId].ControllerKind = EKind::Empty;
		View.Seats[SeatId].CivilizationId = NAME_None;
		Changed();
	}
}

ELobby FRealmLobbyState::SetAI(uint8 Sender, uint8 SeatId, bool bEnabled, uint32 Revision)
{
	if (Sender != 0 || !View.Seats.IsValidIndex(SeatId) || View.Seats[SeatId].ControllerKind == EKind::Human)
	{
		return ELobby::Denied;
	}
	if (Revision != View.Revision)
	{
		return ELobby::Stale;
	}
	FRealmSeat& Seat = View.Seats[SeatId];
	const auto Kind = bEnabled ? EKind::AI : EKind::Empty;
	if (Seat.ControllerKind != Kind)
	{
		Seat.ControllerKind = Kind;
		Seat.CivilizationId = NAME_None;
		Changed();
	}
	return ELobby::Accepted;
}

ELobby FRealmLobbyState::TryChoose(uint8 SeatId, FName CivilizationId, uint32 Revision)
{
	return ChooseFor(SeatId, SeatId, CivilizationId, Revision);
}

ELobby FRealmLobbyState::ChooseFor(uint8 Sender, uint8 SeatId, FName CivilizationId, uint32 Revision)
{
	if (!View.Seats.IsValidIndex(Sender) || !View.Seats.IsValidIndex(SeatId)
		|| View.Seats[Sender].ControllerKind != EKind::Human
		|| (SeatId != Sender && (Sender != 0 || View.Seats[SeatId].ControllerKind != EKind::AI)))
	{
		return ELobby::Denied;
	}
	TArray<FName> Free{TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};
	for (const FRealmSeat& Other : View.Seats)
	{
		if (Other.SeatId != SeatId)
		{
			Free.Remove(Other.CivilizationId);
		}
	}
	if (!CivilizationId.IsNone() && !Free.Contains(CivilizationId))
	{
		return IsRealmCivilization(CivilizationId) ? ELobby::Occupied : ELobby::Invalid;
	}
	if (Revision != View.Revision)
	{
		return ELobby::Stale;
	}
	FRealmSeat& Seat = View.Seats[SeatId];
	if (CivilizationId.IsNone())
	{
		if (Free.Num() > 1)
		{
			Free.Remove(Seat.CivilizationId);
		}
		CivilizationId = Free[Random.RandRange(0, Free.Num() - 1)];
	}
	if (Seat.CivilizationId != CivilizationId)
	{
		Seat.CivilizationId = CivilizationId;
		Changed();
	}
	return ELobby::Accepted;
}
