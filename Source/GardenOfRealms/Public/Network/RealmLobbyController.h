#pragma once

#include "GameFramework/PlayerController.h"
#include "Network/RealmLobbyState.h"
#include "RealmLobbyController.generated.h"

UCLASS()
class GARDENOFREALMS_API ARealmLobbyController : public APlayerController
{
	GENERATED_BODY()

public:
	ARealmLobbyController();
	virtual void BeginPlay() override;
	void DisplayLobby(class URealmBootMenu* Parent);
	void Assign(uint8 Id) { AssignedSeat = Id; }
	uint8 Seat() const { return AssignedSeat; }
	const FRealmLobbySnapshot& Snapshot() const { return LocalView; }

	UFUNCTION(BlueprintCallable, Category = Lobby)
	void Choose(uint8 Target, FName Civilization);
	UFUNCTION(BlueprintCallable, Category = Lobby)
	void Ready(bool bReady);
	UFUNCTION(BlueprintCallable, Category = Lobby)
	void Launch();
	UFUNCTION(BlueprintPure, Category = Lobby)
	bool IsSeatReady(uint8 Target) const;
	UFUNCTION(BlueprintCallable, Category = Lobby)
	void ConfigureAI(uint8 Target, bool bEnabled);
	UFUNCTION(BlueprintCallable, Category = Lobby)
	void SetComputerLevel(uint8 Target, int32 Level);
	UFUNCTION(BlueprintPure, Category = Lobby)
	int32 ComputerLevel(uint8 Target) const;
	UFUNCTION(BlueprintPure, Category = Lobby)
	FName Choice(uint8 Target) const;
	UFUNCTION(BlueprintPure, Category = Lobby)
	FString Notice() const;

	UFUNCTION(BlueprintCallable, Category = Lobby)
	void AskSwap(uint8 From, uint8 To);
	UFUNCTION(BlueprintCallable, Category = Lobby)
	void AnswerSwap(int64 RequestId, bool bConfirm);
	UFUNCTION(BlueprintPure, Category = Lobby)
	int64 PendingSwap() const { return LocalView.Swap.Id; }

	UFUNCTION(Client, Reliable)
	void ClientLobby(const FRealmLobbySnapshot& View, uint8 SeatId, ERealmLobbyResult Result);

	DECLARE_MULTICAST_DELEGATE(FRefresh);
	FRefresh Refresh;

private:
	UFUNCTION(Server, Reliable)
	void ServerChoose(uint8 Target, FName Civilization, uint32 Revision);
	UFUNCTION(Server, Reliable)
	void ServerReady(bool bReady, uint32 Revision);
	UFUNCTION(Server, Reliable)
	void ServerLaunch(uint32 Revision);
	UFUNCTION(Server, Reliable)
	void ServerAI(uint8 Target, bool bEnabled, uint32 Revision);
	UFUNCTION(Server, Reliable)
	void ServerRequestSwap(uint8 From, uint8 To, uint32 Revision);
	UFUNCTION(Server, Reliable)
	void ServerAnswerSwap(uint32 RequestId, bool bConfirm, uint32 Revision);

	UPROPERTY()
	TSubclassOf<class URealmLobby> LobbyClass;

	uint8 AssignedSeat = MAX_uint8;
	FRealmLobbySnapshot LocalView;
	ERealmLobbyResult Last = ERealmLobbyResult::Accepted;
};
