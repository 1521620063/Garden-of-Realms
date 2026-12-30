#pragma once

#include "Components/SceneComponent.h"
#include "RealmBlackKnightVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmBlackKnightVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmBlackKnightVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, int32 Shield, int32 Remaining, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmBlackKnightVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Neck;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Rider;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Plate;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Corner;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spike;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Ribs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Thighs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Hooves;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	FVector Previous = FVector::ZeroVector;
	double Phase = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double Heading = 0.;
	double Brace = 0.;
	double BreakAway = 0.;
	FVector Mount = FVector::ZeroVector;
	int32 PreviousShield = 0;
	int32 PreviousSteps = 0;
	double Strike = 0.;
	uint32 LastTarget = 0;
	double Flinch = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	bool bReleased = false;
};
