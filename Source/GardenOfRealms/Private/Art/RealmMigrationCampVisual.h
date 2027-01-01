#pragma once

#include "Components/SceneComponent.h"
#include "RealmMigrationCampVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmMigrationCampVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmMigrationCampVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmMigrationCampVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Pose(double Collapse);
	void SetSpread(double Scale);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tent;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Roof;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mast;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Watch;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Flag;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> RibbonL;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> RibbonR;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Fire;

	FVector RoofPivot;
	FVector WatchPivot;
	FVector FlagPivot;
	FVector LeftPivot;
	FVector RightPivot;
	double Age = 0.;
	double Spread = .28;
	double Damage = 0.;
	double Fall = -1.;
	bool bReleased = false;
};
