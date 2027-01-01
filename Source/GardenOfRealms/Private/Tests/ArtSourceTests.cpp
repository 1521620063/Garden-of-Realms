#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "EditorFramework/AssetImportData.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Misc/SecureHash.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArtSourceFiles, "GardenOfRealms.Art.SourceFiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArtSourceFiles::RunTest(const FString& Parameters)
{
	// Verify the import actually used the checked-in export, including split meshes and review models.
	const FString Art = FPaths::ProjectDir() / TEXT("ArtSource");
	TArray<FString> Sources;
	IFileManager::Get().FindFilesRecursive(Sources, *(Art / TEXT("Samples")), TEXT("*.fbx"), true, false);
	TestEqual(TEXT("FBX files"), Sources.Num(), 1469);
	IFileManager::Get().FindFilesRecursive(Sources, *(Art / TEXT("Icons")), TEXT("*.png"), true, false, false);
	TestEqual(TEXT("Meshes and icons"), Sources.Num(), 1735);
	IFileManager::Get().FindFilesRecursive(Sources, *(Art / TEXT("Samples/BaySurface")), TEXT("*.png"), true, false, false);
	TestEqual(TEXT("Meshes, icons and terrain masks"), Sources.Num(), 1739);
	TMap<FString, FString> ByName;
	for (const FString& File : Sources)
	{
		const FString Key = FPaths::GetBaseFilename(File);
		TestFalse(Key + TEXT(" ambiguous source"), ByName.Contains(Key));
		ByName.Add(Key, File);
	}

	int32 Verified = 0;
	for (const TCHAR* Folder : {TEXT("Civilizations"), TEXT("Environment/Bay"), TEXT("UI/Icons")})
	{
		TArray<FString> Packages;
		FPackageName::FindPackagesInDirectory(Packages, FPaths::ProjectContentDir() / Folder);
		for (const FString& Package : Packages)
		{
			const FString Key = FPaths::GetBaseFilename(Package);
			FString File;
			if (!ByName.RemoveAndCopyValue(Key, File))
			{
				continue;
			}
			const FString Path = FPackageName::FilenameToLongPackageName(Package) + TEXT(".") + Key;
			const UObject* Asset = LoadObject<UObject>(nullptr, *Path);
			const UAssetImportData* Import = nullptr;
			if (const auto* Mesh = Cast<UStaticMesh>(Asset))
			{
				Import = Mesh->GetAssetImportData();
			}
			else if (const auto* Rig = Cast<USkeletalMesh>(Asset))
			{
				Import = Rig->GetAssetImportData();
			}
			else if (const auto* Texture = Cast<UTexture2D>(Asset))
			{
				Import = Texture->AssetImportData;
			}
			if (!TestTrue(Key + TEXT(" single imported source"), Import && Import->GetSourceFileCount() == 1))
			{
				continue;
			}
			const auto& Record = Import->GetSourceData().SourceFiles[0];
			if (!FPaths::IsSamePath(Import->GetFirstFilename(), File) || !Record.FileHash.IsValid()
				|| Record.FileHash != FMD5Hash::HashFile(*File))
			{
				AddError(TEXT("Stale import ") + Path + TEXT(" from ") + File);
				continue;
			}
			++Verified;
		}
	}
	for (const auto& Pair : ByName)
	{
		AddError(TEXT("Missing import for ") + Pair.Value);
	}
	AddInfo(FString::Printf(TEXT("Verified %d of %d import sources"), Verified, Sources.Num()));
	return TestEqual(TEXT("All imports current"), Verified, Sources.Num());
}

#endif
