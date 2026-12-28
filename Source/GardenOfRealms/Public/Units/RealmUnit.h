#pragma once

#include "Core/RealmEntity.h"
#include "RealmUnit.generated.h"

UCLASS()
class GARDENOFREALMS_API ARealmUnit : public ARealmEntity
{
	GENERATED_BODY()

public:
	ARealmUnit();
	int32 GetHealth() const { return Health; }
	int32 GetMaxHealth() const { return MaxHealth; }
	int32 GetShield() const { return Shield; }
	int32 GetShieldCapacity() const { return ShieldCapacity; }
	int32 GetStarSlowSteps() const { return StarSlowSteps; }
	bool InShieldWall() const { return bInShieldWall; }
	void UpdateShieldWall(const TArray<ARealmUnit*>& Soldiers, const class URealmNavigationSubsystem& Nav);
	int32 GuardCooldown() const { return BlackGuardCooldown; }
	int32 GuardSteps() const { return BlackGuardSteps; }
	void StartBlackGuard(bool bUpgraded, int32 Cooldown);
	void AdvanceBlackGuard();
	void AdvanceDefenses();
	void RecordCombat();
	void SetWorkshopShield(bool bEnabled);
	void ApplyStarSlow();
	void SetMaxHealth(int32 Amount);
	void ApplyResearch(const struct FRealmResearch& Research, int32 Rank);
	void ApplyDamagePoints(int32 Amount);
	void RestoreHealth(int32 Amount);

private:
	int32 Shield = 0;
	int32 ShieldCapacity = 0;
	int32 BarrierRecovery = 0;
	int32 BlackGuardSteps = 0;
	int32 BlackGuardCooldown = 0;
	bool bInShieldWall = false;
	int32 StarSlowSteps = 0;
	int32 BaseHealth = 0;
	int32 MaxHealth = 0;
	int32 Health = 0;
};
