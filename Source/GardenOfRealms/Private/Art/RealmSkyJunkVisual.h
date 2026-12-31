#pragma once

#include "Components/SceneComponent.h"
#include "RealmSkyJunkVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmSkyJunkVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSkyJunkVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, int32 Health, uint32 Target, uint16 CastHeading);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmSkyJunkVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hull;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Rudder;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sail;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Top;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Pennant;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Bows;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Lids;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Sides;
	FVector Previous = FVector::ZeroVector;
	FVector Aim = FVector::ZeroVector;
	FVector BowPivot = FVector::ZeroVector;
	FTransform Released;
	double Heading = 0.;
	double RudderAngle = 0.;
	double Phase = 0.;
	double Speed = 0.;
	double ShotAge = 1.;
	double SalvoAge = 2.;
	double Recoil = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	uint16 LastCast = 0;
	uint32 LastTarget = 0;
	bool bReleased = false;
};
