#pragma once

#include "Components/SceneComponent.h"
#include "RealmAncientGroveVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;
class URealmProductionComponent;

UCLASS()
class URealmAncientGroveVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmAncientGroveVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void RestoreBuilt(const URealmProductionComponent& Production);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmAncientGroveVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Refresh(float Seconds, const URealmProductionComponent* InitialProduction);
	void Pose(bool bDamaged);
	void ResetLane();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bridge;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Motes;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Roots;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Trunks;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Crowns;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cracks;

	FVector CrownPivot[2];
	FVector LightPivot;
	double Age = 0.;
	double Opening = 0.;
	double Hold = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
