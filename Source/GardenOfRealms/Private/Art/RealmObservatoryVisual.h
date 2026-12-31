#pragma once

#include "Components/SceneComponent.h"
#include "RealmObservatoryVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmObservatoryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Orbit;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Dial;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Fork;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Scope;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Lenses;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Marks;
};
