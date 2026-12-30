#pragma once

#include "Components/SceneComponent.h"
#include "RealmSentryVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmSentryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSentryVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmSentryVisual* Assemble(AActor* Owner, UMaterialInterface* Color);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mount;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Barrel;

	double Clock = 0.;
	double AfterShot = 2.;
	double Shake = 0.;
	uint32 LastTarget = 0;
	int32 LastHealth = 0;
	bool bFiring = false;
	bool bFalling = false;
	bool bReleased = false;
};
