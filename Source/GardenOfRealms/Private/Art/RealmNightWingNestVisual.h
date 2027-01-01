#pragma once

#include "Components/SceneComponent.h"
#include "RealmNightWingNestVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmNightWingNestVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmNightWingNestVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmNightWingNestVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Seconds, bool bOwner, int32 Health, uint8 ExitSteps, const struct FRealmProductionJob* Job);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Frames;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Eaves;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Roofs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Claws;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Slabs;

	double Age = 0.;
	double Shake = 0.;
	double Fall = -1.;
	int32 LastHealth = 0;
	bool bReleased = false;
};
