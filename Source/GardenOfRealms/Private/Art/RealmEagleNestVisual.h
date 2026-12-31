#pragma once

#include "Components/SceneComponent.h"
#include "RealmEagleNestVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmEagleNestVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmEagleNestVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmEagleNestVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Seconds, bool bOwner, bool bDamaged, const struct FRealmProductionJob* Job);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Trunk;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ForkL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ForkR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bowl;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PlumeL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PlumeR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PerchL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PerchR;

	double Clock = 0.;
	double Opening = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
