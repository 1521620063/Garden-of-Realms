#pragma once

#include "GameFramework/GameStateBase.h"
#include "RealmGameState.generated.h"

// Public match information only. Visibility, finances and research remain seat-private.
UCLASS()
class GARDENOFREALMS_API ARealmGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	int32 AliveCount() const { return Alive.Num(); }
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
	TSet<uint8> Alive;
	TMap<uint8, int64> OutAt;
	int64 CurrentStep = 0;
	bool bFinished = false;
	void FinalizeStep(int64 StepNumber, const TSet<uint8>& Lost);
};
