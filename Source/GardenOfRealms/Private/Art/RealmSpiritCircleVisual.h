#pragma once

#include "Components/SceneComponent.h"
#include "RealmSpiritCircleVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;
enum class ERealmFormationKind : uint8;

UCLASS()
class URealmSpiritCircleVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSpiritCircleVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmSpiritCircleVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Seconds, int32 Health, ERealmFormationKind Formation, int32 Remaining);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Steles;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Lights;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Screens;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Jade;

	double Age = 0.;
	double Angle = 0.;
	double Closure = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
