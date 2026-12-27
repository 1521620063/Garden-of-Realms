#pragma once

#include "GameFramework/GameModeBase.h"
#include "Core/RealmTypes.h"
#include "Network/RealmLobbyState.h"
#include "RealmGameMode.generated.h"

class URealmCatalogAsset;

UCLASS()
class GARDENOFREALMS_API ARealmGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARealmGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId,
		FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void HandleSeamlessTravelPlayer(AController*& Controller) override;
	bool LaunchLobby(uint32 Revision);
	virtual APlayerController* Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal,
		const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	FRealmLobbyState Lobby;
	void PublishLobby(class ARealmLobbyController* Requester = nullptr, ERealmLobbyResult Result = ERealmLobbyResult::Accepted);
	void ResolveStep(int64 Step);
	void AbortBattle();
	bool ReturnAfterResult();
	void ConfirmResult(uint32 Round, uint8 Seat);
	bool IsAborting() const { return bAborting; }
	struct FRealmSeatView BuildSeatView(uint8 SeatId) const;
	void PublishViews(int64 Step);
	bool IsDuel() const { return bDuel; }
	bool RestartDuel();
	const FRealmMatchConfig* GetMatchConfig() const { return Match ? &Match.GetValue() : nullptr; }
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void OpenLobby(int32 Count);
	class URealmLayout* BayLayout(int32 Count) const;
	void CheckLoading();
	void CheckReturn();
	bool BeginReturn(bool bFailure);
	TSet<uint8> WaitingForResults;
	double ReturnDeadline = 0.;
	FTimerHandle ReturnTimer;
	void StartStrategy(const FRealmSeat& Seat, const URealmLayout& Layout);
	TSet<uint8> Disconnected;
	bool bAborting = false;
	FTimerHandle LoadTimer;
	int32 LastSeconds = -2;
	void StartRealmMatch(const FRealmMatchConfig& Config);
	bool bDuel = false;
	UPROPERTY()
	TObjectPtr<class URealmHarvestComponent> Harvest;

	UPROPERTY()
	TObjectPtr<class URealmProductionComponent> Production;

	UPROPERTY()
	TObjectPtr<class URealmCombatComponent> Combat;
	UPROPERTY()
	TObjectPtr<class URealmCivilizationComponent> Civilization;

	UPROPERTY(Transient)
	TObjectPtr<const URealmCatalogAsset> Catalog;

	UPROPERTY()
	TObjectPtr<class URealmLayout> BayTwo;
	UPROPERTY()
	TObjectPtr<class URealmLayout> BayFive;
	UPROPERTY()
	TObjectPtr<class URealmLayout> BayThree;
	UPROPERTY()
	TObjectPtr<class URealmLayout> BayFour;
	UPROPERTY()
	TSubclassOf<class URealmBuildPreview> PreviewClass;
	UPROPERTY()
	TSubclassOf<class URealmProductionBar> ProductionClass;
	bool bLoadRecovery = false;
	bool bEntry = false;
	bool bWorkshopPreview = false;
	TOptional<FRealmMatchConfig> Match;
};
