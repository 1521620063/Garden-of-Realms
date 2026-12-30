#pragma once

#include "Components/SceneComponent.h"
#include "RealmJammer.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmJammer : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmJammer();
	static bool Attach(ARealmEntity* Entity, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	static URealmJammer* Assemble(AActor* Entity, UMaterialInterface* Color);
	void Present(float Seconds, bool bJamming, uint32 Target, int32 Health);
	void Settle(double Seconds);
	void Drive(float Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Gun;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Dish;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Antenna;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Contacts;

	FVector Previous = FVector::ZeroVector;
	double Spins[6] = {};
	double Heading = 0.;
	double Steering = 0.;
	double Cruise = 0.;
	double Sweep = 0.;
	double Raise = 0.;
	double Kick = 0.;
	double Shake = 0.;
	int32 LastHealth = 0;
	uint32 LastTarget = 0;
	bool bReleased = false;
	double WreckAge = -1.;
	FRotator RestDish = FRotator::ZeroRotator;
	FRotator RestAntenna = FRotator::ZeroRotator;
};
