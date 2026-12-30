#pragma once

#include "Components/SceneComponent.h"
#include "RealmSkyShieldVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmSkyShieldVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSkyShieldVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmSkyShieldVisual* Assemble(AActor* Owner, UMaterialInterface* Color);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mount;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Radar;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bolt;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Racks;
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	int32 NextRack = 0;
	double Pitch = 0.;

	double Clock = 0.;
	double AfterShot = 2.;
	double Tilt = 0.;
	uint32 LastTarget = 0;
	bool bFiring = false;
	bool bFalling = false;
	bool bReleased = false;
};
