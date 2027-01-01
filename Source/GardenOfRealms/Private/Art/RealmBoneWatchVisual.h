#pragma once

#include "Components/SceneComponent.h"
#include "RealmBoneWatchVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmBoneWatchVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmBoneWatchVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmBoneWatchVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Dock();
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> RibL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> RibR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Rack;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> JawL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> JawR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Heart;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spike;

	uint32 PreviousShot = 0;
	uint32 Follow = 0;
	int32 LastHealth = 0;
	double Age = 0.;
	double SinceShot = 2.;
	double Shake = 0.;
	double Fall = -1.;
	double LastHeading = 0.;
	bool bReleased = false;
};
