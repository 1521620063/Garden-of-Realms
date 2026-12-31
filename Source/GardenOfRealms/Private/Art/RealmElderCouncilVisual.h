#pragma once

#include "Components/SceneComponent.h"
#include "RealmElderCouncilVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmElderCouncilVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	URealmElderCouncilVisual();
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmElderCouncilVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void SetChart(double Extension, double Height);
	void Collapse();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Posts;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Banners;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Map;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Seats;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Tables;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rolls;

	double Clock = 0.;
	double Extension = 0.;
	bool bFalling = false;
	bool bReleased = false;
};
