#pragma once

#include "Components/SceneComponent.h"
#include "RealmFixedWingVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmFixedWingVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmFixedWingVisual();
	static bool Attach(ARealmEntity* Plane, UMaterialInterface* Color);
	void Present(double Seconds, bool bBoost, int32 Cooldown, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmFixedWingVisual* Assemble(AActor* Owner, bool bBomber, UMaterialInterface* Color);
	void BombRun(double Seconds, int32 Cooldown, bool bFire);
	void Launch(double Seconds, uint32 Target);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Nozzle;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wings;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Flaps;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Stores;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Bombs;
	bool bHeavy = false;
	bool bReleased = false;
	double Heading = 0.;
	double Bank = 0.;
	double Sweep = 0.;
	double Phase = 0.;
	double Hit = 0.;
	double Fall = -1.;
	double Bay = 0.;
	double SingleAge = 2.;
	double FlightAge[2] = {2.,2.};
	FVector LaunchFrom[2] = {};
	FVector LaunchTo[2] = {};
	FVector Previous = FVector::ZeroVector;
	FVector TakeoffStart = FVector::ZeroVector;
	double TakeoffAge = -1.;
	uint32 LastTarget = 0;
	int32 LastHealth = 0;
	int32 LastCooldown = 0;
	int32 CastStart = 0;
	int32 NextRail = 0;
};
