#pragma once

#include "Components/SceneComponent.h"
#include "RealmWindTreeVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmWindTreeVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmWindTreeVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmWindTreeVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void ResetAim();
	void PoseBow(const FRotator& Aim, double Draw, bool bLoaded);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Trunk;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Vane;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Grip;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Arrow;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Upper;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lower;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> StringUpper;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> StringLower;

	double Fall = -1.;
	double Age = 0.;
	double SinceShot = 2.;
	double Shake = 0.;
	int32 LastHealth = 0;
	uint32 PreviousShot = 0;
	uint32 Follow = 0;
	bool bReleased = false;
};
