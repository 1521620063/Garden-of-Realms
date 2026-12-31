#pragma once

#include "Components/SceneComponent.h"
#include "RealmBeastPenVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmBeastPenVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmBeastPenVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmBeastPenVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Seconds, bool bOwner, bool bDamaged, const struct FRealmProductionJob* Job);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FenceL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FenceR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Posts;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Roof;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bar;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bells;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Saddle;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Brace;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Inner;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Outer;

	double Clock = 0.;
	double InnerOpen = 0.;
	double OuterOpen = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
