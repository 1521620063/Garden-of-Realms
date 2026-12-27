#include "Core/RealmGameMode.h"

#include "AI/RealmAIStrategyComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmLayout.h"
#include "Core/RealmBlockout.h"
#include "Buildings/RealmBuilding.h"
#include "Units/RealmUnit.h"
#include "Practice/RealmPracticeBar.h"
#include "UI/RealmBuildPreview.h"
#include "UI/RealmProductionBar.h"
#include "UObject/ConstructorHelpers.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmGameState.h"
#include "Civilizations/RealmCivilizationComponent.h"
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
#include "Network/RealmLanSessionService.h"
#include "Network/RealmLobbyController.h"
#include "TimerManager.h"

ARealmGameMode::ARealmGameMode()
{
	static ConstructorHelpers::FObjectFinder<URealmLayout> Two(TEXT("/Game/Data/Maps/DA_BAY_2.DA_BAY_2"));
	static ConstructorHelpers::FObjectFinder<URealmLayout> Five(TEXT("/Game/Data/Maps/DA_BAY_5.DA_BAY_5"));
	static ConstructorHelpers::FClassFinder<URealmBuildPreview> Preview(TEXT("/Game/UI/WBP_BuildPreview"));
	static ConstructorHelpers::FClassFinder<URealmProductionBar> Bar(TEXT("/Game/UI/WBP_ProductionBar"));
	BayTwo = Two.Object;
	BayFive = Five.Object;
	PreviewClass = Preview.Class;
	ProductionClass = Bar.Class;
	PlayerStateClass = ARealmPlayerState::StaticClass();
	Harvest = CreateDefaultSubobject<URealmHarvestComponent>(TEXT("Harvest"));
	Production = CreateDefaultSubobject<URealmProductionComponent>(TEXT("Production"));
	Combat = CreateDefaultSubobject<URealmCombatComponent>(TEXT("Combat"));
	GameStateClass = ARealmGameState::StaticClass();
	Civilization = CreateDefaultSubobject<URealmCivilizationComponent>(TEXT("Civilization"));
}

void ARealmGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	const FString Level = UGameplayStatics::GetCurrentLevelName(this, true);
	bEntry = Level == TEXT("L_Boot");
	if (bEntry)
	{
		PlayerControllerClass = ARealmLobbyController::StaticClass();
	}
	TArray<FString> Errors;
	Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (URealmMatchTravel* Travel = GetGameInstance()->GetSubsystem<URealmMatchTravel>())
	{
		bWorkshopPreview = Travel->IsWorkshopPreview();
		bDuel = Travel->IsDuel();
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

void ARealmGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId,
	FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	const auto* Service = GetGameInstance()->GetSubsystem<URealmLanSessionService>();
	if (Service->Capacity() > 0)
	{
		if (!FRealmSessionFlow::Accepts(Options))
		{
			ErrorMessage = TEXT("规则或内容版本不一致");
		}
		else if (!bEntry || Service->State() != ERealmSessionAction::Room || !Lobby.HasVacancy())
		{
			ErrorMessage = TEXT("房间已满或已锁定");
		}
	}
}

void ARealmGameMode::OpenLobby(int32 Count)
{
	Lobby.Open(Count, FMath::Rand());
	FTimerHandle Poll;
	GetWorldTimerManager().SetTimer(Poll, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (Lobby.ExpireSwap(FPlatformTime::Seconds()))
		{
			PublishLobby(nullptr, ERealmLobbyResult::Expired);
		}
	}), .2f, true);
	if (auto* Host = Cast<ARealmLobbyController>(GetGameInstance()->GetFirstLocalPlayerController()))
	{
		Host->Assign(0);
	}
	PublishLobby();
}

APlayerController* ARealmGameMode::Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal,
	const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	// Multiple connections can pass PreLogin before the first one finishes joining.
	if (bEntry && Lobby.Revision() && !Lobby.HasVacancy())
	{
		ErrorMessage = TEXT("房间已满或已锁定");
		return nullptr;
	}
	return Super::Login(NewPlayer, InRemoteRole, Portal, Options, UniqueId, ErrorMessage);
}

void ARealmGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (auto* Guest = Cast<ARealmLobbyController>(NewPlayer); Guest && !Guest->IsLocalController() && Lobby.Revision())
	{
		Guest->Assign(Lobby.JoinHuman());
		PublishLobby();
	}
}

void ARealmGameMode::Logout(AController* Exiting)
{
	if (auto* Guest = Cast<ARealmLobbyController>(Exiting); Guest && Guest->Seat() != MAX_uint8)
	{
		Lobby.Leave(Guest->Seat());
		Guest->Assign(MAX_uint8);
		PublishLobby();
	}
	Super::Logout(Exiting);
}

void ARealmGameMode::PublishLobby(ARealmLobbyController* Requester, ERealmLobbyResult Result)
{
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* Player = Cast<ARealmLobbyController>(It->Get());
		if (Player && Player->Seat() != MAX_uint8
			&& (Result == ERealmLobbyResult::Accepted || Result == ERealmLobbyResult::Expired || Player == Requester))
		{
			Player->ClientLobby(Lobby.Snapshot(), Player->Seat(), Result);
		}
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
		StartRealmMatch(*Match);
		return;
	}
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->IsLocalController())
	{
		URealmBootMenu* Menu = CreateWidget<URealmBootMenu>(Player);
		Menu->Open(Catalog);
		auto* Service = GetGameInstance()->GetSubsystem<URealmLanSessionService>();
		Service->Completed.AddWeakLambda(this, [this, Service](const FRealmSessionResult& Result)
		{
			if (Result.Action == ERealmSessionAction::Host && Result.bSuccess)
			{
				OpenLobby(Service->Capacity());
			}
		});
		Player->SetShowMouseCursor(true);
		Player->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Menu->TakeWidget())
			.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
		if (GetNetMode() == NM_ListenServer)
		{
			OpenLobby(MaxRealmSeats);
			Menu->OpenLan();
		}
		else if (Service->ShouldReopenBrowser())
		{
			Menu->OpenLan();
		}
	}
}

bool ARealmGameMode::RestartDuel()
{
	if (!bDuel || !Match || GetNetMode() != NM_Standalone || !GetGameState<ARealmGameState>()->IsFinished())
	{
		return false;
	}
	GetGameInstance()->GetSubsystem<URealmMatchTravel>()->PrepareDuel(*Match);
	bDuel = false;
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_BAY"));
	return true;
}

void ARealmGameMode::StartRealmMatch(const FRealmMatchConfig& Config)
{
	// Layout starts are keyed by SpawnIndex, independent of the controlling seat.
	TMap<FName, FVector> Starts;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		const FVector Point = It->GetActorLocation();
		Starts.Add(It->PlayerStartTag, FVector(Point.X, Point.Y, 0.));
	}
	const int32 Count = Config.Seats.Num();
	const bool bBay = Config.MapId == TEXT("BAY");
	const URealmLayout* Layout = bBay ? (Count == 2 ? BayTwo.Get() : BayFive.Get()) : nullptr;
	if (bBay && (!Layout || Layout->LayoutId != Config.LayoutId || Layout->Starts.Num() != Count
		|| Layout->NearMines.Num() != Count || Layout->HalfExtent <= 0.))
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
		return;
	}
	const double Boundary = Layout ? Layout->HalfExtent : 26000. + 6000. * (Count - 2);
	GetWorld()->GetSubsystem<URealmOrderRouter>()->Start(Count, Boundary);
	auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	Nav->Configure(Catalog, false);
	if (Layout)
	{
		Nav->ConfigureBay(Count == 5);
	}
	auto* Local = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	for (const FRealmSeat& Seat : Config.Seats)
	{
		const FName Tag(*FString::Printf(TEXT("Spawn_%d"), Seat.SpawnIndex));
		const FVector* Origin = Layout ? &Layout->Starts[Seat.SpawnIndex] : Starts.Find(Tag);
		if (!Origin || !Harvest->OpenSeat(Seat, *Origin)
			|| !Harvest->AddDeposit(Layout ? Layout->NearMines[Seat.SpawnIndex] : *Origin + FVector(0, 3800, 0), 12000, Seat.SeatId))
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
				Camera->SetHalfMap(Boundary);
				Camera->FocusGround(*Origin);
			}
			Local = nullptr;
		}
	}
#if !UE_BUILD_SHIPPING
	if (Layout && bWorkshopPreview)
	{
		const FVector Start = Layout->Starts[0];
		auto* Site = GetWorld()->SpawnActor<ARealmBuilding>(Start + FVector(1700,1100,0), FRotator::ZeroRotator);
		Site->Initialize(0, TEXT("EMR_B03"));
		auto* Beast = GetWorld()->SpawnActor<ARealmUnit>(Start + FVector(2400,1100,0), FRotator::ZeroRotator);
		Beast->Initialize(0, TEXT("EMR_U09"));
	}
#endif
	auto* Construction = GetWorld()->GetSubsystem<URealmConstructionSubsystem>();
	Construction->Start(Catalog, Harvest, Boundary);
	if (Layout)
	{
		for (int32 Index = 0; Index < Count && Index < Layout->Expansions.Num(); ++Index)
		{
			const FVector Direction = (Layout->Expansions[Index] - Layout->Starts[Index]).GetSafeNormal2D();
			const FVector Center = Layout->Starts[Index] + Direction * 6600.;
			Civilization->AddWoodland(Center, Direction);
			FRealmBlockout::Woodland(GetWorld(), Center, Direction);
		}
		for (const FVector& Location : Layout->Expansions)
		{
			Harvest->AddDeposit(Location, 9000, MAX_uint8);
			Construction->Rules.MarkExpansion(FRealmPlacement::Snap(Location + FVector(1200,0,0)), true);
		}
		for (const FVector& Location : Layout->RichMines)
		{
			Harvest->AddDeposit(Location, 18000, MAX_uint8);
		}
		for (int32 X = -int32(Boundary / 200.); X <= int32(Boundary / 200.); ++X)
		{
			for (int32 Y = -16; Y <= 16; ++Y)
			{
				Construction->Rules.ProtectRoad({X,Y});
			}
		}
		FRealmBlockout::Populate(GetWorld(), Catalog, Production);
	}
	auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Configure(Catalog, Count);
	Fog->Advance();
	Production->Configure(Catalog, Harvest);
	Civilization->Configure(Harvest, Production);
	Combat->Configure(Catalog, Harvest, Production, GetGameState<ARealmGameState>());
	Nav->CombatPhase.AddUObject(this, &ARealmGameMode::ResolveStep);
	if (Layout && !bWorkshopPreview)
	{
		for (const auto& Seat : Config.Seats)
		{
			if (Seat.ControllerKind == ERealmControllerKind::AI
				&& (Seat.CivilizationId == TEXT("FED") || Seat.CivilizationId == TEXT("EMR")))
			{
				auto* Strategy = NewObject<URealmAIStrategyComponent>(this);
				Strategy->RegisterComponent();
				Strategy->Configure(Seat, Layout->NearMines[Seat.SpawnIndex], Harvest, Production);
			}
		}
	}
	auto* Controller = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (Layout && Controller && Controller->IsLocalController())
	{
		auto* Bar = CreateWidget<URealmPracticeBar>(Controller);
		Bar->AddToViewport();
		Bar->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (PreviewClass && ProductionClass)
		{
			CreateWidget<URealmBuildPreview>(Controller, PreviewClass)->Open(Catalog);
			CreateWidget<URealmProductionBar>(Controller, ProductionClass)->Open(Catalog, Production);
		}
	}
}
