#pragma once

class URealmCatalogAsset;
class URealmProductionComponent;
class UWorld;
class ARealmEntity;

struct FRealmBlockout
{
	static void Populate(UWorld* World, const URealmCatalogAsset* Data, URealmProductionComponent* Production);
	static void Dress(ARealmEntity* Entity, const URealmCatalogAsset* Data);
};
