#pragma once

#include "Commandlets/Commandlet.h"
#include "RealmImportCatalogCommandlet.generated.h"

UCLASS()
class URealmImportCatalogCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
