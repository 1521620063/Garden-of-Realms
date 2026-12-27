#include "Core/RealmPlayerState.h"

#include "Core/RealmTypes.h"

void ARealmPlayerState::BindSeat(uint8 Id)
{
	if (HasAuthority() && Id < MaxRealmSeats)
	{
		SeatId = Id;
	}
}
