#pragma once

#include "Components/SceneComponent.h"
#include "RealmSoulCartVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmSoulCartVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSoulCartVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(int32 Health, int32 Amount, bool bFull, int32 Progress);
	void Wreck();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmSoulCartVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Now);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Wick;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Chest;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lid;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lock;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cargo;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	FVector CargoMount = FVector::ZeroVector;
	FVector Previous = FVector::ZeroVector;
	double HitTime = -10.;
	double FallTime = -1.;
	bool bLocked = false;
	double Stride = 0.;
	double Heading = 0.;
	double Fill = 0.;
	double Unload = 0.;
	double Weight = 0.;
	int32 LastHealth = 0;
	bool bReleased = false;
};
