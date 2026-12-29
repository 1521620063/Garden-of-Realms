#pragma once

#include "Components/StaticMeshComponent.h"
#include "RealmFactoryVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;
struct FRealmProductionJob;

UCLASS()
class URealmFactoryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	static bool Attach(ARealmEntity* Plant, UMaterialInterface* Color);
	static UStaticMesh* DroneMesh();
	bool ReadyForLaunch(FVector Location) const;
	FVector LaunchPosition() const;
	void Present(bool bHeavy, bool bBoost, int32 Remaining, bool bFast, const TArray<FRealmProductionJob>& Jobs);

private:
	void ReadProduction();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Crane;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Light;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Heavy;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Relay;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Gate;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Left;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Right;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Drone;
	double Opening = 0.;
	int32 SwitchDuration = 0;
};

UCLASS()
class URealmDroneHull : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	URealmDroneHull();
	static void Launch(ARealmEntity* Unit, UStaticMesh* Mesh, UMaterialInterface* Color);
	virtual void TickComponent(float DeltaTime, ELevelTick Tick, FActorComponentTickFunction* Function) override;

private:
	FVector Start = FVector::ZeroVector;
	double Elapsed = 0.;
};
