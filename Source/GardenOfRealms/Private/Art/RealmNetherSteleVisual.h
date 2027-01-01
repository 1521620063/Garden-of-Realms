#pragma once

#include "Components/SceneComponent.h"
#include "RealmNetherSteleVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmNetherSteleVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmNetherSteleVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmNetherSteleVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void SetBorder(bool bSelected, double Seconds);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Stone;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> WingL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> WingR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mirror;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Light;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> RibbonL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> RibbonR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BorderL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BorderR;

	int32 LastHealth = 0;
	double Age = 0.;
	double Spread = 0.;
	double Shake = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
