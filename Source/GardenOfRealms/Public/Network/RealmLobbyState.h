#pragma once

#include "Core/RealmTypes.h"
#include "RealmLobbyState.generated.h"

UENUM()
enum class ERealmLobbyResult : uint8
{
	Accepted, Occupied, Stale, Denied, Invalid, Locked
};

USTRUCT()
struct GARDENOFREALMS_API FRealmLobbySnapshot
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FRealmSeat> Seats;

	UPROPERTY()
	uint32 Revision = 0;
};

class GARDENOFREALMS_API FRealmLobbyState
{
public:
	void Open(int32 Count, int32 Seed);
	bool HasVacancy() const;
	uint8 JoinHuman();
	void Leave(uint8 SeatId);
	ERealmLobbyResult SetAI(uint8 Sender, uint8 SeatId, bool bEnabled, uint32 Revision);
	ERealmLobbyResult TryChoose(uint8 SeatId, FName CivilizationId, uint32 Revision);
	ERealmLobbyResult ChooseFor(uint8 Sender, uint8 SeatId, FName CivilizationId, uint32 Revision);
	uint32 Revision() const { return View.Revision; }
	const TArray<FRealmSeat>& Seats() const { return View.Seats; }
	const FRealmLobbySnapshot& Snapshot() const { return View; }

private:
	void Changed();
	FRealmLobbySnapshot View;
	FRandomStream Random;
};
