#pragma once

#include "Components/SceneComponent.h"
#include "RealmNameTowerVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmNameTowerVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmNameTowerVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmNameTowerVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Seconds, int32 Health, const struct FRealmTowerCue& Cue, const struct FRealmProductionJob* Job);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tower;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spire;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lantern;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Wick;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Desk;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Book;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cover;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Page;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ink;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ArmorL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ArmorR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Gate;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> AirGate;

	FVector SpireRest = FVector::ZeroVector;
	FVector SpineRest = FVector::ZeroVector;
	FVector LanternRest = FVector::ZeroVector;
	double Clock = 0.;
	double Shake = 0.;
	double Fall = -1.;
	int32 LastHealth = 0;
	bool bReleased = false;
};
