#pragma once

#include "Components/SceneComponent.h"
#include "RealmTribulationAltarVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmTribulationAltarVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmTribulationAltarVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmTribulationAltarVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Seconds, bool bOwner, bool bDamaged, const struct FRealmProductionJob* Job);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lower;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Upper;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Disc;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Steps;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Gates;

	double Clock = 0.;
	double Open = 0.;
	double Rise = 0.;
	double Fall = -1.;
	FTransform RingAtImpact;
	bool bReleased = false;
};
