#pragma once

#include "Components/SceneComponent.h"
#include "RealmRailTankVisual.generated.h"

class ARealmEntity;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

UCLASS()
class URealmRailTankVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmRailTankVisual();
	static bool Attach(ARealmEntity* Entity, UMaterialInterface* SeatColor);
	void Wreck();
	void Present(float Seconds, uint8 Charge, int32 Health, FVector Shot);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	static URealmRailTankVisual* Assemble(AActor* Actor, UMaterialInterface* SeatColor);
	void RollBelt(int32 Index, double Travel);
	void Settle(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Turret;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Breech;
	UPROPERTY()
	TObjectPtr<USceneComponent> Muzzle;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Tracks;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Skirts;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rails;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cells;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Vents;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Belts;
	FVector Previous = FVector::ZeroVector;
	double Distance[2] = {};
	double Aim = 0.;
	double Sweep = 0.;
	double WreckAge = -1.;
	double AfterShot = 1.;
	double Shake = 0.;
	int32 LastHealth = 0;
	bool bFull = false;
	bool bDischarge = false;
	bool bFiring = false;
	bool bReleased = false;
};
