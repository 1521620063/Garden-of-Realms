#include "Core/RealmCatalogAsset.h"

const FSoftObjectPath& URealmCatalogAsset::CatalogPath()
{
	static const FSoftObjectPath Path(TEXT("/Game/Data/DA_RealmCatalog.DA_RealmCatalog"));
	return Path;
}

const URealmCatalogAsset* URealmCatalogAsset::LoadValidated(TArray<FString>& OutErrors)
{
	OutErrors.Reset();
	const TSoftObjectPtr<URealmCatalogAsset> Reference(CatalogPath());
	const URealmCatalogAsset* Asset = Reference.LoadSynchronous();
	if (!Asset)
	{
		OutErrors.Add(TEXT("Missing catalog: ") + CatalogPath().ToString());
		return nullptr;
	}
	if (Asset->ContentRevision != RealmContentRevision)
	{
		OutErrors.Add(TEXT("Incompatible catalog revision"));
		return nullptr;
	}
	return Asset->Catalog.Validate(OutErrors) ? Asset : nullptr;
}
