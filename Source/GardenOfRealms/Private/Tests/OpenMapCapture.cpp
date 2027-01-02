#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camera/CameraComponent.h"
#include "Camera/RealmCameraPawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/RealmEntity.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "UnrealClient.h"

namespace
{
void InspectOpenMap(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone
		|| UGameplayStatics::GetCurrentLevelName(World) != TEXT("L_OPEN") || Args.Num() != 1)
	{
		return;
	}
	auto* Player = World->GetFirstPlayerController();
	auto* Pawn = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	auto* Graph = World->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	if (!Camera || !Graph || !Graph->IsOpenField() || !Player->GetHUD())
	{
		return;
	}
	if (Args[0] == TEXT("Home") || Args[0] == TEXT("Field") || Args[0] == TEXT("Ridge")
		|| Args[0] == TEXT("Saddle") || Args[0] == TEXT("Crescent") || Args[0].StartsWith(TEXT("Tile")))
	{
		const FString File = FPaths::ScreenShotDir() / (TEXT("Open") + Args[0] + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(File, Args[0] == TEXT("Home"), false);
		return;
	}
	Pawn->SetActorTickEnabled(false);
	if (Args[0] == TEXT("Focus"))
	{
		const FVector Home = Graph->PublicStarts()[0];
		Pawn->FocusGround(Home + (Graph->PublicNearMines()[0] - Home) * .45);
		return;
	}
	Player->GetHUD()->bShowHUD = false;
	// The inspection camera runs only in a standalone PIE world. Never publish hidden actors to a client.
	World->GetSubsystem<URealmNavigationSubsystem>()->Freeze();
	for (TActorIterator<ARealmEntity> Entity(World); Entity; ++Entity)
	{
		Entity->SetActorHiddenInGame(false);
	}
	// One fixed exposure keeps adjacent inspection tiles comparable.
	auto& View = Camera->PostProcessSettings;
	View.bOverride_AutoExposureMethod = true;
	View.AutoExposureMethod = AEM_Manual;
	View.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	View.AutoExposureApplyPhysicalCameraExposure = false;
	View.bOverride_AutoExposureBias = true;
	View.AutoExposureBias = -.65f;
	if (Args[0] == TEXT("Overlook") || Args[0] == TEXT("Overlook1") || Args[0] == TEXT("Overlook2"))
	{
		Player->ConsoleCommand(TEXT("ShowFlag.Atmosphere 0"));
		const int32 Index = FCString::Atoi(*Args[0].Mid(8));
		if (!Graph->PublicRocks().IsValidIndex(Index))
		{
			return;
		}
		const auto Rock = Graph->PublicRocks()[Index];
		Pawn->SetViewWidth(170.f);
		Pawn->FocusGround(Rock);
	}
	else if (Args[0].StartsWith(TEXT("Aim")))
	{
		const int32 Index = FCString::Atoi(*Args[0].Mid(3));
		int32 Width = 0, Height = 0;
		Player->GetViewportSize(Width, Height);
		Pawn->SetActorLocation(FVector((2 - Index / 5) * 24000., (Index % 5 - 2) * 24000., 0.));
		Camera->SetProjectionMode(ECameraProjectionMode::Perspective);
		Camera->SetFieldOfView(60.f);
		const double Z = 12000. * Width / (FMath::Max(1, Height) * FMath::Tan(UE_DOUBLE_PI / 6.));
		Camera->SetRelativeLocationAndRotation(FVector(0., 0., Z), FRotator(-90., 0., 0.));
	}
	else if (Args[0] == TEXT("Overview"))
	{
		int32 W = 0, H = 0;
		Player->GetViewportSize(W, H);
		Pawn->SetActorLocation(FVector::ZeroVector);
		Camera->SetProjectionMode(ECameraProjectionMode::Perspective);
		Camera->SetFieldOfView(90.f);
		const double Z = 60600. * FMath::Max(1.f, float(W) / FMath::Max(1, H));
		Camera->SetRelativeLocationAndRotation(FVector(0., 0., Z), FRotator(-90., 0., 0.));
		Player->PlayerCameraManager->UpdateCamera(0.f);
	}
}
FAutoConsoleCommandWithWorldAndArgs OpenInspection(TEXT("Realm.InspectOpenMap"), TEXT("Standalone OPEN inspection camera"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&InspectOpenMap));
}
#endif
