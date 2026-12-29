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
	uint8 AirSlowPercent() const { return ThunderSteps ? 40 : WingLockSteps ? 25 : StarSlowSteps ? 15 : 0; }
	uint8 AirSlowSteps() const { return ThunderSteps ? ThunderSteps : WingLockSteps ? WingLockSteps : StarSlowSteps; }
	void SlowFlight(bool bThunder);
	void ApplyCloudSlow() { CloudRemaining = 100; }
	uint8 CloudSteps() const { return CloudRemaining; }
	static constexpr uint8 LockDuration = 40;
	void BeginLock(uint32 Target)
	{
		LockTarget = Target;
		LockOrigin = GetActorLocation();
		LockRemaining = LockDuration;
	}
	uint8 LockSteps() const { return LockRemaining; }
	void CancelLock() { LockRemaining = 0; }
	bool SiegeLocked() const { return bSiegeLocked; }
	uint8 DeploySteps() const { return DeployRemaining; }
	bool Braced() const { return bSiegeLocked && !DeployRemaining; }
	static constexpr double SiegeBonusCm = 800.;
	void ToggleSiege();
	int32 CombatSkillCooldown() const { return CombatSkillReadyIn; }
	uint8 ChargeSteps() const { return StationarySteps; }
	void Discharge() { StationarySteps = 0; }
	void StartCombatCooldown(int32 Steps) { CombatSkillReadyIn = Steps; }
	bool InShieldWall() const { return bInShieldWall; }
	void UpdateShieldWall(const TArray<ARealmUnit*>& Soldiers, const class URealmNavigationSubsystem& Nav);
	int32 GuardCooldown() const { return BlackGuardCooldown; }
	int32 GuardSteps() const { return BlackGuardSteps; }
	void StartBlackGuard(bool bUpgraded, int32 Cooldown);
	void AdvanceBlackGuard();
	bool RunesArmed() const { return bRunesArmed; }
	uint8 RuneSteps() const { return RuneRemaining; }
	uint8 BindSteps() const { return BindRemaining; }
	void ArmRunes() { bRunesArmed = true; }
	void TriggerRunes(bool bUpgraded);
	void BindGround() { BindRemaining = 40; }
	uint8 ArmorBreakSteps() const { return ArmorBreakRemaining; }
	uint8 ShatterSteps() const { return ShatterRemaining; }
	void ShatterArmor() { ShatterRemaining = 100; }
	void BreakArmor(bool bUpgraded) { ArmorBreakRemaining = bUpgraded ? 140 : 100; }
	uint8 StunSteps() const { return StunRemaining; }
	void Stun(uint8 Steps = 20) { StunRemaining = FMath::Max(StunRemaining, Steps); }
	uint8 RushSteps() const { return RushRemaining; }
	bool RushArmed() const { return bRushArmed; }
	bool SwordArmed() const { return bSwordArmed; }
	void ArmSword() { bSwordArmed = true; }
	void SpendSword() { bSwordArmed = false; }
	void SpendRush() { bRushArmed = false; }
	int32 BeastCooldown() const { return BeastRemaining; }
	void StartBeastSkill(int32 Cooldown, bool bRush);
	void StartMobileSkill(uint8 Duration, int32 Cooldown, int32 ShieldPoints);
	uint8 MobileSteps() const { return MobileRemaining; }
	int32 MobileCooldown() const { return MobileReadyIn; }
	void FinishEffectStep();
	void AdvanceDefenses();
	void RecordCombat();
	void SetWorkshopShield(bool bEnabled);
	void ApplyStarSlow();
	void SetMaxHealth(int32 Amount);
	void ApplyResearch(const struct FRealmResearch& Research, int32 Rank);
	void ApplyDamagePoints(int32 Amount);
	void RestoreHealth(int32 Amount);

private:
	friend struct FRealmEntitySnapshot;
	friend class URealmCombatComponent;
	FVector LockOrigin = FVector::ZeroVector;
	uint32 LockTarget = 0;
	uint8 LockRemaining = 0;
	int32 Shield = 0;
	int32 ShieldCapacity = 0;
	bool bRunesArmed = false;
	uint8 RuneRemaining = 0;
	uint8 BindRemaining = 0;
	uint8 ArmorBreakRemaining = 0;
	uint8 ShatterRemaining = 0;
	uint8 StunRemaining = 0;
	uint8 CloudRemaining = 0;
	bool bSiegeLocked = false;
	uint8 DeployRemaining = 0;
	uint8 RushRemaining = 0;
	bool bRushArmed = false;
	bool bSwordArmed = false;
	int32 BeastRemaining = 0;
	uint8 MobileRemaining = 0;
	int32 MobileReadyIn = 0;
	int32 BarrierRecovery = 0;
	int32 BlackGuardSteps = 0;
	int32 BlackGuardCooldown = 0;
	bool bInShieldWall = false;
	int32 StarSlowSteps = 0;
	uint8 ThunderSteps = 0;
	uint8 WingLockSteps = 0;
	int32 CombatSkillReadyIn = 0;
	FVector LastChargePosition = FVector::ZeroVector;
	uint8 StationarySteps = 0;
	bool bTrackingCharge = false;
	int32 BaseHealth = 0;
	int32 MaxHealth = 0;
	int32 Health = 0;
};
