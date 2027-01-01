#pragma once

#include "Components/SceneComponent.h"
#include "RealmNightWingsVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmNightWingsVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmNightWingsVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmNightWingsVisual* Assemble(AActor* Owner, FName Type, UMaterialInterface* Color, bool bRemnant);
	void Present(float Seconds, int32 Health, bool bBoost, uint16 Cast, uint32 Target, FVector Aim);
	void Pose(bool bBoost);
	void Fire();
	void Collapse(double Seconds);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Projectile;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Trails;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Chips;
	TArray<FTransform> LastPose;
	FVector Previous = FVector::ZeroVector;
	FVector Release = FVector::ZeroVector;
	FVector Impact = FVector::ZeroVector;
	double Height = 0.;
	double Phase = 0.;
	double Heading = 0.;
	double Bank = 0.;
	double StillTime = 0.;
	double Speed = 0.;
	double Sweep = 0.;
	double Hit = 0.;
	double ShotAge = 1.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	uint32 LastTarget = 0;
	uint16 LastCast = 0;
	bool bStone = false;
	bool bObserved = false;
	bool bLaunched = false;
	bool bReleased = false;
};
