#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmPlacement.h"
#include "Camera/RealmCameraPawn.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "InputActionValue.h"
#include "UI/RealmPause.h"
#include "UI/RealmResult.h"
#include "Combat/RealmCombatComponent.h"
#include "SaveGame/RealmSnapshotService.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"
#include "UI/RealmOptions.h"
#include "AI/RealmAIStrategyComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmGameState.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchTravel.h"
#include "Economy/RealmHarvestComponent.h"
#include "Economy/RealmEconomyComponent.h"
#include "Engine/GameInstance.h"
#include "InputKeyEventArgs.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/RealmWidgetTest.h"
#include "Commands/RealmPlayerController.h"
#include "UI/RealmBuildPreview.h"
#include "UI/RealmProductionBar.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "UI/RealmBootMenu.h"
#include "Practice/RealmPracticeBar.h"
#include "UI/RealmHUDViewModel.h"
#include "UI/RealmMatchSetup.h"
#include "UI/RealmUserSettings.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBattlefieldTravelTest, "GardenOfRealms.Map.BattlefieldTravel",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FOpenBattlefield, FAutomationTestBase*, Test, FString, Map, int32, Count);

bool FOpenBattlefield::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	TArray<UUserWidget*> Panels;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmBootMenu::StaticClass(), true);
	if (!Test->TestEqual(TEXT("Boot menu"), Panels.Num(), 1))
	{
		return true;
	}
	CastChecked<URealmBootMenu>(Panels[0])->OpenSetup();
	Panels.Reset();
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmMatchSetup::StaticClass(), true);
	if (Test->TestEqual(TEXT("Setup panel"), Panels.Num(), 1))
	{
		auto* Setup = CastChecked<URealmMatchSetup>(Panels[0]);
		Test->TestTrue(TEXT("Select map and seats"), Setup->SelectBattle(FName(*Map), Count, TEXT("EMR"), Count - 1));
		Test->TestTrue(TEXT("Select difficulty"), Setup->SelectDifficulty(ERealmAIDifficulty((Count - 2) % 3)));
		for (const TCHAR* Former : {TEXT("VAL"), TEXT("SEA"), TEXT("SUN"), TEXT("STA")})
		{
			Test->TestFalse(TEXT("Retired map"), Setup->SelectBattle(Former, Count, TEXT("FED"), 0));
		}
		Test->TestFalse(TEXT("Invalid map"), Setup->SelectBattle(TEXT("BAD"), Count, TEXT("FED"), 0));
		Test->TestFalse(TEXT("Invalid spawn"), Setup->SelectBattle(TEXT("BAY"), Count, TEXT("FED"), Count));
		Test->TestFalse(TEXT("Invalid count"), Setup->SelectBattle(TEXT("BAY"), 6, TEXT("FED"), 0));
		Test->TestFalse(TEXT("Invalid civilization"), Setup->SelectBattle(TEXT("BAY"), 2, TEXT("BAD"), 0));
		if (Count == 5 && FParse::Param(FCommandLine::Get(), TEXT("RealmSetupShot")))
		{
			FScreenshotRequest::RequestScreenshot(TEXT("Bay-Setup.png"), true, false);
		}
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FStartBattlefield, FAutomationTestBase*, Test);

bool FStartBattlefield::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	TArray<UUserWidget*> Panels;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmMatchSetup::StaticClass(), true);
	if (Panels.Num() == 1)
	{
		auto* Setup = CastChecked<URealmMatchSetup>(Panels[0]);
		Test->TestTrue(TEXT("Launch selected battlefield"), Setup->LaunchSelected());
		Test->TestFalse(TEXT("Double click cannot overwrite travel"), Setup->LaunchSelected());
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FCheckBattlefield, FAutomationTestBase*, Test, FString, Map, int32, Count);

bool FCheckBattlefield::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Mode = World->GetAuthGameMode<ARealmGameMode>();
	const FString Id = FString::Printf(TEXT("%s_%d"), *Map, Count);
	const auto* Match = Mode ? Mode->GetMatchConfig() : nullptr;
	if (!Test->TestTrue(*Id, Match && Match->LayoutId == FName(*Id) && Match->Seats.Num() == Count
		&& UGameplayStatics::GetCurrentLevelName(World) == TEXT("L_") + Map))
	{
		return true;
	}
	const auto* State = World->GetGameState<ARealmGameState>();
	const auto* Harvest = Mode->FindComponentByClass<URealmHarvestComponent>();
	const auto* Civ = Mode->FindComponentByClass<URealmCivilizationComponent>();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Layout = LoadObject<URealmLayout>(nullptr, *FString::Printf(TEXT("/Game/Data/Maps/DA_%s.DA_%s"), *Id, *Id));
	FRealmLayoutData Sites;
	if (!Test->TestTrue(TEXT("Battle initialized"), State && State->AliveCount() == Count && Harvest && Civ && Layout
		&& Layout->Resolve(Match->MapId, Count, Sites)))
	{
		return true;
	}
	TArray<UUserWidget*> Bars;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Bars, URealmPracticeBar::StaticClass(), true);
	if (Test->TestEqual(TEXT("One battle toolbar"), Bars.Num(), 1))
	{
		auto* Bar = CastChecked<URealmPracticeBar>(Bars[0]);
		const auto* HUD = Bar->Model();
		Test->TestEqual(TEXT("Battle widget"), Bar->GetClass()->GetName(), FString(TEXT("WBP_BattleHUD_C")));
		Test->TestTrue(TEXT("Local seat HUD"), HUD && HUD->Seat == 0 && HUD->Civilization == Match->Seats[0].CivilizationId
			&& HUD->Resources.Contains(TEXT("庭晶")) && !HUD->Special.IsEmpty());
	}
	Test->TestEqual(TEXT("Selected civilization"), Match->Seats[0].CivilizationId, FName(TEXT("EMR")));
	Test->TestEqual(TEXT("Selected spawn survives travel"), int32(Match->Seats[0].SpawnIndex), Count - 1);
	Test->TestEqual(TEXT("Bay graph only in Bay"), World->GetSubsystem<URealmNavigationSubsystem>()->Bay() != nullptr, Map == TEXT("BAY"));
	TMap<FVector, int32> Deposits;
	for (TActorIterator<ARealmDeposit> It(World); It; ++It)
	{
		Deposits.Add(It->GetActorLocation(), It->Remaining);
	}
	Test->TestEqual(TEXT("Active deposits"), Deposits.Num(), 2 * Count + Sites.RichMines.Num());
	for (const auto& Seat : Match->Seats)
	{
		const int32 I = Seat.SpawnIndex;
		Test->TestEqual(TEXT("Difficulty survives level travel"), int32(Seat.Difficulty), Seat.SeatId == 0 ? 1 : (Count - 2) % 3);
		const auto* Core = Registry->Find(Harvest->GetCore(Seat.SeatId));
		Test->TestTrue(TEXT("Correct core location"), Core && Core->GetActorLocation().Equals(Sites.Starts[I], 1.));
		const auto* Economy = Harvest->GetEconomy(Seat.SeatId);
		Test->TestTrue(TEXT("Same starting balance before income"), Economy && Economy->GetBalance() - Economy->GetIncome() == 2000);
		for (const TCHAR* Kind : {TEXT("_B01"), TEXT("_B02"), TEXT("_U02")})
		{
			const FName Type(*(Seat.CivilizationId.ToString() + Kind));
			int32 Matches = 0;
			for (uint32 Entity : Registry->OwnedIds(Seat.SeatId))
			{
				Matches += Registry->Find(Entity)->GetDefinitionId() == Type;
			}
			Test->TestEqual(*Type.ToString(), Matches, 1);
		}
		Test->TestEqual(TEXT("Two workers"), Harvest->GetWorkers(Seat.SeatId).Num(), 2);
		Test->TestTrue(TEXT("Woodland at expansion approach"), Civ->InWoodland(Sites.Woodlands[I].Center, 0));
		Test->TestEqual(TEXT("Near deposit"), Deposits.FindRef(Sites.NearMines[I]), 12000);
		Test->TestEqual(TEXT("Expansion deposit"), Deposits.FindRef(Sites.Expansions[I]), 9000);
		auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		const FIntPoint Home = FRealmPlacement::Snap(Sites.Starts[I]);
		const FName Barracks(*(Seat.CivilizationId.ToString() + TEXT("_B03")));
		for (int32 Side : {-1, 1})
		{
			const FIntPoint Bend = Home + FIntPoint(Side > 0 ? 14 : -13, Home.Y > 0 ? -6 : 6);
			Test->TestTrue(TEXT("Keep both turns clear"), Rules.Check(Seat.SeatId, Barracks, Bend) == ERealmPlacementResult::ProtectedRoad);
			const auto Result = Rules.Check(Seat.SeatId, Barracks, Home + FIntPoint(Side * 8, 0));
			Test->TestTrue(*FString::Printf(TEXT("%s exit %d side %d result %d"), *Id, I, Side, int32(Result)),
				Result == ERealmPlacementResult::ProtectedExit);
		}
		const auto Inland = Home + FIntPoint(-7, Home.Y > 0 ? 7 : -7);
		Test->TestTrue(*FString::Printf(TEXT("%s spawn %d can build inland after both turns are rejected"), *Id, I),
			Rules.Check(Seat.SeatId, Barracks, Inland) == ERealmPlacementResult::Allowed);
		if (Count == 5 && I == 0)
		{
			Test->TestTrue(TEXT("Salt flats riverward retry overlaps the quay"),
				Rules.Check(Seat.SeatId, Barracks, Home + FIntPoint(-7, -7)) == ERealmPlacementResult::ProtectedRoad);
		}
		if (Seat.SeatId == 0)
		{
			const auto* Previous = Rules.Current(0);
			const FIntPoint Edge = Home + FIntPoint(-8, 2);
			Test->TestTrue(TEXT("Footprint touches exit even with anchor outside"),
				!Previous && Rules.Check(0, Barracks, Edge) == ERealmPlacementResult::ProtectedExit
				&& Rules.Begin(0, Barracks, Edge) == ERealmPlacementResult::ProtectedExit && !Rules.Current(0));
			Test->TestTrue(TEXT("Unloading approach stays open"),
				Rules.Check(0, Barracks, Home + FIntPoint(0, 13)) == ERealmPlacementResult::ProtectedExit);
			Test->TestTrue(*FString::Printf(TEXT("%s retains space for barracks"), *Id),
				Rules.Check(0, Barracks, Home + FIntPoint(-7, -7)) == ERealmPlacementResult::Allowed);
		}
	}
	for (const auto& Mine : Sites.RichMines)
	{
		Test->TestEqual(TEXT("Rich deposit"), Deposits.FindRef(Mine), 18000);
	}
	Test->AddInfo(FString::Printf(TEXT("Battlefield %s cores=%d deposits=%d"), *Id, State->AliveCount(), Deposits.Num()));
	FString Prefix;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmStartShot="), Prefix))
	{
		FScreenshotRequest::RequestScreenshot(Prefix + Id + TEXT(".png"), true, false);
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCheckSidebar, FAutomationTestBase*, Test, int32, Phase);

bool FCheckSidebar::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	TArray<UUserWidget*> Bars;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Bars, URealmBuildPreview::StaticClass(), true);
	if (!Test->TestTrue(TEXT("Sidebar in battle"), Player && Bars.Num() == 1 && Player->GetProduction()))
	{
		return true;
	}
	auto Click = [&](FName Tag)
	{
		return ClickRosterButton(Bars[0]->GetCachedWidget().ToSharedRef(), Tag);
	};
	const auto* Mode = World->GetAuthGameMode<ARealmGameMode>();
	const uint32 Core = Mode->FindComponentByClass<URealmHarvestComponent>()->GetCore(0);
	const auto& Jobs = Player->GetProduction()->GetJobs(Core);
	FString Prefix;
	auto Shot = [&](const TCHAR* Name)
	{
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmStartShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + Name + TEXT(".png"), true, false);
		}
	};
	switch (Phase)
	{
	case 0:
		Test->TestFalse(TEXT("Research locked by missing workshop and spring"), Click(TEXT("EMR_B06")));
		Test->TestTrue(TEXT("Defense page"), Click(TEXT("TabDefense")));
		break;
	case 1:
		Test->TestFalse(TEXT("Tower requires workshop"), Click(TEXT("EMR_B05")));
		Test->TestTrue(TEXT("Air page"), Click(TEXT("TabAir")));
		break;
	case 2:
		Test->TestFalse(TEXT("Age one cannot train aircraft"), Click(TEXT("EMR_U10")));
		Test->TestTrue(TEXT("Research page"), Click(TEXT("TabResearch")));
		break;
	case 3:
		Test->TestFalse(TEXT("Missing laboratory"), Click(TEXT("Age2")));
		Shot(TEXT("research"));
		break;
	case 4:
		Test->TestTrue(TEXT("Special page"), Click(TEXT("TabSpecial")));
		break;
	case 5:
		Test->TestFalse(TEXT("Missing ultimate site"), Click(TEXT("EMR_A17")));
		Test->TestTrue(TEXT("Ground page"), Click(TEXT("TabGround")));
		break;
	case 6:
		Test->TestFalse(TEXT("Other tabs hidden"), Click(TEXT("EMR_B03")));
		Test->TestTrue(TEXT("Train scout without selecting core"), Jobs.IsEmpty() && Click(TEXT("EMR_U02")));
		break;
	case 7:
		Test->TestTrue(TEXT("Correct queue and unchanged selection"), Jobs.Num() == 1 && Jobs[0].Definition == TEXT("EMR_U02")
			&& Player->GetSelectedIds().IsEmpty());
		Shot(TEXT("ground"));
		break;
	case 8:
		Test->TestTrue(TEXT("Inspect producer"), Click(TEXT("LastQueue")) && Player->GetSelectedIds() == TArray<uint32>{Core});
		break;
	case 9:
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Bars, URealmProductionBar::StaticClass(), true);
		Test->TestTrue(TEXT("Cancel from producer"), Bars.Num() == 1 && Click(NAME_None));
		break;
	case 10:
		Test->TestTrue(TEXT("No stale queue"), Jobs.IsEmpty() && !Click(TEXT("LastQueue")));
		Test->TestTrue(TEXT("Return to base"), Click(TEXT("TabBase")));
		break;
	case 11:
	{
		int32 Width, Height;
		Player->GetViewportSize(Width, Height);
		Player->SelectScreen({0,0}, FVector2D(Width, Height), false, false);
		Test->TestEqual(TEXT("Five starting entities"), Player->GetSelectionCount(), 5);
		Player->UseGroup(2, true, 1.);
		break;
	}
	case 12:
		Shot(TEXT("mixed"));
		break;
	case 13:
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Bars, URealmPracticeBar::StaticClass(), true);
		Test->TestTrue(TEXT("Filter workers"), Bars.Num() == 1 && Click(TEXT("EMR_U01")));
		Test->TestEqual(TEXT("Two workers selected"), Player->GetSelectionCount(), 2);
		break;
	case 14:
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Bars, URealmPracticeBar::StaticClass(), true);
		Test->TestTrue(TEXT("Filtered commands"), Bars.Num() == 1 && !Click(TEXT("EMR_U02"))
			&& Click(TEXT("GroupGuard")) && Click(TEXT("GroupStop")) && Click(TEXT("GroupAttack"))
			&& Player->GetSelectionMessage().Contains(TEXT("点选攻击移动位置")));
		Shot(TEXT("workers"));
		break;
	case 15:
		Player->UseGroup(2, false, 3.);
		Test->TestEqual(TEXT("Stored group preserved"), Player->GetSelectionCount(), 5);
		break;
	case 16:
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Bars, URealmPracticeBar::StaticClass(), true);
		Test->TestTrue(TEXT("Pick core from mixed group"), Bars.Num() == 1 && Click(TEXT("EMR_B01"))
			&& Player->GetSelectedIds() == TArray<uint32>{Core});
		break;
	case 17:
		Test->TestTrue(TEXT("Choose building"), Click(TEXT("EMR_B03")) && Player->BlueprintId == TEXT("EMR_B03"));
		break;
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND(FLeaveBattlefield);

bool FLeaveBattlefield::Update()
{
	UGameplayStatics::OpenLevel(AutomationCommon::GetAnyGameWorld(), TEXT("/Game/Maps/L_Boot"));
	return true;
}

bool FRealmBattlefieldTravelTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	const FString Map = TEXT("BAY");
	for (int32 Count = 2; Count <= 5; ++Count)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.2f));
		ADD_LATENT_AUTOMATION_COMMAND(FOpenBattlefield(this, Map, Count));
		if (Count == 5)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.45f));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FStartBattlefield(this));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
		ADD_LATENT_AUTOMATION_COMMAND(FCheckBattlefield(this, Map, Count));
		FString ShotPrefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmStartShot="), ShotPrefix))
		{
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.45f));
		}
		if (Count == 5)
		{
			for (int32 I = 0; I < 18; ++I)
			{
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.3f));
				ADD_LATENT_AUTOMATION_COMMAND(FCheckSidebar(this, I));
			}
		}
		ADD_LATENT_AUTOMATION_COMMAND(FLeaveBattlefield());
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCameraInputTest, "GardenOfRealms.Settings.CameraFocus",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckRealmCameraInput, FAutomationTestBase*, Test);

bool FCheckRealmCameraInput::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Pawn = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	if (!Test->TestNotNull(TEXT("Local battle camera"), Pawn))
	{
		return true;
	}
	auto& Slate = FSlateApplication::Get();
	const auto Viewport = World->GetGameViewport()->GetGameViewportWidget();
	auto Focus = [&]()
	{
		Slate.SetKeyboardFocus(Viewport, EFocusCause::SetDirectly);
		Test->TestTrue(TEXT("Battle viewport has focus"), Pawn->HasViewportFocus());
	};
	Focus();
	auto* Settings = World->GetGameInstance()->GetSubsystem<URealmUserSettings>();
	const auto Original = Settings->Options;
	auto& Local = Settings->Options;
	Local = FRealmLocalOptions();
	Local.bEdgeScroll = false;
	int32 Width, Height;
	Player->GetViewportSize(Width, Height);
	Player->SelectScreen({0,0}, FVector2D(Width, Height), false, false);
	Test->TestTrue(TEXT("Selection active"), Player->GetSelectionCount() > 0);
	Pawn->SetViewWidth(100.f);
	Pawn->FocusGround(FVector::ZeroVector);
	auto Pan = [&](FVector2D Direction)
	{
		const FVector Before = Pawn->GetActorLocation();
		Pawn->MoveView(Direction);
		Pawn->Tick(.1f);
		return Pawn->GetActorLocation() - Before;
	};
	for (int32 Speed : {50, 100, 200})
	{
		Local.CameraPercent = Speed;
		const FVector Delta = Pan({1., 0.});
		Test->TestTrue(TEXT("Speed scales camera travel"), Delta.Equals(FVector(6.5 * Speed,0,0), .01));
		Test->AddInfo(FString::Printf(TEXT("Camera %d percent %.2f cm"), Speed, Delta.X));
	}
	Local.CameraPercent = 100;
	Test->TestTrue(TEXT("A and S reserved for orders"), Pan({0.,-1.}).IsNearlyZero() && Pan({-1.,0.}).IsNearlyZero());
	Settings->TryBind(TEXT("AttackMove"), EKeys::R);
	Settings->TryBind(TEXT("Stop"), EKeys::F);
	Test->TestTrue(TEXT("Freed A and S pan"), Pan({0.,-1.}).Equals(FVector(0,-650,0), .01)
		&& Pan({-1.,0.}).Equals(FVector(-650,0,0), .01));
	const auto Center = Pawn->GetActorLocation();
	const auto Extent = Pawn->GetViewExtent();
	Slate.ClearKeyboardFocus();
	Test->TestFalse(TEXT("Focus lost"), Pawn->HasViewportFocus());
	Pawn->Zoom(FInputActionValue(1.f));
	Test->TestTrue(TEXT("No scroll or zoom while unfocused"), Pan({1.,0.}).IsNearlyZero() && Pawn->GetViewExtent().Equals(Extent));
	Pawn->MoveView({1.,0.});
	Focus();
	Pawn->Tick(.1f);
	Test->TestTrue(TEXT("Ignore input delivered before refocus"), Pawn->GetActorLocation().Equals(Center, .01));
	Pawn->FocusGround(Center);
	Pawn->MoveView({0.,1.});
	Player->FlushPressedKeys();
	Pawn->Tick(.1f);
	Test->TestTrue(TEXT("Flush discards buffered pan"), Pawn->GetActorLocation().Equals(Center, .01));
	Pawn->FocusGround(Center);
	Pawn->MoveView({1.,0.});
	Player->OpenBattleMenu();
	TArray<UUserWidget*> Menus;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Menus, URealmPause::StaticClass(), true);
	if (Test->TestEqual(TEXT("One pause menu"), Menus.Num(), 1))
	{
		Test->TestFalse(TEXT("Pause takes focus"), Pawn->HasViewportFocus());
		Pawn->MoveView({0.,1.});
		Pawn->Zoom(FInputActionValue(1.f));
		CastChecked<URealmPause>(Menus[0])->Resume();
		Pawn->Tick(.1f);
		Test->TestTrue(TEXT("Resume without drift"), Pawn->HasViewportFocus() && Pawn->GetActorLocation().Equals(Center, .01)
			&& Pawn->GetViewExtent().Equals(Extent));
		Test->TestTrue(TEXT("Fresh input works"), Pan({1.,0.}).Equals(FVector(650,0,0), .01));
	}
	auto EdgePan = [&](FVector2D Cursor, bool bOverMap = false)
	{
		const auto Before = Pawn->GetActorLocation();
		Pawn->PanView(FVector2D::ZeroVector, {Width, Height}, Cursor, bOverMap, .1f);
		return Pawn->GetActorLocation() - Before;
	};
	const FVector2D Left(0., Height * .5);
	Test->TestTrue(TEXT("Disabled edges stay still"), EdgePan(Left).IsNearlyZero());
	Local.bEdgeScroll = true;
	Test->TestTrue(TEXT("Left edge pans west"), EdgePan(Left).Equals(FVector(0,-650,0), .01));
	Test->TestTrue(TEXT("Map and outside do not scroll"), EdgePan(Left, true).IsNearlyZero()
		&& EdgePan({-1., 1.}).IsNearlyZero() && EdgePan({double(Width),1.}).IsNearlyZero());
	Test->TestTrue(TEXT("Corner speed normalized"), FMath::IsNearlyEqual(EdgePan({1.,1.}).Size(), 650., .01));
	Local.bEdgeScroll = false;
	if (FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")) && Slate.IsActive())
	{
		const auto Before = Pawn->GetActorLocation();
		Pawn->MoveView({1.,0.});
		Slate.OnApplicationActivationChanged(false);
		Test->TestFalse(TEXT("Application deactivated"), Pawn->HasViewportFocus());
		Pawn->Zoom(FInputActionValue(1.f));
		Slate.OnApplicationActivationChanged(true);
		Focus();
		Pawn->Tick(.1f);
		Test->TestTrue(TEXT("No pending motion across app activation"), Pawn->GetActorLocation().Equals(Before, .01)
			&& Pawn->GetViewExtent().Equals(Extent));
		Test->AddInfo(TEXT("Slate activation cycle checked"));
	}
	Local = Original;
	return true;
}

bool FRealmCameraInputTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FOpenBattlefield(this, TEXT("BAY"), 5));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattlefield(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_BAY")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckRealmCameraInput(this));
	ADD_LATENT_AUTOMATION_COMMAND(FLeaveBattlefield());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBattleTipsTest, "GardenOfRealms.Settings.BattleTips",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCheckRealmTips, FAutomationTestBase*, Test, int32, Phase);

bool FCheckRealmTips::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	TArray<UUserWidget*> Panels;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmPracticeBar::StaticClass(), true);
	if (!Test->TestEqual(TEXT("One active battle HUD"), Panels.Num(), 1))
	{
		return true;
	}
	const auto Root = Panels[0]->GetCachedWidget().ToSharedRef();
	const auto& Options = URealmUserSettings::For(World);
	const bool bIsolated = FPaths::GetCleanFilename(URealmUserSettings::LocalPath()).StartsWith(TEXT("OptionsTest-"));
	const bool bRestart = FParse::Param(FCommandLine::Get(), TEXT("RealmReadTips"));
	auto Commands = [&](auto&& Self, const TSharedRef<SWidget>& Widget) -> FString
	{
		if (!Widget->GetVisibility().IsVisible())
		{
			return {};
		}
		if (Widget->GetTag() == TEXT("TipCommands") && Widget->GetType() == TEXT("STextBlock"))
		{
			return StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString();
		}
		auto* Children = Widget->GetChildren();
		for (int32 I = 0; Children && I < Children->Num(); ++I)
		{
			const auto Value = Self(Self, Children->GetChildAt(I));
			if (!Value.IsEmpty())
			{
				return Value;
			}
		}
		return {};
	};
	auto Click = [&](UClass* Type, FName Tag)
	{
		TArray<UUserWidget*> All;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, All, Type, true);
		Test->TestTrue(Tag.ToString(), All.Num() == 1 && ClickRosterButton(All[0]->GetCachedWidget().ToSharedRef(), Tag));
	};
	if (Phase == 0)
	{
		FString Prefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmTipsShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + TEXT("-tips.png"), true, false);
		}
		Test->TestTrue(TEXT("Visibility matches local setting"), Commands(Commands, Root).IsEmpty() != Options.bShowTips);
		if (bIsolated && bRestart)
		{
			Test->TestFalse(TEXT("Restart remembers dismissal"), Options.bShowTips);
		}
	}
	else if (!bIsolated)
	{
		return true;
	}
	else if (Phase == 1 && !bRestart)
	{
		Test->TestTrue(TEXT("Hints enabled on first launch"), Options.bShowTips);
		Test->TestTrue(TEXT("Initial hints use defaults"), Commands(Commands, Root).Contains(TEXT("A 攻击移动")));
		Test->TestTrue(TEXT("Dismiss tips from live HUD"), ClickRosterButton(Root, TEXT("DismissTips")));
		Test->TestFalse(TEXT("Dismissal changes preference"), Options.bShowTips);
	}
	else if (Phase == 2 || Phase == 1)
	{
		Test->TestTrue(TEXT("Tips stay hidden"), Commands(Commands, Root).IsEmpty());
		Test->TestFalse(TEXT("Hidden tips do not receive clicks"), ClickRosterButton(Root, TEXT("DismissTips")));
		if (Phase == 2 && bRestart)
		{
			CastChecked<ARealmPlayerController>(World->GetFirstPlayerController())->OpenBattleMenu();
		}
	}
	else if (Phase == 3)
	{
		Click(URealmPause::StaticClass(), TEXT("BattleOptions"));
	}
	else if (Phase == 4)
	{
		Click(URealmOptions::StaticClass(), TEXT("ShowTips"));
		Click(URealmOptions::StaticClass(), TEXT("AttackMove"));
		TArray<UUserWidget*> All;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, All, URealmOptions::StaticClass(), true);
		if (All.Num() == 1)
		{
			CastChecked<URealmOptions>(All[0])->HandleKey(EKeys::R);
		}
		Click(URealmOptions::StaticClass(), TEXT("Apply"));
	}
	else if (Phase == 5)
	{
		Click(URealmPause::StaticClass(), TEXT("Resume"));
	}
	else
	{
		Test->TestTrue(TEXT("Reenabled hints use new binding"), Options.bShowTips
			&& Commands(Commands, Root).Contains(TEXT("R 攻击移动")));
		FString Prefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmTipsShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + TEXT("-rebound.png"), true, false);
		}
	}
	return true;
}

bool FRealmBattleTipsTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FOpenBattlefield(this, TEXT("BAY"), 5));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattlefield(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_BAY")));
	const int32 Steps = FParse::Param(FCommandLine::Get(), TEXT("RealmReadTips")) ? 7 : 3;
	for (int32 Phase = 0; Phase < Steps; ++Phase)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.45f));
		ADD_LATENT_AUTOMATION_COMMAND(FCheckRealmTips(this, Phase));
	}
	// Give Slate a frame to capture the HUD before travel tears it down.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.45f));
	ADD_LATENT_AUTOMATION_COMMAND(FLeaveBattlefield());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPauseTest, "GardenOfRealms.Settings.PauseBattle",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

struct FRealmPauseSample
{
	int64 Step = 0;
	int32 Cooldown = 0;
	uint32 Orders = 0;
};

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FCheckRealmPause, FAutomationTestBase*, Test, int32, Phase, TSharedPtr<FRealmPauseSample>, Frozen);

bool FCheckRealmPause::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Nav = World ? World->GetSubsystem<URealmNavigationSubsystem>() : nullptr;
	if (!Player || !Nav || !Nav->Bay())
	{
		if (Phase <= 1)
		{
			Test->AddError(TEXT("Esc must keep the offline match open"));
		}
		return true;
	}
	auto FindPanel = [World](const TCHAR* Class) -> UUserWidget*
	{
		TArray<UUserWidget*> All;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, All, UUserWidget::StaticClass(), true);
		for (auto* Panel : All)
		{
			if (Panel->GetClass()->GetName() == Class)
			{
				return Panel;
			}
		}
		return nullptr;
	};
	auto Click = [&](UUserWidget* Panel, FName Tag)
	{
		Test->TestTrue(Tag.ToString(), Panel && Panel->GetCachedWidget()
			&& ClickRosterButton(Panel->GetCachedWidget().ToSharedRef(), Tag));
	};
	auto* Menu = FindPanel(TEXT("WBP_Pause_C"));
	auto* Settings = FindPanel(TEXT("WBP_Options_C"));
	auto* Mode = World->GetAuthGameMode<ARealmGameMode>();
	if (!Test->TestNotNull(TEXT("Battle mode"), Mode))
	{
		return true;
	}
	auto Sample = [&]()
	{
		FRealmPauseSample Result;
		Result.Step = Nav->SimulationStep();
		const auto View = Mode->BuildSeatView(0);
		const auto* Scout = View.Own(TEXT("EMR_U02"));
		Result.Cooldown = Scout ? Scout->AbilityCooldown : 0;
		TInlineComponentArray<URealmAIStrategyComponent*> Rivals(Mode);
		Test->TestEqual(TEXT("Four active AI seats"), Rivals.Num(), 4);
		for (auto* AI : Rivals)
		{
			Result.Orders += AI->OrdersIssued();
		}
		return Result;
	};
	if (Phase == 0)
	{
		int32 Width, Height;
		Player->GetViewportSize(Width, Height);
		Player->SelectScreen({0,0}, FVector2D(Width,Height), false, false);
		Player->FocusSelectionType(TEXT("EMR_U02"));
		Test->TestTrue(TEXT("Start a real scan cooldown"), Player->GetSelectionCount() == 1
			&& Player->UseAbility(TEXT("EMR_A02")) == ERealmOrderResult::Accepted);
		Test->TestTrue(TEXT("Running at entry"), Nav->SimulationStep() > 0 && !UGameplayStatics::IsGamePaused(World));
		FInputKeyEventArgs Escape;
		Escape.Key = EKeys::Escape;
		Escape.Event = IE_Pressed;
		Player->InputKey(Escape);
		Escape.Event = IE_Released;
		Player->InputKey(Escape);
	}
	else if (Phase == 1)
	{
		Test->TestTrue(TEXT("Esc pauses offline"), Menu && UGameplayStatics::IsGamePaused(World));
		*Frozen = Sample();
		Test->TestTrue(TEXT("Scan and AI active before pause"), Frozen->Cooldown > 0 && Frozen->Orders > 0);
		FString Prefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmPauseShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + TEXT("-pause.png"), true, false);
		}
	}
	else if (Phase == 2)
	{
		Click(Menu, TEXT("BattleOptions"));
	}
	else if (Phase == 3)
	{
		Test->TestTrue(TEXT("Settings keep world paused"), Settings && UGameplayStatics::IsGamePaused(World));
		Click(Settings, TEXT("Cancel"));
	}
	else if (Phase == 4)
	{
		Test->TestTrue(TEXT("Back to paused match"), Menu && !Settings && UGameplayStatics::IsGamePaused(World));
		const auto During = Sample();
		Test->TestEqual(TEXT("Simulation frozen through settings"), During.Step, Frozen->Step);
		Test->TestEqual(TEXT("AI stopped"), During.Orders, Frozen->Orders);
		Test->TestEqual(TEXT("Cooldown stopped"), During.Cooldown, Frozen->Cooldown);
		Click(Menu, TEXT("Resume"));
	}
	else if (Phase == 5)
	{
		const auto After = Sample();
		Test->TestTrue(TEXT("Simulation resumes"), !Menu && !UGameplayStatics::IsGamePaused(World) && After.Step > Frozen->Step);
		Test->TestTrue(TEXT("Cooldown resumes"), After.Cooldown > 0 && After.Cooldown < Frozen->Cooldown);
		Test->AddInfo(FString::Printf(TEXT("Pause step %lld -> %lld cooldown %d -> %d AI orders %u -> %u"),
			Frozen->Step, After.Step, Frozen->Cooldown, After.Cooldown, Frozen->Orders, After.Orders));
		Click(FindPanel(TEXT("WBP_BattleHUD_C")), TEXT("BattleMenu"));
	}
	else
	{
		Test->TestTrue(TEXT("Button also pauses"), Menu && UGameplayStatics::IsGamePaused(World));
		Click(Menu, TEXT("Resume"));
	}
	return true;
}

bool FRealmPauseTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FOpenBattlefield(this, TEXT("BAY"), 5));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattlefield(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_BAY")));
	auto Frozen = MakeShared<FRealmPauseSample>();
	for (int32 Phase = 0; Phase <= 6; ++Phase)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Phase == 0 ? 1.5f : .5f));
		ADD_LATENT_AUTOMATION_COMMAND(FCheckRealmPause(this, Phase, Frozen));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FLeaveBattlefield());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveMenuTest, "GardenOfRealms.Save.Menu",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FCheckRealmSavedBattle, FAutomationTestBase*, Test, int32, Phase,
	TSharedPtr<FRealmPauseSample>, Frozen);

bool FCheckRealmSavedBattle::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	if (!Test->TestNotNull(TEXT("Menu world"), World))
	{
		return true;
	}
	auto Click = [&](UClass* Class, FName Tag)
	{
		TArray<UUserWidget*> Panels;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, Class, true);
		return Test->TestTrue(Tag.ToString(), Panels.Num() == 1 && Panels[0]->GetCachedWidget()
			&& ClickRosterButton(Panels[0]->GetCachedWidget().ToSharedRef(), Tag));
	};
	if (Phase == 0)
	{
		if (!Test->TestTrue(TEXT("Use an isolated test slot"), URealmSnapshotService::MenuSlot().StartsWith(TEXT("RealmOffline_"))))
		{
			return true;
		}
		Click(URealmPause::StaticClass(), TEXT("SaveOffline"));
		FString Prefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmSaveShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + TEXT("-confirmation.png"), true, false);
		}
		Test->TestTrue(TEXT("Saving keeps battle frozen"), UGameplayStatics::IsGamePaused(World)
			&& World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep() == Frozen->Step);
	}
	else if (Phase == 1)
	{
		const FString Name = URealmSnapshotService::MenuSlot();
		if (!Name.StartsWith(TEXT("RealmOffline_")))
		{
			return true;
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("RealmBrokenSave")))
		{
			Click(URealmPause::StaticClass(), TEXT("SaveOffline"));
			FRealmOfflineSnapshot Backup;
			FText Error;
			Test->TestTrue(TEXT("Damage only the isolated main file after preserving a valid generation"),
				FRealmSaveGame::Read(Name, Backup, Error, true) && Backup.Step == Frozen->Step
				&& UGameplayStatics::SaveDataToSlot({1, 2, 3}, Name, 0));
		}
		Click(URealmPause::StaticClass(), TEXT("LeaveBattle"));
	}
	else if (Phase == 2)
	{
		Click(URealmBootMenu::StaticClass(), TEXT("ContinueOffline"));
	}
	else if (Phase == 3 || Phase == 5)
	{
		TArray<UUserWidget*> Panels;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, UUserWidget::StaticClass(), true);
		auto** Found = Panels.FindByPredicate([](const auto* Panel)
		{
			return Panel->GetClass()->GetName() == TEXT("WBP_SaveSlots_C");
		});
		if (!Test->TestTrue(TEXT("Save slots panel"), Found && (*Found)->GetCachedWidget()))
		{
			return true;
		}
		const auto Root = (*Found)->GetCachedWidget().ToSharedRef();
		const bool bDamaged = FParse::Param(FCommandLine::Get(), TEXT("RealmBrokenSave"));
		if (Phase == 3)
		{
			Test->TestFalse(TEXT("Unavailable slot is disabled"),
				ClickRosterButton(Root, bDamaged ? TEXT("LoadCurrent") : TEXT("LoadPrevious")));
			Test->TestTrue(TEXT("Cancel without loading"), ClickRosterButton(Root, TEXT("CancelLoad")));
		}
		else
		{
			Test->TestTrue(TEXT("Choose a readable generation"),
				ClickRosterButton(Root, bDamaged ? TEXT("LoadPrevious") : TEXT("LoadCurrent")));
		}
	}
	else if (Phase == 4)
	{
		Click(URealmBootMenu::StaticClass(), TEXT("ContinueOffline"));
		FString Prefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmSaveShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + TEXT("-slots.png"), true, false);
		}
	}
	else
	{
		const auto Slot = URealmSnapshotService::MenuSlot();
		if (Slot.StartsWith(TEXT("RealmOffline_")))
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("RealmBrokenSave")))
			{
				TArray<uint8> Original;
				Test->TestTrue(TEXT("Recovery leaves damaged primary intact"),
					UGameplayStatics::LoadDataFromSlot(Original, Slot, 0) && Original == TArray<uint8>{1, 2, 3});
			}
			UGameplayStatics::DeleteGameInSlot(Slot, 0);
			UGameplayStatics::DeleteGameInSlot(Slot + TEXT("_Previous"), 0);
		}
		auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		auto* Mode = World->GetAuthGameMode<ARealmGameMode>();
		if (!Test->TestTrue(TEXT("Continued battle"), Player && Mode && Mode->GetMatchConfig()
			&& Mode->GetMatchConfig()->Seats.Num() == 5))
		{
			return true;
		}
		const int64 Now = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
		const auto View = Mode->BuildSeatView(0);
		const auto* Scout = View.Own(TEXT("EMR_U02"));
		TInlineComponentArray<URealmAIStrategyComponent*> Rivals(Mode);
		uint32 Issued = 0;
		for (auto* Rival : Rivals)
		{
			Issued += Rival->OrdersIssued();
		}
		Test->TestTrue(TEXT("Resume existing clock, scan and AI"), Now > Frozen->Step && Scout
			&& Scout->AbilityCooldown == Frozen->Cooldown - (Now - Frozen->Step)
			&& Rivals.Num() == 4 && Issued >= Frozen->Orders);
		int32 Width, Height;
		Player->GetViewportSize(Width, Height);
		Player->SelectScreen({0,0}, FVector2D(Width,Height), false, false);
		Player->FocusSelectionType(TEXT("EMR_U02"));
		Test->TestTrue(TEXT("First order after loading uses the next sequence"), Player->GetSelectionCount() == 1
			&& Player->CommandAt({Width * .55,Height * .55}, false, false) == ERealmOrderResult::Accepted);
		Test->TestTrue(TEXT("Editor resumes in standalone PIE"), !GIsEditor
			|| (World->WorldType == EWorldType::PIE && World->GetNetMode() == NM_Standalone));
		Test->AddInfo(FString::Printf(TEXT("Save menu step %lld -> %lld scan %d -> %d orders %u -> %u"),
			Frozen->Step, Now, Frozen->Cooldown, Scout ? Scout->AbilityCooldown : -1, Frozen->Orders, Issued));
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FCheckRealmRematch, FAutomationTestBase*, Test, int32, Phase,
	TSharedPtr<FRealmMatchConfig>, Previous);

bool FCheckRealmRematch::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Mode = World ? World->GetAuthGameMode<ARealmGameMode>() : nullptr;
	const auto* State = World ? World->GetGameState<ARealmGameState>() : nullptr;
	if (Phase == 4)
	{
		TArray<UUserWidget*> Menus;
		if (World)
		{
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Menus, URealmBootMenu::StaticClass(), true);
		}
		Test->TestTrue(TEXT("Result exits to main menu"), Menus.Num() == 1);
		return true;
	}
	const auto* Config = Mode ? Mode->GetMatchConfig() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	if (!Test->TestTrue(TEXT("Offline five seats"), Player && Combat && Harvest && State && Config
		&& Config->Seats.Num() == 5 && World->GetNetMode() == NM_Standalone))
	{
		return true;
	}
	if (Phase == 0)
	{
		*Previous = *Config;
		for (uint8 Id = 1; Id < 5; ++Id)
		{
			Test->TestTrue(TEXT("Eliminate rival"), Combat->ScheduleImpact(0, Harvest->GetCore(Id), 100000, State->Step() + Id));
		}
		return true;
	}
	if (Phase == 2)
	{
		Test->TestTrue(TEXT("Fresh round after loading"), !State->IsFinished() && State->AliveCount() == 5
			&& !Player->HasResult() && !Combat->Report(0) && State->Step() > 0 && State->Step() < 36
			&& Config->MapId == Previous->MapId && Config->Seed == Previous->Seed && Previous->Seats.Num() == 5);
		for (int32 I = 0; I < Previous->Seats.Num(); ++I)
		{
			const auto& A = Previous->Seats[I];
			const auto& B = Config->Seats[I];
			Test->TestTrue(TEXT("Keep all seat choices"), A.CivilizationId == B.CivilizationId
				&& A.ControllerKind == B.ControllerKind && A.SpawnIndex == B.SpawnIndex && A.Difficulty == B.Difficulty);
		}
		const auto View = Mode->BuildSeatView(0);
		const auto* Scout = View.Own(TEXT("EMR_U02"));
		Test->TestTrue(TEXT("Fresh scout and wallet"), Scout && Scout->AbilityCooldown == 0
			&& Harvest->GetEconomy(0)->GetBalance() == 2000 + Harvest->GetEconomy(0)->GetIncome());
		for (uint8 Id = 0; Id < 5; ++Id)
		{
			Test->TestTrue(TEXT("Simultaneous core loss"), Combat->ScheduleImpact((Id + 1) % 5,
				Harvest->GetCore(Id), 100000, State->Step() + 1));
		}
		return true;
	}
	TArray<UUserWidget*> Panels;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmResult::StaticClass(), true);
	const auto* Report = Combat->Report(0);
	if (!Test->TestTrue(TEXT("One result with fresh statistics"), Panels.Num() == 1 && Panels[0]->GetCachedWidget()
		&& Player->HasResult() && Report && Report->BuildingsDestroyed == (Phase == 1 ? 4 : 1)
		&& (Phase == 1 ? State->Winner() == 0 : State->Drew(0))))
	{
		return true;
	}
	Test->AddInfo(FString::Printf(TEXT("Result phase %d step %lld destroyed %d"), Phase, State->Step(), Report->BuildingsDestroyed));
	Test->TestTrue(TEXT("Click result action"), ClickRosterButton(Panels[0]->GetCachedWidget().ToSharedRef(),
		Phase == 1 ? TEXT("Rematch") : TEXT("ExitResult")));
	return true;
}

bool FRealmSaveMenuTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	auto Frozen = MakeShared<FRealmPauseSample>();
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FOpenBattlefield(this, TEXT("BAY"), 5));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattlefield(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckRealmPause(this, 0, Frozen));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckRealmPause(this, 1, Frozen));
	for (int32 Phase = 0; Phase < 7; ++Phase)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.9f));
		ADD_LATENT_AUTOMATION_COMMAND(FCheckRealmSavedBattle(this, Phase, Frozen));
	}
	auto Previous = MakeShared<FRealmMatchConfig>();
	for (int32 Phase = 0; Phase <= 4; ++Phase)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
		ADD_LATENT_AUTOMATION_COMMAND(FCheckRealmRematch(this, Phase, Previous));
		if (Phase == 0)
		{
			FString Name;
			if (FParse::Value(FCommandLine::Get(), TEXT("RealmResultShot="), Name))
			{
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.55f));
				ADD_LATENT_AUTOMATION_COMMAND(FExecStringLatentCommand(FString::Printf(TEXT("Shot showui filename=%s"), *Name)));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBattleThemesTest, "GardenOfRealms.UI.BattleThemes",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FOpenRealmTheme, FAutomationTestBase*, Test, FName, Nation);

bool FOpenRealmTheme::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	TArray<UUserWidget*> Panels;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmBootMenu::StaticClass(), true);
	if (!Test->TestEqual(TEXT("One main menu before each match"), Panels.Num(), 1))
	{
		return true;
	}
	CastChecked<URealmBootMenu>(Panels[0])->OpenSetup();
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmMatchSetup::StaticClass(), true);
	if (Test->TestEqual(TEXT("Match setup"), Panels.Num(), 1))
	{
		Test->TestTrue(TEXT("Five seats, fixed starting point"), CastChecked<URealmMatchSetup>(Panels[0])->SelectBattle(TEXT("BAY"), 5, Nation, 4));
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FInspectRealmTheme, FAutomationTestBase*, Test, FName, Nation, int32, Phase);

bool FInspectRealmTheme::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	TArray<UUserWidget*> Panels;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmPracticeBar::StaticClass(), true);
	if (!Test->TestTrue(TEXT("One battle panel"), Player && Panels.Num() == 1))
	{
		return true;
	}
	const auto* Bar = CastChecked<URealmPracticeBar>(Panels[0]);
	const auto* HUD = Bar->Model();
	if (Phase == 0)
	{
		Test->TestTrue(TEXT("Same sky blue first seat"), HUD && HUD->Seat == 0 && HUD->SeatColor.ToFColorSRGB() == FColor(87,185,255));
		TFunction<bool(const TSharedRef<SWidget>&)> HasFrame = [&](const TSharedRef<SWidget>& Widget)
		{
			if (Widget->GetTag() == TEXT("RealmCivilizationFrame") && Widget->GetVisibility().IsVisible()
				&& Widget->GetCachedGeometry().GetLocalSize().X > 100.)
			{
				return true;
			}
			auto* Children = Widget->GetChildren();
			for (int32 I = 0; Children && I < Children->Num(); ++I)
			{
				if (HasFrame(Children->GetChildAt(I)))
				{
					return true;
				}
			}
			return false;
		};
		Test->TestTrue(TEXT("Visible faction frame"), HasFrame(Bar->GetCachedWidget().ToSharedRef()));
		Test->TestTrue(TEXT("Faction from setup"), HUD && HUD->Civilization == Nation && !HUD->Special.IsEmpty()
			&& HUD->Nation == URealmMatchSetup::FactionTitle(Nation));
		int32 Width, Height;
		Player->GetViewportSize(Width, Height);
		Player->SelectScreen({0,0}, FVector2D(Width,Height), false, false);
		Player->UseGroup(1, true, 1.);
	}
	else if (Phase == 1)
	{
		Test->TestEqual(TEXT("All five starting pieces"), Player->GetSelectionCount(), 5);
		FString Prefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmThemeShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + TEXT("-") + Nation.ToString() + TEXT(".png"), true, false);
		}
	}
	else
	{
		const auto Root = Bar->GetCachedWidget().ToSharedRef();
		Test->TestTrue(TEXT("Same three commands in each civilization"), ClickRosterButton(Root, TEXT("GroupGuard"))
			&& ClickRosterButton(Root, TEXT("GroupStop")) && ClickRosterButton(Root, TEXT("GroupAttack"))
			&& Player->GetSelectionMessage().Contains(TEXT("点选攻击移动位置")));
		Test->TestTrue(TEXT("Correct worker type"), ClickRosterButton(Root, FName(*(Nation.ToString() + TEXT("_U01"))))
			&& Player->GetSelectionCount() == 2);
		Player->UseGroup(1, false, 3.);
		Test->TestEqual(TEXT("Group retained"), Player->GetSelectionCount(), 5);
		auto Tap = [Player](FKey Key)
		{
			FInputKeyEventArgs Event;
			Event.Key = Key;
			Event.Event = IE_Pressed;
			Event.AmountDepressed = 1.f;
			const bool bHandled = Player->InputKey(Event);
			Event.Event = IE_Released;
			Event.AmountDepressed = 0.f;
			Player->InputKey(Event);
			return bHandled;
		};
		const auto& Keys = URealmUserSettings::For(World);
		for (const FKey& Key : {Keys.Stop, Keys.Guard})
		{
			Test->TestTrue(TEXT("Bound key starts attack move"), Tap(Keys.AttackMove)
				&& Player->GetSelectionMessage().Contains(TEXT("点选攻击移动位置")));
			const TCHAR* Expected = Key == Keys.Stop ? TEXT("停止") : TEXT("原地警戒");
			Test->TestTrue(TEXT("Stop and guard have distinct confirmations"), Tap(Key)
				&& Player->GetSelectionMessage().Contains(Expected));
		}
		Player->FocusSelectionType(FName(*(Nation.ToString() + TEXT("_U01"))));
		Test->TestTrue(TEXT("Number recalls the group"), Player->GetSelectionCount() == 2
			&& Tap(EKeys::One) && Player->GetSelectionCount() == 5);
		Test->AddInfo(FString::Printf(TEXT("Theme %s checked"), *Nation.ToString()));
	}
	return true;
}

bool FRealmBattleThemesTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	for (FName Nation : {FName(TEXT("FED")), FName(TEXT("ARC")), FName(TEXT("TAI")), FName(TEXT("EMR")), FName(TEXT("NGT"))})
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.25f));
		ADD_LATENT_AUTOMATION_COMMAND(FOpenRealmTheme(this, Nation));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.25f));
		ADD_LATENT_AUTOMATION_COMMAND(FStartBattlefield(this));
		for (int32 Phase = 0; Phase < 3; ++Phase)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.55f));
			ADD_LATENT_AUTOMATION_COMMAND(FInspectRealmTheme(this, Nation, Phase));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FLeaveBattlefield());
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	}
	return true;
}

#endif
