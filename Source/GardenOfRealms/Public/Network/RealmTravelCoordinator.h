#pragma once

#include "Network/RealmLobbyState.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RealmTravelCoordinator.generated.h"

enum class ERealmLoadPhase : uint8
{
	Idle, Loading, Countdown, Playing, Failed
};

struct FRealmLoadGate
{
	bool Begin(const FRealmMatchConfig& Config, double Now);
	bool Acknowledge(uint8 Seat, double Now);
	ERealmLoadPhase Phase(double Now) const;
	int32 SecondsLeft(double Now) const { return FMath::Max(0, FMath::CeilToInt(Launch - Now)); }

private:
	TSet<uint8> Waiting;
	double Timeout = 0.;
	double Launch = 0.;
};

UCLASS()
class GARDENOFREALMS_API URealmTravelCoordinator : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	void ReturnToLobby();
	bool ConfirmLoad(uint32 Id, uint8 Seat, bool bValid, double Now);
	FRealmLoadGate Gate;
	FRealmLobbyState Saved;
	uint32 Round = 0;
	bool bReturning = false;
	bool bLoadFailed = false;
};
