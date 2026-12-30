#pragma once

#include "Components/SceneComponent.h"
#include "RealmSwordCannonVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmSwordCannonVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSwordCannonVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, int32 Cooldown, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmSwordCannonVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cases;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Volleys;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	FVector Previous = FVector::ZeroVector;
	FVector MuzzleOffset = FVector::ZeroVector;
	double Spins[4] = {};
	double Speed = 0.;
	double Heading = 0.;
	double Aim = 0.;
	double ShotAge = 1.;
	double Shake = 0.;
	double Fall = -1.;
	int32 LastHealth = 0;
	int32 LastCooldown = -1;
	int32 CastStart = 0;
	uint32 LastTarget = 0;
	bool bReleased = false;
};
