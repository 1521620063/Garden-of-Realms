#pragma once

#include "Components/SceneComponent.h"
#include "RealmObservatoryVisual.generated.h"

class ARealmBuilding;
struct FRealmAreaCue;
class UStaticMeshComponent;

UCLASS()
class URealmObservatoryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	URealmObservatoryVisual();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Function) override;
	void Present(double Seconds, const TArray<FRealmAreaCue>& Areas, bool bDamaged);
	void Wreck();

private:
	static URealmObservatoryVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void ShowBatches(int32 Remaining);
	void Collapse(double Seconds);

	double Clock = 0.;
	double Fall = -1.;
	double Bearing = 0.;
	double Elevation = 0.;
	double ScopeSize = 1.;
	FVector LensOrigin = FVector::ZeroVector;
	FRotator LensRotation = FRotator::ZeroRotator;
	int32 RemainingBatches = 0;
	bool bReleased = false;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Orbit;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Dial;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Fork;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Scope;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Lenses;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Marks;
};
