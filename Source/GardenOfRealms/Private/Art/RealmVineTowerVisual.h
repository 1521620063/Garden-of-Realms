#pragma once

#include "Components/SceneComponent.h"
#include "RealmVineTowerVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmVineTowerVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmVineTowerVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmVineTowerVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Dock();
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Platform;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Vines;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Stock;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Limbs;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> String;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spool;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bolt;

	uint32 PreviousShot = 0;
	uint32 Follow = 0;
	int32 LastHealth = 0;
	double Age = 0.;
	double SinceShot = 2.;
	double Shake = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
