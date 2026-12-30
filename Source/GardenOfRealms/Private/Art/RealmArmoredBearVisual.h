#pragma once

#include "Components/SceneComponent.h"
#include "RealmArmoredBearVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmArmoredBearVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmArmoredBearVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, bool bRoaring, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmArmoredBearVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Jaw;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Wave;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Legs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Paws;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Plates;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	FVector Previous = FVector::ZeroVector;
	FVector Socket = FVector::ZeroVector;
	double Heading = 0.;
	double Phase = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double Hit = 0.;
	double FireAge = 1.;
	double Fall = -1.;
	int32 LastHealth = 0;
	uint32 LastTarget = 0;
	double Roar = 0.;
	double RingDistance = 0.;
	bool bReleased = false;
};
