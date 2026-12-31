#pragma once

#include "Components/SceneComponent.h"
#include "RealmTaixuInfantryVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmTaixuInfantryVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmTaixuInfantryVisual();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, uint32 Target, uint16 CastHeading, int32 Health);
	void Wreck();
	void SetShadeConcealed(bool bConcealed);

private:
	static URealmTaixuInfantryVisual* Assemble(AActor* Owner, UMaterialInterface* Color, FName Type);
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Blade;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sheath;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Gourd;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Stopper;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bag;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Pill;
	FVector Patient = FVector::ZeroVector;
	void PoseMedicine(double Swing);
	void PoseDisk(double Swing, double Strike);
	void PoseLord(double Seconds, double Swing);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> GreatBlade;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mantle;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wings;
	double WingOpen = 0.;
	double Trail = 0.;
	bool bAscended = false;
	bool bFastThrust = false;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Jewel;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Petals;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cuffs;
	bool bStorm = false;
	double Spin = 0.;
	void PoseShade(double Swing, double Drop = 0.);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cape;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Swords;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Ink;
	FVector ThrowPoint = FVector::ZeroVector;
	bool bVeiled = false;
	double Tuck = 0.;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Seals;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Sleeves;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Palms;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Thighs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Boots;
	FVector Grip = FVector::ZeroVector;
	FVector Tip = FVector::ZeroVector;
	FVector Previous = FVector::ZeroVector;
	FTransform Released;
	double Phase = 0.;
	double Heading = 0.;
	double Speed = 0.;
	double Stride = 0.;
	double AttackAge = 2.;
	double Flinch = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	uint32 LastTarget = 0;
	uint16 LastCast = 0;
	bool bReleased = false;
	void Reach(int32 Side, FVector Hand);
	void PoseWeapons(double Swing, double Strike);
	void Collapse(double Seconds);
};
