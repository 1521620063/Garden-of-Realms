#pragma once

#include "Components/SceneComponent.h"
#include "RealmRefineryVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmRefineryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmRefineryVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmRefineryVisual* Assemble(AActor* Owner, UMaterialInterface* Color, bool bKiln);
	void AnimateKiln(int32 Unload);
	void PositionBucket(FVector Pivot, double Tip);
	void Animate(double Seconds, int32 Health, int32 Unload, int32 StepsLeft);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hopper;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ramp;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Gate;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Garage;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hook;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Vent;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Roof;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Furnace;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bricks;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lid;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bucket;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cable;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Crystals;

	int32 LastHealth = 0;
	double Clock = 0.;
	double Shake = 0.;
	double Exhaust = 0.;
	double HoistPhase = 0.;
	double Opening = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
