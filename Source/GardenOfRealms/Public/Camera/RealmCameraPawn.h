#pragma once

#include "GameFramework/Pawn.h"
#include "RealmCameraPawn.generated.h"

class UCameraComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
class URealmMinimap;
struct FInputActionValue;

UCLASS()
class GARDENOFREALMS_API ARealmCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	ARealmCameraPawn();
	UFUNCTION(BlueprintCallable, Category = Camera)
	void FocusGround(FVector WorldPoint);
	void SetHalfMap(double HalfExtent) { HalfMap = HalfExtent; SetViewWidth(RequestedWidth); }
	void SetViewWidth(float Meters);
	FVector2D GroundToMap(FVector Point) const;
	FVector MapToGround(FVector2D UV) const;
	FVector2D GetViewExtent() const;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PawnClientRestart() override;
	void ClearCameraInput() { Keyboard = FVector2D::ZeroVector; }
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

protected:
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

private:
	friend class FCheckRealmCameraInput;
	void MoveView(FVector2D Direction);
	void Zoom(const FInputActionValue& Value);
	bool HasViewportFocus() const;
	void OnActivationChanged(bool bActive);
	void PanView(FVector2D Direction, FIntPoint Size, TOptional<FVector2D> Cursor, bool bOverMap, float DeltaSeconds);

	// Layout half extent in centimeters, centered on the origin.
	double HalfMap = 26000.;
	float RequestedWidth = 100.f;
	FVector2D Keyboard = FVector2D::ZeroVector;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> Controls;

	UPROPERTY()
	TSubclassOf<URealmMinimap> MinimapClass;

	UPROPERTY(Transient)
	TObjectPtr<URealmMinimap> Minimap;

	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSubsystem;
};
