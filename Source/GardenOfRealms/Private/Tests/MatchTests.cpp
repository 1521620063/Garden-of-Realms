#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmMatchRules.h"
#include "Core/RealmMatchTravel.h"
#include "Core/RealmGameMode.h"
#include "Commands/RealmPlayerController.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
#include "UI/RealmResult.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameState.h"
#include "Core/RealmLayout.h"
#include "Economy/RealmHarvestComponent.h"
#include "Economy/RealmEconomyComponent.h"
#include "Buildings/RealmProductionComponent.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMatchConfigTest, "GardenOfRealms.Match.InvalidSeatConfig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmMatchConfigTest::RunTest(const FString& Parameters)
{
	using EResult = ERealmConfigResult;
	FRealmMatchConfig Full;
	Full.MapId = TEXT("OPEN");
	Full.LayoutId = TEXT("OPEN_5");
	Full.Seed = 2177;
	const FName Civilizations[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};
	if (!TestEqual(TEXT("Full lobby"), Full.Seats.Num(), 5))
	{
		return false;
	}
	for (int32 Index = 0; Index < Full.Seats.Num(); ++Index)
	{
		FRealmSeat& Seat = Full.Seats[Index];
		Seat.CivilizationId = Civilizations[Index];
		Seat.ControllerKind = Index == 0 ? ERealmControllerKind::Human : ERealmControllerKind::AI;
		Seat.bReady = true;
	}

	auto Expect = [&](const TCHAR* Label, EResult Expected, auto Change)
	{
		FRealmMatchConfig Config = Full;
		Change(Config);
		TestTrue(Label, FRealmMatchRules::Validate(Config) == Expected);
	};
	Expect(TEXT("Independent spawns"), EResult::Valid, [](auto& C) { Swap(C.Seats[0].SpawnIndex, C.Seats[4].SpawnIndex); });
	Expect(TEXT("Seat order"), EResult::Valid, [](auto& C) { C.Seats.Swap(0, 3); });
	Expect(TEXT("One seat"), EResult::InvalidSeatCount, [](auto& C) { C.Seats.SetNum(1); });
	Expect(TEXT("Six seats"), EResult::InvalidSeatCount, [](auto& C) { C.Seats.SetNum(6); });
	Expect(TEXT("Map"), EResult::InvalidMap, [](auto& C) { C.MapId = TEXT("OTHER"); C.LayoutId = TEXT("OTHER_5"); });
	Expect(TEXT("Foreign layout"), EResult::InvalidLayout, [](auto& C) { C.LayoutId = TEXT("SEA_5"); });
	Expect(TEXT("Capacity"), EResult::InvalidLayout, [](auto& C) { C.LayoutId = TEXT("OPEN_4"); });
	Expect(TEXT("Rules"), EResult::RulesMismatch, [](auto& C) { ++C.RulesVersion; });
	Expect(TEXT("Data"), EResult::ContentMismatch, [](auto& C) { ++C.ContentRevision; });
	Expect(TEXT("Duplicate seat"), EResult::InvalidSeatId, [](auto& C) { C.Seats[2].SeatId = 0; });
	Expect(TEXT("Seat bounds"), EResult::InvalidSeatId, [](auto& C) { C.Seats[2].SeatId = 5; });
	Expect(TEXT("Empty"), EResult::InvalidController, [](auto& C) { C.Seats[1].ControllerKind = ERealmControllerKind::Empty; });
	Expect(TEXT("Invalid save enum"), EResult::InvalidController, [](auto& C)
	{
		C.Seats[1].ControllerKind = static_cast<ERealmControllerKind>(255);
	});
	Expect(TEXT("Unknown"), EResult::InvalidCivilization, [](auto& C) { C.Seats[0].CivilizationId = TEXT("XYZ"); });
	Expect(TEXT("Unassigned"), EResult::InvalidCivilization, [](auto& C) { C.Seats[0].CivilizationId = NAME_None; });
	Expect(TEXT("Duplicate human and AI"), EResult::DuplicateCivilization, [](auto& C) { C.Seats[2].CivilizationId = TEXT("FED"); });
	Expect(TEXT("Duplicate humans"), EResult::DuplicateCivilization, [](auto& C)
	{
		C.Seats[1].ControllerKind = ERealmControllerKind::Human;
		C.Seats[1].CivilizationId = TEXT("FED");
	});
	Expect(TEXT("Spawn bounds"), EResult::InvalidSpawn, [](auto& C) { C.Seats[0].SpawnIndex = 255; });
	Expect(TEXT("Duplicate spawn"), EResult::DuplicateSpawn, [](auto& C) { C.Seats[2].SpawnIndex = 1; });

	FString Text;
	if (!TestTrue(TEXT("Test matrix"), FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Docs/Data/TestMatrix.csv")))))
	{
		return false;
	}
	const FCsvParser Csv(MoveTemp(Text));
	const auto& Rows = Csv.GetRows();
	TestEqual(TEXT("Planned configurations"), Rows.Num() - 1, 320);
	for (int32 Index = 1; Index < Rows.Num(); ++Index)
	{
		const auto& Row = Rows[Index];
		if (!TestEqual(TEXT("Matrix columns"), Row.Num(), 14))
		{
			return false;
		}
		FRealmMatchConfig Config = Full;
		Config.MapId = FName(Row[1]);
		Config.LayoutId = FName(Row[2]);
		const int32 Count = FCString::Atoi(Row[3]);
		if (!TestTrue(Row[0], Count >= 2 && Count <= 5))
		{
			return false;
		}
		Config.Seats.SetNum(Count);
		for (int32 Slot = 0; Slot < Count; ++Slot)
		{
			Config.Seats[Slot].CivilizationId = FName(Row[5 + Slot]);
		}
		if (!TestTrue(Row[0], FRealmMatchRules::Validate(Config) == EResult::Valid))
		{
			return false;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFirstMatchTest, "GardenOfRealms.Match.FirstPlayableLoop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmFirstMatchTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Data"), Data))
	{
		return false;
	}
	TestTrue(TEXT("Random shores valid"), FRealmMatchRules::Validate(URealmMatchTravel::Duel(true, INDEX_NONE, 2177))
		== ERealmConfigResult::Valid);
	TestTrue(TEXT("Invalid shore rejected"), FRealmMatchRules::Validate(URealmMatchTravel::Duel(false, 256, 2177))
		== ERealmConfigResult::InvalidSpawn);
	const auto* Layout = LoadObject<URealmLayout>(nullptr, TEXT("/Game/Data/Maps/DA_OPEN_2.DA_OPEN_2"));
	if (!TestNotNull(TEXT("Open field layout"), Layout))
	{
		return false;
	}
	for (int32 Choice = 0; Choice < 4; ++Choice)
	{
		const bool bEmerald = (Choice & 1) != 0;
		const int32 Spawn = Choice / 2;
		const auto Config = URealmMatchTravel::Duel(bEmerald, Spawn, 2177);
		TestTrue(TEXT("Valid duel"), FRealmMatchRules::Validate(Config) == ERealmConfigResult::Valid);
		if (!TestEqual(TEXT("Two seats"), Config.Seats.Num(), 2))
		{
			return false;
		}
		TestEqual(TEXT("Player civilization"), Config.Seats[0].CivilizationId, FName(bEmerald ? TEXT("EMR") : TEXT("FED")));
		TestEqual(TEXT("Opponent civilization"), Config.Seats[1].CivilizationId, FName(bEmerald ? TEXT("FED") : TEXT("EMR")));
		TestEqual(TEXT("Player shore"), int32(Config.Seats[0].SpawnIndex), Spawn);
		TestTrue(TEXT("Controllers"), Config.Seats[0].ControllerKind == ERealmControllerKind::Human
			&& Config.Seats[1].ControllerKind == ERealmControllerKind::AI);
		auto* Gate = NewObject<URealmMatchTravel>(NewObject<UGameInstance>());
		for (int32 Round = 0; Round < 2; ++Round)
		{
			Gate->Prepare(Config);
			const auto Handoff = Gate->Consume(TEXT("L_OPEN"), true);
			if (!TestTrue(TEXT("Validated handoff"), Handoff.IsSet()))
			{
				return false;
			}
			FRealmLayoutData Sites;
			if (!TestTrue(TEXT("Resolve the selected layout"), Layout->Resolve(Handoff->MapId, Handoff->Seats.Num(), Sites)))
			{
				return false;
			}
			auto* World = UWorld::CreateWorld(EWorldType::Game, false);
			auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
			Nav->Configure(Data, false);
			Nav->ConfigureOpenField(Sites);
			auto* Owner = World->SpawnActor<AActor>();
			auto* Harvest = NewObject<URealmHarvestComponent>(Owner);
			auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
			int32 CoreCount = 0;
			TArray<uint32> Mines;
			for (const auto& Seat : Handoff->Seats)
			{
				const FVector Start = Layout->Starts[Seat.SpawnIndex];
				if (TestTrue(TEXT("Open seat"), Harvest->OpenSeat(Seat, Start)))
				{
					const auto* Core = Registry->Find(Harvest->GetCore(Seat.SeatId));
					Mines.Add(Harvest->AddDeposit(Layout->NearMines[Seat.SpawnIndex], 12000, Seat.SeatId));
					CoreCount += Core && Core->GetActorLocation().Equals(Start);
					auto* Wallet = Harvest->GetEconomy(Seat.SeatId);
					TestEqual(TEXT("Initial funds"), Wallet->GetBalance(), 2000);
					Wallet->Spend(1200);
					TestEqual(TEXT("Fresh workers"), Harvest->GetWorkers(Seat.SeatId).Num(), 2);
				}
			}
			TestEqual(TEXT("Fresh cores"), CoreCount, 2);
			auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
			Fog->Configure(Data, 2);
			Fog->Advance();
			for (int32 Index = 0; Index < Mines.Num(); ++Index)
			{
				TestTrue(TEXT("Opening workers see own mine"), Fog->CanObserve(Index, Mines[Index]));
				TestFalse(TEXT("Opposite mine hidden"), Fog->CanObserve(1 - Index, Mines[Index]));
			}
			World->DestroyWorld(false);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmLoadTest, "GardenOfRealms.Match.FiveArmiesBaseline",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmLoadTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Layout = LoadObject<URealmLayout>(nullptr, TEXT("/Game/Data/Maps/DA_BAY_5.DA_BAY_5"));
	if (!TestNotNull(TEXT("Catalog"), Data) || !TestNotNull(TEXT("Layout"), Layout)
		|| !TestEqual(TEXT("Five starts"), Layout->Starts.Num(), 5))
	{
		return false;
	}
	FRealmMatchConfig Config;
	Config.MapId = TEXT("BAY");
	Config.LayoutId = TEXT("BAY_5");
	Config.Seed = 2177;
	const FName Civs[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};
	for (auto& Seat : Config.Seats)
	{
		Seat.CivilizationId = Civs[Seat.SeatId];
		Seat.ControllerKind = ERealmControllerKind::AI;
		Seat.bReady = true;
	}
	if (!TestTrue(TEXT("Five unique armies"), FRealmMatchRules::Validate(Config) == ERealmConfigResult::Valid))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Lines = NewObject<URealmProductionComponent>(State);
	auto* Combat = NewObject<URealmCombatComponent>(State);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Router->Start(5, Layout->HalfExtent);
	Nav->Configure(Data, false);
	Nav->ConfigureBay(5);
	Nav->AfterMovement.AddUObject(Harvest, &URealmHarvestComponent::AdvanceOneStep);
	// The 3 opening units stay at home. Send 77 infantry per seat toward a shared shore.
	const FVector Beach(0, 8800, 0);
	for (const auto& Seat : Config.Seats)
	{
		const uint8 Id = Seat.SeatId;
		const FVector Start = Layout->Starts[Id];
		TestTrue(TEXT("Seat opened"), Harvest->OpenSeat(Seat, Start));
		Harvest->AddDeposit(Layout->NearMines[Id], 12000, Id);
		const FName UnitId(*(Seat.CivilizationId.ToString() + TEXT("_U03")));
		FRealmOrder Advance;
		Advance.Kind = ERealmOrderKind::AttackMove;
		Advance.Sequence = 1;
		Advance.Destination = Beach;
		const FVector Front = FVector::ForwardVector.RotateAngleAxis(72. * Id, FVector::UpVector);
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Front);
		for (int32 Index = 0; Index < 77; ++Index)
		{
			const FVector Position = Beach + Front * (2400. + 230. * (Index / 11)) + Right * (230. * (Index % 11 - 5));
			auto* Troop = World->SpawnActor<ARealmUnit>(Position, FRotator::ZeroRotator);
			Advance.UnitIds.Add(Troop->Initialize(Id, UnitId));
		}
		TestTrue(TEXT("March accepted"), Router->Submit(Id, Advance) == ERealmOrderResult::Accepted);
	}
	World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, Layout->HalfExtent);
	Lines->Configure(Data, Harvest);
	Fog->Configure(Data, 5);
	Fog->Advance();
	Combat->Configure(Data, Harvest, Lines, State);
	for (uint8 Seat = 0; Seat < 5; ++Seat)
	{
		TestEqual(TEXT("Initial population"), Lines->Population(Seat), 80);
	}
	double BeginCombat = 0., EndCombat = 0.;
	Nav->CombatPhase.AddLambda([&](int64 Step)
	{
		BeginCombat = FPlatformTime::Seconds();
		Combat->ResolveStep(Step);
		EndCombat = FPlatformTime::Seconds();
	});
	constexpr int32 Samples = 160;
	double Total = 0., Peak = 0., Movement = 0., Battle = 0., Vision = 0.;
	bool bFired = false;
	for (int32 Index = 0; Index < Samples; ++Index)
	{
		const double Begin = FPlatformTime::Seconds();
		Nav->Step();
		const double End = FPlatformTime::Seconds();
		Movement += BeginCombat - Begin;
		Battle += EndCombat - BeginCombat;
		Vision += End - EndCombat;
		Peak = FMath::Max(Peak, End - Begin);
		Total += End - Begin;
		bFired |= !Combat->RecentShots().IsEmpty();
	}
	int32 Survivors = 0;
	for (uint8 Seat = 0; Seat < 5; ++Seat)
	{
		Survivors += Lines->Population(Seat);
	}
	TestEqual(TEXT("All steps resolved"), State->Step(), int64(Samples));
	TestTrue(TEXT("Live engagement"), bFired && Survivors < 400);
	AddInfo(FString::Printf(TEXT("Five armies 400 -> %d, %d steps, total %.1f ms, mean %.3f ms, peak %.3f ms, move+economy %.3f ms, combat %.3f ms, vision %.3f ms"),
		Survivors, Samples, Total * 1000., Total * 1000. / Samples, Peak * 1000.,
		Movement * 1000. / Samples, Battle * 1000. / Samples, Vision * 1000. / Samples));
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDuelReportTest, "GardenOfRealms.Match.DuelReport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmDuelReportTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Lines = NewObject<URealmProductionComponent>(State);
	auto* Combat = NewObject<URealmCombatComponent>(State);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	World->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
	Nav->Configure(Data, false);
	Nav->AfterMovement.AddUObject(Harvest, &URealmHarvestComponent::AdvanceOneStep);
	const auto Duel = URealmMatchTravel::Duel(false, 0, 2177);
	for (const auto& Seat : Duel.Seats)
	{
		Harvest->OpenSeat(Seat, FVector(0, Seat.SeatId ? 18500 : -18500, 0));
	}
	World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Combat->Configure(Data, Harvest, Lines, State);
	Nav->CombatPhase.AddUObject(Combat, &URealmCombatComponent::ResolveStep);
	auto* Wallet = Harvest->GetEconomy(0);
	Wallet->Deliver(1, 85);
	Wallet->Deliver(1, 85);
	Wallet->Refund(120);
	Lines->Queue(0, Harvest->GetCore(0), TEXT("FED_U02"));
	Combat->ScheduleImpact(0, Harvest->GetWorkers(1)[0], 1000, 100);
	Combat->ScheduleImpact(0, Harvest->GetCore(1), 10000, 200);
	Combat->ScheduleImpact(0, Harvest->GetCore(1), 10000, 200);
	TestNull(TEXT("Report withheld until settlement"), Combat->Report(0));
	for (int32 Step = 0; Step < 220; ++Step)
	{
		Nav->Step();
	}
	const auto* Winner = Combat->Report(0);
	const auto* Loser = Combat->Report(1);
	if (TestNotNull(TEXT("Winner report"), Winner) && TestNotNull(TEXT("Loser report"), Loser))
	{
		TestEqual(TEXT("Income excludes start, refund and duplicate"), Winner->Income, int64(105));
		TestEqual(TEXT("Units produced"), Winner->Produced, 1);
		TestEqual(TEXT("One actual kill"), Winner->UnitsDestroyed, 1);
		TestEqual(TEXT("No double credit"), Winner->BuildingsDestroyed, 1);
		TestEqual(TEXT("Lethal hits only"), Loser->UnitsLost, 1);
		TestEqual(TEXT("Core loss"), Loser->BuildingsLost, 1);
		TestEqual(TEXT("Opening age"), Winner->Age, 1);
		TestEqual(TEXT("No completed studies"), Winner->Studies, 0);
	}
	TestNull(TEXT("No absent seat"), Combat->Report(2));
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDuelTravelTest, "GardenOfRealms.Match.PlayAndRestart",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace
{
template<class T>
T* ActivePanel(UWorld* World)
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, T::StaticClass(), true);
	return Widgets.Num() == 1 ? Cast<T>(Widgets[0]) : nullptr;
}
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FOpenDuelPanel, FAutomationTestBase*, Test);

bool FOpenDuelPanel::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Menu = ActivePanel<URealmBootMenu>(World);
	if (Test->TestNotNull(TEXT("Menu"), Menu))
	{
		Menu->OpenSetup();
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FConfigureDuel, FAutomationTestBase*, Test, int32, Choice);

bool FConfigureDuel::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Panel = ActivePanel<URealmMatchSetup>(World);
	if (Test->TestNotNull(TEXT("Setup"), Panel))
	{
		Test->TestTrue(TEXT("Start duel"), Panel->Launch((Choice & 1) != 0, Choice / 2));
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FPlayDuel, FAutomationTestBase*, Test, int32, Choice, bool, bReplay);

bool FPlayDuel::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Mode = World->GetAuthGameMode<ARealmGameMode>();
	auto* State = World->GetGameState<ARealmGameState>();
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	if (!Test->TestNotNull(TEXT("Mode"), Mode) || !Test->TestNotNull(TEXT("Player"), Player)
		|| !Test->TestNotNull(TEXT("State"), State))
	{
		return true;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Harvest = Mode->FindComponentByClass<URealmHarvestComponent>();
	auto* Lines = Mode->FindComponentByClass<URealmProductionComponent>();
	auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
	const auto* Core = Registry->Find(Harvest->GetCore(0));
	if (!Test->TestNotNull(TEXT("Core spawned"), Core))
	{
		return true;
	}
	Test->TestEqual(TEXT("Human"), Player->GetSeatId(), uint8(0));
	Test->TestEqual(TEXT("Player core"), Core->GetDefinitionId(), FName((Choice & 1) ? TEXT("EMR_B01") : TEXT("FED_B01")));
	Test->TestEqual(TEXT("Shore"), Core->GetActorLocation().Y, Choice >= 2 ? 18500. : -18500.);
	Test->TestEqual(TEXT("Two active"), State->AliveCount(), 2);
	Test->TestEqual(TEXT("New player army"), Lines->Population(0), 3);
	Test->TestEqual(TEXT("New opposing army"), Lines->Population(1), 3);
	Test->TestEqual(TEXT("New research"), Lines->Age(1), 1);
	Test->TestTrue(TEXT("Player funds"), Harvest->GetEconomy(0)->GetBalance() == 2000 + 2 * (State->Step() / 20));
	Test->TestFalse(TEXT("Fog reset"), Fog->Contacts(0).Contains(Harvest->GetCore(1)));
	Test->TestTrue(TEXT("No stale orders"), World->GetSubsystem<URealmOrderRouter>()->GetQueue(Harvest->GetWorkers(0)[0]).IsEmpty());
	Test->TestNull(TEXT("No old report"), ActivePanel<URealmResult>(World));
	if (bReplay)
	{
		UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/L_Boot"));
		return true;
	}
	// Exercise the human command path before letting the computer finish the fight.
	auto Screen = [Player](FVector Point)
	{
		FVector2D Pixel;
		Player->ProjectWorldLocationToScreen(Point, Pixel);
		return Pixel;
	};
	const FVector Home = Core->GetActorLocation();
	const auto Pick = Screen(Registry->Find(Harvest->GetWorkers(0)[0])->GetActorLocation());
	Player->SelectScreen(Pick, Pick, false, true);
	Test->TestEqual(TEXT("Select both workers"), Player->GetSelectionCount(), 2);
	Test->TestTrue(TEXT("Gather"), Player->CommandAt(Screen(Home + FVector(0,3800,0)), false, false)
		== ERealmOrderResult::Accepted);
	const auto Site = Screen(Home + FVector(-1400,-1400,0));
	Player->ChooseBuilding((Choice & 1) ? TEXT("EMR_B03") : TEXT("FED_B03"));
	Test->TestTrue(TEXT("Construct infantry facility"), Player->ConfirmBuilding(Site));
	for (int32 I = 0; I < 340; ++I)
	{
		Nav->Step();
	}
	Player->SelectScreen(Site, Site, false, false);
	Test->TestTrue(TEXT("Train defender"), Player->OrderProduction((Choice & 1) ? TEXT("EMR_U03") : TEXT("FED_U03")));
	for (int32 I = 0; I < 12000 && !State->IsFinished(); ++I)
	{
		Nav->Step();
	}
	Test->TestTrue(TEXT("AI completed duel"), State->IsFinished() && State->Winner() == 1);
	Test->TestNotNull(TEXT("Report on screen"), ActivePanel<URealmResult>(World));
	const auto* PlayerStats = Combat->Report(0);
	Test->TestTrue(TEXT("Human delivery and training recorded"), PlayerStats && PlayerStats->Produced == 1
		&& PlayerStats->Income >= 2 * (State->Step() / 20) + 200 && PlayerStats->BuildingsLost >= 1);
	const auto* Stats = Combat->Report(1);
	if (Test->TestNotNull(TEXT("Winning report"), Stats))
	{
		Test->TestTrue(TEXT("Economy, army, research and kills"), Stats->Income > 2000 && Stats->Produced >= 5
			&& Stats->BuildingsDestroyed >= 1 && Stats->Age >= 2);
		Test->AddInfo(FString::Printf(TEXT("OPEN_2 case %d step %lld income %lld made %d kills %d/%d lost %d/%d age %d"),
			Choice, State->Step(), Stats->Income, Stats->Produced, Stats->UnitsDestroyed, Stats->BuildingsDestroyed,
			Stats->UnitsLost, Stats->BuildingsLost, Stats->Age));
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FRepeatDuel, FAutomationTestBase*, Test);

bool FRepeatDuel::Update()
{
	auto* Panel = ActivePanel<URealmResult>(AutomationCommon::GetAnyGameWorld());
	Test->TestTrue(TEXT("Play again"), Panel && Panel->Rematch());
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FDuelCapture, FString, Suffix);

bool FDuelCapture::Update()
{
	FString Path;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmDuelShot="), Path))
	{
		FScreenshotRequest::RequestScreenshot(Path + Suffix + TEXT(".png"), true, false);
	}
	return true;
}

bool FRealmDuelTravelTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	for (int32 Choice = 0; Choice < 4; ++Choice)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
		ADD_LATENT_AUTOMATION_COMMAND(FOpenDuelPanel(this));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.25f));
		if (!Choice)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDuelCapture(TEXT("-setup")));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.3f));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FConfigureDuel(this, Choice));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_OPEN")));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
		ADD_LATENT_AUTOMATION_COMMAND(FPlayDuel(this, Choice, false));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
		ADD_LATENT_AUTOMATION_COMMAND(FDuelCapture(FString::Printf(TEXT("-result%d"), Choice)));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.3f));
		ADD_LATENT_AUTOMATION_COMMAND(FRepeatDuel(this));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.75f));
		ADD_LATENT_AUTOMATION_COMMAND(FPlayDuel(this, Choice, true));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	}
	return true;
}

#endif
