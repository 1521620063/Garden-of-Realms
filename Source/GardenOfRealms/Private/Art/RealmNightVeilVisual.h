#pragma once

#include "Components/SceneComponent.h"
#include "RealmNightVeilVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmNightVeilVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmNightVeilVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmNightVeilVisual* Assemble(AActor* Owner, FName Type, UMaterialInterface* Color, bool bRemnant);
	void Present(float Seconds, int32 Health, bool bConcealed, bool bWither, uint32 Target, FVector Aim);
	void SetCloak(bool bConcealed);
	void Pose();
	void StepLegs(double Swing);
	void Collapse(double Seconds);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Projectile;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Veil;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	TArray<FVector> Bind;
	TArray<FTransform> LastPose;
	FVector Previous = FVector::ZeroVector;
	FVector Release = FVector::ZeroVector;
	FVector Impact = FVector::ZeroVector;
	double Stride = 0.;
	double Phase = 0.;
	double Heading = 0.;
	double Fold = 0.;
	double StillTime = 0.;
	double Speed = 0.;
	double Spin = 0.;
	double Hit = 0.;
	double ShotAge = 1.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	uint32 LastTarget = 0;
	bool bVeiled = false;
	bool bWithering = false;
	bool bAssassin = false;
	bool bObserved = false;
	bool bLaunched = false;
	bool bReleased = false;
};
