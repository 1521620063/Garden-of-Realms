#include "Core/RealmCatalog.h"

#if WITH_EDITOR
#include "Core/RealmTypes.h"
#include "Misc/FileHelper.h"
#include "Serialization/Csv/CsvParser.h"

bool FRealmCatalogSource::Load(const FString& Directory, TArray<FString>& OutErrors)
{
	OutErrors.Reset();
	auto Read = [&](const TCHAR* Filename, FString& Contents)
	{
		const FString Path = Directory / Filename;
		if (!FFileHelper::LoadFileToString(Contents, *Path))
		{
			OutErrors.Add(TEXT("Cannot read ") + Path);
		}
	};
	Read(TEXT("Units.csv"), Units);
	Read(TEXT("Buildings.csv"), Buildings);
	Read(TEXT("Technologies.csv"), Technologies);
	Read(TEXT("Abilities.csv"), Abilities);
	return OutErrors.IsEmpty();
}

namespace
{
struct FSourceRow
{
	const TArray<const TCHAR*>& Fields;
	const TArray<FString>& Header;
	FString Location;
	TArray<FString>& Errors;

	void Error(int32 Index) const
	{
		Errors.Add(FString::Printf(TEXT("%s invalid %s: %s"), *Location, *Header[Index], Fields[Index]));
	}

	FName Name(int32 Index) const
	{
		const FString Value(Fields[Index]);
		return Value == TEXT("-") ? NAME_None : FName(*Value);
	}

	int32 Integer(int32 Index, const FString& Value) const
	{
		if (!Value.IsEmpty() && Value.Len() <= 10 && Value.IsNumeric() && !Value.Contains(TEXT(".")) && FChar::IsDigit(Value[0]))
		{
			const int64 Parsed = FCString::Atoi64(*Value);
			if (Parsed <= MAX_int32)
			{
				return int32(Parsed);
			}
		}
		Error(Index);
		return 0;
	}

	int32 Integer(int32 Index) const
	{
		return Integer(Index, Fields[Index]);
	}

	float Number(int32 Index, double Scale = 1.0) const
	{
		const FString Text(Fields[Index]);
		const double Value = FCString::Atod(*Text) * Scale;
		if (!Text.IsNumeric() || !FChar::IsDigit(Text[0]) || !FChar::IsDigit(Text[Text.Len() - 1])
			|| !FMath::IsFinite(Value) || Value < 0 || Value > MAX_flt)
		{
			Error(Index);
			return 0.f;
		}
		return float(Value);
	}
};

template <typename T, typename Reader>
void ParseTable(const TCHAR* Table, const FString& Source, const TCHAR* Columns, TMap<FName, T>& Output,
	TArray<FString>& Errors, Reader Read)
{
	const FCsvParser Csv(Source);
	const auto& Rows = Csv.GetRows();
	TArray<FString> Header;
	FString(Columns).ParseIntoArray(Header, TEXT(","));
	if (Rows.IsEmpty() || Rows[0].Num() != Header.Num())
	{
		Errors.Add(FString::Printf(TEXT("%s:1 expected %d columns"), Table, Header.Num()));
		return;
	}
	for (int32 Index = 0; Index < Header.Num(); ++Index)
	{
		if (!Header[Index].Equals(Rows[0][Index], ESearchCase::CaseSensitive))
		{
			Errors.Add(FString::Printf(TEXT("%s:1 expected %s"), Table, *Header[Index]));
			return;
		}
	}
	for (int32 Line = 1; Line < Rows.Num(); ++Line)
	{
		const auto& Fields = Rows[Line];
		const FString Location = FString::Printf(TEXT("%s:%d %s"), Table, Line + 1,
			Fields.IsEmpty() ? TEXT("?") : Fields[0]);
		if (Fields.Num() != Header.Num())
		{
			Errors.Add(Location + TEXT(" wrong column count"));
			continue;
		}
		const FSourceRow Row{Fields, Header, Location, Errors};
		const int32 Before = Errors.Num();
		for (int32 Index = 0; Index < Fields.Num(); ++Index)
		{
			const FString Value(Fields[Index]);
			if (Value.IsEmpty() || Value.Len() >= NAME_SIZE || Value != Value.TrimStartAndEnd()
				|| Value.Equals(TEXT("None"), ESearchCase::IgnoreCase))
			{
				Row.Error(Index);
			}
		}
		if (Before != Errors.Num())
		{
			continue;
		}
		T Entry;
		Entry.SourceLine = Line + 1;
		Entry.Id = Row.Name(0);
		Entry.CivilizationId = Row.Name(1);
		if (!IsRealmCivilization(Entry.CivilizationId))
		{
			Row.Error(1);
			continue;
		}
		if (Output.Contains(Entry.Id))
		{
			Errors.Add(Location + TEXT(" duplicate ID"));
			continue;
		}
		Read(Row, Entry);
		Output.Add(Entry.Id, MoveTemp(Entry));
	}
}

void ReadUnit(const FSourceRow& Row, FRealmUnitDefinition& Unit)
{
	Unit.NameZh = Row.Fields[2];
	Unit.Role = Row.Fields[3];
	Unit.Tier = Row.Integer(4);
	Unit.ProducerId = Row.Name(5);
	Unit.ExtraBuildingId = Row.Name(6);
	Unit.Cost = Row.Integer(7);
	Unit.Seconds = Row.Integer(8);
	Unit.Population = Row.Integer(9);
	Unit.Health = Row.Integer(10);
	Unit.Armor = Row.Name(11);
	Unit.Movement = Row.Name(12);
	Unit.SpeedCmPerSec = Row.Number(13, 100);
	Unit.SightCm = Row.Number(14, 100);
	Unit.Weapon = Row.Name(15);
	Unit.Damage = Row.Integer(16);
	Unit.IntervalS = Row.Number(17);
	Unit.RangeCm = Row.Number(18, 100);
	Unit.Targets = Row.Name(19);
	Unit.AbilityId = Row.Name(20);
	Unit.Counter = Row.Fields[21];
	Unit.Limit = Row.Integer(22);
	Unit.MeshKey = Row.Name(23);
	Unit.IconKey = Row.Name(24);
}

void ReadBuilding(const FSourceRow& Row, FRealmBuildingDefinition& Building)
{
	Building.NameZh = Row.Fields[2];
	Building.Role = Row.Fields[3];
	Building.Tier = Row.Integer(4);
	const FString Required(Row.Fields[5]);
	if (Required != TEXT("初始"))
	{
		TArray<FString> Names;
		Required.ParseIntoArray(Names, TEXT("|"), false);
		for (const FString& Name : Names)
		{
			if (Name.IsEmpty() || Building.Prerequisites.Contains(FName(*Name)))
			{
				Row.Error(5);
			}
			Building.Prerequisites.Add(FName(*Name));
		}
	}
	Building.Cost = Row.Integer(6);
	Building.Seconds = Row.Integer(7);
	Building.Health = Row.Integer(8);
	FString Width, Depth;
	if (!FString(Row.Fields[9]).Split(TEXT("x"), &Width, &Depth))
	{
		Row.Error(9);
	}
	else
	{
		Building.Grid = FIntPoint(Row.Integer(9, Width), Row.Integer(9, Depth));
	}
	Building.Limit = Row.Integer(10);
	Building.FunctionZh = Row.Fields[11];
	Building.AbilityId = Row.Name(12);
	Building.MeshKey = Row.Name(13);
	Building.IconKey = Row.Name(14);
}

void ReadTechnology(const FSourceRow& Row, FRealmTechnologyDefinition& Tech)
{
	Tech.NameZh = Row.Fields[2];
	Tech.Branch = Row.Name(3);
	Tech.Tier = Row.Integer(4);
	Tech.LabId = Row.Name(5);
	Tech.PriorId = Row.Name(6);
	Tech.Cost = Row.Integer(7);
	Tech.Seconds = Row.Integer(8);
	Tech.EffectId = Tech.Id;
	Tech.EffectZh = Row.Fields[9];
	Tech.IconKey = Row.Name(10);
}

void ReadAbility(const FSourceRow& Row, FRealmAbilityDefinition& Ability)
{
	Ability.OwnerId = Row.Name(2);
	Ability.NameZh = Row.Fields[3];
	Ability.Kind = Row.Name(4);
	Ability.CooldownS = Row.Number(5);
	Ability.TelegraphS = Row.Number(6);
	Ability.EffectId = Ability.Id;
	Ability.EffectZh = Row.Fields[7];
}
}

bool FRealmCatalog::TryImport(const FRealmCatalogSource& Source, TArray<FString>& OutErrors)
{
	OutErrors.Reset();
	FRealmCatalog Candidate;
	ParseTable(TEXT("Units"), Source.Units,
		TEXT("UnitId,CivilizationId,NameZh,Role,Tier,ProducerId,ExtraBuildingId,Cost,Seconds,Population,Health,Armor,")
		TEXT("Movement,SpeedMps,SightM,Weapon,Damage,IntervalS,RangeM,Targets,AbilityId,Counter,Limit,MeshKey,IconKey"),
		Candidate.Units, OutErrors, ReadUnit);
	ParseTable(TEXT("Buildings"), Source.Buildings,
		TEXT("BuildingId,CivilizationId,NameZh,Role,Tier,Prerequisites,Cost,Seconds,Health,Grid,Limit,FunctionZh,AbilityId,MeshKey,IconKey"),
		Candidate.Buildings, OutErrors, ReadBuilding);
	ParseTable(TEXT("Technologies"), Source.Technologies,
		TEXT("TechnologyId,CivilizationId,NameZh,Branch,Tier,LabId,PriorId,Cost,Seconds,EffectZh,IconKey"),
		Candidate.Technologies, OutErrors, ReadTechnology);
	ParseTable(TEXT("Abilities"), Source.Abilities,
		TEXT("AbilityId,CivilizationId,OwnerId,NameZh,Kind,CooldownS,TelegraphS,EffectZh"),
		Candidate.Abilities, OutErrors, ReadAbility);

	if (!OutErrors.IsEmpty() || !Candidate.Validate(OutErrors))
	{
		return false;
	}
	*this = MoveTemp(Candidate);
	return true;
}
#endif
