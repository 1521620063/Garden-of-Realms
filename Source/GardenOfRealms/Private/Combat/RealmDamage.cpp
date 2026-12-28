#include "Combat/RealmDamage.h"

int32 FRealmDamage::Resolve(const FRealmHit& Hit)
{
	if (Hit.Base <= 0 || !FMath::IsFinite(Hit.Bonus) || Hit.Bonus <= 0. || !FMath::IsFinite(Hit.Reduction))
	{
		return 0;
	}
	int32 Percent = 100;
	if (!Hit.bFixed)
	{
		static const TArray<FName> Weapons = {TEXT("轻武"), TEXT("穿甲"), TEXT("对空"), TEXT("攻城"), TEXT("爆破")};
		static const TArray<FName> Armor = {TEXT("步兵"), TEXT("轻甲"), TEXT("重甲"), TEXT("航空"), TEXT("建筑")};
		static constexpr int32 Table[][5] = {
			{120, 100, 35, 0, 35},
			{55, 100, 135, 0, 75},
			{0, 0, 0, 125, 0},
			{80, 90, 90, 0, 175},
			{115, 110, 85, 100, 110}
		};
		const int32 Row = Weapons.IndexOfByKey(Hit.Weapon);
		const int32 Column = Armor.IndexOfByKey(Hit.Armor);
		if (Row == INDEX_NONE || Column == INDEX_NONE)
		{
			return 0;
		}
		Percent = Table[Row][Column];
	}
	// Flat on-hit damage bypasses the weapon table but shares mitigation and rounding.
	const double Value = (double(Hit.Base) * Percent * .01 + Hit.ExtraDamage) * Hit.Bonus * (1. - FMath::Clamp(Hit.Reduction, 0., 1.));
	return FMath::RoundToInt(FMath::Min(Value, double(MAX_int32)));
}
