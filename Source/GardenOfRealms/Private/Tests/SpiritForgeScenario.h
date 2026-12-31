#pragma once

#include "Tests/TaixuProductionScenario.h"

namespace SpiritForgeScenario
{
	using TaixuProductionScenario::Center;

	inline bool Stage(UWorld* World, uint8 Seat, uint32& ForgeId, uint32& GuardId)
	{
		return TaixuProductionScenario::Stage(World, Seat, ForgeId, GuardId, false);
	}
}
