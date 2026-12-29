#pragma once

#include "Components/SceneComponent.h"
#include "RealmStationVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;
struct FRealmProductionJob;

UCLASS()
class URealmStationVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmStationVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	FVector LaunchPoint() const { return GetComponentTransform().TransformPosition(Exit); }
	void Present(int32 Health, int32 MaxHealth, const TArray<FRealmProductionJob>& Jobs);
	void Extinguish();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmStationVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Time);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cabin;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Antenna;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Scout;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Signals;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Dark;
	FVector Exit = FVector::ZeroVector;
	double CollapseTime = -1.;
	double CloseStart = -1.;
	double Opening = 0.;
	double ClosingFrom = 0.;
	int32 Broken = 0;
	bool bReleased = false;
};
