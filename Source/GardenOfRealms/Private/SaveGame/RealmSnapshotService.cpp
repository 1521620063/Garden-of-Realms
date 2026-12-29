#include "SaveGame/RealmSnapshotService.h"

#include "AI/RealmAIStrategyComponent.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmGameState.h"
#include "Core/RealmMatchTravel.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "SaveGame/RealmMatchSnapshot.h"

FString URealmSnapshotService::MenuSlot()
{
#if WITH_DEV_AUTOMATION_TESTS
	if (GIsAutomationTesting)
	{
		static const FString TestSlot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
		return TestSlot;
	}
#endif
	return TEXT("RealmOffline");
}

bool URealmSnapshotService::WriteSlot(const FString& SlotName)
{
	auto* World = GetWorld();
	if (!World || World->GetNetMode() != NM_Standalone || Pending || !UGameplayStatics::IsGamePaused(World))
	{
		return false;
	}
	auto* Mode = World->GetAuthGameMode<ARealmGameMode>();
	auto* State = World->GetGameState<ARealmGameState>();
	const auto* Config = Mode ? Mode->GetMatchConfig() : nullptr;
	if (!Config || !Mode->IsDuel() || !State || State->IsFinished())
	{
		return false;
	}
	auto* Harvest = Mode->FindComponentByClass<URealmHarvestComponent>();
	auto* Production = Mode->FindComponentByClass<URealmProductionComponent>();
	auto* Civ = Mode->FindComponentByClass<URealmCivilizationComponent>();
	auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Harvest || !Production || !Civ || !Combat || !Data)
	{
		return false;
	}
	FRealmMatchSnapshot Match{*Data, *State, *Harvest, *Production, *Civ, *Combat, {}};
	Match.Strategies.SetNumZeroed(Config->Seats.Num() - 1);
	TInlineComponentArray<URealmAIStrategyComponent*> Rivals(Mode);
	for (auto* Rival : Rivals)
	{
		const int32 Index = int32(Rival->GetSeatId()) - 1;
		if (!Match.Strategies.IsValidIndex(Index) || Match.Strategies[Index])
		{
			return false;
		}
		Match.Strategies[Index] = Rival;
	}
	FRealmOfflineSnapshot Save;
	FText Error;
	return Match.Capture(*Config, Save) && FRealmMatchSnapshot::Validate(*Data, Save)
		&& FRealmSaveGame::Write(SlotName, Save, Error);
}

bool URealmSnapshotService::RestoreSlot(const FString& SlotName, FText& OutError)
{
	return RestoreGeneration(SlotName, OutError, false);
}

bool URealmSnapshotService::RestoreGeneration(const FString& SlotName, FText& OutError, bool bPrevious)
{
	OutError = FText::FromString(TEXT("请从主菜单继续单机会战。"));
	auto* World = GetWorld();
	if (!World || World->GetNetMode() != NM_Standalone || Pending
		|| UGameplayStatics::GetCurrentLevelName(World) != TEXT("L_Boot"))
	{
		return false;
	}
	FRealmOfflineSnapshot Save;
	if (!FRealmSaveGame::Read(SlotName, Save, OutError, bPrevious))
	{
		return false;
	}
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	auto* Travel = GetGameInstance()->GetSubsystem<URealmMatchTravel>();
	if (!Data || !FRealmMatchSnapshot::Validate(*Data, Save) || !Travel || !Travel->LaunchConfigured(Save.Match))
	{
		OutError = FText::FromString(TEXT("无法恢复此单机存档，原档已保留。"));
		return false;
	}
	Pending = MoveTemp(Save);
	OutError = FText::GetEmpty();
	return true;
}

TOptional<FRealmOfflineSnapshot> URealmSnapshotService::TakePending()
{
	auto Result = MoveTemp(Pending);
	Pending.Reset();
	return Result;
}
