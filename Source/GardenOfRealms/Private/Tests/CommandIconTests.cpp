#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Civilizations/RealmCivilizationComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCommandIcons, "GardenOfRealms.Art.CommandIcons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmCommandIcons::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Asset = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Asset))
	{
		return false;
	}
	const auto& Data = Asset->GetCatalog();
	TSet<FName> Keys;
	TArray<FString> Missing;
	int32 Loaded = 0;
	auto Check = [&](FName Key)
	{
		TestTrue(TEXT("Unique icon"), !Keys.Contains(Key) && !Key.IsNone());
		Keys.Add(Key);
		const FString Path = TEXT("/Game/UI/Icons/") + Key.ToString();
		if (!FPackageName::DoesPackageExist(Path))
		{
			Missing.Add(Key.ToString());
			return;
		}
		auto* Texture = LoadObject<UTexture2D>(nullptr, *(Path + TEXT(".") + Key.ToString()));
		if (!TestNotNull(Path, Texture))
		{
			return;
		}
		// NullRHI has no resident platform texture. Source dimensions are available in both modes.
		if (FApp::CanEverRender())
		{
			Texture->BlockOnAnyAsyncBuild();
			TestTrue(Path + TEXT(" resident 64px texture"), Texture->GetSizeX() == 64 && Texture->GetSizeY() == 64);
		}
		TestTrue(Path + TEXT(" 64px UI artwork"), Texture->Source.GetSizeX() == 64 && Texture->Source.GetSizeY() == 64
			&& Texture->SRGB && Texture->NeverStream && Texture->LODGroup == TEXTUREGROUP_UI
			&& Texture->MipGenSettings == TMGS_NoMipmaps && Texture->CompressionSettings == TC_EditorIcon
			&& Texture->Filter == TF_Bilinear);
		++Loaded;
	};
	auto Subjects = [&](const auto& Definitions)
	{
		for (const auto& Pair : Definitions)
		{
			Check(Pair.Value.IconKey);
		}
	};
	Subjects(Data.GetUnits());
	Subjects(Data.GetBuildings());
	Subjects(Data.GetTechnologies());
	TestEqual(TEXT("Units, buildings and research"), Keys.Num(), 195);
	for (const auto& Pair : Data.GetAbilities())
	{
		if (GetDefault<URealmCivilizationComponent>()->HasAbilityOrder(Pair.Key))
		{
			Check(FName(*(Pair.Key.ToString() + TEXT("_Icon"))));
		}
	}
	TestEqual(TEXT("Includes 71 manual abilities"), Keys.Num(), 266);
	Missing.Sort();
	AddInfo(FString::Printf(TEXT("Command icons loaded %d/266 missing %d render=%d"), Loaded, Missing.Num(), int32(FApp::CanEverRender())));
	if (!Missing.IsEmpty())
	{
		AddError(FString::Printf(TEXT("%d icons missing, first %s"), Missing.Num(), *Missing[0]));
	}
	return Missing.IsEmpty() && Loaded == 266;
}

#endif
