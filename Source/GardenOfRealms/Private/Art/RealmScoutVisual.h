#pragma once

#include "Components/SceneComponent.h"
#include "RealmScoutVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmScoutVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmScoutVisual();
	static bool Attach(ARealmEntity* Entity, UMaterialInterface* SeatColor);
	void Present(float Seconds, bool bScanning, bool bFiring, int32 Health);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sensor;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Gun;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Doors;
	FVector Previous = FVector::ZeroVector;
	FVector GunBase = FVector::ZeroVector;
	double Spins[4] = {};
	double Heading = 0.;
	double Steering = 0.;
	double Sweep = 0.;
	double Aperture = 0.;
	double Kick = 0.;
	double Shake = 0.;
	int32 LastHealth = 0;
	bool bLastFiring = false;
};
