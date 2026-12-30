#pragma once

#include "Components/SceneComponent.h"
#include "RealmRiflemanVisual.generated.h"

class ARealmEntity;
class UStaticMeshComponent;

UCLASS()
class URealmRiflemanVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmRiflemanVisual();
	static bool Attach(ARealmEntity* Unit, UMaterialInterface* Color);
	void Present(float Seconds, uint32 Target, int32 Health, uint32 Secondary = 0);
	void Wreck();
	virtual void TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	static URealmRiflemanVisual* Assemble(AActor* Owner, UMaterialInterface* Color, FName Type);
	void Collapse(double Seconds);
	void TrackRails(uint32 Target, uint32 Secondary, double Brace, double Seconds);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bolt;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rails;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rockets;
	double LaunchAge[2] = {1.,1.};
	double Bearing[2] = {};
	int32 NextRail = 0;
	uint32 LastSecondary = 0;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Rifle;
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
	double Aim = 0.;
	uint32 LastTarget = 0;
	double Flinch = 0.;
	double Fall = -1.;
	int32 PreviousHealth = 0;
	bool bReleased = false;
};
