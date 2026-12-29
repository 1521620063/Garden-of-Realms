#pragma once

#include "Components/SceneComponent.h"
#include "RealmCollectorVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmCollectorVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmCollectorVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(int32 Health, int32 Amount, bool bFull, int32 Progress);
	void Wreck();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmCollectorVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Now);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Dial;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cargo;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arcs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Leaves;
	FVector Socket = FVector::ZeroVector;
	double HitTime = -10.;
	double FallTime = -1.;
	double Lift = 0.;
	double Opening = 0.;
	int32 LastHealth = 0;
	bool bReleased = false;
};
