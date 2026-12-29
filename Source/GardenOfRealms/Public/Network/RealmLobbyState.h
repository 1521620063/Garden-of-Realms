#pragma once

#include "Core/RealmTypes.h"
#include "RealmLobbyState.generated.h"

UENUM()
enum class ERealmLobbyResult : uint8
{
	Accepted, Occupied, Stale, Denied, Invalid, Locked, Busy, Expired, NotReady, LoadFailed
};

USTRUCT()
struct GARDENOFREALMS_API FRealmSwapRequest
{
	GENERATED_BODY()

	UPROPERTY()
	uint32 Id = 0;

	UPROPERTY()
	uint8 From = MAX_uint8;

	UPROPERTY()
	uint8 To = MAX_uint8;

	UPROPERTY()
	FName Previous;

	UPROPERTY()
	FName Desired;

	UPROPERTY()
	uint32 Revision = 0;

	UPROPERTY()
	double Deadline = 0.;
};

USTRUCT()
struct GARDENOFREALMS_API FRealmLobbySnapshot
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FRealmSeat> Seats;

	UPROPERTY()
	FRealmSwapRequest Swap;

	UPROPERTY()
	bool bLocked = false;

	UPROPERTY()
	uint32 Revision = 0;
};

class GARDENOFREALMS_API FRealmLobbyState
{
public:
	void Open(int32 Count, int32 Seed);
	bool HasVacancy() const;
	ERealmLobbyResult SetReady(uint8 Sender, bool bReady, uint32 Revision);
	bool FreezeAt(FRealmMatchConfig& OutConfig, uint32 Revision);
	bool Freeze(FRealmMatchConfig& OutConfig) { return FreezeAt(OutConfig, View.Revision); }
	void Unlock();
	uint8 JoinHuman();
	void Leave(uint8 SeatId);
	ERealmLobbyResult SetAI(uint8 Sender, uint8 SeatId, bool bEnabled, uint32 Revision);
	ERealmLobbyResult SetDifficulty(uint8 Sender, uint8 SeatId, ERealmAIDifficulty Level, uint32 Revision);
	ERealmLobbyResult TryChoose(uint8 SeatId, FName CivilizationId, uint32 Revision);
	ERealmLobbyResult ChooseFor(uint8 Sender, uint8 SeatId, FName CivilizationId, uint32 Revision);
	ERealmLobbyResult RequestSwap(uint8 Sender, uint8 From, uint8 To, uint32 Revision);
	ERealmLobbyResult ConfirmSwap(uint32 RequestId, uint8 ResponderId, uint32 Revision);
	ERealmLobbyResult DeclineSwap(uint32 RequestId, uint8 Sender);
	bool ExpireSwap(double Now);
	uint32 Revision() const { return View.Revision; }
	const TArray<FRealmSeat>& Seats() const { return View.Seats; }
	const FRealmLobbySnapshot& Snapshot() const { return View; }

private:
	bool Represents(uint8 Sender, uint8 Target) const;
	uint32 LastRequest = 0;
	void Changed();
	FRealmLobbySnapshot View;
	FRandomStream Random;
};
