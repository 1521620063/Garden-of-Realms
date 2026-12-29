#pragma once

#include "Components/SceneComponent.h"
#include "RealmTrackedVisual.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;

UCLASS(Abstract)
class URealmTrackedVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	URealmTrackedVisual();
	void Wreck();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

protected:
	using FPart = TFunctionRef<UStaticMeshComponent*(USceneComponent*, const TCHAR*, FVector)>;
	bool Build(AActor* Actor, UMaterialInterface* SeatColor, const TCHAR* Folder, const TCHAR* UnitId,
		const TCHAR* Prefix, std::initializer_list<const TCHAR*> Extra);
	virtual bool ReadAnchors(UStaticMesh* Mesh) { return true; }
	virtual void BuildWeapon(FPart Part) PURE_VIRTUAL(URealmTrackedVisual::BuildWeapon, );
	virtual void ShowState(float Seconds, uint8 Charge, bool bLocked, uint8 Steps, int32 Health, FVector Shot)
		PURE_VIRTUAL(URealmTrackedVisual::ShowState, );
	virtual URealmTrackedVisual* BuildRemnant(AActor* Actor, UMaterialInterface* Dark)
		PURE_VIRTUAL(URealmTrackedVisual::BuildRemnant, return nullptr;);
	virtual void Settle(double Seconds) PURE_VIRTUAL(URealmTrackedVisual::Settle, );
	void UpdateChassis(float Seconds, int32 Health, FVector Shot, double Lower);
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Turret;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Breech;
	UPROPERTY()
	TObjectPtr<USceneComponent> Muzzle;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Tracks;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Belts;
	double Aim = 0.;
	double WreckAge = -1.;
	double AfterShot = 1.;
	double Shake = 0.;
	bool bFiring = false;

private:
	void RollBelt(int32 Index, double Travel);
	FVector Previous = FVector::ZeroVector;
	double Distance[2] = {};
	int32 LastHealth = 0;
	bool bReleased = false;
};
