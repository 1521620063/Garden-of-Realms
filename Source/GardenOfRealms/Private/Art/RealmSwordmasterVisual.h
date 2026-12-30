#pragma once

#include "Components/SceneComponent.h"
#include "RealmSwordmasterVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmSwordmasterVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSwordmasterVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, int32 Shield, int32 Remaining, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmSwordmasterVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Pearl;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Blades;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Thighs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Boots;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	FVector Previous = FVector::ZeroVector;
	double Phase = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double Heading = 0.;
	FVector Fan = FVector::ZeroVector;
	FVector Chest = FVector::ZeroVector;
	int32 PreviousShield = 0;
	int32 PreviousSteps = 0;
	double Strike = 0.;
	uint32 LastTarget = 0;
	double Flinch = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	bool bReleased = false;
};
