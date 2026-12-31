#pragma once

#include "Components/SceneComponent.h"
#include "RealmSkyDragonVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmSkyDragonVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSkyDragonVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, int32 Health, uint32 Target, uint16 CastHeading);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmSkyDragonVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Jaw;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Horns;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Whiskers;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Spine;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Clouds;
	FVector Previous = FVector::ZeroVector;
	FVector Aim = FVector::ZeroVector;
	FVector Neck = FVector::ZeroVector;
	FVector Links[9];
	double Bend[9] = {};
	double Heading = 0.;
	double Desired = 0.;
	double Phase = 0.;
	double ShotAge = 2.;
	double BreathAge = 2.;
	double Recoil = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	uint16 LastCast = 0;
	uint32 LastTarget = 0;
	bool bReleased = false;
	void Pose();
};
