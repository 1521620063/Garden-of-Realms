#pragma once

#include "Components/SceneComponent.h"
#include "RealmArcaneIndustryVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;
struct FRealmProductionJob;

UCLASS()
class URealmArcaneIndustryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmArcaneIndustryVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Function) override;
	void Wreck();

private:
	static URealmArcaneIndustryVisual* Assemble(AActor* Owner, UMaterialInterface* Color, bool bArchive);
	void Read(double Seconds, const FRealmProductionJob* Job, int32 Age, bool bLearned, bool bDamaged);
	void Forge(double Seconds, const FRealmProductionJob* Job, bool bDamaged);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Wheel;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bookmark;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Roof;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pages;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shelves;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cracks;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hoop;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Block;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Frames;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Hands;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Gates;

	double Clock = 0.;
	double Fall = -1.;
	double Angle = 0.;
	double Signal = 0.;
	double Opening = 0.;
	double Grip = 0.;
	uint32 ActiveJob = 0;
	int32 PreviousSteps = 0;
	int32 PreviousAge = 0;
	FName Study;
	bool bReleased = false;
};
