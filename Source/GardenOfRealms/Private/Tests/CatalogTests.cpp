#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmCatalog.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCatalogTest, "GardenOfRealms.Catalog.ValidateReferences",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmCatalogTest::RunTest(const FString& Parameters)
{
	FRealmCatalogSource Source;
	TArray<FString> Errors;
	if (!Source.Load(FPaths::ProjectDir() / TEXT("Docs/Data"), Errors))
	{
		AddError(FString::Join(Errors, TEXT("\n")));
		return false;
	}

	FRealmCatalog Catalog;
	if (!Catalog.TryImport(Source, Errors))
	{
		AddError(FString::Join(Errors, TEXT("\n")));
		return false;
	}

	TestTrue(TEXT("Catalog validates"), Catalog.Validate(Errors));
	TestEqual(TEXT("Units"), Catalog.GetUnits().Num(), 75);
	TestEqual(TEXT("Buildings"), Catalog.GetBuildings().Num(), 60);
	TestEqual(TEXT("Technologies"), Catalog.GetTechnologies().Num(), 60);
	TestEqual(TEXT("Abilities"), Catalog.GetAbilities().Num(), 86);
	const FRealmUnitDefinition* Rifle = Catalog.GetUnits().Find(TEXT("FED_U03"));
	if (TestNotNull(TEXT("Rifle"), Rifle))
	{
		TestEqual(TEXT("Range in cm"), Rifle->RangeCm, 1200.f);
		TestEqual(TEXT("Speed in cm/s"), Rifle->SpeedCmPerSec, 460.f);
		TestEqual(TEXT("Name"), Rifle->NameZh, FString(TEXT("联邦步枪兵")));
	}

	auto Reject = [&](const TCHAR* Label, FString FRealmCatalogSource::* Table, const TCHAR* From,
		const TCHAR* To, const TCHAR* Location, const TCHAR* Detail)
	{
		FRealmCatalogSource Bad = Source;
		if (!TestEqual(Label, (Bad.*Table).ReplaceInline(From, To, ESearchCase::CaseSensitive), 1))
		{
			return;
		}
		TestFalse(Label, Catalog.TryImport(Bad, Errors));
		const FString Report = FString::Join(Errors, TEXT("\n"));
		TestTrue(FString::Printf(TEXT("%s diagnostic [%s]"), Label, *Report),
			Report.Contains(Location) && Report.Contains(Detail));
	};

	Reject(TEXT("ForeignProducer"), &FRealmCatalogSource::Units, TEXT("FED_B03,-,100,6,1,135"),
		TEXT("EMR_B03,-,100,6,1,135"), TEXT("Units:4 FED_U03"), TEXT("ProducerId"));
	Reject(TEXT("Unknown ability"), &FRealmCatalogSource::Units, TEXT(",FED_A03,"),
		TEXT(",FED_A99,"), TEXT("FED_U03"), TEXT("AbilityId"));
	Reject(TEXT("Duplicate"), &FRealmCatalogSource::Units, TEXT("FED_U03,FED,"),
		TEXT("FED_U02,FED,"), TEXT("Units:4 FED_U02"), TEXT("duplicate"));
	Reject(TEXT("Numeric junk"), &FRealmCatalogSource::Units, TEXT(",4.6,14,轻武,14,1,12,地,FED_A03"),
		TEXT(",4.6x,14,轻武,14,1,12,地,FED_A03"), TEXT("FED_U03"), TEXT("SpeedMps"));
	Reject(TEXT("Negative cost"), &FRealmCatalogSource::Units, TEXT("FED_B03,-,100,6,1,135"),
		TEXT("FED_B03,-,-1,6,1,135"), TEXT("FED_U03"), TEXT("Cost"));
	Reject(TEXT("Building cycle"), &FRealmCatalogSource::Buildings, TEXT("FED_B01,320,16,1100"),
		TEXT("FED_B06,320,16,1100"), TEXT("FED_B03"), TEXT("cycle"));
	Reject(TEXT("Lab gated by its own upgrade"), &FRealmCatalogSource::Buildings, TEXT("科技研究,1,FED_B03|FED_B04,650"),
		TEXT("科技研究,2,FED_B03|FED_B04,650"), TEXT("Buildings:7 FED_B06"), TEXT("Tier"));
	Reject(TEXT("Factory gated by its own upgrade"), &FRealmCatalogSource::Buildings, TEXT("重型生产,2,FED_B06,800"),
		TEXT("重型生产,3,FED_B06,800"), TEXT("Buildings:8 FED_B07"), TEXT("Tier"));
	Reject(TEXT("Research cycle"), &FRealmCatalogSource::Technologies, TEXT("FED_B06,-,250,20,空载"),
		TEXT("FED_B06,FED_T02,250,20,空载"), TEXT("FED_T01"), TEXT("cycle"));
	Reject(TEXT("Invalid owner"), &FRealmCatalogSource::Abilities, TEXT("FED_A03,FED,FED_U03"),
		TEXT("FED_A03,FED,FED_U02"), TEXT("FED_A03"), TEXT("OwnerId"));
	Reject(TEXT("Unregistered effect"), &FRealmCatalogSource::Abilities, TEXT("FED_A18,FED,"),
		TEXT("FED_A19,FED,"), TEXT("FED_A19"), TEXT("EffectId"));
	Reject(TEXT("Header"), &FRealmCatalogSource::Units, TEXT("Health,"), TEXT("HitPoints,"),
		TEXT("Units:1"), TEXT("Health"));

	FRealmCatalogSource Unknown = Source;
	Unknown.Units.ReplaceInline(TEXT("FED_U03,FED,"), TEXT("FED_U03,XYZ,"));
	TestFalse(TEXT("Unknown civilization"), Catalog.TryImport(Unknown, Errors));
	TestEqual(TEXT("Reject civilization before deriving dependent IDs"), Errors.Num(), 1);
	const FString LongRow = TEXT("FED_U03,") + FString::ChrN(NAME_SIZE - 1, 'X') + TEXT(",");
	Reject(TEXT("Maximum length civilization"), &FRealmCatalogSource::Units, TEXT("FED_U03,FED,"),
		*LongRow, TEXT("Units:4 FED_U03"), TEXT("CivilizationId"));

	FRealmCatalogSource Missing = Source;
	Missing.Abilities.Reset();
	TestFalse(TEXT("Missing table"), Catalog.TryImport(Missing, Errors));
	Rifle = Catalog.GetUnits().Find(TEXT("FED_U03"));
	if (TestNotNull(TEXT("Retained rifle"), Rifle))
	{
		TestEqual(TEXT("Retained producer"), Rifle->ProducerId, FName(TEXT("FED_B03")));
	}
	TestTrue(TEXT("Previous catalog remains valid"), Catalog.Validate(Errors));
	TestTrue(TEXT("No stale errors"), Errors.IsEmpty());
	return true;
}

#endif
