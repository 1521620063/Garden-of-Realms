#pragma once

#include "Components/SceneComponent.h"
#include "RealmPyromancerVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmPyromancerVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmPyromancerVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, int32 Cooldown, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmPyromancerVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hem;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Sleeves;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Slabs;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	FVector Previous = FVector::ZeroVector;
	FVector Socket = FVector::ZeroVector;
	double Heading = 0.;
	double Phase = 0.;
	int32 LastCooldown = -1;
	double Speed = 0.;
	double Hit = 0.;
	double FireAge = 1.;
	double Fall = -1.;
	int32 LastHealth = 0;
	bool bShooting = false;
	bool bReleased = false;
};
