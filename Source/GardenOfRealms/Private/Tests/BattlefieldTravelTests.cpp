#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmPlacement.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmGameState.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchTravel.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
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
		Test->TestFalse(TEXT("Invalid map"), Setup->SelectBattle(TEXT("BAD"), Count, TEXT("FED"), 0));
		Test->TestFalse(TEXT("Invalid spawn"), Setup->SelectBattle(TEXT("BAY"), Count, TEXT("FED"), Count));
		Test->TestFalse(TEXT("Invalid count"), Setup->SelectBattle(TEXT("BAY"), 6, TEXT("FED"), 0));
		Test->TestFalse(TEXT("Invalid civilization"), Setup->SelectBattle(TEXT("BAY"), 2, TEXT("BAD"), 0));
		if (Count == 5 && Map == TEXT("STA") && FParse::Param(FCommandLine::Get(), TEXT("RealmSetupShot")))
		{
			FScreenshotRequest::RequestScreenshot(TEXT("M02-Setup.png"), true, false);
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
		const auto* Core = Registry->Find(Harvest->GetCore(Seat.SeatId));
		Test->TestTrue(TEXT("Correct core location"), Core && Core->GetActorLocation().Equals(Sites.Starts[I], 1.));
		Test->TestEqual(TEXT("Two workers"), Harvest->GetWorkers(Seat.SeatId).Num(), 2);
		Test->TestTrue(TEXT("Woodland at expansion approach"), Civ->InWoodland(Sites.Woodlands[I].Center, 0));
		Test->TestEqual(TEXT("Near deposit"), Deposits.FindRef(Sites.NearMines[I]), 12000);
		Test->TestEqual(TEXT("Expansion deposit"), Deposits.FindRef(Sites.Expansions[I]), 9000);
		auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		const FIntPoint Home = FRealmPlacement::Snap(Sites.Starts[I]);
		const FName Barracks(*(Seat.CivilizationId.ToString() + TEXT("_B03")));
		for (int32 Side : {-1, 1})
		{
			const auto Result = Rules.Check(Seat.SeatId, Barracks, Home + FIntPoint(Side * 8, 0));
			Test->TestTrue(*FString::Printf(TEXT("%s exit %d side %d result %d"), *Id, I, Side, int32(Result)),
				Result == ERealmPlacementResult::ProtectedExit);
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
	if (Map == TEXT("VAL") && !Harvest->GetWorkers(0).IsEmpty())
	{
		const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		const uint32 Worker = Harvest->GetWorkers(0)[0];
		auto* Unit = Registry->Find(Worker);
		const FVector Home = Unit->GetActorLocation();
		Unit->SetActorLocation(FVector(0, -5200, 0));
		const auto Crossing = Nav->Plan(Worker, FVector(0, 5200, 0), 0);
		Test->TestTrue(TEXT("Valley must cross by stone bridge before tide"),
			Crossing.Points.ContainsByPredicate([](const FRealmPathPoint& Point)
			{
				return FMath::Abs(FMath::Abs(Point.Location.X) - 16500.) < 950.;
			}));
		Test->TestTrue(TEXT("Deep water cannot be a destination"),
			Nav->Plan(Worker, FVector(8500, 1900, 0), 0).Points.IsEmpty());
		Test->TestTrue(TEXT("River island remains reachable"), !Nav->Plan(Worker, FVector::ZeroVector, 0).Points.IsEmpty());
		Unit->SetActorLocation(Home);
	}
	Test->AddInfo(FString::Printf(TEXT("Battlefield %s cores=%d deposits=%d"), *Id, State->AliveCount(), Deposits.Num()));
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
	for (const TCHAR* Map : {TEXT("VAL"), TEXT("SEA"), TEXT("SUN"), TEXT("STA"), TEXT("BAY")})
	{
		for (int32 Count = 2; Count <= 5; ++Count)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.2f));
			ADD_LATENT_AUTOMATION_COMMAND(FOpenBattlefield(this, Map, Count));
			if (Count == 5 && FString(Map) == TEXT("STA"))
			{
				ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.45f));
			}
			ADD_LATENT_AUTOMATION_COMMAND(FStartBattlefield(this));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
			ADD_LATENT_AUTOMATION_COMMAND(FCheckBattlefield(this, Map, Count));
			ADD_LATENT_AUTOMATION_COMMAND(FLeaveBattlefield());
			ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
		}
	}
	return true;
}

#endif
