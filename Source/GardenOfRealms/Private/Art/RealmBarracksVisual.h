#pragma once

#include "Components/SceneComponent.h"
#include "RealmBarracksVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmBarracksVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmBarracksVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmBarracksVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Seconds, int32 Health, const struct FRealmProductionJob* Job);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Roof;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Target;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Doors;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Walls;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Lamps;

	double Clock = 0.;
	double Fall = -1.;
	double Open[2] = {};
	bool bReleased = false;
};
