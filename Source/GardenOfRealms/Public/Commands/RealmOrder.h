#pragma once

#include "CoreMinimal.h"
#include "RealmOrder.generated.h"

UENUM()
enum class ERealmOrderKind : uint8
{
	Move,
	AttackMove,
	Attack,
	Guard,
	Stop,
	Rally,
	Interact,
	Ability,
	Build,
	Produce,
	PauseProduction,
	ResumeProduction,
	CancelConstruction,
	CancelProduction,
	ToggleRepair
};

UENUM()
enum class ERealmOrderResult : uint8
{
	Accepted,
	Inactive,
	Replay,
	InvalidSource,
	InvalidTarget,
	InvalidDestination,
	InvalidKind,
	Pending,
	InsufficientElements,
	NoSoulTower,
	NoStoredSoul,
	NoPopulation,
	Charging,
	ProtectedExit,
	ProtectedRoad
};

USTRUCT()
struct GARDENOFREALMS_API FRealmOrder
{
	GENERATED_BODY()

	UPROPERTY()
	uint32 Sequence = 0;

	UPROPERTY()
	ERealmOrderKind Kind = ERealmOrderKind::Move;

	UPROPERTY()
	TArray<uint32> UnitIds;

	UPROPERTY()
	uint32 TargetEntityId = 0;

	UPROPERTY()
	FVector Destination = FVector::ZeroVector;

	UPROPERTY()
	uint8 RoadLayer = 0;

	UPROPERTY()
	FName DefinitionId;

	UPROPERTY()
	bool bAppend = false;

	UPROPERTY()
	uint32 JobId = 0;

	UPROPERTY()
	bool bRepair = false;
};

GARDENOFREALMS_API FString RealmOrderMessage(ERealmOrderResult Result, ERealmOrderKind Kind);
