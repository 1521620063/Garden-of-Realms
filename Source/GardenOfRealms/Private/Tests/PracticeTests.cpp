#if WITH_DEV_AUTOMATION_TESTS

#include "Commands/RealmPlayerController.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmBuilding.h"
#include "Core/RealmGameState.h"
#include "Core/RealmMatchTravel.h"
#include "Core/RealmLayout.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Camera/RealmCameraPawn.h"
#include "Units/RealmUnit.h"
#include "Combat/RealmCombatComponent.h"
#include "Buildings/RealmProductionComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/UserWidget.h"
#include "Core/RealmEntity.h"
#include "Commands/RealmOrderRouter.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Economy/RealmHarvestComponent.h"
#include "Economy/RealmEconomyComponent.h"
#include "GameFramework/GameModeBase.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPracticeTest, "GardenOfRealms.Selection.PracticeMap",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckPracticeSelection, FAutomationTestBase*, Test);

bool FCheckPracticeSelection::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	if (!Test->TestNotNull(TEXT("Practice controller"), Player))
	{
		return true;
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	Test->TestEqual(TEXT("Visible actors"), Registry->VisibleIds(0).Num(), 22);
	int32 W, H;
	Player->GetViewportSize(W, H);
	Test->TestTrue(TEXT("Viewport"), W > 0 && H > 0);
	Player->SelectScreen(FVector2D::ZeroVector, FVector2D(W, H), false, false);
	Test->TestEqual(TEXT("Mixed group"), Player->GetSelectionCount(), 20);
	Player->UseGroup(1, true, 1.);
	Player->SelectScreen({2,2}, {2,2}, false, false);
	Test->TestEqual(TEXT("Ground clears selection"), Player->GetSelectionCount(), 0);
	Player->UseGroup(1, false, 2.);
	Test->TestEqual(TEXT("Recall"), Player->GetSelectionCount(), 20);
	const FVector2D First(W * .47, H * .84);
	const FVector2D Second(W * .68, H * .79);
	Test->TestTrue(TEXT("Move"), Player->CommandAt(First, false, false) == ERealmOrderResult::Accepted);
	Test->TestTrue(TEXT("Shift attack move"), Player->CommandAt(Second, true, true) == ERealmOrderResult::Accepted);
	Test->TestEqual(TEXT("Two pending destinations"), Player->GetWaypoints().Num(), 3);
	FString Screenshot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmPracticeShot="), Screenshot))
	{
		FScreenshotRequest::RequestScreenshot(Screenshot, true, false);
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice);

bool FReturnFromRealmPractice::Update()
{
	UGameplayStatics::OpenLevel(AutomationCommon::GetAnyGameWorld(), TEXT("/Game/Maps/L_Boot"));
	return true;
}

bool FRealmPracticeTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Practice")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckPracticeSelection(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNavigationMapTest, "GardenOfRealms.Navigation.PracticeBridge",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckRealmBridge, FAutomationTestBase*, Test);

bool FCheckRealmBridge::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	if (!Test->TestNotNull(TEXT("Practice controller"), Player))
	{
		return true;
	}
	int32 Width, Height;
	Player->GetViewportSize(Width, Height);
	Player->SelectScreen({0., 0.}, FVector2D(Width, Height), false, false);
	Test->TestEqual(TEXT("Twenty selected"), Player->GetSelectionCount(), 20);
	FVector2D Pixel;
	Player->ProjectWorldLocationToScreen(FVector(0., 6100., 0.), Pixel);
	Test->TestTrue(TEXT("Far bank"), Player->CommandAt(Pixel, false, false) == ERealmOrderResult::Accepted);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	for (int32 I = 0; I < 280; ++I)
	{
		Nav->Step();
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	int32 Deck = 0, Lower = 0;
	for (uint32 Id : Player->GetSelectedIds())
	{
		const FVector Point = Registry->Find(Id)->GetActorLocation();
		Deck += Point.Z > 700.;
		Lower += Nav->GetLayer(Id) == 1;
	}
	Test->TestTrue(TEXT("Both roads occupied"), Deck > 0 && Lower > 0);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND(FCaptureRealmBridge);

bool FCaptureRealmBridge::Update()
{
	FString Screenshot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmNavShot="), Screenshot))
	{
		FScreenshotRequest::RequestScreenshot(Screenshot, true, false);
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckRealmArrival, FAutomationTestBase*, Test);

bool FCheckRealmArrival::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Router = World->GetSubsystem<URealmOrderRouter>();
	for (int32 I = 0; I < 1000 && !Router->ActiveIds().IsEmpty(); ++I)
	{
		Nav->Step();
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	int32 Arrived = 0;
	for (uint32 Id : Registry->VisibleIds(0))
	{
		Arrived += Registry->Find(Id)->GetActorLocation().Y > 5400. && Router->GetQueue(Id).IsEmpty();
	}
	Test->TestEqual(TEXT("Arrived in map"), Arrived, 20);
	return true;
}

bool FRealmNavigationMapTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_NavTest")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckRealmBridge(this));
	// Let scene transforms and temporal rendering settle after the accelerated march.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureRealmBridge());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckRealmArrival(this));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHarvestMapTest, "GardenOfRealms.Economy.PracticeQuarry",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FDispatchRealmTrucks, FAutomationTestBase*, Test);

bool FDispatchRealmTrucks::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	if (!Test->TestNotNull(TEXT("Quarry controller"), Player))
	{
		return true;
	}
	const auto* Harvest = World->GetAuthGameMode()->FindComponentByClass<URealmHarvestComponent>();
	if (!Test->TestNotNull(TEXT("Seat"), Harvest) || !Test->TestNotNull(TEXT("Wallet"), Harvest->GetEconomy(0)))
	{
		return true;
	}
	int32 Width, Height;
	Player->GetViewportSize(Width, Height);
	Player->SelectScreen({0.,0.}, FVector2D(Width, Height), false, false);
	Test->TestEqual(TEXT("Five owned actors"), Player->GetSelectionCount(), 5);
	FVector2D Pixel;
	Player->ProjectWorldLocationToScreen(FVector(0., 500., 0.), Pixel);
	Test->TestTrue(TEXT("Mixed selection dispatch"), Player->CommandAt(Pixel, false, false) == ERealmOrderResult::Accepted);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int32 Before = Harvest->GetEconomy(0)->GetBalance();
	for (int32 I = 0; I < 200; ++I)
	{
		Nav->Step();
	}
	Test->TestEqual(TEXT("Income only while hauling"), Harvest->GetEconomy(0)->GetBalance(), Before + 20);
	int32 Cargo = 0;
	for (uint32 Id : Harvest->GetWorkers(0))
	{
		Cargo += Harvest->Cargo(Id);
	}
	Test->TestEqual(TEXT("Two full loads"), Cargo, 200);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND(FCaptureRealmHarvest);

bool FCaptureRealmHarvest::Update()
{
	FString Screenshot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmHarvestShot="), Screenshot))
	{
		FScreenshotRequest::RequestScreenshot(Screenshot, true, false);
	}
	return true;
}

bool FRealmHarvestMapTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_HarvestTest")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FDispatchRealmTrucks(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureRealmHarvest());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmScoutMapTest, "GardenOfRealms.Vision.ScoutRange",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FScoutRangeLeg, FAutomationTestBase*, Test, bool, bReturn);

bool FScoutRangeLeg::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	if (!Test->TestNotNull(TEXT("Scout controller"), Player))
	{
		return true;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	if (!bReturn)
	{
		int32 Width, Height;
		Player->GetViewportSize(Width, Height);
		Player->SelectScreen({0.,0.}, FVector2D(Width, Height), false, false);
		Test->TestEqual(TEXT("Scout selected"), Player->GetSelectionCount(), 1);
		Test->TestEqual(TEXT("Only own contact"), Fog->Contacts(0).Num(), 1);
	}
	FVector2D Pixel;
	Player->ProjectWorldLocationToScreen(FVector(0., bReturn ? -3400. : 450., 0.), Pixel);
	Test->TestTrue(TEXT("Scout moves"), Player->CommandAt(Pixel, false, false) == ERealmOrderResult::Accepted);
	for (int32 Step = 0; Step < 100; ++Step)
	{
		Nav->Step();
	}
	const auto& Markers = Fog->Contacts(0);
	Test->TestEqual(TEXT("Displayed contacts"), Markers.Num(), bReturn ? 2 : 4);
	int32 Memories = 0;
	for (const auto& Pair : Markers)
	{
		Memories += Pair.Value.bRemembered && Pair.Value.bBuilding;
	}
	Test->TestEqual(TEXT("Old footprint only on return"), Memories, bReturn ? 1 : 0);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCaptureScoutRange, bool, bReturn);

bool FCaptureScoutRange::Update()
{
	FString Screenshot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmScoutShot="), Screenshot))
	{
		FScreenshotRequest::RequestScreenshot(Screenshot + (bReturn ? TEXT("-after.png") : TEXT("-before.png")), true, false);
	}
	return true;
}

bool FRealmScoutMapTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_ScoutTest")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FScoutRangeLeg(this, false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureScoutRange(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FScoutRangeLeg(this, true));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureScoutRange(true));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBuildMapTest, "GardenOfRealms.Placement.BuildRange",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FBuildRangeOrder, FAutomationTestBase*, Test);

bool FBuildRangeOrder::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	if (!Test->TestNotNull(TEXT("Construction controller"), Player))
	{
		return true;
	}
	auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	auto* Class = LoadClass<UUserWidget>(nullptr, TEXT("/Game/UI/WBP_BuildPreview.WBP_BuildPreview_C"));
	Test->TestNotNull(TEXT("Cooked widget class"), Class);
	if (Class)
	{
		TArray<UUserWidget*> Panels;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, Class, true);
		Test->TestEqual(TEXT("Sidebar"), Panels.Num(), 1);
	}
	const FName Building(TEXT("FED_B03"));
	Player->ChooseBuilding(Building);
	for (const auto Cell : {FIntPoint(0,-4), FIntPoint(-6,-8)})
	{
		FVector2D Pixel;
		Player->ProjectWorldLocationToScreen(FRealmPlacement::Center(Cell), Pixel);
		const auto Expected = Cell.X == 0 ? ERealmPlacementResult::ProtectedRoad : ERealmPlacementResult::Allowed;
		Test->TestTrue(TEXT("Preview"), Rules.Check(0, Building, Cell) == Expected);
		Test->TestEqual(TEXT("Confirmation"), Player->ConfirmBuilding(Pixel), Expected == ERealmPlacementResult::Allowed);
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	for (int32 I = 0; I < 150; ++I)
	{
		Nav->Step();
	}
	Test->TestTrue(TEXT("One active job"), Rules.Current(0) && Rules.Current(0)->Paid == 150);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND(FCaptureBuildRange);

bool FCaptureBuildRange::Update()
{
	FString Screenshot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmBuildShot="), Screenshot))
	{
		FScreenshotRequest::RequestScreenshot(Screenshot, true, false);
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckBuilt, FAutomationTestBase*, Test);

bool FCheckBuilt::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	for (int32 I = 0; I < 180; ++I)
	{
		Nav->Step();
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	int32 Found = 0;
	for (uint32 Id : Registry->VisibleIds(0))
	{
		Found += Registry->Find(Id)->GetDefinitionId() == TEXT("FED_B03");
	}
	Test->TestEqual(TEXT("One finished building"), Found, 1);
	return true;
}

bool FRealmBuildMapTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_BuildTest")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FBuildRangeOrder(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureBuildRange());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckBuilt(this));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRecruitMapTest, "GardenOfRealms.Production.RecruitRange",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRecruitRangeOrder, FAutomationTestBase*, Test, bool, bFinish);

bool FRecruitRangeOrder::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	auto* Production = World->GetAuthGameMode()->FindComponentByClass<URealmProductionComponent>();
	if (!Test->TestNotNull(TEXT("Controller"), Player) || !Test->TestNotNull(TEXT("Production"), Production))
	{
		return true;
	}
	if (!bFinish)
	{
		auto* Class = LoadClass<UUserWidget>(nullptr, TEXT("/Game/UI/WBP_ProductionBar.WBP_ProductionBar_C"));
		if (!Test->TestNotNull(TEXT("Cooked production bar"), Class))
		{
			return true;
		}
		TArray<UUserWidget*> Panels;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, Class, true);
		Test->TestEqual(TEXT("One production bar"), Panels.Num(), 1);
		Test->TestFalse(TEXT("No selection"), Player->OrderProduction(TEXT("FED_U03")));
		FVector2D Pixel;
		Player->ProjectWorldLocationToScreen(FRealmPlacement::FootprintCenter({-6,-8}, {4,3}), Pixel);
		Player->SelectScreen(Pixel, Pixel, false, false);
		Test->TestTrue(TEXT("Start first job"), Player->OrderProduction(TEXT("FED_U03")));
		Test->TestTrue(TEXT("Cancel first"), Player->CancelProduction());
		Test->TestFalse(TEXT("No replay"), Player->CancelProduction());
		Test->TestTrue(TEXT("Start again"), Player->OrderProduction(TEXT("FED_U03")));
		Test->TestTrue(TEXT("Second in line"), Player->OrderProduction(TEXT("FED_U05")));
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	for (int32 Step = 0; Step < (bFinish ? 95 : 58); ++Step)
	{
		Nav->Step();
	}
	Test->TestEqual(TEXT("One soldier after six seconds"), Production->Population(0), bFinish ? 4 : 3);
	Test->TestEqual(TEXT("Only the head reserves"), Production->Reserved(0), 1);
	if (bFinish)
	{
		Test->TestTrue(TEXT("Cancel remaining soldier"), Player->CancelProduction());
		Test->TestEqual(TEXT("Reservation released"), Production->Reserved(0), 0);
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND(FCaptureProduction);

bool FCaptureProduction::Update()
{
	FString Screenshot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmProductionShot="), Screenshot))
	{
		FScreenshotRequest::RequestScreenshot(Screenshot, true, false);
	}
	return true;
}

bool FRealmRecruitMapTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_BuildTest")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FBuildRangeOrder(this));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckBuilt(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRecruitRangeOrder(this, false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureProduction());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FRecruitRangeOrder(this, true));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPowerMapTest, "GardenOfRealms.Federation.PowerRange",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FRoutePower, FAutomationTestBase*, Test);

bool FRoutePower::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	auto* Production = World->GetAuthGameMode()->FindComponentByClass<URealmProductionComponent>();
	if (!Test->TestNotNull(TEXT("Power controller"), Player) || !Test->TestNotNull(TEXT("Production"), Production))
	{
		return true;
	}
	auto Step = [Nav = World->GetSubsystem<URealmNavigationSubsystem>()](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Nav->Step();
		}
	};
	FVector2D Pixel;
	Player->ChooseBuilding(TEXT("FED_B04"));
	Player->ProjectWorldLocationToScreen(FRealmPlacement::Center({6,-9}), Pixel);
	Test->TestTrue(TEXT("Place station"), Player->ConfirmBuilding(Pixel));
	Step(365);
	Player->ProjectWorldLocationToScreen(FRealmPlacement::FootprintCenter({6,-9}, {3,3}), Pixel);
	Player->SelectScreen(Pixel, Pixel, false, false);
	Player->ProjectWorldLocationToScreen(FRealmPlacement::FootprintCenter({-6,-8}, {4,3}), Pixel);
	Test->TestTrue(TEXT("Connect barracks"), Player->CommandAt(Pixel, false, false) == ERealmOrderResult::Accepted);
	Player->SelectScreen(Pixel, Pixel, false, false);
	if (!Test->TestTrue(TEXT("Recruit rifle"), Player->OrderProduction(TEXT("FED_U03"))))
	{
		return true;
	}
	const uint32 Id = Player->SelectedFacility()->GetEntityId();
	Step(48);
	const auto& Jobs = Production->GetJobs(Id);
	Test->TestTrue(TEXT("Halfway in 2.4 seconds"), Jobs.Num() == 1 && Jobs[0].Steps == 60);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND(FCapturePower);

bool FCapturePower::Update()
{
	FString Screenshot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmPowerShot="), Screenshot))
	{
		FScreenshotRequest::RequestScreenshot(Screenshot, true, false);
	}
	return true;
}

bool FRealmPowerMapTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_BuildTest")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FBuildRangeOrder(this));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckBuilt(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRoutePower(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FCapturePower());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCombatRangeTest, "GardenOfRealms.Combat.ScoutForSiege",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCombatRangeLeg, FAutomationTestBase*, Test, int32, Phase);

bool FCombatRangeLeg::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	auto* State = World->GetGameState<ARealmGameState>();
	auto* Harvest = World->GetAuthGameMode()->FindComponentByClass<URealmHarvestComponent>();
	if (!Test->TestNotNull(TEXT("Combat controller"), Player) || !Test->TestNotNull(TEXT("Public state"), State)
		|| !Test->TestNotNull(TEXT("Initial bases"), Harvest))
	{
		return true;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const uint32 Target = Harvest->GetCore(1);
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Phase == 0)
	{
		const auto* Core = Cast<ARealmBuilding>(Registry->Find(Target));
		if (!Test->TestNotNull(TEXT("Target core"), Core))
		{
			return true;
		}
		Test->TestTrue(TEXT("No fire in fog"), !Core->IsVisibleTo(0) && Core->GetHealth() == 6500);
		FVector2D Scout, Goal;
		Player->ProjectWorldLocationToScreen(FVector(1050,-3300,0), Scout);
		Player->ProjectWorldLocationToScreen(FVector(1050,300,0), Goal);
		Player->SelectScreen(Scout, Scout, false, false);
		Test->TestTrue(TEXT("Scout moves"), Player->CommandAt(Goal, false, false) == ERealmOrderResult::Accepted);
		for (int32 I = 0; I < 95; ++I)
		{
			Nav->Step();
		}
		Test->TestTrue(TEXT("Siege damages revealed core"), Core->IsVisibleTo(0) && Core->GetHealth() < 6500);
	}
	else if (Phase == 1)
	{
		for (int32 I = 0; I < 600 && !State->IsFinished(); ++I)
		{
			Nav->Step();
		}
		Test->TestTrue(TEXT("Winning seat"), State->IsFinished() && State->Winner() == 0);
		Test->TestTrue(TEXT("Core removed"), Registry->Find(Target) == nullptr);
		const int64 Last = State->Step();
		Nav->Step();
		Test->TestEqual(TEXT("Simulation stopped"), State->Step(), Last);
		auto* Class = LoadClass<UUserWidget>(nullptr, TEXT("/Game/UI/WBP_Result.WBP_Result_C"));
		if (Test->TestNotNull(TEXT("Cooked result"), Class))
		{
			TArray<UUserWidget*> Panels;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, Class, true);
			Test->TestEqual(TEXT("One result"), Panels.Num(), 1);
		}
	}
	else if (Phase == 2)
	{
		Test->TestTrue(TEXT("Fresh cores"), State->AliveCount() == 2 && !State->IsFinished());
		Test->TestTrue(TEXT("Surrender through controller"), Player->Surrender());
		Nav->Step();
		Test->TestEqual(TEXT("Defeat"), State->Winner(), 1);
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCaptureCombatRange, bool, bResult);

bool FCaptureCombatRange::Update()
{
	FString Screenshot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmCombatShot="), Screenshot))
	{
		if (!bResult)
		{
			auto* World = AutomationCommon::GetAnyGameWorld();
			auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
			for (int32 I = 0; Combat && Combat->RecentShots().IsEmpty() && I < 90; ++I)
			{
				World->GetSubsystem<URealmNavigationSubsystem>()->Step();
			}
		}
		FScreenshotRequest::RequestScreenshot(Screenshot + (bResult ? TEXT("-result.png") : TEXT("-siege.png")), true, false);
	}
	return true;
}

bool FRealmCombatRangeTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_CombatTest")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCombatRangeLeg(this, 0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureCombatRange(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FCombatRangeLeg(this, 1));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureCombatRange(true));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSurrenderRangeTest, "GardenOfRealms.Combat.SurrenderRange",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmSurrenderRangeTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_CombatTest")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCombatRangeLeg(this, 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCampRangeTest, "GardenOfRealms.Emerald.WorkshopRange",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND(FLaunchCamp);

bool FLaunchCamp::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	World->GetGameInstance()->GetSubsystem<URealmMatchTravel>()->LaunchBayPreview(2, true);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCampLeg, FAutomationTestBase*, Test, int32, Phase);

bool FCampLeg::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	auto* Lines = World->GetAuthGameMode()->FindComponentByClass<URealmProductionComponent>();
	if (!Test->TestNotNull(TEXT("Controller"), Player) || !Test->TestNotNull(TEXT("Production"), Lines))
	{
		return true;
	}
	auto* Camera = CastChecked<ARealmCameraPawn>(Player->GetPawn());
	auto Pixel = [Player](double X)
	{
		FVector2D P;
		Player->ProjectWorldLocationToScreen({X,-17400,0}, P);
		return P;
	};
	auto Step = [Nav = World->GetSubsystem<URealmNavigationSubsystem>()](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Nav->Step();
		}
	};
	if (Phase == 0)
	{
		Test->TestEqual(TEXT("Royal roster"), Player->CivilizationCode(), FString(TEXT("EMR")));
		Camera->FocusGround({2300,-17400,0});
	}
	else if (Phase == 1)
	{
		Player->SelectScreen(Pixel(1700), Pixel(1700), false, false);
		Test->TestTrue(TEXT("Start archer"), Player->OrderProduction(TEXT("EMR_U03")));
		Step(60);
		Player->SelectScreen(Pixel(2400), Pixel(2400), false, false);
		Test->TestTrue(TEXT("Load"), Player->CommandAt(Pixel(1700), false, false) == ERealmOrderResult::Accepted);
		Step(120);
		Test->TestTrue(TEXT("Carried"), Player->GetSelectionMessage().Contains(TEXT("已装载")));
		Test->TestTrue(TEXT("March"), Player->CommandAt(Pixel(4800), false, false) == ERealmOrderResult::Accepted);
		Step(140);
		Test->TestEqual(TEXT("Still four"), Lines->Population(0), 4);
		Camera->FocusGround({5100,-17400,0});
	}
	else if (Phase == 2)
	{
		Test->TestFalse(TEXT("Carrier in the way"), Player->DeployWorkshop(Pixel(4800)));
		Test->TestTrue(TEXT("Set down"), Player->DeployWorkshop(Pixel(5600)));
		Step(121);
		Player->SelectScreen(Pixel(5500), Pixel(5500), false, false);
		Test->TestNotNull(TEXT("Selectable again"), Player->SelectedFacility());
	}
	else
	{
		Step(65);
		Test->TestEqual(TEXT("Archer spawned"), Lines->Population(0), 5);
		Test->TestEqual(TEXT("Reservation used"), Lines->Reserved(0), 0);
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCaptureCamp, bool, bTravelling);

bool FCaptureCamp::Update()
{
	FString Screenshot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmCampShot="), Screenshot))
	{
		FScreenshotRequest::RequestScreenshot(Screenshot + (bTravelling ? TEXT("-carry.png") : TEXT("-deploy.png")), true, false);
	}
	return true;
}

bool FRealmCampRangeTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FLaunchCamp());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_BAY")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FCampLeg(this, 0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCampLeg(this, 1));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureCamp(true));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FCampLeg(this, 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureCamp(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FCampLeg(this, 3));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayWorldTest, "GardenOfRealms.Map.BayTravel",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FLaunchBay, FAutomationTestBase*, Test, int32, Count);

bool FLaunchBay::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Gate = World->GetGameInstance()->GetSubsystem<URealmMatchTravel>();
	Test->TestFalse(TEXT("Preview excludes unavailable layouts"), Gate->LaunchBayPreview(6));
	Test->TestTrue(TEXT("Request bay"), Gate->LaunchBayPreview(Count));
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCheckBayLayout, FAutomationTestBase*, Test, int32, Count);

bool FCheckBayLayout::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	auto* State = World->GetGameState<ARealmGameState>();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	if (!Test->TestNotNull(TEXT("Player"), Player) || !Test->TestNotNull(TEXT("Road graph"), Nav->Bay())
		|| !Test->TestNotNull(TEXT("Match state"), State))
	{
		return true;
	}
	Test->TestEqual(TEXT("All starting cores"), State->AliveCount(), Count);
	if (Count == 3)
	{
		TArray<AActor*> Roads;
		UGameplayStatics::GetAllActorsWithTag(World, TEXT("BayShortRing"), Roads);
		Test->TestEqual(TEXT("Three-seat ring has four visible sides"), Roads.Num(), 4);
		for (int32 Side : {-1, 1})
		{
			Test->TestTrue(TEXT("Visible crossing matches navigation"), Roads.ContainsByPredicate([Side](AActor* Road)
			{
				const auto Bounds = Road->GetComponentsBoundingBox(true);
				return Bounds.IsInsideOrOn(FVector(Side * 27000., -2800., 0.))
					&& Bounds.IsInsideOrOn(FVector(Side * 27000., 2800., 0.));
			}));
		}
	}
	const auto* Civ = World->GetAuthGameMode()->FindComponentByClass<URealmCivilizationComponent>();
	const auto* Harvest = World->GetAuthGameMode()->FindComponentByClass<URealmHarvestComponent>();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto Path = FString::Printf(TEXT("/Game/Data/Maps/DA_BAY_%d.DA_BAY_%d"), Count, Count);
	const auto* Layout = LoadObject<URealmLayout>(nullptr, *Path);
	if (Civ && Harvest && Layout && Layout->Expansions.Num() == Count && !Harvest->GetWorkers(1).IsEmpty())
	{
		auto* Hauler = Registry->Find(Harvest->GetWorkers(1)[0]);
		const FVector Home = Hauler->GetActorLocation();
		for (int32 I = 0; I < Count; ++I)
		{
			const FVector Direction = (Layout->Expansions[I] - Layout->Starts[I]).GetSafeNormal2D();
			Hauler->SetActorLocation(Layout->Starts[I] + Direction * 6600.);
			Test->TestEqual(TEXT("Woodland toward expansion"), Civ->MovementRate(*Hauler), 1.15);
			Hauler->SetActorLocation(Layout->NearMines[I]);
			Test->TestEqual(TEXT("Near mine off trail"), Civ->MovementRate(*Hauler), 1.);
		}
		Hauler->SetActorLocation(Home);
	}
	else
	{
		Test->AddError(TEXT("Missing woodland test inputs"));
	}
	int32 Units = 0;
	int32 Bases = 0;
	int32 Near = 0;
	int32 Expansion = 0;
	int32 Rich = 0;
	for (TActorIterator<ARealmEntity> It(World); It; ++It)
	{
		Units += It->IsA<ARealmUnit>();
		Bases += It->IsA<ARealmBuilding>();
		if (auto* Mine = Cast<ARealmDeposit>(*It))
		{
			Near += Mine->Remaining == 12000;
			Expansion += Mine->Remaining == 9000;
			Rich += Mine->Remaining == 18000;
		}
	}
	Test->TestEqual(TEXT("Units"), Units, Count * 3);
	Test->TestEqual(TEXT("Buildings"), Bases, Count * 2);
	Test->TestEqual(TEXT("Near mines"), Near, Count);
	Test->TestEqual(TEXT("Expansion mines"), Expansion, Count);
	Test->TestEqual(TEXT("Rich mines"), Rich, Count <= 3 ? 1 : 2);
	auto* Camera = Cast<ARealmCameraPawn>(Player->GetPawn());
	if (!Test->TestNotNull(TEXT("Camera"), Camera))
	{
		return true;
	}
	const double Half = 26000. + 6000. * (Count - 2);
	Test->TestTrue(TEXT("Minimap scaled"), Camera->MapToGround({0,0}).Equals({Half,-Half,0}, .1));
	if (Count >= 3)
	{
		const FVector Crossing(Count == 3 ? 27000 : 34000, 0, 0);
		Camera->FocusGround(Crossing);
		for (uint32 Id : Registry->VisibleIds(0))
		{
			auto* Scout = Registry->Find(Id);
			if (Scout->GetDefinitionId() == TEXT("FED_U02"))
			{
				Scout->SetActorLocation(Crossing);
				World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
				break;
			}
		}
		Test->TestTrue(TEXT("Full ring"), Nav->Bay()->TraceLayer(FRay(Crossing + FVector(0,0,4000), -FVector::UpVector), 0).Route == ERealmBayRoute::Outer);
	}
	else
	{
		Test->TestTrue(TEXT("Open"), Player->ToggleOldRoad());
		Test->TestFalse(TEXT("Close"), Player->ToggleOldRoad());
		for (uint32 Id : Registry->VisibleIds(0))
		{
			auto* Unit = Registry->Find(Id);
			if (Unit->GetDefinitionId() == TEXT("FED_U02"))
			{
				FVector2D Pixel;
				Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel);
				Player->SelectScreen(Pixel, Pixel, false, false);
				Test->TestTrue(TEXT("Order across"), Player->Issue(ERealmOrderKind::Move, {0,5000,0}, 0, false) == ERealmOrderResult::Accepted);
				for (int32 I = 0; I < 620 && Unit->GetActorLocation().Y < -900.; ++I)
				{
					Nav->Step();
				}
				Test->TestTrue(TEXT("Scout on bridge"), Unit->GetActorLocation().Z > 790.);
				const auto* Economy = World->GetAuthGameMode()->FindComponentByClass<URealmHarvestComponent>();
				const auto* Production = World->GetAuthGameMode()->FindComponentByClass<URealmProductionComponent>();
				if (Economy && Production)
				{
					Test->TestEqual(TEXT("AI trained one worker"), Production->Population(1), 4);
					Test->TestTrue(TEXT("AI completed workshop"), Registry->VisibleIds(1).ContainsByPredicate([&](uint32 Site)
					{
						return Registry->Find(Site)->GetDefinitionId() == TEXT("EMR_B03");
					}));
					Test->TestTrue(TEXT("AI delivered crystals"), Economy->GetEconomy(1)->GetBalance() > 1550);
					Test->TestEqual(TEXT("No player automation"), Production->Population(0), 3);
				}
				Camera->FocusGround(FVector::ZeroVector);
				break;
			}
		}
		Test->TestEqual(TEXT("Scout selected"), Player->GetSelectionCount(), 1);
		const auto& Build = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		Test->TestTrue(TEXT("West core exit"), Build.Check(0, TEXT("FED_B03"), {0,-98}) == ERealmPlacementResult::ProtectedExit);
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckBayFlight, FAutomationTestBase*, Test);

bool FCheckBayFlight::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = CastChecked<ARealmPlayerController>(World->GetFirstPlayerController());
	FVector2D Pixel;
	const FVector Water(3200,0,0);
	Player->ProjectWorldLocationToScreen(Water, Pixel);
	// A mouse event carries integral screen coordinates. Compare the simulation to that pixel's ray.
	Pixel = FVector2D(FMath::RoundToDouble(Pixel.X), FMath::RoundToDouble(Pixel.Y));
	FVector Origin, Ray;
	if (!Test->TestTrue(TEXT("Water ray"), Player->DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Origin, Ray)
		&& !FMath::IsNearlyZero(Ray.Z)))
	{
		return true;
	}
	const FVector Ground = Origin - Ray * (Origin.Z / Ray.Z);
	Test->TestTrue(TEXT("Within one projected pixel"), FVector::Dist2D(Water, Ground) < 7.);
	Test->TestTrue(TEXT("Scout rejects deep water"), Player->CommandAt(Pixel, false, false) == ERealmOrderResult::InvalidDestination);
	auto* Drone = World->SpawnActor<ARealmUnit>(FVector(-1300,0,1200), FRotator::ZeroRotator);
	const uint32 Id = Drone->Initialize(0, TEXT("FED_U09"));
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	Nav->Step();
	FVector2D Start;
	Player->ProjectWorldLocationToScreen(Drone->GetActorLocation(), Start);
	Player->SelectScreen(Start, Start, false, false);
	Test->TestTrue(TEXT("Selected drone"), Player->GetSelectedIds().Contains(Id));
	Test->TestTrue(TEXT("Fly over water"), Player->CommandAt(Pixel, false, false) == ERealmOrderResult::Accepted);
	for (int32 I = 0; I < 200; ++I)
	{
		Nav->Step();
	}
	Test->AddInfo(FString::Printf(TEXT("Hover pixel %s, arrived %s"), *Pixel.ToString(), *Drone->GetActorLocation().ToString()));
	Test->TestTrue(TEXT("Hover at commanded XY"), Drone->GetActorLocation().Equals(Ground + FVector(0,0,1200), .01));
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCaptureBay, int32, Count);

bool FCaptureBay::Update()
{
	FString Screenshot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmBayShot="), Screenshot))
	{
		FScreenshotRequest::RequestScreenshot(Screenshot + (Count == 2 ? TEXT("-deck.png") : Count == 5 ? TEXT("-ring.png") : FString::Printf(TEXT("-ring%d.png"), Count)), true, false);
	}
	return true;
}

bool FRealmBayWorldTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	for (int32 Count : {2, 3, 4, 5})
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
		ADD_LATENT_AUTOMATION_COMMAND(FLaunchBay(this, Count));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_BAY")));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
		ADD_LATENT_AUTOMATION_COMMAND(FCheckBayLayout(this, Count));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.45f));
		ADD_LATENT_AUTOMATION_COMMAND(FCaptureBay(Count));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.45f));
		if (Count == 2)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FCheckBayFlight(this));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FReturnFromRealmPractice());
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	}
	return true;
}

#endif
