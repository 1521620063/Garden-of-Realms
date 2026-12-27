#include "Core/RealmCatalog.h"
#include "Core/RealmTypes.h"

namespace
{
FName MakeId(FName Civilization, TCHAR Category, int32 Number)
{
	if (!IsRealmCivilization(Civilization))
	{
		return NAME_None;
	}
	return FName(*FString::Printf(TEXT("%s_%c%02d"), *Civilization.ToString(), Category, Number));
}

struct FRowCheck
{
	const TCHAR* Table;
	const FRealmDefinition& Row;
	TArray<FString>& Errors;

	void Require(bool bValid, const TCHAR* Field) const
	{
		if (!bValid)
		{
			Errors.Add(FString::Printf(TEXT("%s:%d %s invalid %s"), Table, Row.SourceLine, *Row.Id.ToString(), Field));
		}
	}

	int32 CheckId(FName Key, TCHAR Category, int32 Max) const
	{
		const FString Text = Row.Id.ToString();
		const int32 Number = FCString::Atoi(*Text.Right(2));
		Require(IsRealmCivilization(Row.CivilizationId), TEXT("CivilizationId"));
		Require(!Row.NameZh.IsEmpty(), TEXT("NameZh"));
		const bool bKnown = Key == Row.Id && Number > 0 && Number <= Max
			&& Row.Id == MakeId(Row.CivilizationId, Category, Number);
		Require(bKnown, TEXT("ID"));
		return bKnown ? Number : 0;
	}

	void Purchase(const FRealmPurchaseDefinition& Item, bool bCore = false) const
	{
		Require(Item.Tier >= 1 && Item.Tier <= 3, TEXT("Tier"));
		Require(bCore ? Item.Cost == 0 : Item.Cost > 0, TEXT("Cost"));
		Require(bCore ? Item.Seconds == 0 : Item.Seconds > 0, TEXT("Seconds"));
		Require(!Item.IconKey.IsNone(), TEXT("IconKey"));
	}

	void Entity(const FRealmEntityDefinition& Item, bool bUnique, bool bCore = false) const
	{
		Purchase(Item, bCore);
		Require(Item.Health > 0, TEXT("Health"));
		Require(!Item.MeshKey.IsNone(), TEXT("MeshKey"));
		Require(Item.Limit == (bUnique ? 1 : 0), TEXT("Limit"));
	}
};

template <typename T>
void CheckCycles(const TCHAR* Table, const TMap<FName, T>& Rows,
	const TMultiMap<FName, FName>& Edges, TArray<FString>& Errors)
{
	TSet<FName> Active;
	TSet<FName> Finished;
	auto Visit = [&](auto& Self, FName Id) -> void
	{
		if (Finished.Contains(Id))
		{
			return;
		}
		if (Active.Contains(Id))
		{
			const FRowCheck Check{Table, Rows.FindChecked(Id), Errors};
			Check.Require(false, TEXT("prerequisite cycle"));
			return;
		}
		Active.Add(Id);
		for (auto It = Edges.CreateConstKeyIterator(Id); It; ++It)
		{
			Self(Self, It.Value());
		}
		Active.Remove(Id);
		Finished.Add(Id);
	};
	for (const auto& Pair : Rows)
	{
		Visit(Visit, Pair.Key);
	}
}
}

bool FRealmCatalog::Validate(TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	auto Count = [&](const TCHAR* Table, int32 Actual, int32 Expected)
	{
		if (Actual != Expected)
		{
			OutErrors.Add(FString::Printf(TEXT("%s:1 expected %d rows, got %d"), Table, Expected, Actual));
		}
	};
	Count(TEXT("Units"), Units.Num(), 75);
	Count(TEXT("Buildings"), Buildings.Num(), 60);
	Count(TEXT("Technologies"), Technologies.Num(), 60);
	Count(TEXT("Abilities"), Abilities.Num(), 86);

	for (const auto& Pair : Units)
	{
		const FRealmUnitDefinition& Unit = Pair.Value;
		const FRowCheck Check{TEXT("Units"), Unit, OutErrors};
		const int32 Number = Check.CheckId(Pair.Key, 'U', 15);
		// Indexed by U01–U15, with slot zero reserved for a malformed ID.
		static constexpr int32 Producer[] = {0, 2, 1, 3, 3, 3, 7, 7, 7, 7, 8, 8, 11, 11, 11, 11};
		const FName Civ = Unit.CivilizationId;
		Check.Entity(Unit, Number == 15);
		Check.Require(Unit.ProducerId == MakeId(Civ, 'B', Producer[Number])
			&& Buildings.Contains(Unit.ProducerId), TEXT("ProducerId"));
		Check.Require(Number == 15 ? Unit.ExtraBuildingId == MakeId(Civ, 'B', 12)
			&& Buildings.Contains(Unit.ExtraBuildingId) : Unit.ExtraBuildingId.IsNone(), TEXT("ExtraBuildingId"));
		Check.Require(Unit.AbilityId == MakeId(Civ, 'A', Number) && Abilities.Contains(Unit.AbilityId), TEXT("AbilityId"));
		Check.Require(Unit.Population == 1, TEXT("Population"));
		Check.Require(Unit.SpeedCmPerSec > 0 && FMath::IsFinite(Unit.SpeedCmPerSec), TEXT("SpeedMps"));
		Check.Require(Unit.SightCm > 0 && FMath::IsFinite(Unit.SightCm), TEXT("SightM"));
		static const TSet<FName> Armors{TEXT("步兵"), TEXT("轻甲"), TEXT("重甲"), TEXT("航空")};
		static const TSet<FName> Movement{TEXT("小型地面"), TEXT("大型地面"), TEXT("空")};
		static const TSet<FName> Weapons{TEXT("轻武"), TEXT("穿甲"), TEXT("对空"), TEXT("攻城"), TEXT("爆破"), TEXT("无")};
		static const TSet<FName> Targets{TEXT("地"), TEXT("空"), TEXT("地空"), TEXT("无")};
		Check.Require(Armors.Contains(Unit.Armor), TEXT("Armor"));
		Check.Require(Movement.Contains(Unit.Movement), TEXT("Movement"));
		Check.Require(Weapons.Contains(Unit.Weapon), TEXT("Weapon"));
		const bool bArmed = Unit.Weapon != TEXT("无");
		Check.Require(Targets.Contains(Unit.Targets) && (Unit.Targets != TEXT("无")) == bArmed, TEXT("Targets"));
		Check.Require(bArmed ? Unit.Damage > 0 : Unit.Damage == 0, TEXT("Damage"));
		Check.Require(FMath::IsFinite(Unit.IntervalS) && (bArmed ? Unit.IntervalS > 0 : Unit.IntervalS == 0), TEXT("IntervalS"));
		Check.Require(FMath::IsFinite(Unit.RangeCm) && (bArmed ? Unit.RangeCm > 0 : Unit.RangeCm == 0), TEXT("RangeM"));
	}

	TMultiMap<FName, FName> BuildingEdges;
	for (const auto& Pair : Buildings)
	{
		const FRealmBuildingDefinition& Building = Pair.Value;
		const FRowCheck Check{TEXT("Buildings"), Building, OutErrors};
		const int32 Number = Check.CheckId(Pair.Key, 'B', 12);
		const FName Civ = Building.CivilizationId;
		Check.Entity(Building, Number == 1 || Number == 6 || Number == 12, Number == 1);
		// Age II requires the lab. Age III also requires the heavy factory.
		if (Number == 6 || Number == 7)
		{
			Check.Require(Building.Tier <= (Number == 6 ? 1 : 2), TEXT("Tier for age upgrade"));
		}
		Check.Require(Building.Grid.X > 0 && Building.Grid.Y > 0, TEXT("Grid"));
		Check.Require(Building.Prerequisites.IsEmpty() == (Number == 1), TEXT("Prerequisites"));
		for (FName Id : Building.Prerequisites)
		{
			const FRealmBuildingDefinition* Other = Buildings.Find(Id);
			Check.Require(Other && Other->CivilizationId == Civ && Other->Tier <= Building.Tier, TEXT("Prerequisites"));
			BuildingEdges.Add(Pair.Key, Id);
		}
		int32 Ability = 0;
		if (Number == 4)
		{
			Ability = 16;
		}
		else if (Number == 12)
		{
			Ability = 17;
		}
		else if (Number == 7 && Civ == TEXT("FED"))
		{
			Ability = 18;
		}
		Check.Require(Ability ? Building.AbilityId == MakeId(Civ, 'A', Ability) && Abilities.Contains(Building.AbilityId)
			: Building.AbilityId.IsNone(), TEXT("AbilityId"));
	}
	CheckCycles(TEXT("Buildings"), Buildings, BuildingEdges, OutErrors);

	TMultiMap<FName, FName> ResearchEdges;
	for (const auto& Pair : Technologies)
	{
		const FRealmTechnologyDefinition& Tech = Pair.Value;
		const FRowCheck Check{TEXT("Technologies"), Tech, OutErrors};
		const int32 Number = Check.CheckId(Pair.Key, 'T', 12);
		Check.Purchase(Tech);
		Check.Require(Number && Tech.EffectId == Tech.Id && !Tech.EffectZh.IsEmpty(), TEXT("EffectId"));
		Check.Require(Tech.LabId == MakeId(Tech.CivilizationId, 'B', 6) && Buildings.Contains(Tech.LabId), TEXT("LabId"));
		static const FName Branches[] = {TEXT("经济"), TEXT("军事"), TEXT("防御"), TEXT("文明")};
		Check.Require(Number && Branches[(Number - 1) / 3] == Tech.Branch, TEXT("Branch"));
		Check.Require(Number && Tech.Tier == (Number - 1) % 3 + 1, TEXT("Tier"));
		Check.Require(Tech.Tier == 1 ? Tech.PriorId.IsNone() :
			Tech.PriorId == MakeId(Tech.CivilizationId, 'T', Number - 1) && Technologies.Contains(Tech.PriorId), TEXT("PriorId"));
		if (!Tech.PriorId.IsNone())
		{
			ResearchEdges.Add(Pair.Key, Tech.PriorId);
		}
	}
	CheckCycles(TEXT("Technologies"), Technologies, ResearchEdges, OutErrors);

	for (const auto& Pair : Abilities)
	{
		const FRealmAbilityDefinition& Ability = Pair.Value;
		const FRowCheck Check{TEXT("Abilities"), Ability, OutErrors};
		const FName Civ = Ability.CivilizationId;
		const int32 Number = Check.CheckId(Pair.Key, 'A', Civ == TEXT("FED") ? 18 : 17);
		Check.Require(Number && Ability.EffectId == Ability.Id && !Ability.EffectZh.IsEmpty(), TEXT("EffectId"));
		if (Number <= 15)
		{
			Check.Require(Ability.OwnerId == MakeId(Civ, 'U', Number) && Units.Contains(Ability.OwnerId), TEXT("OwnerId"));
			Check.Require(Ability.Kind == TEXT("采集") || Ability.Kind == TEXT("单位技能")
				|| Ability.Kind == TEXT("持续或交互"), TEXT("Kind"));
		}
		else
		{
			static constexpr int32 Owners[] = {4, 12, 7};
			static const FName Kinds[] = {TEXT("文明机制"), TEXT("终极能力"), TEXT("设施指令")};
			Check.Require(Ability.OwnerId == MakeId(Civ, 'B', Owners[Number - 16])
				&& Buildings.Contains(Ability.OwnerId), TEXT("OwnerId"));
			Check.Require(Ability.Kind == Kinds[Number - 16], TEXT("Kind"));
		}
		Check.Require(FMath::IsFinite(Ability.CooldownS) && Ability.CooldownS >= 0, TEXT("CooldownS"));
		Check.Require(FMath::IsFinite(Ability.TelegraphS) && Ability.TelegraphS >= 0, TEXT("TelegraphS"));
	}
	return OutErrors.IsEmpty();
}
