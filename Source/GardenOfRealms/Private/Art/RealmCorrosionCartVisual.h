#pragma once

#include "Components/SceneComponent.h"
#include "RealmCorrosionCartVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmCorrosionCartVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmCorrosionCartVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmCorrosionCartVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Winch;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Arm;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Latch;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lid;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Jar;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	FVector Previous = FVector::ZeroVector;
	FVector Socket = FVector::ZeroVector;
	double Heading = 0.;
	double Phase = 0.;
	double Stride = 0.;
	double Hit = 0.;
	double FireAge = 2.;
	double Fall = -1.;
	int32 LastHealth = 0;
	uint32 LastTarget = 0;
	bool bHasAim = false;
	FVector Aim = FVector::ZeroVector;
	FVector Release = FVector::ZeroVector;
	bool bReleased = false;
};
