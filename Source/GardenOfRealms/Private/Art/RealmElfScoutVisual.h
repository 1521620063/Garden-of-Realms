#pragma once

#include "Components/SceneComponent.h"
#include "RealmElfScoutVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmElfScoutVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmElfScoutVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, bool bScanning, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmElfScoutVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	void PoseBow(double Draw, double Flight, double Rest, double Fold);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Plume;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bow;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Arrow;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Strings;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Bracers;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Thighs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Boots;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	FVector Previous = FVector::ZeroVector;
	double Phase = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double Heading = 0.;
	FVector Grip = FVector::ZeroVector;
	double EyeHeight = 0.;
	double Scan = 0.;
	double ShotAge = 1.;
	uint32 LastTarget = 0;
	double Flinch = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	bool bReleased = false;
};
