#pragma once

#include "Components/SceneComponent.h"
#include "RealmSoulPalaceVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmSoulPalaceVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSoulPalaceVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmSoulPalaceVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Seconds, bool bOwner, int32 Health, int32 Cooldown, const struct FRealmTowerCue& Cue);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hall;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> LeafL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> LeafR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Panes;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Seals;

	FVector Spine = FVector::ZeroVector;
	double InitialPitch = 0.;

	int32 LastHealth = 0;
	double Age = 0.;
	double Shake = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
