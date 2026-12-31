#pragma once

#include "Components/SceneComponent.h"
#include "RealmThunderArrayVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmThunderArrayVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmThunderArrayVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmThunderArrayVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void ResetAim();
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Pier;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spindle;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Needles;

	double Fall = -1.;
	double Age = 0.;
	double SinceShot = 2.;
	double Shake = 0.;
	int32 LastHealth = 0;
	uint32 PreviousShot = 0;
	uint32 Follow = 0;
	bool bReleased = false;
};
