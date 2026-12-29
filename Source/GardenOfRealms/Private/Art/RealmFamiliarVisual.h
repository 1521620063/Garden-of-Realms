#pragma once

#include "Components/SceneComponent.h"
#include "RealmFamiliarVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmFamiliarVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmFamiliarVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, bool bIlluminating, bool bShot, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmFamiliarVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Curl(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Eye;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spark;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tail;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Ears;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Paws;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Stars;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	FVector Previous = FVector::ZeroVector;
	double Phase = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double Heading = 0.;
	double Spread = 0.;
	double Flinch = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	bool bReleased = false;
};
