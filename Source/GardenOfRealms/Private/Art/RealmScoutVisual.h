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
	void Wreck();
	void Present(float Seconds, bool bScanning, bool bFiring, int32 Health);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	static URealmScoutVisual* Assemble(AActor* Entity, UMaterialInterface* SeatColor, bool bEscort);
	void AimAt(uint32 Target);
	void Settle(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Antenna;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Arch;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Port;
	double Compression = 0.;
	double AimWorldYaw = 0.;
	double AimHold = 0.;
	double BurstAge = 1.;
	double Skid = 0.;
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
	bool bReleased = false;
	double WreckAge = -1.;
	FRotator RestPose = FRotator::ZeroRotator;
	FVector RestPosition = FVector::ZeroVector;
	double SensorYaw = 0.;
};
