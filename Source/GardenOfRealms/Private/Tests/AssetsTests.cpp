#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Core/RealmCatalogAsset.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCatalogAssetTest, "GardenOfRealms.Assets.CatalogAvailable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCatalogAssetTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const URealmCatalogAsset* Asset = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Asset))
	{
		AddError(FString::Join(Errors, TEXT("\n")));
		return false;
	}
	TestEqual(TEXT("Canonical path"), Asset->GetPathName(), FString(TEXT("/Game/Data/DA_RealmCatalog.DA_RealmCatalog")));
	const FRealmCatalog& Catalog = Asset->GetCatalog();
	TestTrue(TEXT("Offline rifle"), Catalog.GetUnits().Contains(TEXT("FED_U03")));
	TestTrue(TEXT("Offline ability"), Catalog.GetAbilities().Contains(TEXT("NGT_A17")));
#if WITH_EDITOR
	FRealmCatalogSource Source;
	FRealmCatalog Expected;
	if (!Source.Load(FPaths::ProjectDir() / TEXT("Docs/Data"), Errors) || !Expected.TryImport(Source, Errors))
	{
		AddError(FString::Join(Errors, TEXT("\n")));
		return false;
	}
	TestTrue(TEXT("Asset matches CSVs"), FRealmCatalog::StaticStruct()->CompareScriptStruct(&Catalog, &Expected, 0));
#endif
	return true;
}

#endif
