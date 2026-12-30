#pragma once

#include "Components/SceneComponent.h"
#include "RealmQuantumVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmQuantumVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmQuantumVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	static void Launch(class ARealmEntity* Unit, USceneComponent* Body);
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmQuantumVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Seconds, int32 Health, const struct FRealmProductionJob* Job);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Frames;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Walls;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Clamps;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Gates;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Roofs;
	FVector LaunchOffset = FVector::ZeroVector;
	FName Pending;
	double Clock = 0.;
	double Fall = -1.;
	double Hold = 0.;
	bool bReleased = false;
};
