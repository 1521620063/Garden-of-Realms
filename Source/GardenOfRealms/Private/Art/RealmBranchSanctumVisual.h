#pragma once

#include "Components/SceneComponent.h"
#include "RealmBranchSanctumVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;
enum class ERealmFormationKind : uint8;

UCLASS()
class URealmBranchSanctumVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmBranchSanctumVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmBranchSanctumVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Seconds, int32 Health, ERealmFormationKind Formation, int32 Remaining);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mast;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cord;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Banner;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Chamber;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Seal;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Progress;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Posts;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Doors;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Discs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Glyphs;
	double Age = 0.;
	double Angle = 0.;
	double Closure = 0.;
	double Fall = -1.;
	int32 InitialSteps = 0;
	bool bReleased = false;
};
