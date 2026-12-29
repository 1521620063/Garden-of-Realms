#include "Camera/RealmCameraPawn.h"

#include "Camera/CameraComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Engine/GameViewportClient.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputMappingContext.h"
#include "UI/RealmMinimap.h"
#include "UI/RealmUserSettings.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/SViewport.h"

namespace
{
constexpr double Tilt = 55.;
}

ARealmCameraPawn::ARealmCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	bOnlyRelevantToOwner = true;
	SetReplicateMovement(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetRootComponent());
	const FRotator Angle(-Tilt, 0., 0.);
	Camera->SetRelativeLocationAndRotation(-Angle.Vector() * 30000., Angle);
	Camera->SetProjectionMode(ECameraProjectionMode::Orthographic);
	Camera->SetAutoCalculateOrthoPlanes(false);
	Camera->SetOrthoNearClipPlane(1.f);
	Camera->SetOrthoFarClipPlane(65000.f);
	Camera->SetConstraintAspectRatio(false);
	Camera->bOverrideAspectRatioAxisConstraint = true;
	Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
	Camera->SetAspectRatio(16.f / 9.f);
	Camera->SetOrthoWidth(10000.f);

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> Context(TEXT("/Game/Input/IMC_Realm.IMC_Realm"));
	static ConstructorHelpers::FClassFinder<URealmMinimap> Map(TEXT("/Game/UI/WBP_Minimap"));
	Controls = Context.Object;
	MinimapClass = Map.Class;
}

FVector2D ARealmCameraPawn::GetViewExtent() const
{
	const double HalfWidth = Camera->OrthoWidth * .5;
	return FVector2D(HalfWidth / Camera->AspectRatio / FMath::Sin(FMath::DegreesToRadians(Tilt)), HalfWidth);
}

void ARealmCameraPawn::FocusGround(FVector WorldPoint)
{
	const FVector2D Limit = FVector2D(HalfMap, HalfMap) - GetViewExtent();
	SetActorLocation(FVector(FMath::Clamp(WorldPoint.X, -Limit.X, Limit.X),
		FMath::Clamp(WorldPoint.Y, -Limit.Y, Limit.Y), 0.));
}

void ARealmCameraPawn::SetViewWidth(float Meters)
{
	RequestedWidth = FMath::Clamp(Meters, 45.f, 180.f);
	const float Fit = 2.f * HalfMap * Camera->AspectRatio * FMath::Sin(FMath::DegreesToRadians(Tilt));
	Camera->SetOrthoWidth(FMath::Min(RequestedWidth * 100.f, Fit));
	FocusGround(GetActorLocation());
}

FVector2D ARealmCameraPawn::GroundToMap(FVector Point) const
{
	return FVector2D(HalfMap + Point.Y, HalfMap - Point.X) / (2. * HalfMap);
}

FVector ARealmCameraPawn::MapToGround(FVector2D UV) const
{
	return FVector(1. - 2. * UV.Y, 2. * UV.X - 1., 0.) * HalfMap;
}

void ARealmCameraPawn::PawnClientRestart()
{
	Super::PawnClientRestart();
	APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player || !Player->IsLocalController())
	{
		return;
	}
	InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer());
	ClearCameraInput();
	if (FSlateApplication::IsInitialized())
	{
		auto& Activation = FSlateApplication::Get().OnApplicationActivationStateChanged();
		if (!Activation.IsBoundToObject(this))
		{
			Activation.AddUObject(this, &ARealmCameraPawn::OnActivationChanged);
		}
	}
	if (InputSubsystem.IsValid() && Controls)
	{
		InputSubsystem->AddMappingContext(Controls, 0);
	}
	if (MinimapClass && !Minimap)
	{
		Minimap = CreateWidget<URealmMinimap>(Player, MinimapClass);
		Minimap->AddToViewport();
		Minimap->SetPositionInViewport(FVector2D(24., -24.), false);
		Minimap->SetDesiredSizeInViewport(FVector2D(260., 260.));
		// The viewport position and size setters both restore the top-left anchor.
		Minimap->SetAnchorsInViewport(FAnchors(0.f, 1.f));
		Minimap->SetAlignmentInViewport(FVector2D(0., 1.));
		Minimap->SetVisibility(ESlateVisibility::Visible);
	}
	Player->SetShowMouseCursor(true);
	Player->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
		.SetWidgetToFocus(GetWorld()->GetGameViewport()->GetGameViewportWidget())
		.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen));
	FocusGround(GetActorLocation());
}

void ARealmCameraPawn::EndPlay(const EEndPlayReason::Type Reason)
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnApplicationActivationStateChanged().RemoveAll(this);
	}
	if (InputSubsystem.IsValid() && Controls)
	{
		InputSubsystem->RemoveMappingContext(Controls);
	}
	if (Minimap)
	{
		Minimap->RemoveFromParent();
	}
	Super::EndPlay(Reason);
}

void ARealmCameraPawn::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	auto* Enhanced = CastChecked<UEnhancedInputComponent>(Input);
	if (!Controls)
	{
		return;
	}
	static const TMap<FName, FVector2D> Directions{
		{TEXT("IA_North"), {1., 0.}}, {TEXT("IA_South"), {-1., 0.}},
		{TEXT("IA_East"), {0., 1.}}, {TEXT("IA_West"), {0., -1.}}};
	TSet<const UInputAction*> Bound;
	for (const FEnhancedActionKeyMapping& Mapping : Controls->GetMappings())
	{
		const UInputAction* Action = Mapping.Action;
		if (!Action || Bound.Contains(Action))
		{
			continue;
		}
		Bound.Add(Action);
		if (const FVector2D* Axis = Directions.Find(Action->GetFName()))
		{
			Enhanced->BindAction(Action, ETriggerEvent::Triggered, this, &ARealmCameraPawn::MoveView, *Axis);
		}
		else if (Action->GetFName() == TEXT("IA_Zoom"))
		{
			Enhanced->BindAction(Action, ETriggerEvent::Triggered, this, &ARealmCameraPawn::Zoom);
		}
	}
}

bool ARealmCameraPawn::HasViewportFocus() const
{
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().IsActive())
	{
		return false;
	}
	// Slate applies the UI focus change after the input event which opened the menu.
	const auto* Player = Cast<ARealmPlayerController>(GetController());
	if (Player && (Player->IsBattleMenuOpen() || Player->HasResult()))
	{
		return false;
	}
	const UGameViewportClient* Client = GetWorld()->GetGameViewport();
	return Client && Client->GetGameViewportWidget().IsValid()
		&& Client->GetGameViewportWidget()->HasKeyboardFocus();
}

void ARealmCameraPawn::OnActivationChanged(bool bActive)
{
	if (!bActive)
	{
		ClearCameraInput();
	}
}

void ARealmCameraPawn::MoveView(FVector2D Direction)
{
	if (!HasViewportFocus())
	{
		ClearCameraInput();
		return;
	}
	const auto* Player = Cast<ARealmPlayerController>(GetController());
	if (Player && Player->GetSelectionCount() > 0 && (Direction.X < 0. || Direction.Y < 0.))
	{
		// Keep the arrows available when a camera key also issues a selection command.
		const FKey Letter = Direction.X < 0. ? EKeys::S : EKeys::A;
		const FKey Key = Direction.X < 0. ? EKeys::Down : EKeys::Left;
		if (URealmUserSettings::For(GetWorld()).IsCommand(Letter) && !Player->IsInputKeyDown(Key))
		{
			return;
		}
	}
	Keyboard += Direction;
}

void ARealmCameraPawn::Zoom(const FInputActionValue& Value)
{
	if (HasViewportFocus())
	{
		SetViewWidth(RequestedWidth - Value.Get<float>() * 10.f);
	}
}

void ARealmCameraPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FVector2D Direction = Keyboard;
	ClearCameraInput();
	APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player || !Player->IsLocalController())
	{
		return;
	}
	int32 W, H;
	Player->GetViewportSize(W, H);
	if (W <= 0 || H <= 0)
	{
		return;
	}
	const float Aspect = float(W) / H;
	if (!FMath::IsNearlyEqual(Camera->AspectRatio, Aspect))
	{
		Camera->SetAspectRatio(Aspect);
		SetViewWidth(RequestedWidth);
	}
	if (!HasViewportFocus())
	{
		return;
	}
	float X, Y;
	// An offscreen viewport can inherit a desktop cursor at its corner.
	static const bool bOffscreen = FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen"));
	TOptional<FVector2D> Cursor;
	if (!bOffscreen && Player->GetMousePosition(X, Y))
	{
		Cursor = FVector2D(X, Y);
	}
	PanView(Direction, {W,H}, Cursor, Minimap && Minimap->IsHovered(), DeltaSeconds);
}

void ARealmCameraPawn::PanView(FVector2D Direction, FIntPoint Size, TOptional<FVector2D> Cursor, bool bOverMap, float DeltaSeconds)
{
	const auto& Options = URealmUserSettings::For(GetWorld());
	if (Options.bEdgeScroll && !bOverMap && Cursor && Cursor->X >= 0 && Cursor->Y >= 0
		&& Cursor->X < Size.X && Cursor->Y < Size.Y)
	{
		const float Edge = FMath::Clamp(Size.Y * .01f, 5.f, 20.f);
		Direction.X += (Cursor->Y < Edge) - (Cursor->Y >= Size.Y - Edge);
		Direction.Y += (Cursor->X >= Size.X - Edge) - (Cursor->X < Edge);
	}
	if (Direction.Normalize())
	{
		const double Speed = Camera->OrthoWidth * .65 * Options.CameraPercent / 100.;
		FocusGround(GetActorLocation() + FVector(Direction, 0.) * (Speed * DeltaSeconds));
	}
}
