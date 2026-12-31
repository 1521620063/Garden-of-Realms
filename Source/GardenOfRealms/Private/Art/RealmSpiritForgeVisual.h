#pragma once

#include "Components/SceneComponent.h"
#include "RealmSpiritForgeVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmSpiritForgeVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSpiritForgeVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmSpiritForgeVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Seconds, bool bOwner, bool bDamaged, const struct FRealmProductionJob* Job);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Arm;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hammer;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Handle;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Furnace;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Billet;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Fire;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wings;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Doors;

	double Clock = 0.;
	double Opening = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
