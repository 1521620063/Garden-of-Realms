#pragma once

#include "Components/SceneComponent.h"
#include "RealmBarracksVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmBarracksVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmBarracksVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmBarracksVisual* Assemble(AActor* Owner, UMaterialInterface* Color, FName Definition);
	void AnimateGraveyard(double Seconds, int32 Health, const struct FRealmProductionJob* Job, int32 Left);
	void CollapseGraveyard(double T);
	void Drill(const struct FRealmProductionJob* Job, int32 Left);
	void Animate(double Seconds, int32 Health, const struct FRealmProductionJob* Job);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Roof;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Target;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Doors;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Walls;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Lamps;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Dummy;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Rack;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> March;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rows;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sigil;
	int32 LastHealth = 0;
	double Shake = 0.;

	FName Trainee;
	double Clock = 0.;
	double Fall = -1.;
	double Open[2] = {};
	bool bReleased = false;
};
