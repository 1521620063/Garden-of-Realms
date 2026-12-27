#pragma once

#include "GameFramework/PlayerState.h"
#include "RealmPlayerState.generated.h"

UCLASS()
class GARDENOFREALMS_API ARealmPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	void BindSeat(uint8 Id);
	uint8 GetSeatId() const { return SeatId; }

private:
	uint8 SeatId = MAX_uint8;
};
