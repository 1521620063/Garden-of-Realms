#pragma once

#include "Components/SceneComponent.h"
#include "RealmLifeSpringVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmLifeSpringVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmLifeSpringVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void ObserveHealth(int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmLifeSpringVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate();
	void Collapse();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Basin;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Coping;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Roots;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Water;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spouts;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Leaves;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Corolla;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ripple;
	double Age = 0.;
	double Shake = 0.;
	int32 LastHealth = 0;
	bool bFalling = false;
	bool bReleased = false;
};
