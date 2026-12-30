#pragma once

#include "Components/SceneComponent.h"
#include "RealmAirbaseVisual.generated.h"

class ARealmBuilding;
class UStaticMeshComponent;

UCLASS()
class URealmAirbaseVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmAirbaseVisual();
	static bool Attach(ARealmBuilding* Site, UMaterialInterface* Color);
	void Wreck();
	bool BeginTakeoff(FVector Exit, FVector& Start);
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmAirbaseVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Animate(double Seconds, int32 Health, const struct FRealmProductionJob* Job);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Deck;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Deflector;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Roofs;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Lights;
	double Clock = 0.;
	double Fall = -1.;
	double Open = 0.;
	double Raised = 0.;
	double Hold = 0.;
	bool bReleased = false;
};
