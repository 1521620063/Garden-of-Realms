#pragma once

#include "Components/SceneComponent.h"
#include "RealmCouncilVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmCouncilVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmCouncilVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Present(int32 Health, int32 MaxHealth);
	void Extinguish();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmCouncilVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Time, double Loss);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Platform;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Crowns;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Seats;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Ash;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Dry;
	double Damage = 0.;
	double HitTime = -1.;
	double CollapseTime = -1.;
	bool bReleased = false;
};
