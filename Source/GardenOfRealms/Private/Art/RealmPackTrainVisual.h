#pragma once

#include "Components/SceneComponent.h"
#include "RealmPackTrainVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmPackTrainVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmPackTrainVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(int32 Health, int32 Amount, bool bFull, int32 Progress);
	void Wreck();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmPackTrainVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Now);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tail;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Ears;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Bags;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cargo;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Buckles;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Thighs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Hooves;
	FVector Previous = FVector::ZeroVector;
	double HitTime = -10.;
	double FallTime = -1.;
	double MoveTime = -10.;
	double Stride = 0.;
	double Heading = 0.;
	double Fill = 0.;
	double Unload = 0.;
	double Weight = 0.;
	int32 LastHealth = 0;
	bool bReleased = false;
};
