#pragma once

#include "GameFramework/GameStateBase.h"
#include "RealmGameState.generated.h"

USTRUCT()
struct FRealmPublicBattle
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<uint8> Survivors;
	UPROPERTY()
	TArray<uint8> Takeovers;
	UPROPERTY()
	TArray<int64> EliminationSteps;
	UPROPERTY()
	int64 Step = 0;
	UPROPERTY()
	bool bFinished = false;
};

// Public match information only. Visibility, finances and research remain seat-private.
UCLASS()
class GARDENOFREALMS_API ARealmGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UFUNCTION(BlueprintPure, Category = Match)
	int32 AliveCount() const { return Alive.Num(); }
	bool TakeOver(struct FRealmMatchConfig& Config, uint8 Seat);
	const TArray<uint8>& Takeovers() const { return PublicBattle.Takeovers; }
	bool Eliminated(uint8 Seat) const { return OutAt.Contains(Seat); }
	bool IsAlive(uint8 Seat) const { return Alive.Contains(Seat); }
	UFUNCTION(BlueprintPure, Category = Match)
	bool IsFinished() const { return bFinished; }
	UFUNCTION(BlueprintPure, Category = Match)
	int32 Winner() const;
	bool IsDraw() const { return bFinished && Alive.IsEmpty(); }
	bool Drew(uint8 Seat) const { return IsDraw() && OutAt.FindRef(Seat) == CurrentStep; }
	int64 Step() const { return CurrentStep; }
	int64 TimePlayed(uint8 Seat) const { return OutAt.Contains(Seat) ? OutAt.FindRef(Seat) : CurrentStep; }

private:
	friend class URealmCombatComponent;
	UPROPERTY(ReplicatedUsing=OnRep_PublicBattle)
	FRealmPublicBattle PublicBattle;
	UFUNCTION()
	void OnRep_PublicBattle();
	TSet<uint8> Alive;
	TMap<uint8, int64> OutAt;
	int64 CurrentStep = 0;
	bool bFinished = false;
	void FinalizeStep(int64 StepNumber, const TSet<uint8>& Lost);
};
