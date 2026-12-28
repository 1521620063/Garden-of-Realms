#pragma once

#include "CoreMinimal.h"
#include "RealmTypes.generated.h"

constexpr int32 MaxRealmSeats = 5;
constexpr int32 RealmRulesVersion = 12;
constexpr int32 RealmContentRevision = 1;

inline bool IsRealmCivilization(FName Id)
{
	return Id == TEXT("FED") || Id == TEXT("ARC") || Id == TEXT("TAI") || Id == TEXT("EMR") || Id == TEXT("NGT");
}

UENUM()
enum class ERealmControllerKind : uint8
{
	Empty,
	Human,
	AI
};

USTRUCT()
struct GARDENOFREALMS_API FRealmSeat
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 SeatId = 0;

	UPROPERTY()
	FName CivilizationId;

	UPROPERTY()
	uint8 SpawnIndex = 0;

	UPROPERTY()
	ERealmControllerKind ControllerKind = ERealmControllerKind::Empty;

	UPROPERTY()
	bool bReady = false;
};

USTRUCT()
struct GARDENOFREALMS_API FRealmMatchConfig
{
	GENERATED_BODY()

	FRealmMatchConfig()
	{
		Seats.SetNum(MaxRealmSeats);
		for (uint8 Index = 0; Index < MaxRealmSeats; ++Index)
		{
			Seats[Index].SeatId = Index;
			Seats[Index].SpawnIndex = Index;
		}
	}

	UPROPERTY()
	FName MapId;

	UPROPERTY()
	FName LayoutId;

	UPROPERTY()
	TArray<FRealmSeat> Seats;

	UPROPERTY()
	int32 Seed = 0;

	UPROPERTY()
	int32 RulesVersion = RealmRulesVersion;

	UPROPERTY()
	int32 ContentRevision = RealmContentRevision;
};
