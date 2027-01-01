#pragma once

#include "Components/SceneComponent.h"
#include "RealmAncientTombVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmAncientTombVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmAncientTombVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmAncientTombVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Seconds, bool bOwner, int32 Health, uint8 ExitSteps, bool bAir, const struct FRealmProductionJob* Job);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lower;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Middle;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Upper;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Rim;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> GateL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> GateR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> DomeL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> DomeR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Light;

	int32 LastHealth = 0;
	double Age = 0.;
	double Shake = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
