#pragma once

#include "Components/SceneComponent.h"
#include "RealmNightInfantryVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmNightInfantryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmNightInfantryVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmNightInfantryVisual* Assemble(AActor* Owner, FName Type, UMaterialInterface* Color);
	void Pose(bool bWall);
	void AimArms(const FVector& Left, const FVector& Right);
	void Collapse(double Seconds);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
	TArray<FVector> Bind;
	TArray<FTransform> LastPose;
	FVector Previous = FVector::ZeroVector;
	FVector Hands[2];
	double Heading = 0.;
	double Clock = 0.;
	double Speed = 0.;
	double Stride = 0.;
	double Hit = 0.;
	double ShotAge = 1.;
	double Fall = -1.;
	uint32 LastTarget = 0;
	uint16 LastCast = 0;
	int32 Health = 0;
	bool bShield = false;
	bool bBow = false;
	bool bSkill = false;
	bool bReleased = false;
};
