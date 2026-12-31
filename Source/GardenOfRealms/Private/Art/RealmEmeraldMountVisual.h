#pragma once

#include "Components/SceneComponent.h"
#include "RealmEmeraldMountVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

struct FRealmMountPose
{
	int32 Health = 0;
	int32 Shield = 0;
	bool bRushing = false;
	bool bArmed = false;
	bool bCircling = false;
	bool bDiving = false;
	uint32 Target = 0;
	FVector Aim = FVector::ForwardVector;
};

UCLASS()
class URealmEmeraldMountVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmEmeraldMountVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, const FRealmMountPose& Pose);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmEmeraldMountVisual* Assemble(AActor* Owner, FName Id, UMaterialInterface* Color);
	void Gallop(const FVector& Point, const FRealmMountPose& Pose);
	void Fly(const FRealmMountPose& Pose);
	void Throw(const FRealmMountPose& Pose);
	void Collapse(double Seconds);

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Tail;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Rider;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ThrowArm;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ReinArm;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Spear;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Claws;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Legs;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shins;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Hooves;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wings;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Fans;
	FVector Previous = FVector::ZeroVector;
	FVector Aim = FVector::ForwardVector;
	FVector Release = FVector::ZeroVector;
	FRealmMountPose Last;
	double Phase = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double Heading = 0.;
	double Bank = 0.;
	double Flinch = 0.;
	double ShotAge = 1.;
	double DiveAge = 1.;
	double Fall = -1.;
	bool bReleased = false;
	bool bThrown = false;
	bool bFirstStrike = false;
};
