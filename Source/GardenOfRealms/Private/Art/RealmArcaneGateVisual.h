#pragma once

#include "Components/SceneComponent.h"
#include "RealmArcaneGateVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;
struct FRealmProductionJob;

UCLASS()
class URealmArcaneGateVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmArcaneGateVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Function) override;
	bool BeginMarch(const FVector& Exit, FVector& Start);
	void Wreck();

private:
	static URealmArcaneGateVisual* Assemble(AActor* Owner, UMaterialInterface* Color, bool bBeacon);
	void Survey(bool bDamaged);
	void RaiseCourt(double Seconds, const FRealmProductionJob* Job, bool bDamaged);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Tracks;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lens;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Courts;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Gates;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Stones;

	double Clock = 0.;
	double Fall = -1.;
	double Lift = 0.;
	double Open = 0.;
	double Hold = 0.;
	bool bReleased = false;
};
