#pragma once

#include "Components/SceneComponent.h"
#include "RealmSkyCarrier.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmSkyCarrier : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmSkyCarrier();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	static URealmSkyCarrier* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Present(double Seconds, bool bEscorting, int32 Health);
	void Track(uint32 Target);
	void FlyEscorts(double Seconds, bool bEscorting);
	void Dim(int32 Count);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Deck;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Guns;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Doors;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Engines;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Beacons;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Lights;

	FVector Previous = FVector::ZeroVector;
	double Heading = 0.;
	double Course = 0.;
	double Clock = 0.;
	double Deployment = 0.;
	double Fall = -1.;
	int32 DarkPairs = 0;
	int32 LastHealth = 0;
	bool bReleased = false;
};
