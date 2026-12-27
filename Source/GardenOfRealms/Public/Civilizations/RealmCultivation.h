#pragma once

#include "CoreMinimal.h"
#include "Commands/RealmOrder.h"

class ARealmEntity;
class ARealmUnit;
class URealmCombatComponent;
class URealmProductionComponent;

struct GARDENOFREALMS_API FRealmCultivation
{
	void Configure(URealmProductionComponent* Lines, URealmCombatComponent* InCombat);
	void BindCombat(URealmCombatComponent* InCombat);
	void AdvanceOneStep();
	void OnEntityRemoved(uint32 Id);
	bool InterruptRetreat(uint32 Id);
	ERealmOrderResult ApplyOrder(const FRealmOrder& Order, ARealmEntity& Source);
	bool Retreating(uint32 Id) const;
	int32 Points(uint32 Id) const;
	int32 Rank(uint32 Id) const;
	double DamageFactor(uint32 Id) const;
	double Reduction(uint32 Id) const;
	bool InSwordFormation(uint32 Id) const;

private:
	enum class EFormation : uint8
	{
		None,
		Sword,
		Defense,
		Gathering
	};
	struct FDisciple
	{
		int32 Points = 0;
		int32 Rank = 0;
		int32 Progress = 0;
		int64 ReadyAt = 0;
		uint32 Anchor = 0;
		EFormation Formation = EFormation::None;
	};
	TMap<uint32, FDisciple> Disciples;
	TMap<uint32, TSet<uint32>> Anchors;
	TMap<uint32, int64> AbilityReady;
	TWeakObjectPtr<URealmProductionComponent> Production;
	TWeakObjectPtr<URealmCombatComponent> Combat;
	int64 Clock = 0;

	bool IsCultivable(const ARealmEntity& Unit) const;
	bool IsFormationMember(const ARealmEntity& Unit) const;
	bool ValidAnchor(uint8 Seat, uint32 Id) const;
	void UpdateFormation(uint32 Anchor);
	void CancelRetreat(uint32 Id, bool bKeepPoints);
	bool BeginRetreat(uint32 Id, uint32 Anchor);
	bool ToggleFormation(uint32 Source, uint32 Anchor);
	bool CastStorm(uint32 Source);
};
