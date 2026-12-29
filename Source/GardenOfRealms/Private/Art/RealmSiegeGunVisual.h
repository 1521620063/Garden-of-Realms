#pragma once

#include "Art/RealmTrackedVisual.h"
#include "RealmSiegeGunVisual.generated.h"

class ARealmEntity;

UCLASS()
class URealmSiegeGunVisual : public URealmTrackedVisual
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmEntity* Entity, UMaterialInterface* SeatColor);
	void Present(float Seconds, bool bLocked, uint8 Steps, int32 Health, FVector Shot);

private:
	static URealmSiegeGunVisual* Assemble(AActor* Actor, UMaterialInterface* SeatColor);
	virtual bool ReadAnchors(UStaticMesh* Mesh) override;
	virtual void BuildWeapon(FPart Part) override;
	virtual void ShowState(float Seconds, uint8 Charge, bool bLocked, uint8 Steps, int32 Health, FVector Shot) override;
	virtual URealmTrackedVisual* BuildRemnant(AActor* Actor, UMaterialInterface* Dark) override;
	virtual void Settle(double Seconds) override;
	void PoseLegs(double ShakeAngle);
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Jacks;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Feet;
	FVector Hinges[2] = {};
	double Open = 0.;
	FRotator Rest = FRotator::ZeroRotator;
};
