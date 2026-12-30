#pragma once

#include "Components/SceneComponent.h"
#include "RealmWraithScoutVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmWraithScoutVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmWraithScoutVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, bool bScanning, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmWraithScoutVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hood;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lantern;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hand;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bolt;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Sleeves;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Panels;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	FVector Previous = FVector::ZeroVector;
	double Phase = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double Heading = 0.;
	FVector Grip = FVector::ZeroVector;
	FVector Light = FVector::ZeroVector;
	FVector Aim = FVector::ZeroVector;
	FVector Release = FVector::ZeroVector;
	bool bHasAim = false;
	double Scan = 0.;
	double ShotAge = 1.;
	uint32 LastTarget = 0;
	double Flinch = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	bool bReleased = false;
};
