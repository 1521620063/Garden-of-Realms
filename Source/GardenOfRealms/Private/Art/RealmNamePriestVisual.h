#pragma once

#include "Components/SceneComponent.h"
#include "RealmNamePriestVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmNamePriestVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmNamePriestVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmNamePriestVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose();
	void StepLegs(double Swing);
	void Collapse(double Seconds);
	void Present(float Seconds, int32 Health, uint16 CastHeading, bool bHasLamp);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
	TArray<FVector> Bind;
	TArray<FTransform> LastPose;
	FVector Previous = FVector::ZeroVector;
	FVector Hands[2] = {};
	double Heading = 0.;
	double Clock = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double StillTime = 0.;
	double Closed = 0.;
	double Hit = 0.;
	double ReachAge = 1.;
	double EntryAge = 2.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	bool bCarrying = false;
	bool bObserved = false;
	uint16 LastCast = 0;
	bool bReleased = false;
};
