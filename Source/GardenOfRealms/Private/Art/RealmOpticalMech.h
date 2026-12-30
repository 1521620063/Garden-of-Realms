#pragma once

#include "Components/SceneComponent.h"
#include "RealmOpticalMech.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmOpticalMech : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmOpticalMech();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void ShowDetected();
	void Present(double Seconds, bool bConcealed, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmOpticalMech* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Kneel);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cannon;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shoulders;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Thighs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shins;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Greaves;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Feet;

	FVector Previous = FVector::ZeroVector;
	double Heading = 0.;
	double Stride = 0.;
	double Walk = 0.;
	double Cloak = 0.;
	double Hit = 0.;
	double Recoil = 0.;
	double Fall = -1.;
	int32 LastHealth = 0;
	uint32 LastTarget = 0;
	bool bReleased = false;
};
