#pragma once

#include "GameFramework/Actor.h"
#include "RealmBridgeVisual.generated.h"

class UStaticMeshComponent;

UCLASS()
class ARealmBridgeVisual : public AActor
{
	GENERATED_BODY()

public:
	ARealmBridgeVisual();
	static ARealmBridgeVisual* Install(UWorld* World);
	static bool WantsLower(const UWorld* World);
	static bool OnOtherLevel(const class ARealmEntity& Entity, bool bLower);
#if WITH_DEV_AUTOMATION_TESTS
	TOptional<bool> InspectLower;
#endif
	void Refresh(bool bRequestLower);
	virtual void Tick(float DeltaTime) override;

private:
	bool Build();
	void RefreshShutters(int64 Step, bool bOpen);
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Blades;
	FName ShownBlade;
	int64 LastShutterStep = INDEX_NONE;
	int64 FlipStart = INDEX_NONE;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Deck;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Arch;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Signals;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Open;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Closed;
	bool bLastOpen = false;
	bool bInitialized = false;
};
