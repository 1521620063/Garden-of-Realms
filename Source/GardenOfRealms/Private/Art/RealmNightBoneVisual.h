#pragma once

#include "Components/SceneComponent.h"
#include "RealmNightBoneVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmNightBoneVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmNightBoneVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmNightBoneVisual* Assemble(AActor* Owner, FName Type, UMaterialInterface* Color, bool bRemnant);
	void Present(float Seconds, int32 Health, uint16 Cast, uint32 Target, FVector Aim);
	void PoseGiant();
	void PoseDragon();
	void Fire();
	void Collapse(double Seconds);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Projectile;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Bursts;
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
	double CastAge = 2.;
	FVector CastOrigin = FVector::ZeroVector;
	double Hit = 0.;
	double ShotAge = 1.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	uint32 LastTarget = 0;
	uint16 LastCast = 0;
	bool bGiant = false;
	bool bObserved = false;
	bool bLaunched = false;
	bool bReleased = false;
};
