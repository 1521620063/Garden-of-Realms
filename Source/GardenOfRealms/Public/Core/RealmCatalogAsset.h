#pragma once

#include "Core/RealmCatalog.h"
#include "Core/RealmTypes.h"
#include "Engine/DataAsset.h"
#include "RealmCatalogAsset.generated.h"

UCLASS()
class GARDENOFREALMS_API URealmCatalogAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	static const FSoftObjectPath& CatalogPath();
	static const URealmCatalogAsset* LoadValidated(TArray<FString>& OutErrors);
	const FRealmCatalog& GetCatalog() const { return Catalog; }

private:
	friend class URealmImportCatalogCommandlet;

	UPROPERTY()
	int32 ContentRevision = 0;

	UPROPERTY()
	FRealmCatalog Catalog;
};
