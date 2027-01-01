#pragma once

#include "Components/SceneComponent.h"
#include "RealmMemoryGalleryVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmMemoryGalleryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmMemoryGalleryVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmMemoryGalleryVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void SetScroll(double Progress, double StampTime = -1.);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arches;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Lights;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Scroll;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Roller;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Seal;

	FName Study;
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	FVector Lab = FVector::ZeroVector;
	int32 LastHealth = 0;
	double Age = 0.;
	double Shake = 0.;
	double Stamp = -1.;
	double Fall = -1.;
	bool bReleased = false;
};
