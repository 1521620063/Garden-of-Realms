#pragma once

#include "Components/SceneComponent.h"
#include "RealmEmeraldInfantryVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmEmeraldInfantryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmEmeraldInfantryVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, int32 Health, bool bRooted, uint32 Target, FVector Aim, uint32 Second = 0, FVector OtherAim = FVector::ZeroVector);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmEmeraldInfantryVisual* Assemble(AActor* Owner, FName Id, UMaterialInterface* Color);
	void PoseArms(FVector LeftHand, FVector RightHand);
	void PoseWeapon(double Swing, double FallAmount);
	void Collapse(double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Plume;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Weapon;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Arrow;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Extra;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shield;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cords;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Roots;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Bracers;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Thighs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Boots;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	FVector Previous = FVector::ZeroVector;
	FVector PrimaryAim = FVector::ForwardVector;
	FVector SecondaryAim = FVector::ForwardVector;
	double Phase = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double Heading = 0.;
	double Root = 0.;
	double ShotAge = 1.;
	uint32 LastTarget = 0;
	uint32 LastSecond = 0;
	double Flinch = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	bool bDouble = false;
	bool bReleased = false;
};
