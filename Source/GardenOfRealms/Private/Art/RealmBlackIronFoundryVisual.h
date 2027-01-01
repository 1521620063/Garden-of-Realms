#pragma once

#include "Components/SceneComponent.h"
#include "RealmBlackIronFoundryVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmBlackIronFoundryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmBlackIronFoundryVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmBlackIronFoundryVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void CastMetal(const struct FRealmProductionJob* Job);
	void SetGate(double Fraction);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Stacks;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Gates;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Spills;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bellows;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Wheel;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Chain;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mold;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Stream;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Pool;

	FVector Rest = FVector::ZeroVector;
	FVector LeftGate = FVector::ZeroVector;
	FVector RightGate = FVector::ZeroVector;
	int32 LastHealth = 0;
	double Age = 0.;
	double Shake = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
