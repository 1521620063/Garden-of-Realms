#pragma once

#include "Components/SceneComponent.h"
#include "RealmSoulSpireVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmSoulSpireVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSoulSpireVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmSoulSpireVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Dock();
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tower;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Crown;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FinL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FinR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Prism;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tip;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Flare;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ray;

	uint32 PreviousShot = 0;
	uint32 Follow = 0;
	int32 LastHealth = 0;
	double Age = 0.;
	double SinceShot = 2.;
	double Shake = 0.;
	double Fall = -1.;
	double LastHeading = 0.;
	double LastPitch = 0.;
	bool bReleased = false;
};
