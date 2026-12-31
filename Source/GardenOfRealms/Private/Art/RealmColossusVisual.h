#pragma once

#include "Components/SceneComponent.h"
#include "RealmColossusVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmColossusVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmColossusVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmColossusVisual* Assemble(AActor* Owner, bool bTitan, UMaterialInterface* Color, bool bShell);
	void Present(double Seconds, int32 Health, uint32 Target, bool bField);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shield;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spear;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Gyro;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Waist;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CrownA;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CrownB;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Feet;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Fractures;
	FVector Previous = FVector::ZeroVector;
	FVector Doorway = FVector::ZeroVector;
	double MarchAge = -1.;
	FVector Aim = FVector::ZeroVector;
	FVector Release = FVector::ZeroVector;
	double Heading = 0.;
	double Phase = 0.;
	double Stride = 0.;
	double MotionRemaining = 0.;
	double Speed = 0.;
	double Hit = 0.;
	double Spread = 0.;
	double Attack = 1.;
	double Fall = -1.;
	uint32 LastTarget = 0;
	int32 LastHealth = 0;
	bool bReleased = false;
};
