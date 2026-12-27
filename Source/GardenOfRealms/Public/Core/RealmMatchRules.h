#pragma once

#include "Core/RealmTypes.h"

enum class ERealmConfigResult : uint8
{
	Valid,
	InvalidSeatCount,
	InvalidMap,
	InvalidLayout,
	RulesMismatch,
	ContentMismatch,
	InvalidSeatId,
	InvalidController,
	InvalidCivilization,
	DuplicateCivilization,
	InvalidSpawn,
	DuplicateSpawn
};

struct GARDENOFREALMS_API FRealmMatchRules
{
	// Shared by the lobby, saved games, and simulation fixtures. Readiness belongs to lobby freeze.
	static ERealmConfigResult Validate(const FRealmMatchConfig& Config);
};
