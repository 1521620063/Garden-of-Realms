#pragma once

#include "Components/SceneComponent.h"
#include "RealmSwordPeakVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmSwordPeakVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSwordPeakVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmSwordPeakVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Seconds, bool bOwner, bool bDamaged, const struct FRealmProductionJob* Job);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lower;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Upper;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Jade;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Threads;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Deck;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CloudL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CloudR;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Spans;

	double Clock = 0.;
	double Lift = 0.;
	double Orbit = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
