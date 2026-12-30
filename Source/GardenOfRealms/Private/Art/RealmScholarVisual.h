#pragma once

#include "Components/SceneComponent.h"
#include "RealmScholarVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmScholarVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmScholarVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, int32 Cooldown, uint32 Target, int32 Health);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmScholarVisual* Assemble(AActor* Owner, UMaterialInterface* Color, FName Type);
	void Collapse(double Seconds);
	void PoseArms(double Release, double Spell);
	void PoseSpecialist(double Swing, double Dash, double FallAmount);
	void UpdateLink(uint32 Target);
	void PoseRings(double Spell, double Release);
	void PoseShards(double Spell, double Release);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Focus;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Orbit;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Meridian;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Entrance;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Exit;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Crown;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shards;
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	FVector SpearTarget = FVector::ZeroVector;
	bool bLaunched = false;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Blades;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spine;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Leaves;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Link;
	double Raise = 0.;
	double DashAge = 1.;
	bool bOffHand = false;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hem;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Drop;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Forks;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Hands;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Staff;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Forearms;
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
	double Recoil = 0.;
	double SpellAge = 2.;
	int32 LastCooldown = -1;
	FVector Grip = FVector::ZeroVector;
	FTransform ReleasePose;
	uint32 LastTarget = 0;
	double Flinch = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	bool bReleased = false;
};
