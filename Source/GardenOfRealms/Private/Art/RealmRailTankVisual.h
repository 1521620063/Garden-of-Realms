#pragma once

#include "Art/RealmTrackedVisual.h"
#include "RealmRailTankVisual.generated.h"

class ARealmEntity;

UCLASS()
class URealmRailTankVisual : public URealmTrackedVisual
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmEntity* Entity, UMaterialInterface* SeatColor);
	void Present(float Seconds, uint8 Charge, int32 Health, FVector Shot);

private:
	static URealmRailTankVisual* Assemble(AActor* Actor, UMaterialInterface* SeatColor);
	virtual void BuildWeapon(FPart Part) override;
	virtual void ShowState(float Seconds, uint8 Charge, bool bLocked, uint8 Steps, int32 Health, FVector Shot) override;
	virtual URealmTrackedVisual* BuildRemnant(AActor* Actor, UMaterialInterface* Dark) override;
	virtual void Settle(double Seconds) override;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Skirts;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rails;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cells;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Vents;
	double Sweep = 0.;
	FTransform TrackRest = FTransform::Identity;
	bool bFull = false;
	bool bDischarge = false;
};
