#pragma once

#include "Components/SceneComponent.h"
#include "RealmDiscipleVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmDiscipleVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmDiscipleVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, bool bScanning, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmDiscipleVisual* Assemble(AActor* Owner, UMaterialInterface* Color);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cape;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hand;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Leaf;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Sleeves;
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
	FVector Grip = FVector::ZeroVector;
	FVector Brow = FVector::ZeroVector;
	double Scan = 0.;
	double Throw = 0.;
	uint32 LastTarget = 0;
	double Flinch = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	bool bReleased = false;
};
