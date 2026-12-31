#pragma once

#include "Components/SceneComponent.h"
#include "RealmWorkshopVisual.generated.h"

class ARealmEntity;
class UPoseableMeshComponent;
class UStaticMeshComponent;
struct FRealmProductionJob;

UCLASS()
class URealmWorkshopVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmWorkshopVisual();
	void Wreck();
	void ObserveHealth(int32 Health);
	virtual void TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function) override;
	static bool Attach(ARealmEntity* Entity, UMaterialInterface* Color);
	void Present(uint8 Phase, int32 Remaining, uint32 Workshop, FIntPoint Cell, bool bFast, bool bBlocked);
	void PresentProduction(const TArray<FRealmProductionJob>& Jobs);
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	static URealmWorkshopVisual* Assemble(AActor* Owner, UMaterialInterface* Color, bool bCarrier);
	void SetCurtain(double Open, bool bShown);
	void RaiseFrame(double Rise);
	void ReadCamp();
	void ReadProduction();
	void Fold(double Progress, bool bShown);
	void ReleaseShop();
	void Pose(double Crouch, bool bLoaded);

	UPROPERTY()
	TObjectPtr<UPoseableMeshComponent> Skin;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Deck;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Canvas;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Curtains;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Hems;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Ties;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ladder;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Roll;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Ropes;
	TWeakObjectPtr<URealmWorkshopVisual> MovingShop;
	FVector Previous = FVector::ZeroVector;
	TMap<FName, FTransform> Rest;
	double Stride = 0.;
	int32 Duration = 0;
	int32 ReturnStart = 0;
	uint8 PreviousPhase = MAX_uint8;
	uint32 DeployingId = 0;
	bool bMoving = false;
	bool bReleased = false;
	double Clock = 0.;
	double Fall = -1.;
	double Shake = 0.;
	int32 LastHealth = 0;
	double ProductionOpen = 0.;
};
