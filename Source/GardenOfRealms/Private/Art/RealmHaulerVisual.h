#pragma once

#include "Components/SceneComponent.h"
#include "RealmHaulerVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmHaulerVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmEntity* Truck, UMaterialInterface* SeatColor);
	void UpdateHaul(int32 Amount, bool bFull, int32 Loading, int32 Unloading);

private:
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Arm;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hopper;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cargo;
	FVector Previous = FVector::ZeroVector;
	double Spin[6] = {};
	double Heading = 0.;
	double PreviousDistance = 0.;
	double Brake = 0.;
	double Tilt = 0.;
};
