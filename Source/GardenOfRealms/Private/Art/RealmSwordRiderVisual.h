#pragma once

#include "Components/SceneComponent.h"
#include "RealmSwordRiderVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmSwordRiderVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSwordRiderVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, bool bArmed, uint8 EvadeSteps, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmSwordRiderVisual* Assemble(AActor* Owner, UMaterialInterface* Color, bool bFlying);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Board;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ribbon;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Charge;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Sleeves;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Daggers;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wings;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Clouds;
	FVector Previous = FVector::ZeroVector;
	FVector Aim = FVector::ZeroVector;
	FTransform ReleaseBoard;
	double Heading = 0.;
	double Speed = 0.;
	double Phase = 0.;
	double Bank = 0.;
	double Lag = 0.;
	double ShotAge = 1.;
	double Flinch = 0.;
	double Surge = 0.;
	double Fall = -1.;
	int32 LastHealth = 0;
	uint32 LastTarget = 0;
	bool bReleased = false;
};
