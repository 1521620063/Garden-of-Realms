#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmAIStrategyComponent.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchTravel.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "SaveGame/RealmMatchSnapshot.h"
#include "Tests/RealmResearchMatch.h"

namespace
{
struct FOfflineWorld
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ARealmGameState* State = World->SpawnActor<ARealmGameState>();
	URealmNavigationSubsystem* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	FRealmMatchSnapshot Match;

	explicit FOfflineWorld(const URealmCatalogAsset& Data)
		: Match{Data, *State, *NewObject<URealmHarvestComponent>(State), *NewObject<URealmProductionComponent>(State),
			*NewObject<URealmCivilizationComponent>(State), *NewObject<URealmCombatComponent>(State), {}}
	{
		Nav->AfterMovement.AddUObject(&Match.Harvest, &URealmHarvestComponent::AdvanceOneStep);
		Nav->CombatPhase.AddUObject(&Match.Combat, &URealmCombatComponent::ResolveStep);
	}

	~FOfflineWorld() { World->DestroyWorld(false); }

	bool Start(const FRealmMatchConfig& Config)
	{
		FRealmLayoutData Layout;
		if (!URealmLayout::LoadForMatch(Config, Layout))
		{
			return false;
		}
		auto& Harvest = Match.Harvest;
		const int32 Seats = Config.Seats.Num();
		World->GetSubsystem<URealmOrderRouter>()->Start(Seats, Layout.HalfExtent);
		Nav->Configure(&Match.Data, false);
		Nav->ConfigureBay(Seats);
		Nav->Bay()->ConfigureLayout(Layout);
		for (const auto& Seat : Config.Seats)
		{
			if (!Harvest.OpenSeat(Seat, Layout.Starts[Seat.SpawnIndex])
				|| !Harvest.AddDeposit(Layout.NearMines[Seat.SpawnIndex], 12000, Seat.SeatId))
			{
				return false;
			}
		}
		auto* Sites = World->GetSubsystem<URealmConstructionSubsystem>();
		Sites->Start(&Match.Data, &Harvest, Layout.HalfExtent);
		Sites->Rules.ApplyLayout(Config.MapId, Layout);
		for (const auto& Woods : Layout.Woodlands)
		{
			Match.Civ.AddWoodland(Woods.Center, Woods.Direction);
		}
		for (const auto& Point : Layout.Expansions)
		{
			Harvest.AddDeposit(Point, 9000, MAX_uint8);
		}
		for (const auto& Point : Layout.RichMines)
		{
			Harvest.AddDeposit(Point, 18000, MAX_uint8);
		}
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Configure(&Match.Data, Seats);
		Fog->Advance();
		Match.Production.Configure(&Match.Data, &Harvest);
		Match.Civ.Configure(&Harvest, &Match.Production);
		Match.Combat.Configure(&Match.Data, &Harvest, &Match.Production, State);
		for (const auto& Seat : Config.Seats)
		{
			if (Seat.ControllerKind == ERealmControllerKind::AI)
			{
				auto* AI = NewObject<URealmAIStrategyComponent>(State);
				AI->Configure(Seat, Layout.NearMines[Seat.SpawnIndex], &Harvest, &Match.Production);
				Match.Strategies.Add(AI);
			}
		}
		return true;
	}
};
}

// CheckOfflineResume.ps1 starts a writer, waits for it to exit, then runs
// the reader against the same slots. Neither process uses the player's slot.
namespace
{
bool CheckProcessResume(FAutomationTestBase& Test, const URealmCatalogAsset& Data, const FString& Run, bool bRead)
{
	FGuid Id;
	if (!FGuid::ParseExact(Run, EGuidFormats::Digits, Id))
	{
		Test.AddError(TEXT("Expected a unique offline test run ID"));
		return false;
	}
	for (int32 Count = 2; Count <= MaxRealmSeats; ++Count)
	{
		FOfflineWorld Battle(Data);
		auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), Count, TEXT("FED"), Count - 1, 791);
		Config.Seats.Last().Difficulty = ERealmAIDifficulty::Hard;
		auto Slot = [&](int32 Step)
		{
			return FString::Printf(TEXT("RealmOffline_%s%d%04d"), *Run.Left(27), Count, Step);
		};
		FText Error;
		if (bRead)
		{
			FRealmOfflineSnapshot Input;
			if (!Test.TestTrue(TEXT("Read the other process's battle"), FRealmSaveGame::Read(Slot(1103), Input, Error)
				&& Input.Step == 1103 && Input.Match.Seats.Num() == Count && Input.Match.Seed == Config.Seed
				&& FRealmMatchSnapshot::Validate(Data, Input) && Battle.Match.RestoreFresh(Input)))
			{
				return false;
			}
			Config = Input.Match;
		}
		else if (!Test.TestTrue(TEXT("Start and schedule one hit"), Battle.Start(Config)
			&& Battle.Match.Combat.ScheduleImpact(1, Battle.Match.Harvest.GetCore(0), 37, 1104)))
		{
			return false;
		}

		const auto* Registry = Battle.World->GetSubsystem<URealmEntityRegistry>();
		const auto* Core = Cast<ARealmBuilding>(Registry->Find(Battle.Match.Harvest.GetCore(0)));
		if (!Test.TestNotNull(TEXT("Human core"), Core))
		{
			return false;
		}
		int32 Before = 0;
		for (int32 Step : {1103, 1104, 1200, 1600})
		{
			for (int64 I = Battle.Nav->SimulationStep(); I < Step; ++I)
			{
				Battle.Nav->Step();
			}
			if (Step == 1103)
			{
				Before = Core->GetHealth();
			}
			FRealmOfflineSnapshot Current;
			if (!Test.TestTrue(*FString::Printf(TEXT("Capture BAY_%d at %d"), Count, Step),
				Battle.Match.Capture(Config, Current) && Current.Step == Step
				&& (Step != 1104 || Core->GetHealth() == Before - 37)))
			{
				return false;
			}
			const auto Name = Slot(Step);
			if (!bRead)
			{
				if (!Test.TestTrue(TEXT("Write a unique reference slot"), !UGameplayStatics::DoesSaveGameExist(Name, 0)
					&& FRealmSaveGame::Write(Name, Current, Error)))
				{
					return false;
				}
			}
			else
			{
				FRealmOfflineSnapshot Reference;
				if (!Test.TestTrue(TEXT("Read uninterrupted reference"), FRealmSaveGame::Read(Name, Reference, Error)
					&& Reference.Step == Step && Reference.Match.Seats.Num() == Count))
				{
					return false;
				}
				if (Current.Simulation != Reference.Simulation)
				{
					int32 Offset = 0;
					while (Current.Simulation.IsValidIndex(Offset) && Reference.Simulation.IsValidIndex(Offset)
						&& Current.Simulation[Offset] == Reference.Simulation[Offset])
					{
						++Offset;
					}
					Test.AddError(FString::Printf(TEXT("Process mismatch BAY_%d at %d byte %d sizes %d/%d"),
						Count, Step, Offset, Current.Simulation.Num(), Reference.Simulation.Num()));
					return false;
				}
			}
			UE_LOG(LogTemp, Display, TEXT("OfflineProcess %s BAY_%d step %d bytes %d pid %u"),
				bRead ? TEXT("Read") : TEXT("Write"), Count, Step, Current.Simulation.Num(), FPlatformProcess::GetCurrentProcessId());
		}
	}
	return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveMatch, "GardenOfRealms.Save.Match",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveMatch::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FString Run;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmOfflineWrite="), Run))
	{
		return CheckProcessResume(*this, *Data, Run, false);
	}
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmOfflineRead="), Run))
	{
		return CheckProcessResume(*this, *Data, Run, true);
	}
	for (int32 Count = 2; Count <= MaxRealmSeats; ++Count)
	{
		auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), Count, TEXT("FED"), Count - 1, 791);
		Config.Seats.Last().Difficulty = ERealmAIDifficulty::Hard;
		FOfflineWorld Live(*Data);
		if (!TestTrue(TEXT("Start BAY with AI"), Live.Start(Config)))
		{
			return false;
		}
		const uint32 Core = Live.Match.Harvest.GetCore(0);
		auto* Building = CastChecked<ARealmBuilding>(Live.World->GetSubsystem<URealmEntityRegistry>()->Find(Core));
		const int32 Full = Building->GetHealth();
		if (!TestTrue(TEXT("Pending damage"), Live.Match.Combat.ScheduleImpact(1, Core, 37, 104)))
		{
			return false;
		}
		for (int32 Step = 1; Step <= 103; ++Step)
		{
			Live.Nav->Step();
		}
		const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
		ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
		FRealmOfflineSnapshot Save, Read, Check;
		FText Error;
		if (!TestTrue(TEXT("Write one file with every seat and subsystem"), Live.Match.Capture(Config, Save)
			&& Save.Step == 103 && FRealmSaveGame::Write(Slot, Save, Error) && FRealmSaveGame::Read(Slot, Read, Error)))
		{
			return false;
		}
		auto Broken = Read;
		Broken.Simulation.Pop();
		TestFalse(TEXT("Reject truncated final AI"), FRealmMatchSnapshot::Validate(*Data, Broken));
		Broken = Read;
		Broken.Simulation[0] ^= 1;
		TestFalse(TEXT("Reject incompatible simulation"), FRealmMatchSnapshot::Validate(*Data, Broken));
		Broken = Read;
		Broken.Simulation.Last() ^= 1;
		TestFalse(TEXT("Reject corrupt section"), FRealmMatchSnapshot::Validate(*Data, Broken));
		TestTrue(TEXT("An active match survives failed reads"), !Live.Match.RestoreFresh(Read)
			&& Live.Match.Capture(Config, Check) && Check.Simulation == Save.Simulation);
		FOfflineWorld Loaded(*Data);
		if (!TestTrue(TEXT("Validate in isolation"), FRealmMatchSnapshot::Validate(*Data, Read))
			|| !TestTrue(TEXT("Rebuild from file alone"), Loaded.Match.RestoreFresh(Read)
				&& Loaded.Match.Strategies.Num() == Count - 1))
		{
			return false;
		}
		auto* Other = CastChecked<ARealmBuilding>(Loaded.World->GetSubsystem<URealmEntityRegistry>()->Find(Core));
		for (int32 Step = 103; Step <= 310; ++Step)
		{
			if (Step != 103)
			{
				Live.Nav->Step();
				Loaded.Nav->Step();
			}
			if (Step > 105 && Step % 10)
			{
				continue;
			}
			FRealmOfflineSnapshot Original, Restored;
			if (!TestTrue(TEXT("Same match and single impact"), Live.Match.Capture(Config, Original)
				&& Loaded.Match.Capture(Read.Match, Restored) && Restored.Step == Step && Original.Step == Step
				&& Original.Simulation == Restored.Simulation && Other->GetHealth() == Full - (Step >= 104 ? 37 : 0)))
			{
				int32 Offset = 0;
				while (Original.Simulation.IsValidIndex(Offset) && Restored.Simulation.IsValidIndex(Offset)
					&& Original.Simulation[Offset] == Restored.Simulation[Offset])
				{
					++Offset;
				}
				AddError(FString::Printf(TEXT("BAY_%d step %d offset %d lengths %d/%d"), Count, Step, Offset,
					Original.Simulation.Num(), Restored.Simulation.Num()));
				return false;
			}
		}
		for (int32 I = 0; I < Count - 1; ++I)
		{
			TestTrue(TEXT("Active AI command streams"), Live.Match.Strategies[I]->OrdersIssued() > 0
				&& Loaded.Match.Strategies[I]->OrdersIssued() == Live.Match.Strategies[I]->OrdersIssued());
		}
	}
	return true;
}

#endif
