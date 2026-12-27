#include "Core/RealmGameMode.h"

#include "Core/RealmCatalogAsset.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmGameState.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/GameInstance.h"
#include "Core/RealmPlayerState.h"
#include "Economy/RealmHarvestComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Commands/RealmOrderRouter.h"
#include "Camera/RealmCameraPawn.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "UI/RealmSelectionHUD.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UI/RealmBootMenu.h"

ARealmGameMode::ARealmGameMode()
{
	PlayerStateClass = ARealmPlayerState::StaticClass();
	Harvest = CreateDefaultSubobject<URealmHarvestComponent>(TEXT("Harvest"));
	Production = CreateDefaultSubobject<URealmProductionComponent>(TEXT("Production"));
	Combat = CreateDefaultSubobject<URealmCombatComponent>(TEXT("Combat"));
	GameStateClass = ARealmGameState::StaticClass();
}

void ARealmGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	const FString Level = UGameplayStatics::GetCurrentLevelName(this, true);
	bEntry = Level == TEXT("L_Boot");
	TArray<FString> Errors;
	Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (URealmMatchTravel* Travel = GetGameInstance()->GetSubsystem<URealmMatchTravel>())
	{
		Match = Travel->Consume(Level, Catalog != nullptr);
	}
	if (!Match)
	{
		DefaultPawnClass = nullptr;
	}
	else
	{
		DefaultPawnClass = ARealmCameraPawn::StaticClass();
		PlayerControllerClass = ARealmPlayerController::StaticClass();
		HUDClass = ARealmSelectionHUD::StaticClass();
	}
	if (!bEntry && !Match)
	{
		ErrorMessage = Catalog ? TEXT("Missing or invalid match configuration") : FString::Join(Errors, TEXT("\n"));
		UE_LOG(LogGameMode, Warning, TEXT("Rejected match on %s: %s"), *Level, *ErrorMessage);
	}
}

void ARealmGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (Match)
	{
		Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	}
}

void ARealmGameMode::ResolveStep(int64 Step)
{
	Combat->ResolveStep(Step);
	if (GetGameState<ARealmGameState>()->IsFinished())
	{
		if (auto* Local = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			Local->ShowResult();
		}
	}
}

void ARealmGameMode::StartPlay()
{
	// UWorld does not abort initialization on InitGame's error string.
	if (!bEntry && !Match)
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
		return;
	}
	Super::StartPlay();
	if (Match)
	{
		// Layout starts are keyed by SpawnIndex, independent of the controlling seat.
		TMap<FName, FVector> Starts;
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			const FVector Point = It->GetActorLocation();
			Starts.Add(It->PlayerStartTag, FVector(Point.X, Point.Y, 0.));
		}
		const int32 Count = Match->Seats.Num();
		GetWorld()->GetSubsystem<URealmOrderRouter>()->Start(Count, 26000. + 6000. * (Count - 2));
		GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Configure(Catalog, false);
		auto* Local = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
		for (const FRealmSeat& Seat : Match->Seats)
		{
			const FName Tag(*FString::Printf(TEXT("Spawn_%d"), Seat.SpawnIndex));
			const FVector* Origin = Starts.Find(Tag);
			if (!Origin || !Harvest->OpenSeat(Seat, *Origin)
				|| !Harvest->AddDeposit(*Origin + FVector(0, 3800, 0), 12000, Seat.SeatId))
			{
				UE_LOG(LogGameMode, Error, TEXT("Invalid starting site %s"), *Tag.ToString());
				UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
				return;
			}
			if (Local && Local->IsLocalController() && Seat.ControllerKind == ERealmControllerKind::Human)
			{
				Local->AssignSeat(Seat.SeatId);
				if (auto* Camera = Cast<ARealmCameraPawn>(Local->GetPawn()))
				{
					Camera->FocusGround(*Origin);
				}
				Local = nullptr;
			}
		}
		auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Configure(Catalog, Count);
		Fog->Advance();
		GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Start(Catalog, Harvest, 26000. + 6000. * (Count - 2));
		Production->Configure(Catalog, Harvest);
		Combat->Configure(Catalog, Harvest, Production, GetGameState<ARealmGameState>());
		GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->CombatPhase.AddUObject(this, &ARealmGameMode::ResolveStep);
		return;
	}
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->IsLocalController())
	{
		URealmBootMenu* Menu = CreateWidget<URealmBootMenu>(Player);
		Menu->Open(Catalog);
		Player->SetShowMouseCursor(true);
		Player->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Menu->TakeWidget())
			.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
	}
}
