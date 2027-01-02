#include "Network/RealmLobbyState.h"
#include "Core/RealmMatchTravel.h"
#include "Core/RealmMatchRules.h"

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
	View.Swap = {};
	++View.Revision;
	for (auto& Seat : View.Seats)
	{
		Seat.bReady = Seat.ControllerKind == EKind::AI;
	}
}

bool FRealmLobbyState::HasVacancy() const
{
	return !View.bLocked && View.Seats.ContainsByPredicate([](const FRealmSeat& Seat) { return Seat.ControllerKind == EKind::Empty; });
}

uint8 FRealmLobbyState::JoinHuman()
{
	if (View.bLocked)
	{
		return MAX_uint8;
	}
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
	if (View.bLocked)
	{
		return ELobby::Locked;
	}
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
		Seat.Difficulty = ERealmAIDifficulty::Normal;
		Seat.CivilizationId = NAME_None;
		Changed();
	}
	return ELobby::Accepted;
}

ELobby FRealmLobbyState::SetDifficulty(uint8 Sender, uint8 SeatId, ERealmAIDifficulty Level, uint32 Revision)
{
	if (View.bLocked)
	{
		return ELobby::Locked;
	}
	if (Sender != 0 || !Represents(Sender, SeatId) || View.Seats[SeatId].ControllerKind != EKind::AI)
	{
		return ELobby::Denied;
	}
	if (Revision != View.Revision)
	{
		return ELobby::Stale;
	}
	if (Level > ERealmAIDifficulty::Hard)
	{
		return ELobby::Invalid;
	}
	if (View.Seats[SeatId].Difficulty != Level)
	{
		View.Seats[SeatId].Difficulty = Level;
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
	if (View.bLocked)
	{
		return ELobby::Locked;
	}
	if (!Represents(Sender, SeatId))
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

bool FRealmLobbyState::Represents(uint8 Sender, uint8 Target) const
{
	return View.Seats.IsValidIndex(Sender) && View.Seats.IsValidIndex(Target)
		&& View.Seats[Sender].ControllerKind == EKind::Human
		&& (Sender == Target || (Sender == 0 && View.Seats[Target].ControllerKind == EKind::AI));
}

ELobby FRealmLobbyState::RequestSwap(uint8 Sender, uint8 From, uint8 To, uint32 Revision)
{
	if (View.bLocked)
	{
		return ELobby::Locked;
	}
	if (!Represents(Sender, From) || !View.Seats.IsValidIndex(To) || From == To)
	{
		return ELobby::Denied;
	}
	if (View.Revision != Revision)
	{
		return ELobby::Stale;
	}
	if (View.Seats.ContainsByPredicate([](const FRealmSeat& Seat) { return Seat.CivilizationId.IsNone(); }))
	{
		return ELobby::Invalid;
	}
	const double Now = FPlatformTime::Seconds();
	ExpireSwap(Now);
	auto& Request = View.Swap;
	if (Request.Id)
	{
		return ELobby::Busy;
	}
	Request.Id = ++LastRequest;
	Request.From = From;
	Request.To = To;
	Request.Previous = View.Seats[From].CivilizationId;
	Request.Desired = View.Seats[To].CivilizationId;
	Request.Revision = Revision;
	Request.Deadline = Now + 20.;
	return ELobby::Accepted;
}

ELobby FRealmLobbyState::ConfirmSwap(uint32 RequestId, uint8 ResponderId, uint32 Revision)
{
	if (View.bLocked)
	{
		return ELobby::Locked;
	}
	const auto& Request = View.Swap;
	if (!RequestId || Request.Id != RequestId || Revision != View.Revision || Request.Revision != Revision)
	{
		return ELobby::Stale;
	}
	if (!Represents(ResponderId, Request.To))
	{
		return ELobby::Denied;
	}
	if (ExpireSwap(FPlatformTime::Seconds()))
	{
		return ELobby::Expired;
	}
	auto& From = View.Seats[Request.From];
	auto& To = View.Seats[Request.To];
	if (From.CivilizationId != Request.Previous || To.CivilizationId != Request.Desired)
	{
		return ELobby::Stale;
	}
	Swap(From.CivilizationId, To.CivilizationId);
	Changed();
	return ELobby::Accepted;
}

ELobby FRealmLobbyState::DeclineSwap(uint32 RequestId, uint8 Sender)
{
	if (!RequestId || View.Swap.Id != RequestId)
	{
		return ELobby::Stale;
	}
	if (!Represents(Sender, View.Swap.From) && !Represents(Sender, View.Swap.To))
	{
		return ELobby::Denied;
	}
	View.Swap = {};
	return ELobby::Accepted;
}

bool FRealmLobbyState::ExpireSwap(double Now)
{
	if (View.Swap.Id && Now >= View.Swap.Deadline)
	{
		View.Swap = {};
		return true;
	}
	return false;
}

ELobby FRealmLobbyState::SetReady(uint8 Sender, bool bReady, uint32 Revision)
{
	if (View.bLocked)
	{
		return ELobby::Locked;
	}
	if (!Represents(Sender, Sender))
	{
		return ELobby::Denied;
	}
	if (Revision != View.Revision || View.Swap.Id)
	{
		return ELobby::Stale;
	}
	auto& Seat = View.Seats[Sender];
	if (Seat.CivilizationId.IsNone())
	{
		return ELobby::Invalid;
	}
	if (Seat.bReady != bReady)
	{
		Seat.bReady = bReady;
		++View.Revision;
	}
	return ELobby::Accepted;
}

bool FRealmLobbyState::FreezeAt(FRealmMatchConfig& OutConfig, uint32 Revision)
{
	if (View.bLocked || View.Swap.Id || Revision != View.Revision || View.Seats.IsEmpty()
		|| View.Seats[0].ControllerKind != EKind::Human)
	{
		return false;
	}
	FRealmMatchConfig Config;
	Config.Seats = View.Seats;
	Config.MapId = URealmMatchTravel::DefaultMap();
	Config.LayoutId = FName(*FString::Printf(TEXT("%s_%d"), *Config.MapId.ToString().ToUpper(), Config.Seats.Num()));
	for (const auto& Seat : Config.Seats)
	{
		if (!Seat.bReady)
		{
			return false;
		}
	}
	if (FRealmMatchRules::Validate(Config) != ERealmConfigResult::Valid)
	{
		return false;
	}
	Config.Seed = int32(Random.GetUnsignedInt() & MAX_int32);
	FRandomStream Shuffle(Config.Seed);
	for (int32 I = Config.Seats.Num() - 1; I > 0; --I)
	{
		Swap(Config.Seats[I].SpawnIndex, Config.Seats[Shuffle.RandRange(0, I)].SpawnIndex);
	}
	View.Seats = Config.Seats;
	View.bLocked = true;
	++View.Revision;
	OutConfig = MoveTemp(Config);
	return true;
}

void FRealmLobbyState::Unlock()
{
	View.bLocked = false;
	Changed();
}
