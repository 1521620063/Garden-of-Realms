#pragma once

#include "Components/SceneComponent.h"
#include "RealmHeavenShrineVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmHeavenShrineVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmHeavenShrineVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmHeavenShrineVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Present(double Seconds, const struct FRealmAreaCue* Cue, bool bDamaged);
	void ShowSeals(int32 Remaining, bool bFlash);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Dais;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sword;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pillars;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Banners;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Seals;

	double Clock = 0.;
	double Tilt = 16.;
	double Fall = -1.;
	double Flash = 0.;
	int32 Previous = 0;
	bool bReleased = false;
};
