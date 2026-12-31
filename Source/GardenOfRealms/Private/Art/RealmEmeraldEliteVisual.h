#pragma once

#include "Components/SceneComponent.h"
#include "RealmEmeraldEliteVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmEmeraldEliteVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmEmeraldEliteVisual();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
	void Wreck();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);

private:
	struct FPose
	{
		int32 Health = 0;
		bool bConcealed = false;
		bool bField = false;
		bool bStomp = false;
		uint32 Target = 0;
		FVector Aim = FVector::ForwardVector;
	};
	void Present(float Seconds, const FPose& Pose);
	void Humanoid();
	void Mammoth();
	void Tree();
	void Launch(UStaticMeshComponent* Payload, FVector Rest, double Arc);
	void Collapse(double Seconds);
	UStaticMeshComponent* Part(FName Name) const { return Parts.FindChecked(Name).Get(); }
	FVector Previous = FVector::ZeroVector;
	FVector Aim = FVector::ForwardVector;
	FVector Release = FVector::ZeroVector;
	FPose Last;
	double Phase = 0.;
	double Stride = 0.;
	double Speed = 0.;
	double Heading = 0.;
	double Flinch = 0.;
	double Power = 0.;
	double ShotAge = 1.;
	double StompAge = 1.;
	double Fall = -1.;
	bool bReleased = false;
	bool bThrown = false;
	static URealmEmeraldEliteVisual* Assemble(AActor* Owner, FName Id, UMaterialInterface* Color);
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Team;
	UPROPERTY()
	TMap<FName, TObjectPtr<UStaticMeshComponent>> Parts;
};
