#pragma once

#include "Components/SceneComponent.h"
#include "RealmFusionVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmFusionVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	URealmFusionVisual();
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmFusionVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void SetDamaged(bool bDamage);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Chamber;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Upper;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lower;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Arm;
	double Clock = 0.;
	bool bDamaged = false;
	bool bFalling = false;
	bool bReleased = false;
};
