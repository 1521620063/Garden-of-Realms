#pragma once

#include "Components/SceneComponent.h"
#include "RealmScriptureHallVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmScriptureHallVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmScriptureHallVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmScriptureHallVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Seconds, int32 Health, bool bOwner, bool bWorking, bool bPaused);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Floors;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Roofs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shelves;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Scrolls;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rolls;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Blind;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Rod;

	double Clock = 0.;
	double Lift = 0.;
	double Signal = 0.;
	double Fall = -1.;
	uint32 ActiveJob = 0;
	FName Study;
	int32 PreviousAge = 0;
	bool bReleased = false;
};
