#pragma once

#include "Commands/RealmOrder.h"
#include "Combat/RealmCombatComponent.h"
#include "Network/RealmSeatView.h"
#include "Commands/RealmSelection.h"
#include "GameFramework/PlayerController.h"
#include "RealmPlayerController.generated.h"

class ARealmEntity;

UCLASS()
class GARDENOFREALMS_API ARealmPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ARealmPlayerController();
	virtual void BeginPlay() override;
	virtual void UpdateHiddenComponents(const FVector& ViewLocation, TSet<FPrimitiveComponentId>& HiddenComponents) override;
	void ShowResult();
	UFUNCTION(Client, Reliable)
	void ClientReport(uint32 Round, const FRealmBattleReport& Report);
	UFUNCTION(Server, Reliable)
	void ServerResultShown(uint32 Round);
	const FRealmBattleReport* GetPrivateReport() const { return PrivateReport ? &PrivateReport.GetValue() : nullptr; }
	UFUNCTION(BlueprintPure, Category = Match)
	bool HasResult() const { return bHasResult; }
	UFUNCTION(BlueprintCallable, Category = Match)
	bool ReturnAfterResult();
	UFUNCTION(Server, Reliable)
	void ServerSubmitOrder(const FRealmOrder& Order);
	UFUNCTION(Client, Reliable)
	void ClientOrderReceipt(uint32 Sequence, ERealmOrderKind Kind, ERealmOrderResult Result);
	UFUNCTION(Client, Reliable)
	void ClientSeatView(const FRealmSeatView& View);
	UFUNCTION(Server, Reliable)
	void ServerViewReceived(int64 Step);
	bool CanSendView() const { return PendingStep == 0; }
	void RecordVehicleLoss(uint32 Id) { PendingVehicleLosses.Add(Id); }
	TArray<uint32> TakeVehicleLosses() { return MoveTemp(PendingVehicleLosses); }
	void SendView(const FRealmSeatView& View);
	const FRealmSeatView& BattleView() const { return LocalView; }
	class URealmProductionComponent* GetProduction() const;
	UFUNCTION(BlueprintPure, Category = Match)
	int32 ObservedBalance() const { return LocalView.Balance; }
	UFUNCTION(BlueprintPure, Category = Match)
	int32 ObservedElements() const { return LocalView.Elements; }
	UFUNCTION(BlueprintPure, Category = Match)
	int32 ObservedStudies() const;
	UFUNCTION(BlueprintCallable, Category = Commands)
	bool CastElementAt(FVector2D Pixel);
	TOptional<FVector> SkillGroundPoint(FVector2D Pixel, uint32 SourceId) const;
	UFUNCTION(BlueprintPure, Category = Commands)
	int32 ObservedAreas() const { return LocalView.Areas.Num(); }
	UFUNCTION(BlueprintCallable, Category = Match)
	bool Surrender();
	UFUNCTION(Server, Reliable)
	void ServerSurrender();
	UFUNCTION(Client, Reliable)
	void ClientHostAborted();
	void LoseCommand();
	bool IsEliminated() const { return bEliminated; }
	void RequestExit();
	UFUNCTION(BlueprintCallable, Category = Match)
	void OpenBattleMenu();
	bool IsBattleMenuOpen() const;
	FString ExitLabel() const;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
	virtual void FlushPressedKeys() override;
	uint8 GetSeatId() const { return Seat; }
	void AssignSeat(uint8 InSeat);
	void ReleaseSeat() { Seat = MAX_uint8; }
	UFUNCTION(Client, Reliable)
	void ClientPrepareBattle(uint8 SeatId, int32 Count, uint8 Spawn, uint32 Round);
	UFUNCTION(Server, Reliable)
	void ServerLoaded(uint32 Round, bool bValid);
	UFUNCTION(Client, Reliable)
	void ClientCountdown(int32 Seconds);
	UFUNCTION(BlueprintPure, Category = Match)
	int32 Countdown() const { return Remaining; }
	UFUNCTION(BlueprintPure, Category = Match)
	uint8 BattleSeat() const { return Seat; }
	TArray<uint32> GetSelectedIds() const { return Selection.GetLiveIds(); }
	void FocusSelectionType(FName Type);
	void CommandSelection(ERealmOrderKind Kind);
	TOptional<FBox2D> GetDragRect() const;
	UFUNCTION(BlueprintCallable, Category = Selection)
	void SelectScreen(FVector2D Start, FVector2D End, bool bToggle, bool bSameType);
	UFUNCTION(BlueprintCallable, Category = Selection)
	void UseGroup(uint8 Index, bool bStore, double Time);
	UFUNCTION(BlueprintPure, Category = Selection)
	int32 GetSelectionCount() const { return GetSelectedIds().Num(); }
	UFUNCTION(BlueprintPure, Category = Selection)
	FString GetSelectionMessage() const;

	UFUNCTION(BlueprintCallable, Category = Commands)
	ERealmOrderResult CommandAt(FVector2D Pixel, bool bAppend, bool bAttackMove);
	ERealmOrderResult Issue(ERealmOrderKind Kind, FVector Point, uint32 Target, bool bAppend, TOptional<uint8> Layer = {});
	UFUNCTION(BlueprintCallable, Category = Navigation)
	bool ToggleOldRoad();
	ERealmOrderResult UseAbility(FName Ability, uint32 Target = 0, bool bRepair = false, FVector Point = FVector::ZeroVector);
	TArray<FVector> GetWaypoints() const;
	FName BlueprintId;
	UFUNCTION(BlueprintCallable, Category = Construction)
	void ChooseBuilding(FName Id);
	UFUNCTION(BlueprintCallable, Category = Production)
	bool OrderProduction(FName Id);
	UFUNCTION(BlueprintCallable, Category = Production)
	bool CancelProduction();
	bool OrderProductionAt(uint32 FacilityId, FName Id);
	bool SelectFacility(uint32 FacilityId);
	class ARealmBuilding* SelectedFacility() const;
	FString CivilizationCode() const;
	UFUNCTION(BlueprintCallable, Category = Commands)
	bool DeployWorkshop(FVector2D Pixel);
	UFUNCTION(BlueprintCallable, Category = Construction)
	bool ConfirmBuilding(FVector2D Pixel);
	TOptional<FIntPoint> BuildCell() const;
	TOptional<FIntPoint> BuildCellAt(FVector2D Pixel) const;

private:
	TWeakObjectPtr<class URealmPause> BattleMenu;
	ERealmOrderResult TargetedSkillOrder(FVector2D Pixel);
	ERealmOrderResult SubmitFacilityOrder(ERealmOrderKind Kind, uint32 Facility, FName Definition, FVector Point = FVector::ZeroVector);
	uint32 CoreId() const;
	ERealmOrderResult SubmitLocal(const FRealmOrder& Order);
	ERealmOrderResult SubmitBound(const FRealmOrder& Order);
	TOptional<FRealmBattleReport> PrivateReport;
	uint32 BattleRound = 0;
	bool bHasResult = false;
	bool bEliminated = false;
	bool bSurrenderPending = false;
	double ConfirmExitUntil = 0.;
	int64 PendingStep = 0;
	TArray<uint32> PendingVehicleLosses;
	FRealmSeatView LocalView;
	UPROPERTY()
	TObjectPtr<URealmProductionComponent> RemoteProduction;
	UPROPERTY()
	TObjectPtr<const class URealmCatalogAsset> RemoteCatalog;
	UPROPERTY()
	TSubclassOf<class URealmResult> ResultClass;
	const ARealmEntity* Pick(FVector2D Pixel, bool bOwnedOnly) const;
	uint32 NextSequence = 1;
	uint32 PendingBuild = 0;
	uint32 LastReceipt = 0;
	double RejectionUntil = 0.;
	FString Rejection;
	bool bAttackPending = false;
	uint8 Seat = MAX_uint8;
	int32 Remaining = 0;
	FVector InitialFocus = FVector::ZeroVector;
	double InitialExtent = 0.;
	virtual void OnRep_Pawn() override;
	void ApplyInitialFocus();
	FRealmSelection Selection;
	TOptional<FVector2D> Press;
	FVector2D PreviousClick = FVector2D::ZeroVector;
	double LastClickTime = -1.;
	double LastGroupTime = -1.;
	uint8 LastGroup = MAX_uint8;
	FString GroupMessage;
};
