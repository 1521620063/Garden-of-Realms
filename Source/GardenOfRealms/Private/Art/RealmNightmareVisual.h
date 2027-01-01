#pragma once

#include "Components/SceneComponent.h"
#include "RealmNightmareVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmNightmareVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmNightmareVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmNightmareVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose();
	void Gallop(double Charge);
	void Collapse(double Seconds);
	void Present(float Seconds, int32 Health, uint16 CastHeading, uint32 Target, const FVector& Aim);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
	TArray<FVector> Bind;
	TArray<FTransform> LastPose;
	FVector Previous = FVector::ZeroVector;
	FVector Grip = FVector::ZeroVector;
	double Heading = 0.;
	double Clock = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double StillTime = 0.;
	double IdleTime = 0.;
	double Hit = 0.;
	double ShotAge = 1.;
	double DashAge = 1.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	uint32 LastTarget = 0;
	uint16 LastCast = 0;
	bool bReleased = false;
};
