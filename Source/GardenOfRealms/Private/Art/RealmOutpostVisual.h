#pragma once

#include "Components/SceneComponent.h"
#include "RealmOutpostVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmOutpostVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	URealmOutpostVisual();
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmOutpostVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mast;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sensor;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Boundary;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Feet;
	double Clock = 0.;
	double Tilt = 0.;
	double InitialLift = 1.;
	bool bFalling = false;
	bool bReleased = false;
};
