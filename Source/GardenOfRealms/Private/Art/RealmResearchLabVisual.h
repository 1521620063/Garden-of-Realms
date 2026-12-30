#pragma once

#include "Components/SceneComponent.h"
#include "RealmResearchLabVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmResearchLabVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	URealmResearchLabVisual();
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmResearchLabVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hall;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Glass;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Scanner;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Gauge;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cracks;
	double Clock = 0.;
	double ScanAngle = 0.;
	double Signal = 0.;
	double InitialHeight = .25;
	uint32 ActiveJob = 0;
	FName Study;
	int32 PreviousAge = 0;
	bool bFalling = false;
	bool bReleased = false;
};
