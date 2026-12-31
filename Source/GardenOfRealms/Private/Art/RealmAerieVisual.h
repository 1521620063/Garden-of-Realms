#pragma once

#include "Components/SceneComponent.h"
#include "RealmAerieVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmAerieVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmAerieVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmAerieVisual* Assemble(AActor* Owner, bool bDragon, UMaterialInterface* Color, bool bShell);
	void Present(double Seconds, int32 Health, uint32 Target, uint16 Breath);
	void Strike();
	void Descend(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wings;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Tips;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tail;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Neck;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Emitter;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Trails;
	FVector Previous = FVector::ZeroVector;
	FVector LaunchStart = FVector::ZeroVector;
	double LaunchAge = -1.;
	FVector Aim = FVector::ZeroVector;
	FVector Origin = FVector::ZeroVector;
	double Heading = 0.;
	double Bank = 0.;
	double Speed = 0.;
	double MotionRemaining = 0.;
	double Cycle = 0.;
	double Hit = 0.;
	double Attack = 1.;
	double Fall = -1.;
	uint32 LastTarget = 0;
	uint16 LastBreath = 0;
	int32 LastHealth = 0;
	bool bBreathing = false;
	bool bReleased = false;
};
