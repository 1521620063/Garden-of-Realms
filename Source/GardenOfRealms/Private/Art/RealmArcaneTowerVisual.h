#pragma once

#include "Components/SceneComponent.h"
#include "RealmArcaneTowerVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmArcaneTowerVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmArcaneTowerVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Function) override;

private:
	static URealmArcaneTowerVisual* Assemble(AActor* Owner, UMaterialInterface* Color, bool bStore, bool bRemnant);
	void AnimateStore(FName Element, int32 Charge, int32 Capacity);
	void AnimatePrism(double Seconds, uint32 Shot, const TOptional<FVector>& Point);
	void Collapse();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Dial;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rings;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Mirrors;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Signs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Gauges;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Emblems;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Table;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lens;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Beam;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Facets;

	double Clock = 0.;
	double Shake = 0.;
	double SinceShot = 2.;
	double Fall = -1.;
	int32 LastHealth = 0;
	int32 Lit = 0;
	uint32 Follow = 0;
	uint32 PreviousShot = 0;
	bool bReleased = false;
};
