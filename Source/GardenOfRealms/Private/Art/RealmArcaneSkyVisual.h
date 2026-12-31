#pragma once

#include "Components/SceneComponent.h"
#include "RealmArcaneSkyVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;
struct FRealmProductionJob;

UCLASS()
class URealmArcaneSkyVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmArcaneSkyVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Function) override;
	bool BeginTakeoff(const FVector& Exit, FVector& Start);
	void Wreck();

private:
	static URealmArcaneSkyVisual* Assemble(AActor* Owner, UMaterialInterface* Color, bool bAltar);
	void FloatDecks(double Seconds, const FRealmProductionJob* Job, bool bDamaged);
	void Discharge(double Seconds, uint32 Shot, const TOptional<FVector>& Point, bool bDamaged);
	void Extinguish();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Decks;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rims;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Flags;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shaft;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Fork;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Tips;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arcs;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Charged;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Dark;

	double Clock = 0.;
	double Fall = -1.;
	double Open = 0.;
	double Hold = 0.;
	double SinceShot = 2.;
	double Bearing = 0.;
	double Elevation = 0.;
	uint32 Follow = 0;
	uint32 LastShot = 0;
	bool bReleased = false;
};
