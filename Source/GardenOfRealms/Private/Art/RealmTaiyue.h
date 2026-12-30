#pragma once

#include "Components/SceneComponent.h"
#include "RealmTaiyue.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmTaiyue : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmTaiyue();
	static bool Attach(ARealmEntity* Entity, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmTaiyue* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Present(double Seconds, int32 Shield, int32 Remaining, uint32 Target, int32 Health);
	void Pose(double Kneel, double Tip);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shoulders;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Guns;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Plates;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Thighs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shins;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Feet;

	FVector Previous = FVector::ZeroVector;
	double Stride = 0.;
	double Walk = 0.;
	double Heading = 0.;
	double Facing = 0.;
	double Aim = 0.;
	double Recoil = 0.;
	double Brace = 0.;
	double Hit = 0.;
	double Break = 0.;
	double Fall = -1.;
	int32 LastShield = 0;
	int32 LastSteps = 0;
	int32 LastHealth = 0;
	uint32 LastTarget = 0;
	bool bReleased = false;
};
