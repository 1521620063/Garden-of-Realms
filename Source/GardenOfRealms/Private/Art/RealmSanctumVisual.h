#pragma once

#include "Components/SceneComponent.h"
#include "RealmSanctumVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;
struct FRealmProductionJob;

UCLASS()
class URealmSanctumVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSanctumVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	FVector LaunchPoint() const { return GetComponentTransform().TransformPosition(Exit); }
	void Present(int32 Health, int32 MaxHealth, const TArray<FRealmProductionJob>& Jobs);
	void Extinguish();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmSanctumVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Time);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Dome;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Scribe;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Crack;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Familiar;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Doors;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Steps;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Dark;
	FVector Exit = FVector::ZeroVector;
	double CollapseTime = -1.;
	double CloseStart = -1.;
	double Opening = 0.;
	double ClosingFrom = 0.;
	bool bDamaged = false;
	bool bReleased = false;
};
