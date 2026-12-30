#pragma once

#include "Components/SceneComponent.h"
#include "RealmRelayVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmRelayVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	URealmRelayVisual();
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmRelayVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mast;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Calibration;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Panels;
	double Clock = 0.;
	double Lift = 1.;
	double Focus = 0.;
	double Fold = 0.;
	void Pose(double Height, double Angle);
	bool bFalling = false;
	bool bReleased = false;
};
