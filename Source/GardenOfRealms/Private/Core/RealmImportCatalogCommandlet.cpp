#include "Core/RealmImportCatalogCommandlet.h"

#include "Core/RealmCatalogAsset.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/SavePackage.h"

int32 URealmImportCatalogCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	FRealmCatalogSource Source;
	FRealmCatalog Candidate;
	TArray<FString> Errors;
	if (!Source.Load(FPaths::ProjectDir() / TEXT("Docs/Data"), Errors) || !Candidate.TryImport(Source, Errors))
	{
		for (const FString& Error : Errors)
		{
			UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
		}
		return 1;
	}

	const FSoftObjectPath& Path = URealmCatalogAsset::CatalogPath();
	const FString PackageName = Path.GetLongPackageName();
	const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
	URealmCatalogAsset* Asset = nullptr;
	if (FPackageName::DoesPackageExist(PackageName))
	{
		Asset = Cast<URealmCatalogAsset>(Path.TryLoad());
		if (!Asset)
		{
			UE_LOG(LogTemp, Error, TEXT("Refusing to overwrite unreadable asset %s"), *Filename);
			return 1;
		}
		if (Asset->ContentRevision == RealmContentRevision
			&& FRealmCatalog::StaticStruct()->CompareScriptStruct(&Asset->Catalog, &Candidate, 0))
		{
			UE_LOG(LogTemp, Display, TEXT("Realm catalog is current"));
			return 0;
		}
	}
	else
	{
		UPackage* Package = CreatePackage(*PackageName);
		Asset = NewObject<URealmCatalogAsset>(Package, FName(*Path.GetAssetName()), RF_Public | RF_Standalone);
	}
	Asset->Catalog = MoveTemp(Candidate);
	Asset->ContentRevision = RealmContentRevision;
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	if (!UPackage::SavePackage(Asset->GetPackage(), Asset, *Filename, Args))
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to save %s"), *Filename);
		return 1;
	}
	UE_LOG(LogTemp, Display, TEXT("Saved realm catalog: %s"), *Filename);
	return 0;
#else
	return 1;
#endif
}
