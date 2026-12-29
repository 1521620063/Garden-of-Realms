#pragma once

#include "CoreMinimal.h"
#include "Commands/RealmOrder.h"

class ARealmEntity;
class URealmCombatComponent;
class URealmProductionComponent;

enum class ERealmFormationKind : uint8
{
	None, Sword, Defense, Gathering
};

struct GARDENOFREALMS_API FRealmCultivation
{
	void Configure(URealmProductionComponent* Lines, URealmCombatComponent* InCombat);
	void BindCombat(URealmCombatComponent* InCombat);
	void AdvanceOneStep();
	bool CaptureCultivation(TArray<uint8>& Out) const;
	bool RestoreCultivation(int64 ExpectedStep, const TArray<uint8>& Bytes);
	void OnProductionCompleted(FName Definition);
	void OnEntityRemoved(uint32 Id);
	void RecordEngagement(uint32 Id);
	bool InterruptRetreat(uint32 Id);
	ERealmOrderResult ApplyOrder(const FRealmOrder& Order, ARealmEntity& Source);
	static bool IsDisciple(FName Definition);
	static bool IsAnchor(FName Definition);
	bool Retreating(uint32 Id) const;
	int32 Points(uint32 Id) const;
	int32 Rank(uint32 Id) const;
	int32 Remaining(uint32 Anchor) const;
	int32 Cooldown(uint32 Id) const;
	double DamageFactor(uint32 Id) const;
	double Reduction(uint32 Id) const;
	bool InSwordFormation(uint32 Id) const;
	ERealmFormationKind Formation(uint32 Id) const;

private:
	struct FDisciple
	{
		int32 Points = 0;
		int32 Rank = 0;
		int32 GuardSteps = 0;
		int32 Fraction = 0;
		int32 CombatSteps = 0;
		int64 EngagedUntil = 0;
		uint32 RetreatSite = 0;
		int64 ReadyAt = 0;
		FVector Exit = FVector::ZeroVector;
		bool bInterrupted = false;
	};
	TMap<uint32, FDisciple> Disciples;
	TMap<uint32, ERealmFormationKind> Modes;
	TMap<uint32, ERealmFormationKind> Active;
	TSet<uint32> Guarding;
	TMap<uint32, int64> AbilityReady;
	TWeakObjectPtr<URealmProductionComponent> Production;
	TWeakObjectPtr<URealmCombatComponent> Combat;
	int64 Clock = 0;

	bool InRange(const ARealmEntity& Unit, const ARealmEntity& Site) const;
	void UpdateFormations(uint32 Removed = 0);
	bool TransferCultivation(FArchive& Ar, int64 ExpectedStep);
	bool TryExit(uint32 Id, FDisciple& State);
	bool BeginRetreat(uint32 Id, uint32 Anchor);
	bool ToggleFormation(uint32 Anchor);
	bool CastSwordSkill(const FRealmOrder& Order, ARealmEntity& Source);
	bool CastStorm(uint32 Source);
};
