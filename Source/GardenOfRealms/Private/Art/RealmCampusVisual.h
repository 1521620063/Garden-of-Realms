#pragma once

#include "Components/SceneComponent.h"
#include "RealmCampusVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;
struct FRealmProductionJob;

UCLASS()
class URealmCampusVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmCampusVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmCampusVisual* Assemble(AActor* Owner, UMaterialInterface* Color, bool bTower, bool bWreck);
	void Purify(double Damage, double Collapse, int32 Unload, int32 Left);
	void Teach(double Seconds, double Damage, int32 Left);
	void Deploy(const FRealmProductionJob* Job, int32 Left);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Basin;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spindle;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Collar;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tray;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Clasps;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Fragments;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cracks;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Tiers;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arches;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Doors;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Recruit;
	UPROPERTY()
	TMap<FName, TObjectPtr<UStaticMesh>> Recruits;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Inlay;

	double Clock = 0.;
	double Fall = -1.;
	double Opening[3] = {};
	bool bReleased = false;
};
