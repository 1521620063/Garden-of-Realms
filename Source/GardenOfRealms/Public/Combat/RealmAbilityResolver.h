#pragma once

#include "CoreMinimal.h"
#include "Commands/RealmOrder.h"
#include "RealmAbilityResolver.generated.h"

class ARealmBuilding;
struct FRealmMatchConfig;
class URealmProductionComponent;
class URealmCombatComponent;

USTRUCT()
struct FRealmAreaCue
{
	GENERATED_BODY()

	UPROPERTY()
	FName Ability;
	UPROPERTY()
	FVector Center = FVector::ZeroVector;
	UPROPERTY()
	int32 Radius = 0;
	UPROPERTY()
	int32 Steps = 0;
	UPROPERTY()
	int32 Pulses = 0;
	UPROPERTY()
	FVector Forward = FVector::ZeroVector;

	// Circles have no heading. A cone follows both radii and the arc between them.
	FVector Outline(int32 Index, int32 Segments) const
	{
		if (Forward.IsZero())
		{
			return Center + FVector(Radius,0,0).RotateAngleAxis(360. * Index / Segments, FVector::UpVector);
		}
		if (Index == 0 || Index == Segments)
		{
			return Center;
		}
		const double Angle = -45. + 90. * (Index - 1) / (Segments - 2);
		return Center + Forward.RotateAngleAxis(Angle, FVector::UpVector) * Radius;
	}
};

struct FRealmGroundBurst
{
	enum class EShape : uint8 { Circle, Cone, Line, BombRun, Rain };

	FName Skill;
	int32 Radius;
	int32 Damage;
	uint8 StunSteps;
	bool bHitBuildings;
	EShape Shape = EShape::Circle;
	int32 HalfWidth = 0;

	bool IsBreath() const { return Skill == TEXT("TAI_A15") || Skill == TEXT("NGT_A15"); }
	bool Directed() const { return Shape != EShape::Circle; }
	bool IsSalvo() const { return Shape == EShape::BombRun || Shape == EShape::Rain; }
	static constexpr int32 SalvoCount = 3;
	static constexpr int32 SalvoInterval = 10;
	static bool InRainRange(FVector Origin, FVector Point, double RangeCm)
	{
		return RangeCm > 0. && FVector::DistSquared2D(Origin, Point) <= FMath::Square(RangeCm);
	}
	FVector ImpactPoint(FVector Base, FVector Aim, int32 Index) const;
	bool Contains(FVector Offset, FVector Forward) const;
};

struct GARDENOFREALMS_API FRealmAbilityResolver
{
	static const FRealmGroundBurst* BurstFor(FName Unit);
	static constexpr int32 NightfallRadius = 600;
	static constexpr int32 NightfallDuration = 120;
	bool InNightfall(uint8 Seat, FVector Position, uint8 Layer) const;
	struct FDash
	{
		FName Skill;
		int32 RangeCm;

		bool InRange(FVector Start, FVector Goal) const
		{
			const double DistanceSquared = FVector::DistSquared2D(Start, Goal);
			return DistanceSquared >= 1. && DistanceSquared <= FMath::Square(RangeCm);
		}
	};
	static const FDash* DashFor(FName Unit);
	static bool IsDirectedSkill(FName Unit, FName Skill);
	enum EField : uint8
	{
		Jam = 1, Law = 2, Rebuild = 4, Roar = 8, Vines = 16, Wither = 32, Escort = 64, Shelter = 128
	};
	struct FFieldSkill
	{
		FName Skill;
		uint8 Effect;
		int32 Radius;
		int32 Duration;
		const TCHAR* Description;
	};
	static const FFieldSkill* FieldFor(FName Unit);
	uint8 FieldEffects(const class ARealmUnit& Unit) const;
	int32 FieldSteps(uint32 Id) const;
	void FinishFields();
	void Corrode(uint32 Target, uint8 Owner);
	int32 CorrosionSteps(uint32 Target) const;
	struct FRecon
	{
		FName Skill;
		int32 Radius;
		int32 Duration;
	};
	struct FMobileSkill
	{
		FName Skill;
		uint8 Duration;
		int32 Shield;
		int32 SpeedBonus;
		int32 Reduction;
		int32 IntervalReduction = 0;
	};
	static const FMobileSkill* MobileFor(FName Unit);
	static FName SelfSkillFor(FName Unit);
	static bool IsVolley(FName Skill) { return Skill == TEXT("FED_A04") || Skill == TEXT("EMR_A03"); }
	static bool TargetsEnemyUnit(FName Skill)
	{
		return IsVolley(Skill) || Skill == TEXT("TAI_A05") || Skill == TEXT("NGT_A05") || Skill == TEXT("NGT_A04");
	}
	static const FRecon* ReconFor(FName Unit);
	ERealmOrderResult TryActivate(FName AbilityId, const FRealmOrder& Order);
	int32 ReconSteps(uint32 Id) const;
	int32 ReconCooldown(uint32 Id) const;
	int32 DetectionRadius(uint32 Id) const;
	void OnFire(uint32 Id);
	struct FAreaUltimate
	{
		int32 RadiusCm;
		int32 Pulses;
		int32 Damage;
		bool bHitsAir;
	};
	static FAreaUltimate AreaUltimate(FName Skill, const URealmProductionComponent& Lines, uint8 Seat);
	static FName UltimateFor(FName Building);
	void Configure(URealmProductionComponent* Lines);
	void Register(ARealmBuilding* Site, bool bNew);
	void Remove(uint32 Id);
	void LoseSeat(uint8 Seat);
	int32 Remaining(uint32 Id) const;
	ERealmOrderResult Launch(const FRealmOrder& Order, const ARealmBuilding& Source);
	void Advance(URealmCombatComponent& Combat, int64 Step);
	void AppendCues(uint8 Seat, TArray<FRealmAreaCue>& Out) const;
	bool CaptureAbilities(const FRealmMatchConfig& Config, TArray<uint8>& Out) const;
	bool RestoreAbilities(const FRealmMatchConfig& Config, int64 Step, const TArray<uint8>& Bytes);
	bool Protected(uint32 Id) const { return Wards.Contains(Id); }

private:
	struct FField
	{
		uint32 Source;
		uint8 Effect;
		int32 Radius;
		int32 Steps;
		TSet<uint32> Marked;
	};
	TArray<FField> Fields;
	struct FCorrosion
	{
		uint8 Owner = 0;
		int64 Next = 0;
		int64 Until = 0;
	};
	TMap<uint32, FCorrosion> Corrosion;
	void AdvancePeriodic(URealmCombatComponent& Combat, int64 Step);
	struct FSalvo
	{
		FRealmAreaCue Area;
		FVector Stride;
		int64 Next;
		int32 Damage;
		uint8 Owner;
		uint8 Layer;
		int32 Interval = FRealmGroundBurst::SalvoInterval;
	};
	TArray<FSalvo> Salvos;
	struct FNightfall
	{
		FVector Center;
		uint8 Owner;
		uint8 Layer;
		int64 Until;
	};
	TArray<FNightfall> Nightfalls;
	void AdvanceSalvos(URealmCombatComponent& Combat, int64 Step);
	struct FCast
	{
		FRealmAreaCue Area;
		int32 Damage = 0;
		bool bHitsAir = false;
		uint8 Owner = 0;
		int64 Next = 0;
		// Each cast owns its own per-core budget, including after the tower is gone.
		TMap<uint32, int32> Spent;
	};
	TWeakObjectPtr<URealmProductionComponent> Production;
	struct FReconState
	{
		int64 Until;
		int64 Ready;
		int32 Radius;
	};
	TMap<uint32, FReconState> Recon;
	TMap<uint32, int64> Started;
	TArray<FCast> Casts;
	TSet<uint32> Wards;
	int64 Clock = 0;
	bool TransferAbilities(FArchive& Ar, const FRealmMatchConfig& Config, int64 Step);
};
