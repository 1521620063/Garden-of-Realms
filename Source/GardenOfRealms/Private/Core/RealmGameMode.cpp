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
#include "Network/RealmTravelCoordinator.h"
#include "Misc/PackageName.h"

ARealmGameMode::ARealmGameMode()
{
	static ConstructorHelpers::FObjectFinder<URealmLayout> Two(TEXT("/Game/Data/Maps/DA_BAY_2.DA_BAY_2"));
	static ConstructorHelpers::FObjectFinder<URealmLayout> Five(TEXT("/Game/Data/Maps/DA_BAY_5.DA_BAY_5"));
	static ConstructorHelpers::FClassFinder<URealmBuildPreview> Preview(TEXT("/Game/UI/WBP_BuildPreview"));
	static ConstructorHelpers::FClassFinder<URealmProductionBar> Bar(TEXT("/Game/UI/WBP_ProductionBar"));
	static ConstructorHelpers::FObjectFinder<URealmLayout> Three(TEXT("/Game/Data/Maps/DA_BAY_3.DA_BAY_3"));
	static ConstructorHelpers::FObjectFinder<URealmLayout> Four(TEXT("/Game/Data/Maps/DA_BAY_4.DA_BAY_4"));
	BayThree = Three.Object;
	BayFour = Four.Object;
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
		// Seamless controller replacement may publish before StartPlay opens the menu.
		auto* Session = GetGameInstance()->GetSubsystem<URealmTravelCoordinator>();
		if (Session->bReturning)
		{
			Lobby = Session->Saved;
			Session->bReturning = false;
			bLoadRecovery = Session->bLoadFailed;
			Session->bLoadFailed = false;
		}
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
	if (GetNetMode() == NM_ListenServer && (!bEntry || Lobby.Snapshot().bLocked))
	{
		ErrorMessage = TEXT("房间已锁定");
		return;
	}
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
	if (!Lobby.Revision())
	{
		Lobby.Open(Count, FMath::Rand());
	}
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
	if ((!bEntry && Match && GetNetMode() == NM_ListenServer) || (bEntry && Lobby.Revision() && !Lobby.HasVacancy()))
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
	if ((Match || Lobby.Snapshot().bLocked) && GetNetMode() == NM_ListenServer)
	{
		auto* Session = GetGameInstance()->GetSubsystem<URealmTravelCoordinator>();
		auto* Battle = Cast<ARealmPlayerController>(Exiting);
		auto* Joining = Cast<ARealmLobbyController>(Exiting);
		const uint8 Seat = Battle ? Battle->GetSeatId() : Joining ? Joining->Seat() : MAX_uint8;
		if (Seat > 0 && Seat < MaxRealmSeats && !bAborting)
		{
			// A player may leave after the freeze but before the battle world exists.
			Session->Saved.Leave(Seat);
			if (LastSeconds != 0)
			{
				Session->bLoadFailed = true;
			}
			else if (Match && !Session->bReturning)
			{
				Disconnected.Add(Seat);
			}
		}
	}
	if (auto* Battle = Cast<ARealmPlayerController>(Exiting))
	{
		const uint8 Leaving = Battle->GetSeatId();
		Battle->ReleaseSeat();
		WaitingForResults.Remove(Leaving);
		// During the return trip the lobby may be live before the guest replaces its controller.
		if (!Match && Lobby.Revision() && !Lobby.Snapshot().bLocked && Leaving < MaxRealmSeats)
		{
			Lobby.Leave(Leaving);
			PublishLobby();
		}
	}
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
	if (Requester)
	{
		bLoadRecovery = false;
	}
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* Player = Cast<ARealmLobbyController>(It->Get());
		if (Player && Player->Seat() != MAX_uint8
			&& (Result == ERealmLobbyResult::Accepted || Result == ERealmLobbyResult::Expired || Player == Requester))
		{
			Player->ClientLobby(Lobby.Snapshot(), Player->Seat(),
				bLoadRecovery && Result == ERealmLobbyResult::Accepted ? ERealmLobbyResult::LoadFailed : Result);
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

FRealmSeatView ARealmGameMode::BuildSeatView(uint8 SeatId) const
{
	auto View = FRealmSeatView::Build(SeatId, *Harvest, *Production);
	const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	for (const auto& Shot : Combat->RecentShots())
	{
		if (Fog->CanObserve(SeatId, Shot.Source) && Fog->CanObserve(SeatId, Shot.Target))
		{
			if (auto* Source = View.Entities.FindByPredicate([&](const auto& Row) { return Row.Id == Shot.Source; }))
			{
				Source->ShotTargets.AddUnique(Shot.Target);
			}
		}
	}
	return View;
}

void ARealmGameMode::PublishViews(int64 Step)
{
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* Player = Cast<ARealmPlayerController>(It->Get());
		if (Player && Player->CanSendView() && GetGameState<ARealmGameState>()->IsAlive(Player->GetSeatId()))
		{
			auto View = BuildSeatView(Player->GetSeatId());
			View.Step = Step;
			if (View.Seat != MAX_uint8)
			{
				Player->SendView(View);
			}
		}
	}
}

void ARealmGameMode::ResolveStep(int64 Step)
{
	if (bAborting)
	{
		return;
	}
	Combat->ResolveStep(Step);
	auto* State = GetGameState<ARealmGameState>();
	// Resolve deaths and surrenders first, including disconnects in the same simulation step.
	for (uint8 Seat : Disconnected)
	{
		if (State->TakeOver(*Match, Seat))
		{
			StartStrategy(Match->Seats[Seat], *BayLayout(Match->Seats.Num()));
			UE_LOG(LogGameMode, Display, TEXT("Realm takeover seat=%d step=%lld"), Seat, Step);
		}
	}
	Disconnected.Reset();
	auto* Local = Cast<ARealmPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
	if (Local && GetNetMode() == NM_ListenServer && State->Eliminated(Local->GetSeatId()))
	{
		Local->LoseCommand();
	}
	if (State->IsFinished())
	{
		if (GetNetMode() == NM_ListenServer)
		{
			auto* Session = GetGameInstance()->GetSubsystem<URealmTravelCoordinator>();
			for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				auto* Player = Cast<ARealmPlayerController>(It->Get());
				if (Player && !Player->IsLocalController())
				{
					if (const auto* Report = Combat->Report(Player->GetSeatId()))
					{
						WaitingForResults.Add(Player->GetSeatId());
						Player->ClientReport(Session->Round, *Report);
					}
				}
			}
		}
		if (Local)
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
		if (GetNetMode() == NM_ListenServer)
		{
			GetWorldTimerManager().SetTimer(LoadTimer, this, &ThisClass::CheckLoading, .1f, true);
		}
		else
		{
			StartRealmMatch(*Match);
		}
		return;
	}
	APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController();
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
			UE_LOG(LogGameMode, Display, TEXT("Realm open room restored=%d"), bLoadRecovery);
			OpenLobby(MaxRealmSeats);
			Menu->OpenLan();
		}
		else if (Service->ShouldReopenBrowser())
		{
			Menu->OpenLan();
		}
	}
}

bool ARealmGameMode::LaunchLobby(uint32 Revision)
{
	FRealmMatchConfig Config;
	if (!bEntry || GetNetMode() != NM_ListenServer || !Catalog || !Lobby.FreezeAt(Config, Revision))
	{
		return false;
	}
	auto* Session = GetGameInstance()->GetSubsystem<URealmTravelCoordinator>();
	const auto* Layout = BayLayout(Config.Seats.Num());
	if (!Layout || Layout->LayoutId != Config.LayoutId || !FPackageName::DoesPackageExist(TEXT("/Game/Maps/L_BAY"))
		|| !Session->Gate.Begin(Config, FPlatformTime::Seconds()))
	{
		Lobby.Unlock();
		PublishLobby();
		return false;
	}
	Session->Saved = Lobby;
	Session->bReturning = false;
	Session->bLoadFailed = false;
	++Session->Round;
	PublishLobby();
	GetGameInstance()->GetSubsystem<URealmMatchTravel>()->Prepare(Config);
	bUseSeamlessTravel = true;
	if (!GetWorld()->ServerTravel(TEXT("/Game/Maps/L_BAY")))
	{
		GetGameInstance()->GetSubsystem<URealmMatchTravel>()->Consume(TEXT(""), false);
		Session->ReturnToLobby();
		Session->bReturning = false;
		Lobby = Session->Saved;
		PublishLobby(nullptr, ERealmLobbyResult::LoadFailed);
		return false;
	}
	return true;
}

URealmLayout* ARealmGameMode::BayLayout(int32 Count) const
{
	switch (Count)
	{
	case 2: return BayTwo;
	case 3: return BayThree;
	case 4: return BayFour;
	case 5: return BayFive;
	default: return nullptr;
	}
}

void ARealmGameMode::HandleSeamlessTravelPlayer(AController*& Controller)
{
	auto* OldLobby = Cast<ARealmLobbyController>(Controller);
	auto* OldBattle = Cast<ARealmPlayerController>(Controller);
	const uint8 Seat = OldLobby ? OldLobby->Seat() : OldBattle ? OldBattle->GetSeatId() : MAX_uint8;
	Super::HandleSeamlessTravelPlayer(Controller);
	if (auto* Player = Cast<ARealmPlayerController>(Controller); Player && Match && Match->Seats.IsValidIndex(Seat))
	{
		Player->AssignSeat(Seat);
		auto* Session = GetGameInstance()->GetSubsystem<URealmTravelCoordinator>();
		Player->ClientPrepareBattle(Seat, Match->Seats.Num(), Match->Seats[Seat].SpawnIndex, Session->Round);
	}
	else if (auto* Guest = Cast<ARealmLobbyController>(Controller); Guest && bEntry)
	{
		Guest->Assign(Seat);
		UE_LOG(LogGameMode, Display, TEXT("Realm return seat=%d revision=%u seats=%d"), Seat, Lobby.Revision(), Lobby.Seats().Num());
		PublishLobby();
	}
}

void ARealmGameMode::CheckLoading()
{
	auto* Session = GetGameInstance()->GetSubsystem<URealmTravelCoordinator>();
	if (Session->bReturning || !Match)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const auto Phase = Session->Gate.Phase(Now);
	if (Phase == ERealmLoadPhase::Failed || Session->bLoadFailed)
	{
		Session->bLoadFailed = true;
		BeginReturn(true);
		return;
	}
	const int32 Seconds = Phase == ERealmLoadPhase::Loading ? -1 : Session->Gate.SecondsLeft(Now);
	if (LastSeconds != Seconds)
	{
		LastSeconds = Seconds;
		for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (auto* Player = Cast<ARealmPlayerController>(It->Get()))
			{
				Player->ClientCountdown(Seconds);
			}
		}
		UE_LOG(LogGameMode, Display, TEXT("Realm travel %s countdown=%d"), *Match->LayoutId.ToString(), Seconds);
	}
	if (Phase == ERealmLoadPhase::Playing)
	{
		GetWorldTimerManager().ClearTimer(LoadTimer);
		StartRealmMatch(*Match);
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
	const URealmLayout* Layout = bBay ? BayLayout(Count) : nullptr;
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
		Nav->ConfigureBay(Count);
		if (Count == 3)
		{
			FRealmBlockout::ShortRing(GetWorld());
		}
	}
	auto* Local = Cast<ARealmPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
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
	if (GetNetMode() == NM_ListenServer)
	{
		Nav->AfterVision.AddUObject(this, &ARealmGameMode::PublishViews);
	}
	if (Layout && !bWorkshopPreview)
	{
		for (const auto& Seat : Config.Seats)
		{
			if (Seat.ControllerKind == ERealmControllerKind::AI
				&& (GetNetMode() == NM_ListenServer || Seat.CivilizationId == TEXT("FED") || Seat.CivilizationId == TEXT("EMR")))
			{
				StartStrategy(Seat, *Layout);
			}
		}
	}
	auto* Controller = Cast<ARealmPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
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

void ARealmGameMode::StartStrategy(const FRealmSeat& Seat, const URealmLayout& Layout)
{
	auto* Strategy = NewObject<URealmAIStrategyComponent>(this);
	Strategy->RegisterComponent();
	Strategy->Configure(Seat, Layout.NearMines[Seat.SpawnIndex], Harvest, Production);
}

void ARealmGameMode::AbortBattle()
{
	if (!Match || GetNetMode() != NM_ListenServer || bAborting || GetGameState<ARealmGameState>()->IsFinished())
	{
		return;
	}
	bAborting = true;
	GetWorldTimerManager().ClearTimer(LoadTimer);
	GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Freeze();
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* Player = Cast<ARealmPlayerController>(It->Get());
		if (Player && !Player->IsLocalController())
		{
			Player->ClientHostAborted();
		}
	}
	// Give the reliable notice a chance to arrive before destroying the listen driver.
	FTimerHandle CloseTimer;
	auto* Service = GetGameInstance()->GetSubsystem<URealmLanSessionService>();
	GetWorldTimerManager().SetTimer(CloseTimer, Service, &URealmLanSessionService::Leave, 1.f, false);
}

bool ARealmGameMode::ReturnAfterResult()
{
	auto* Session = GetGameInstance()->GetSubsystem<URealmTravelCoordinator>();
	if (!Match || GetNetMode() != NM_ListenServer || bAborting || Session->bReturning
		|| !GetGameState<ARealmGameState>()->IsFinished())
	{
		return false;
	}
	if (WaitingForResults.IsEmpty())
	{
		return BeginReturn(false);
	}
	if (!GetWorldTimerManager().IsTimerActive(ReturnTimer))
	{
		ReturnDeadline = FPlatformTime::Seconds() + 5.;
		GetWorldTimerManager().SetTimer(ReturnTimer, this, &ThisClass::CheckReturn, .05f, true);
	}
	return true;
}

void ARealmGameMode::ConfirmResult(uint32 Round, uint8 Seat)
{
	if (Round == GetGameInstance()->GetSubsystem<URealmTravelCoordinator>()->Round)
	{
		WaitingForResults.Remove(Seat);
	}
}

void ARealmGameMode::CheckReturn()
{
	if (WaitingForResults.IsEmpty() || FPlatformTime::Seconds() >= ReturnDeadline)
	{
		BeginReturn(false);
	}
}

bool ARealmGameMode::BeginReturn(bool bFailure)
{
	auto* Session = GetGameInstance()->GetSubsystem<URealmTravelCoordinator>();
	if (Session->bReturning || bAborting)
	{
		return false;
	}
	bUseSeamlessTravel = true;
	GetWorldTimerManager().ClearTimer(ReturnTimer);
	GetWorldTimerManager().ClearTimer(LoadTimer);
	if (!GetWorld()->ServerTravel(TEXT("/Game/Maps/L_Boot")))
	{
		GetGameInstance()->GetSubsystem<URealmLanSessionService>()->HostTravelFailed();
		return false;
	}
	Session->bLoadFailed = bFailure;
	Session->ReturnToLobby();
	return true;
}
