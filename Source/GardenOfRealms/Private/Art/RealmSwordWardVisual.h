#pragma once

#include "Components/SceneComponent.h"
#include "RealmSwordWardVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmSwordWardVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSwordWardVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmSwordWardVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Dock();
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Racks;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Blades;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Patrol;

	uint32 PreviousShot = 0;
	uint32 Follow = 0;
	int32 LastHealth = 0;
	double Age = 0.;
	double SinceShot = 2.;
	double Shake = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
