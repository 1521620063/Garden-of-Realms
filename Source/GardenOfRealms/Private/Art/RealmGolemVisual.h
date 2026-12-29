#pragma once

#include "Components/SceneComponent.h"
#include "RealmGolemVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmGolemVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmGolemVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, bool bArmed, bool bActive, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmGolemVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Seal;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Wedge;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shoulders;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Feet;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Fists;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Plates;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rings;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cracks;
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
	bool bShooting = false;
	bool bReleased = false;
};
