#pragma once

class URealmCatalogAsset;
class URealmProductionComponent;
class UWorld;
class ARealmEntity;

struct FRealmBlockout
{
	static void Populate(UWorld* World, const URealmCatalogAsset* Data, URealmProductionComponent* Production);
	static void OpenField(UWorld* World, const struct FRealmLayoutData& Sites);
	static void ShortRing(UWorld* World);
	static void Woodland(UWorld* World, FVector Center, FVector Direction);
	static void Dress(ARealmEntity* Entity, const URealmCatalogAsset* Data);
};
