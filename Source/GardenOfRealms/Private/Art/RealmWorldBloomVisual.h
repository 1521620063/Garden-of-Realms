#pragma once

#include "Components/SceneComponent.h"
#include "RealmWorldBloomVisual.generated.h"

class ARealmBuilding;
class URealmProductionComponent;
class UStaticMeshComponent;

UCLASS()
class URealmWorldBloomVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmWorldBloomVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color, int32 ChargeSteps);
	void RestoreBuilt(const URealmProductionComponent& Production);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmWorldBloomVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Refresh(float Seconds, const URealmProductionComponent* InitialProduction);
	void Pose();
	void ClearCast();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Stump;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bowl;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Heart;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Seeds;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Petals;

	FVector CupPivot;
	FVector HeartOffset;
	FVector Hinges[8];
	FVector Axes[8];
	int32 ChargeSteps = 0;
	int32 Previous = INDEX_NONE;
	double Age = 0.;
	double Charge = 0.;
	double Flight = -1.;
	double Tilt = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
