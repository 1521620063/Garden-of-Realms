#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmAIStrategyComponent.h"
#include "SaveGame/RealmSaveGame.h"
#include "SaveGame/RealmEntitySnapshot.h"
#include "SaveGame/RealmMovementSnapshot.h"
#include "SaveGame/RealmProductionSnapshot.h"
#include "Tests/RealmResearchMatch.h"
#include "Tests/RealmOfflineWorld.h"
#include "Core/RealmMatchTravel.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Crc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
bool CheckMixedBattle(FAutomationTestBase& Test, const URealmCatalogAsset& Data)
{
	const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 5, TEXT("FED"), 0, 791);
	FOfflineWorld Live(Data);
	if (!Test.TestTrue(TEXT("Start five factions"), Live.Start(Config)))
	{
		return false;
	}
	auto* Registry = Live.World->GetSubsystem<URealmEntityRegistry>();
	auto* Router = Live.World->GetSubsystem<URealmOrderRouter>();
	auto& Harvest = Live.Match.Harvest;
	auto& Lines = Live.Match.Production;
	auto& Civ = Live.Match.Civ;
	auto Core = [&](uint8 Seat) { return Registry->Find(Harvest.GetCore(Seat)); };
	auto Building = [&](uint8 Seat, FName Type, FVector Point)
	{
		auto* Site = Live.World->SpawnActor<ARealmBuilding>(Point, FRotator::ZeroRotator);
		const uint32 Id = Site->Initialize(Seat, Type);
		Site->SetMaxHealth(Data.GetCatalog().GetBuildings().FindChecked(Type).Health);
		return Id;
	};
	auto Unit = [&](uint8 Seat, FName Type, FVector Point)
	{
		auto* Actor = Live.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		const uint32 Id = Actor->Initialize(Seat, Type);
		Actor->SetMaxHealth(Data.GetCatalog().GetUnits().FindChecked(Type).Health);
		return Id;
	};
	auto AdvanceTo = [&](int64 Step)
	{
		while (Live.Nav->SimulationStep() < Step)
		{
			Live.Nav->Step();
		}
	};

	AdvanceTo(3300);
	if (!Test.TestTrue(TEXT("Five-seat fixture has the required bases and workers"),
		Core(0) && Core(1) && Core(3) && Core(4) && Harvest.GetWorkers(0).Num() == 2))
	{
		return false;
	}
	const FVector Temple = Core(3)->GetActorLocation() + FVector(-2500,1000,0);
	const uint32 Anchor = Building(3, TEXT("TAI_B04"), Temple);
	const uint32 Student = Unit(3, TEXT("TAI_U03"), Temple + FVector(650,0,0));
	Live.Nav->Step();
	const auto Workers = Harvest.GetWorkers(0);
	const uint32 Car = Workers[0], Loader = Workers[1];
	while (Live.Nav->SimulationStep() < 4439)
	{
		if (Live.Nav->SimulationStep() == 3600)
		{
			Registry->Find(Car)->SetActorLocation(FVector(-750,-3200,0));
			FRealmOrder Enter;
			Enter.Sequence = 1;
			Enter.UnitIds = {Car};
			Enter.RoadLayer = 1;
			Enter.Destination = FVector(170,0,0);
			if (!Test.TestTrue(TEXT("Move a worker onto the open road"), Router->Submit(0, Enter) == ERealmOrderResult::Accepted))
			{
				return false;
			}
		}
		Civ.Cultivation.RecordEngagement(Student);
		Live.Nav->Step();
	}

	if (!Test.TestTrue(TEXT("Required units survive until setup"), Registry->Find(Student) && Registry->Find(Loader)))
	{
		return false;
	}
	const FVector Home = Core(0)->GetActorLocation();
	const uint32 Barracks = Building(0, TEXT("FED_B03"), Home + FVector(-2500,1000,0));
	const FVector Camp = Core(1)->GetActorLocation() + FVector(-2500,1000,0);
	const uint32 Shop = Building(1, TEXT("EMR_B03"), Camp);
	const uint32 Beast = Unit(1, TEXT("EMR_U09"), Camp + FVector(700,0,0));
	const uint32 Fallen = Unit(4, TEXT("NGT_U03"), Core(4)->GetActorLocation() + FVector(2500,0,0));
	const FVector MinePoint = Home + FVector(3000,1200,0);
	const uint32 Mine = Harvest.AddDeposit(MinePoint, 500, 0);
	Registry->Find(Loader)->SetActorLocation(MinePoint - FVector(300,550,0));
	Live.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	FRealmOrder Gather;
	Gather.Kind = ERealmOrderKind::Interact;
	Gather.Sequence = 2;
	Gather.UnitIds = {Loader};
	Gather.TargetEntityId = Mine;
	FRealmOrder Retreat;
	Retreat.Kind = ERealmOrderKind::Ability;
	Retreat.DefinitionId = TEXT("TAI_A16");
	Retreat.TargetEntityId = Anchor;
	if (!Test.TestTrue(TEXT("Start loading"), Router->Submit(0, Gather) == ERealmOrderResult::Accepted)
		|| !Test.TestTrue(TEXT("Start retreat"), Civ.Cultivation.ApplyOrder(Retreat, *Registry->Find(Student)) == ERealmOrderResult::Accepted)
		|| !Test.TestTrue(TEXT("Pack workshop"), Civ.Workshops.Pack(Beast, Shop))
		|| !Test.TestTrue(TEXT("Queue two recruits"), Lines.Queue(0, Barracks, TEXT("FED_U03")) && Lines.Queue(0, Barracks, TEXT("FED_U04")))
		|| !Test.TestTrue(TEXT("Schedule lamp and impact"), Live.Match.Combat.ScheduleImpact(0, Fallen, 10000, 4499)
			&& Live.Match.Combat.ScheduleImpact(1, Harvest.GetCore(0), 37, 4500)))
	{
		return false;
	}
	AdvanceTo(4499);
	uint32 Lamp = 0;
	for (uint32 Id : Registry->OwnedIds(4))
	{
		const auto* Soul = Cast<ARealmSoulLamp>(Registry->Find(Id));
		if (Soul && Soul->DeathId == Fallen)
		{
			Lamp = Id;
		}
	}
	const auto& Jobs = Lines.GetJobs(Barracks);
	const auto* Packing = Civ.Workshops.Find(Beast);
	if (!Test.TestTrue(TEXT("Inside gate"), Live.Nav->GetLayer(Car) == 1 && Live.Nav->Bay()->IsOldRoadOpen())
		|| !Test.TestTrue(TEXT("Half paid and unpaid"), Jobs.Num() == 2 && Jobs[0].Paid == 50 && Jobs[1].Paid == 0
			&& Lines.Reserved(0) == 1)
		|| !Test.TestTrue(TEXT("Retreat and camp timers"), Civ.Cultivation.Remaining(Anchor) == 340
			&& Packing && Packing->Remaining == 60)
		|| !Test.TestTrue(TEXT("New ground lamp"), Lamp != 0))
	{
		return false;
	}

	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
	FText Error;
	FRealmOfflineSnapshot Saved, Read;
	if (!Test.TestTrue(TEXT("Save combined battle"), Live.Match.Capture(Config, Saved)
		&& FRealmSaveGame::Write(Slot, Saved, Error) && FRealmSaveGame::Read(Slot, Read, Error))
		|| !Test.TestTrue(TEXT("Validate combined battle"), FRealmMatchSnapshot::Validate(Data, Read)))
	{
		return false;
	}
	FRealmOfflineSnapshot Unchanged;
	if (!Test.TestTrue(TEXT("Truncate the isolated file"), UGameplayStatics::SaveDataToSlot({1, 2, 3}, Slot, 0)))
	{
		return false;
	}
	const bool bCorruptLoaded = FRealmSaveGame::Read(Slot, Read, Error);
	if (!Test.TestTrue(TEXT("RoundTrip"), !bCorruptLoaded && !Error.IsEmpty()
		&& Read.Simulation == Saved.Simulation && Live.Match.Capture(Config, Unchanged)
		&& Unchanged.Step == Saved.Step && Unchanged.Simulation == Saved.Simulation))
	{
		return false;
	}
	FOfflineWorld Loaded(Data);
	if (!Test.TestTrue(TEXT("Restore all systems together"), Loaded.Match.RestoreFresh(Read)))
	{
		return false;
	}
	const int32 Health = CastChecked<ARealmBuilding>(Core(0))->GetHealth();
	auto* Other = Loaded.World->GetSubsystem<URealmEntityRegistry>();
	const auto* Castle = Cast<ARealmBuilding>(Other->Find(Harvest.GetCore(0)));
	auto& Copy = Loaded.Match;
	for (int32 Step : {4499, 4500, 4501, 4558, 4559, 4560, 4760, 4839})
	{
		AdvanceTo(Step);
		while (Loaded.Nav->SimulationStep() < Step)
		{
			Loaded.Nav->Step();
		}
		FRealmOfflineSnapshot A, B;
		if (!Test.TestTrue(*FString::Printf(TEXT("RoundTrip at %d"), Step), Live.Match.Capture(Config, A)
			&& Copy.Capture(Read.Match, B) && A.Step == Step && B.Step == Step && A.Simulation == B.Simulation
			&& Castle && Castle->GetHealth() == Health - (Step >= 4500 ? 37 : 0)
			&& Loaded.Nav->Bay()->IsOldRoadOpen() == (Step < 4500)))
		{
			return false;
		}
		if (Step == 4558)
		{
			Test.TestEqual(TEXT("Still loading after 119 steps"), Copy.Harvest.Stock(Mine), 500);
		}
		if (Step == 4559)
		{
			const auto* Moving = Copy.Civ.Workshops.Find(Beast);
			const auto& Queue = Copy.Production.GetJobs(Barracks);
			Test.TestTrue(TEXT("Single load, one recruit and one packed camp"), Copy.Harvest.Cargo(Loader) == 100
				&& Copy.Harvest.Stock(Mine) == 400 && Queue.Num() == 1 && Queue[0].Paid == 0
				&& Moving && Moving->Phase == ERealmCampPhase::Travelling);
		}
	}
	Test.AddInfo(FString::Printf(TEXT("Mixed battle: %d bytes, 8 checkpoints from 4499 to 4839, damage %d"),
		Saved.Simulation.Num(), Health - Castle->GetHealth()));
	return Test.TestTrue(TEXT("Evacuated and promoted"), Other->Find(Car) && Loaded.Nav->GetLayer(Car) == 0
		&& Copy.Civ.Cultivation.Rank(Student) == 1 && !Copy.Civ.Cultivation.Retreating(Student));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveRoundTrip, "GardenOfRealms.Save.RoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveRoundTrip::RunTest(const FString& Parameters)
{
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	FText Error;
	FRealmOfflineSnapshot Loaded;
	Loaded.Step = 47;
	TestTrue(TEXT("Missing slot leaves destination untouched"),
		!FRealmSaveGame::Read(Slot, Loaded, Error) && !Error.IsEmpty() && Loaded.Step == 47);
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(Slot + TEXT("_Previous"), 0);
	};

	FRealmOfflineSnapshot Input;
	Input.Simulation = {0, 4, 255, 83};
	for (int32 Count = 2; Count <= MaxRealmSeats; ++Count)
	{
		Input.Match = URealmMatchTravel::Skirmish(TEXT("BAY"), Count, TEXT("NGT"), Count - 1, -782);
		Input.Match.Seats[1].Difficulty = ERealmAIDifficulty::Hard;
		Input.Step = 3600 + Count;
		Input.Simulation[0] = Count;
		if (!TestTrue(TEXT("Write isolated slot"), FRealmSaveGame::Write(Slot, Input, Error) && Error.IsEmpty())
			|| !TestTrue(TEXT("Read saved layout"), FRealmSaveGame::Read(Slot, Loaded, Error)
				&& Loaded.Match.Seats.Num() == Count && Error.IsEmpty()))
		{
			return false;
		}
		TestTrue(TEXT("RoundTrip"), Loaded.Step == Input.Step && Loaded.Simulation == Input.Simulation
			&& Loaded.Match.Seed == Input.Match.Seed && Loaded.Match.LayoutId == Input.Match.LayoutId
			&& Loaded.Match.MapId == TEXT("BAY"));
		for (int32 I = 0; I < Count; ++I)
		{
			const auto& A = Input.Match.Seats[I];
			const auto& B = Loaded.Match.Seats[I];
			TestTrue(TEXT("Preserve seats"), A.SeatId == B.SeatId && A.SpawnIndex == B.SpawnIndex
				&& A.ControllerKind == B.ControllerKind && A.CivilizationId == B.CivilizationId
				&& A.Difficulty == B.Difficulty && A.bReady == B.bReady);
		}
	}
	TArray<uint8> Good;
	if (!TestTrue(TEXT("Inspect actual save file"), UGameplayStatics::LoadDataFromSlot(Good, Slot, 0) && Good.Num() > 36))
	{
		return false;
	}
	auto Reject = [&](const FRealmOfflineSnapshot& Invalid)
	{
		TArray<uint8> Bytes;
		TestTrue(TEXT("Invalid candidate preserves current file"), !FRealmSaveGame::Write(Slot, Invalid, Error)
			&& !Error.IsEmpty() && UGameplayStatics::LoadDataFromSlot(Bytes, Slot, 0) && Bytes == Good);
	};
	auto Invalid = Input;
	Invalid.Match.RulesVersion++;
	Reject(Invalid);
	Invalid = Input;
	Invalid.Match.ContentRevision++;
	Reject(Invalid);
	Invalid = Input;
	Invalid.Match.Seats[1].ControllerKind = ERealmControllerKind::Human;
	Reject(Invalid);
	Invalid = Input;
	Invalid.Match.Seats[1].CivilizationId = Invalid.Match.Seats[0].CivilizationId;
	Reject(Invalid);
	Invalid = Input;
	Invalid.Match.Seats[1].SpawnIndex = Invalid.Match.Seats[0].SpawnIndex;
	Reject(Invalid);
	Invalid = Input;
	Invalid.Simulation.Reset();
	Reject(Invalid);
	Invalid = Input;
	Invalid.Match.MapId = TEXT("SEA");
	Reject(Invalid);
	Invalid = Input;
	Invalid.Step = -1;
	Reject(Invalid);
	TestFalse(TEXT("Reject invalid slot path"), FRealmSaveGame::Write(TEXT("../RealmOffline"), Input, Error));

	const FString File = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav"));
	auto& Files = FPlatformFileManager::Get().GetPlatformFile();
	if (TestTrue(TEXT("Lock current save"), Files.SetReadOnly(*File, true)))
	{
		ON_SCOPE_EXIT { Files.SetReadOnly(*File, false); };
		Invalid = Input;
		++Invalid.Step;
		Reject(Invalid);
	}

	auto Corrupt = [&](const TArray<uint8>& Bytes)
	{
		TArray<uint8> After;
		TestTrue(TEXT("Damage only the test slot"), UGameplayStatics::SaveDataToSlot(Bytes, Slot, 0));
		TestTrue(TEXT("Reject corruption without changing destination or file"),
			!FRealmSaveGame::Read(Slot, Loaded, Error) && !Error.IsEmpty()
			&& Loaded.Step == Input.Step && Loaded.Simulation == Input.Simulation
			&& UGameplayStatics::LoadDataFromSlot(After, Slot, 0) && After == Bytes);
	};
	// Valid checksum, incompatible rules / content, or impossible payload length.
	for (int32 Offset : {12, 16, 32})
	{
		auto Other = Good;
		Other[Offset] ^= 1;
		const uint32 Crc = FCrc::MemCrc32(Other.GetData() + 4, Other.Num() - 4);
		FMemory::Memcpy(Other.GetData(), &Crc, sizeof(Crc));
		Corrupt(Other);
		if (Offset != 32)
		{
			TestTrue(TEXT("Explain incompatible version"), Error.ToString().Contains(TEXT("版本")));
		}
	}
	auto Damaged = Good;
	Damaged.Last() ^= 1;
	Corrupt(Damaged);
	Damaged = Good;
	Damaged.Add(0);
	Corrupt(Damaged);
	Corrupt({1, 2, 3});
	FRealmOfflineSnapshot Previous;
	TestTrue(TEXT("Recover last verified generation"), FRealmSaveGame::Read(Slot, Previous, Error, true)
		&& Previous.Step == 3604 && Previous.Match.Seats.Num() == 4 && Previous.Simulation.Num() == 4
		&& Previous.Simulation[0] == 4);
	TestTrue(TEXT("New write keeps a readable backup even after corruption"),
		FRealmSaveGame::Write(Slot, Input, Error) && FRealmSaveGame::Read(Slot, Previous, Error, true)
		&& Previous.Step == 3604 && FRealmSaveGame::Read(Slot, Loaded, Error) && Loaded.Step == 3605);
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	return TestNotNull(TEXT("Catalog"), Data) && CheckMixedBattle(*this, *Data);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveProduction, "GardenOfRealms.Save.Production",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveProduction::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	using Snapshot = FRealmProductionSnapshot;
	FRealmOfflineSnapshot Save;
	Save.Match = URealmMatchTravel::Duel(false, 0, 432);
	FResearchMatch Original(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
	const FVector Position(-4700, -4300, 0);
	const uint32 Barracks = Original.Building(TEXT("_B03"), Position);
	Original.Queue(TEXT("FED_T01"));
	Original.Queue(TEXT("Age2"));
	Original.Work(1600);
	const auto Study = Original.Queue(TEXT("FED_T02"));
	const auto Rifle = Original.Lines->Queue(0, Barracks, TEXT("FED_U03"));
	const auto Waiting = Original.Lines->Queue(0, Barracks, TEXT("FED_U04"));
	Original.Work(60);
	Original.Lines->SetPaused(0, Original.Lab, true);
	const auto Cancelled = Original.Lines->Queue(0, Barracks, TEXT("FED_U05"));
	if (!TestTrue(TEXT("Half paid, second unpaid, research paused"), Study && Rifle && Waiting
		&& Original.Lines->Cancel(Cancelled) && Original.Lines->Reserved(0) == 1
		&& Original.Lines->GetJobs(Barracks).Num() == 2 && Original.Lines->GetJobs(Barracks)[0].Paid == 50
		&& Original.Lines->GetJobs(Barracks)[1].Paid == 0 && Original.Lines->GetJobs(Original.Lab)[0].bPaused))
	{
		return false;
	}
	for (int32 I = 0; I < 19; ++I)
	{
		Original.Wallet->AdvanceOneStep(true);
	}
	Original.Harvest->GetEconomy(1)->Spend(731);
	const int32 Balance = Original.Wallet->GetBalance();
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
	FText Error;
	FRealmOfflineSnapshot Read;
	if (!TestTrue(TEXT("Save real orders and research"), Snapshot::Capture(*Original.Lines, Save.Match, Save.Simulation)
		&& FRealmSaveGame::Write(Slot, Save, Error) && FRealmSaveGame::Read(Slot, Read, Error)))
	{
		return false;
	}
	FResearchMatch Loaded(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
	const int32 Before = Loaded.Wallet->GetBalance();
	TestTrue(TEXT("Missing building aborts before changing any seat"),
		!Snapshot::Restore(*Loaded.Lines, Read.Match, Read.Simulation) && Loaded.Wallet->GetBalance() == Before
		&& Loaded.Lines->Age(0) == 1 && Loaded.Lines->GetJobs(Loaded.Lab).IsEmpty());
	TestEqual(TEXT("Matching entity id"), Loaded.Building(TEXT("_B03"), Position), Barracks);
	auto Broken = Read.Simulation;
	Broken.Pop();
	TestTrue(TEXT("Truncated snapshot leaves destination untouched"),
		!Snapshot::Restore(*Loaded.Lines, Read.Match, Broken) && Loaded.Wallet->GetBalance() == Before
		&& Loaded.Lines->Age(0) == 1 && Loaded.Lines->Reserved(0) == 0);
	int32 Produced = 0;
	Loaded.Lines->OnProduced.AddLambda([&](ARealmUnit*) { ++Produced; });
	TArray<uint8> RoundTrip;
	if (!TestTrue(TEXT("Repeat restore has no side effects"), Snapshot::Restore(*Loaded.Lines, Read.Match, Read.Simulation)
		&& Snapshot::Restore(*Loaded.Lines, Read.Match, Read.Simulation)
		&& Snapshot::Capture(*Loaded.Lines, Read.Match, RoundTrip) && RoundTrip == Save.Simulation
		&& Loaded.Lines->Age(0) == 2 && Loaded.Lines->HasTechnology(0, TEXT("FED_T01"))
		&& Loaded.Lines->Reserved(0) == 1 && Loaded.Wallet->GetBalance() == Balance && Produced == 0
		&& Loaded.Harvest->GetEconomy(1)->GetBalance() == Original.Harvest->GetEconomy(1)->GetBalance()))
	{
		return false;
	}
	Loaded.Wallet->AdvanceOneStep(true);
	Loaded.Work(1);
	TestTrue(TEXT("Twentieth income tick, no repeat charge"), Loaded.Wallet->GetBalance() == Balance + 2
		&& Loaded.Wallet->GetIncome() == 2 && Loaded.Lines->GetJobs(Barracks)[0].Steps == 61
		&& Loaded.Lines->GetJobs(Loaded.Lab)[0].Steps == 60);
	Loaded.Work(59);
	TestTrue(TEXT("Exactly one recruit, unpaid tail"), Produced == 1 && Loaded.Lines->Reserved(0) == 0
		&& Loaded.Wallet->GetBalance() == Balance + 2 - 50 && Loaded.Lines->GetJobs(Barracks).Num() == 1
		&& Loaded.Lines->GetJobs(Barracks)[0].Id == Waiting && Loaded.Lines->GetJobs(Barracks)[0].Paid == 0);
	TestTrue(TEXT("Do not recycle cancelled IDs"), Loaded.Lines->Queue(0, Barracks, TEXT("FED_U05")) == Cancelled + 1);
	Loaded.Lines->SetPaused(0, Loaded.Lab, false);
	Loaded.Work(640);
	TestTrue(TEXT("Finish research once"), Loaded.Lines->Studies(0) == 2
		&& Loaded.Lines->ResearchFor(0)->CargoLimit() == 120 && Loaded.Lines->GetJobs(Loaded.Lab).IsEmpty());
	Original.Wallet->Spend(Balance);
	Original.Work(2);
	TArray<uint8> Stalled;
	FResearchMatch Starved(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
	Starved.Building(TEXT("_B03"), Position);
	if (!TestTrue(TEXT("Insufficient funds keeps reservation"), Snapshot::Capture(*Original.Lines, Save.Match, Stalled)
		&& Snapshot::Restore(*Starved.Lines, Save.Match, Stalled) && Starved.Lines->GetJobs(Barracks).Num() == 2
		&& Starved.Lines->GetJobs(Barracks)[0].bNeedsFunds && Starved.Lines->Reserved(0) == 1))
	{
		return false;
	}
	Starved.Work(5);
	TestTrue(TEXT("Refund only actual installments once"), Starved.Wallet->GetBalance() == 0
		&& Starved.Lines->Cancel(Rifle) && !Starved.Lines->Cancel(Rifle) && Starved.Lines->Cancel(Waiting)
		&& Starved.Wallet->GetBalance() == 50 && Starved.Lines->Reserved(0) == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveResearch, "GardenOfRealms.Save.Research",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveResearch::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	using Snapshot = FRealmProductionSnapshot;
	int32 Completed = 0;
	for (const TCHAR* Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")})
	{
		const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, FName(Code), 0, 123);
		const FString Rival = Config.Seats[1].CivilizationId.ToString();
		FResearchMatch Source(Data, Code, NAME_None, *Rival);
		FResearchMatch Target(Data, Code, NAME_None, *Rival);
		TArray<uint8> Bytes;
		for (int32 Tier = 1; Tier <= 3; ++Tier)
		{
			if (Tier > 1)
			{
				Source.Queue(Tier == 2 ? TEXT("Age2") : TEXT("Age3"));
				Source.Work(Tier == 2 ? 1199 : 1799);
				if (!TestTrue(TEXT("Restore on last age step"), Snapshot::Capture(*Source.Lines, Config, Bytes)
					&& Snapshot::Restore(*Target.Lines, Config, Bytes) && Target.Lines->Age(0) == Tier - 1))
				{
					return false;
				}
				Source.Work(1);
				Target.Work(1);
				TestTrue(TEXT("Pay final age installment once"), Target.Lines->Age(0) == Tier
					&& Target.Wallet->GetBalance() == Source.Wallet->GetBalance());
			}
			for (int32 Branch = 0; Branch < 4; ++Branch)
			{
				const auto Tech = Source.Type(*FString::Printf(TEXT("_T%02d"), Branch * 3 + Tier));
				if (!TestTrue(TEXT("Queue technology"), Source.Queue(Tech) != 0))
				{
					return false;
				}
				Source.Work(Data->GetCatalog().GetTechnologies().FindChecked(Tech).Seconds * 20 - 1);
				if (!TestTrue(*Tech.ToString(), Snapshot::Capture(*Source.Lines, Config, Bytes)
					&& Snapshot::Restore(*Target.Lines, Config, Bytes) && !Target.Lines->HasTechnology(0, Tech)))
				{
					return false;
				}
				Source.Work(1);
				Target.Work(1);
				TArray<uint8> Control, Resumed;
				Completed += TestTrue(TEXT("Resume equals uninterrupted research"),
					Target.Lines->HasTechnology(0, Tech) && !Target.Queue(Tech)
					&& Snapshot::Capture(*Source.Lines, Config, Control)
					&& Snapshot::Capture(*Target.Lines, Config, Resumed) && Resumed == Control);
			}
		}
		TestTrue(TEXT("Reopen full technology tree"), Snapshot::Capture(*Source.Lines, Config, Bytes)
			&& Snapshot::Restore(*Target.Lines, Config, Bytes) && Target.Lines->Studies(0) == 12
			&& Target.Lines->Capacity(0) == 80);
	}
	TestEqual(TEXT("All five civilizations"), Completed, 60);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveHaul, "GardenOfRealms.Save.Harvest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveHaul::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	using Snapshot = FRealmProductionSnapshot;
	const auto Match = URealmMatchTravel::Duel(false, 0, 432);
	FResearchMatch Control(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
	const auto Workers = Control.Harvest->GetWorkers(0);
	auto Start = [&](FResearchMatch& M)
	{
		const uint32 Mine = M.Harvest->AddDeposit(FVector(0,3800,0), 145, 0);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		FRealmOrder Gather;
		Gather.Sequence = 1;
		Gather.Kind = ERealmOrderKind::Interact;
		Gather.UnitIds = M.Harvest->GetWorkers(0);
		Gather.TargetEntityId = Mine;
		TestTrue(TEXT("Gather at a visible deposit"), M.Router->Submit(0, Gather) == ERealmOrderResult::Accepted);
		return Mine;
	};
	const uint32 Mine = Start(Control);
	const int32 Initial = Control.Wallet->GetBalance();
	auto Step = [&](FResearchMatch& M, int32 Tick)
	{
		// Hold actors at the exact docks to isolate loading, waiting and unloading from movement.
		for (int32 Index = 0; Index < Workers.Num(); ++Index)
		{
			// The second truck changes bays on the tick after the first truck releases it.
			const FVector Dock = Tick <= 120 + Index ? FVector(Tick == 121 ? -300 : (Index - 1) * 300, 3250, 0)
				: FVector(0, 1850 + (Index == 1 && Tick <= 160 ? 300 : 0), 0);
			M.Registry->Find(Workers[Index])->SetActorLocation(Dock);
		}
		M.Harvest->AdvanceOneStep();
	};
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(Slot + TEXT("_Previous"), 0);
	};
	int32 Current = 0;
	for (int32 At : {60, 120, 121, 140, 159, 160, 199})
	{
		while (Current < At)
		{
			Step(Control, ++Current);
		}
		FRealmOfflineSnapshot Save, Read;
		Save.Match = Match;
		Save.Step = At;
		FText Error;
		if (!TestTrue(TEXT("Save convoy to independent slot"), Snapshot::Capture(*Control.Lines, Match, Save.Simulation)
			&& FRealmSaveGame::Write(Slot, Save, Error) && FRealmSaveGame::Read(Slot, Read, Error)))
		{
			return false;
		}
		FResearchMatch Loaded(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
		TestEqual(TEXT("Restore same deposit"), Start(Loaded), Mine);
		const int32 Before = Loaded.Wallet->GetBalance();
		auto Short = Read.Simulation;
		Short.Pop();
		TestTrue(TEXT("Broken convoy keeps the destination intact"), !Snapshot::Restore(*Loaded.Lines, Match, Short)
			&& Loaded.Wallet->GetBalance() == Before && Loaded.Harvest->Stock(Mine) == 145);
		if (At == 140)
		{
			// Both workers share the one unloading line at this point.
			auto Duplicate = Read.Simulation;
			FMemory::Memcpy(Duplicate.GetData() + Duplicate.Num() - sizeof(uint32), &Workers[0], sizeof(uint32));
			TestTrue(TEXT("Duplicate berth rejected before restoring funds or stock"),
				!Snapshot::Restore(*Loaded.Lines, Match, Duplicate) && Loaded.Wallet->GetBalance() == Before
				&& Loaded.Harvest->Stock(Mine) == 145 && !Loaded.Harvest->Cargo(Workers[0]));
		}
		if (!TestTrue(TEXT("Restore both trucks twice"), Snapshot::Restore(*Loaded.Lines, Match, Read.Simulation)
			&& Snapshot::Restore(*Loaded.Lines, Match, Read.Simulation)
			&& Loaded.Harvest->Stock(Mine) == Control.Harvest->Stock(Mine)
			&& Loaded.Harvest->Cargo(Workers[0]) == Control.Harvest->Cargo(Workers[0])
			&& Loaded.Harvest->Cargo(Workers[1]) == Control.Harvest->Cargo(Workers[1])))
		{
			return false;
		}
		TArray<uint8> Resaved;
		TestTrue(TEXT("Exact convoy state"), Snapshot::Capture(*Loaded.Lines, Match, Resaved) && Resaved == Read.Simulation);
		for (int32 Tick = At + 1; Tick <= 201; ++Tick)
		{
			Step(Loaded, Tick);
			const int32 Credit = (Tick >= 160 ? 100 : 0) + (Tick >= 200 ? 45 : 0);
			if (!TestTrue(*FString::Printf(TEXT("Save %d, tick %d"), At, Tick),
				Loaded.Wallet->GetBalance() == Initial + Credit + (Tick / 20) * 2
				&& Loaded.Harvest->Stock(Mine) == (Tick < 120 ? 145 : Tick == 120 ? 45 : 0)
				&& Loaded.Harvest->Cargo(Workers[0]) == (Tick >= 120 && Tick < 160 ? 100 : 0)
				&& Loaded.Harvest->Cargo(Workers[1]) == (Tick >= 121 && Tick < 200 ? 45 : 0)
				&& Loaded.Harvest->FullLoad(Workers[0]) == (Tick >= 120 && Tick < 160)
				&& !Loaded.Harvest->FullLoad(Workers[1])))
			{
				return false;
			}
		}
		TestTrue(TEXT("Reject both old delivery IDs"), !Loaded.Wallet->Deliver(1, 100) && !Loaded.Wallet->Deliver(2, 45));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveMovement, "GardenOfRealms.Save.Movement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveMovement::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	using Motion = FRealmMovementSnapshot;
	using Economy = FRealmProductionSnapshot;
	const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, TEXT("FED"), 0, 123);
	FResearchMatch Live(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
	auto Prepare = [](FResearchMatch& M)
	{
		const auto Mine = M.Harvest->AddDeposit(FVector(0,3800,0), 145, 0);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		M.Nav->AfterMovement.AddUObject(M.Harvest, &URealmHarvestComponent::AdvanceOneStep);
		return Mine;
	};
	const uint32 Mine = Prepare(Live);
	const auto Workers = Live.Harvest->GetWorkers(0);
	const int32 Initial = Live.Wallet->GetBalance();
	FRealmOrder Gather;
	Gather.Sequence = 1;
	Gather.Kind = ERealmOrderKind::Interact;
	Gather.UnitIds = Workers;
	Gather.TargetEntityId = Mine;
	FRealmOrder Move;
	Move.Sequence = 2;
	Move.UnitIds = Workers;
	Move.Destination = FVector(-4200,1400,0);
	Move.bAppend = true;
	if (!TestTrue(TEXT("Harvest then leave"), Live.Router->Submit(0, Gather) == ERealmOrderResult::Accepted
		&& Live.Router->Submit(0, Move) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	FRealmOrder Rejected;
	Rejected.Sequence = 3;
	TestTrue(TEXT("Consume invalid order"), Live.Router->Submit(0, Rejected) == ERealmOrderResult::InvalidSource);
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(Slot + TEXT("_Previous"), 0);
	};
	for (int32 At : {8, 155, 265})
	{
		while (Live.Nav->SimulationStep() < At)
		{
			Live.Nav->Step();
		}
		TArray<uint8> Ledger;
		FRealmOfflineSnapshot Save, Read;
		Save.Match = Config;
		Save.Step = At;
		FText Error;
		if (!TestTrue(TEXT("Store current march and pending commands"),
			Economy::Capture(*Live.Lines, Config, Ledger) && Motion::Capture(*Live.Nav, Config, Save.Simulation)
			&& FRealmSaveGame::Write(Slot, Save, Error) && FRealmSaveGame::Read(Slot, Read, Error)))
		{
			return false;
		}
		FResearchMatch Loaded(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
		TestEqual(TEXT("Matching mine"), Prepare(Loaded), Mine);
		const FVector Start = Loaded.Registry->Find(Workers[0])->GetActorLocation();
		auto Short = Read.Simulation;
		Short.Pop();
		TestTrue(TEXT("Truncated route has no side effects"), !Motion::Restore(*Loaded.Nav, Config, At, Short)
			&& !Motion::Restore(*Loaded.Nav, Config, At + 1, Read.Simulation)
			&& Loaded.Nav->SimulationStep() == 0 && Loaded.Router->ActiveIds().IsEmpty()
			&& Loaded.Registry->Find(Workers[0])->GetActorLocation() == Start);
		if (!TestTrue(TEXT("Resume without reissuing commands"), Economy::Restore(*Loaded.Lines, Config, Ledger)
			&& Motion::Restore(*Loaded.Nav, Config, Read.Step, Read.Simulation)
			&& Loaded.Router->Submit(0, Rejected) == ERealmOrderResult::Replay))
		{
			return false;
		}
		const int32 End = At == 8 ? 155 : At == 155 ? 265 : 540;
		for (int32 Tick = At; Tick <= End; ++Tick)
		{
			if (Tick > At)
			{
				Live.Nav->Step();
				Loaded.Nav->Step();
			}
			TArray<uint8> Control, Resumed;
			if (!TestTrue(*FString::Printf(TEXT("March at %d after save %d"), Tick, At),
				Motion::Capture(*Live.Nav, Config, Control) && Motion::Capture(*Loaded.Nav, Config, Resumed)
				&& Control == Resumed && Live.Harvest->Stock(Mine) == Loaded.Harvest->Stock(Mine)
				&& Live.Wallet->GetBalance() == Loaded.Wallet->GetBalance()
				&& Live.Harvest->Cargo(Workers[0]) == Loaded.Harvest->Cargo(Workers[0])
				&& Live.Harvest->Cargo(Workers[1]) == Loaded.Harvest->Cargo(Workers[1])))
			{
				return false;
			}
		}
	}
	TestTrue(TEXT("Pay both trips once then complete appended moves"), Live.Harvest->Stock(Mine) == 0
		&& Live.Wallet->GetBalance() == Initial + 145 + 54 && Live.Router->ActiveIds().IsEmpty()
		&& Live.Registry->Find(Workers[0])->GetActorLocation().X < -3800);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveGate, "GardenOfRealms.Save.Gate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveGate::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	using Snapshot = FRealmMovementSnapshot;
	const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, TEXT("FED"), 0, 72);
	auto Setup = [Catalog]()
	{
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		Nav->Configure(Catalog, false);
		Nav->ConfigureBay(2);
		World->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
		World->SpawnActor<ARealmUnit>(FVector(-750,-3200,0), FRotator::ZeroRotator)->Initialize(0, TEXT("FED_U01"));
		return World;
	};
	auto* World = Setup();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const uint32 Car = Registry->OwnedIds(0)[0];
	for (int32 I = 0; I < 3600; ++I)
	{
		Nav->Step();
	}
	FRealmOrder Enter;
	Enter.Sequence = 1;
	Enter.UnitIds = {Car};
	Enter.RoadLayer = 1;
	Enter.Destination = FVector(170,0,0);
	if (!TestTrue(TEXT("Enter the actual open road"), Nav->Bay()->IsOldRoadOpen()
		&& World->GetSubsystem<URealmOrderRouter>()->Submit(0, Enter) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	for (int32 At : {4499, 4520})
	{
		while (Nav->SimulationStep() < At)
		{
			Nav->Step();
		}
		TArray<uint8> Bytes;
		auto* Reload = Setup();
		ON_SCOPE_EXIT { Reload->DestroyWorld(false); };
		auto* Other = Reload->GetSubsystem<URealmNavigationSubsystem>();
		if (!TestTrue(TEXT("Resume parked and evacuating cars inside the gate"),
			Nav->GetLayer(Car) == 1 && Nav->Bay()->IsOldRoadOpen() == (At < 4500)
			&& Snapshot::Capture(*Nav, Config, Bytes) && Snapshot::Restore(*Other, Config, At, Bytes)))
		{
			return false;
		}
		const int32 End = At == 4499 ? 4520 : 4760;
		for (int32 Tick = At; Tick <= End; ++Tick)
		{
			if (Tick > At)
			{
				Nav->Step();
				Other->Step();
			}
			const FVector Pos = Reload->GetSubsystem<URealmEntityRegistry>()->Find(Car)->GetActorLocation();
			if (!TestTrue(TEXT("Closure, lane, position and direction match continuous movement"),
				Other->Bay()->IsOldRoadOpen() == (Tick < 4500) && Other->GetLayer(Car) == Nav->GetLayer(Car)
				&& Pos.Equals(Registry->Find(Car)->GetActorLocation(), .01)))
			{
				return false;
			}
		}
	}
	TestTrue(TEXT("Evacuate to the original destination bank"),
		Nav->GetLayer(Car) == 0 && Registry->Find(Car)->GetActorLocation().Y >= 3150. - .01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveEntities, "GardenOfRealms.Save.Entities",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveEntities::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	using Snapshot = FRealmEntitySnapshot;
	const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, TEXT("FED"), 0, 73);
	FResearchMatch Live(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
	const auto& Catalog = Data->GetCatalog();
	const uint32 Mine = Live.Harvest->AddDeposit(FVector(0,3800,0), 145, 0);
	auto SpawnRifle = [&]()
	{
		auto* Unit = Live.World->SpawnActor<ARealmUnit>(FVector(-3000,4500,0), FRotator::ZeroRotator);
		Unit->Initialize(0, TEXT("FED_U03"));
		return Unit;
	};
	auto* Dead = SpawnRifle();
	const uint32 Gap = Dead->GetEntityId();
	Dead->Destroy();
	auto* Soldier = SpawnRifle();
	const uint32 Rifle = Soldier->GetEntityId();
	const uint32 Barracks = Live.Building(TEXT("_B03"), FVector(-4700,-4300,0));
	auto* Tail = SpawnRifle();
	const uint32 Last = Tail->GetEntityId();
	Tail->Destroy();
	for (uint8 Seat : {0, 1})
	{
		for (uint32 Id : Live.Registry->OwnedIds(Seat))
		{
			auto* Entity = Live.Registry->Find(Id);
			if (auto* Unit = Cast<ARealmUnit>(Entity))
			{
				Unit->SetMaxHealth(Catalog.GetUnits().FindChecked(Unit->GetDefinitionId()).Health);
			}
			else if (auto* Site = Cast<ARealmBuilding>(Entity))
			{
				Site->SetMaxHealth(Catalog.GetBuildings().FindChecked(Site->GetDefinitionId()).Health);
			}
		}
	}
	Live.Queue(TEXT("FED_T07"));
	Live.Work(400);
	Soldier->ApplyDamagePoints(39);
	Soldier->Stun(13);
	Soldier->BreakArmor(true);
	Soldier->StartCombatCooldown(85);
	auto* Site = CastChecked<ARealmBuilding>(Live.Registry->Find(Barracks));
	Site->ApplyDamagePoints(103);
	Site->AdvanceRepairLock();
	Live.Lines->Queue(0, Barracks, TEXT("FED_U03"));
	Live.Work(60);
	Live.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	Live.Nav->AfterMovement.AddUObject(Live.Harvest, &URealmHarvestComponent::AdvanceOneStep);
	FRealmOrder Gather;
	Gather.Sequence = 1;
	Gather.Kind = ERealmOrderKind::Interact;
	Gather.UnitIds = Live.Harvest->GetWorkers(0);
	Gather.TargetEntityId = Mine;
	if (!TestTrue(TEXT("Gather before saving"), Live.Router->Submit(0, Gather) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	for (int32 I = 0; I < 8; ++I)
	{
		Live.Nav->Step();
	}
	TArray<uint8> Entities, Work, Motion;
	if (!TestTrue(TEXT("Capture sparse roster"), Snapshot::Capture(*Live.Harvest, *Data, Config, Entities)
		&& FRealmProductionSnapshot::Capture(*Live.Lines, Config, Work)
		&& FRealmMovementSnapshot::Capture(*Live.Nav, Config, Motion)))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Lines = NewObject<URealmProductionComponent>(State);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	Nav->Configure(Data, false);
	World->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
	auto Broken = Entities;
	Broken.Pop();
	TestTrue(TEXT("Reject incomplete roster before registering actors"), !Snapshot::Restore(*Harvest, *Data, Config, Broken)
		&& !Harvest->GetEconomy(0) && Registry->OwnedIds(0).IsEmpty() && !Registry->Find(Mine));
	auto Wrong = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, TEXT("EMR"), 0, 73);
	TestTrue(TEXT("Reject swapped faction ownership"), !Snapshot::Restore(*Harvest, *Data, Wrong, Entities)
		&& Registry->OwnedIds(0).IsEmpty() && !Harvest->GetEconomy(1));
	if (!TestTrue(TEXT("Rebuild without opening default seats"), Snapshot::Restore(*Harvest, *Data, Config, Entities)
		&& !Snapshot::Restore(*Harvest, *Data, Config, Entities) && !Registry->Find(Gap) && !Registry->Find(Last)
		&& Harvest->GetCore(0) == Live.Harvest->GetCore(0) && Harvest->Stock(Mine) == 145))
	{
		return false;
	}
	World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Nav->AfterMovement.AddUObject(Harvest, &URealmHarvestComponent::AdvanceOneStep);
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Rifle));
	auto* Building = Cast<ARealmBuilding>(Registry->Find(Barracks));
	TArray<uint8> Resaved;
	if (!TestTrue(TEXT("Reconnect roster, jobs and active routes"), Unit && Building
		&& FRealmProductionSnapshot::Restore(*Lines, Config, Work)
		&& FRealmMovementSnapshot::Restore(*Nav, Config, 8, Motion)
		&& Snapshot::Capture(*Harvest, *Data, Config, Resaved) && Entities == Resaved))
	{
		return false;
	}
	TestTrue(TEXT("Recover wounded veteran and timers"), Unit->GetHealth() == Soldier->GetHealth()
		&& Unit->GetMaxHealth() == 149 && Unit->StunSteps() == Soldier->StunSteps()
		&& Unit->ArmorBreakSteps() == Soldier->ArmorBreakSteps() && Unit->CombatSkillCooldown() == Soldier->CombatSkillCooldown()
		&& Building->GetHealth() == Site->GetHealth() && Building->RepairLocked());
	for (int32 I = 0; I < 99; ++I)
	{
		Unit->FinishEffectStep();
		Soldier->FinishEffectStep();
		Building->AdvanceRepairLock();
		Site->AdvanceRepairLock();
	}
	TestTrue(TEXT("Expire at the same step"), !Building->RepairLocked() && !Site->RepairLocked()
		&& Unit->StunSteps() == 0 && Unit->ArmorBreakSteps() == Soldier->ArmorBreakSteps());
	World->GetSubsystem<URealmFogOfWarSubsystem>()->Configure(Data, 2);
	World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	for (int32 I = 0; I < 310; ++I)
	{
		Live.Nav->Step();
		Nav->Step();
	}
	const auto* NewUnit = Cast<ARealmUnit>(Registry->Find(Last + 1));
	TestTrue(TEXT("No recycled ID, duplicate training, lost cargo or health stacking"),
		NewUnit && NewUnit->GetDefinitionId() == TEXT("FED_U03") && NewUnit->GetMaxHealth() == 149
		&& !Registry->Find(Last) && !Registry->Find(Last + 2) && Harvest->Stock(Mine) == 0
		&& Harvest->GetEconomy(0)->GetBalance() == Live.Wallet->GetBalance()
		&& Lines->GetJobs(Barracks).IsEmpty() && Lines->Reserved(0) == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveVision, "GardenOfRealms.Save.Vision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveVision::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FRealmOfflineSnapshot Save, Read;
	Save.Match = URealmMatchTravel::Duel(false, 0, 42);
	FResearchMatch Live(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
	auto* Fog = Live.World->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto ScoutId = Live.Harvest->GetWorkers(0)[0];
	auto* Scout = Live.Registry->Find(ScoutId);
	const FVector Last(7000,8000,0);
	const FVector Origin = Scout->GetActorLocation();
	auto* Site = Live.World->SpawnActor<ARealmBuilding>(Last, FRotator::ZeroRotator);
	const uint32 SiteId = Site->Initialize(1, TEXT("EMR_B03"));
	auto* Shadow = Live.World->SpawnActor<ARealmUnit>(FVector(-1700,0,0), FRotator::ZeroRotator);
	const uint32 HiddenId = Shadow->Initialize(1, TEXT("EMR_U12"));
	Shadow->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("EMR_U12")).Health);
	Fog->SetConcealed(HiddenId, true);
	Scout->SetActorLocation(Last);
	Fog->Refresh(2, {});
	if (!TestTrue(TEXT("Initial contact"), Fog->CanObserve(0, SiteId) && !Fog->CanObserve(0, HiddenId)))
	{
		return false;
	}
	Scout->SetActorLocation(FVector(-8000,7000,0));
	Fog->Refresh(3, {{ScoutId, 1}});
	Scout->SetActorLocation(Origin);
	Site->Destroy();
	Fog->Refresh(4, {});
	Save.Step = 3;
	const FVector Under(-8000,7000,0);
	const auto* Original = Fog->Contacts(0).Find(SiteId);
	if (!TestTrue(TEXT("Hidden death retained"), Original && Original->bRemembered && Original->Step == 2
		&& Fog->Explored(0, Under, 1) && !Fog->Explored(0, Under, 0) && !Fog->Explored(1, Under, 1)))
	{
		return false;
	}
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
	TArray<uint8> Entities;
	FText Error;
	if (!TestTrue(TEXT("Write explored terrain and remembered buildings"),
		FRealmEntitySnapshot::Capture(*Live.Harvest, *Data, Save.Match, Entities)
		&& Fog->CaptureVision(Save.Simulation) && FRealmSaveGame::Write(Slot, Save, Error)
		&& FRealmSaveGame::Read(Slot, Read, Error)))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Loaded = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Router->Start(2, 26000.);
	World->GetSubsystem<URealmNavigationSubsystem>()->Configure(Data, false);
	if (!TestTrue(TEXT("Restore surviving entities"), FRealmEntitySnapshot::Restore(*Harvest, *Data, Read.Match, Entities)))
	{
		return false;
	}
	Loaded->Configure(Data, 2);
	Loaded->Advance();
	TArray<uint8> Before, After;
	auto Broken = Read.Simulation;
	Broken.Pop();
	TestTrue(TEXT("Reject truncation without leaking contact or changing history"),
		Loaded->CaptureVision(Before) && !Loaded->RestoreVision(Broken)
		&& Loaded->CaptureVision(After) && Before == After && Loaded->CanObserve(0, HiddenId)
		&& !Loaded->Explored(0, Under, 1));
	if (!TestTrue(TEXT("Restore exact private views twice"), Loaded->RestoreVision(Read.Simulation)
		&& Loaded->RestoreVision(Read.Simulation) && Loaded->CaptureVision(After) && After == Read.Simulation))
	{
		return false;
	}
	const auto* Memory = Loaded->Contacts(0).Find(SiteId);
	TestTrue(TEXT("No live owner, sound or visual cue for remembered building"),
		Memory && Memory->bRemembered && Memory->Owner == MAX_uint8 && Memory->Step == 2
		&& Memory->Position == Last && !Loaded->CanObserve(0, SiteId) && !Loaded->CuePosition(0, SiteId)
		&& !Loaded->Contacts(1).Contains(SiteId) && !Registry->Find(SiteId));
	TestTrue(TEXT("Exploration survives separately on each road layer and seat"),
		Loaded->Explored(0, Under, 1) && !Loaded->Explored(0, Under, 0) && !Loaded->Explored(1, Under, 1)
		&& Loaded->Explored(0, Last, 0) && !Loaded->Visible(0, Last, 0));
	TestTrue(TEXT("Own hidden unit stays private"), Loaded->CanObserve(1, HiddenId)
		&& !Loaded->CanObserve(0, HiddenId) && !Loaded->CuePosition(0, HiddenId)
		&& !Registry->Find(HiddenId)->IsVisibleTo(0));
	FRealmOrder Attack;
	Attack.Kind = ERealmOrderKind::Attack;
	Attack.Sequence = 1;
	Attack.UnitIds = {ScoutId};
	Attack.TargetEntityId = HiddenId;
	TestTrue(TEXT("Concealment blocks a command"), Router->Submit(0, Attack) == ERealmOrderResult::InvalidTarget);
	Attack.Sequence++;
	Attack.TargetEntityId = SiteId;
	TestTrue(TEXT("Memory cannot be targeted"), Router->Submit(0, Attack) == ERealmOrderResult::InvalidTarget);
	Registry->Find(ScoutId)->SetActorLocation(Last);
	Registry->Find(HiddenId)->SetActorLocation(FVector(1050,100,0));
	Loaded->Advance();
	const auto* Contact = Loaded->Contacts(0).Find(HiddenId);
	TestTrue(TEXT("Next observation clears memory and detects nearby unit"),
		!Loaded->Contacts(0).Contains(SiteId) && Contact && Contact->bConcealed && Contact->Step == 5
		&& Loaded->CanObserve(0, HiddenId) && Loaded->CuePosition(0, HiddenId).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveCombat, "GardenOfRealms.Save.Combat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveCombat::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Live(Data, TEXT("FED"), TEXT("ARC"), TEXT("EMR"));
	FRealmOfflineSnapshot Save, Read;
	Save.Match = URealmMatchTravel::Skirmish(TEXT("BAY"), 3, TEXT("FED"), 0, 73);
	const uint32 Home = Live.Harvest->GetCore(0);
	const uint32 Tree = Live.Harvest->GetCore(1);
	const uint32 Tower = Live.Harvest->GetCore(2);
	const uint32 Worker = Live.Harvest->GetWorkers(1)[0];
	auto* Rifle = Live.World->SpawnActor<ARealmUnit>(FVector(14000,-900,0), FRotator::ZeroRotator);
	Rifle->Initialize(0, TEXT("FED_U03"));
	Rifle->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("FED_U03")).Health);
	Live.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	if (!TestTrue(TEXT("Schedule staggered hits and simultaneous core losses"),
		Live.Combat->ScheduleImpact(0, Tower, 10000, 1) && Live.Combat->ScheduleImpact(0, Worker, 10000, 5)
		&& Live.Combat->ScheduleImpact(0, Tree, 10000, 23) && Live.Combat->ScheduleImpact(1, Home, 10000, 23)))
	{
		return false;
	}
	Live.Combat->ResolveStep(1);
	Live.Combat->ResolveStep(2);
	Save.Step = Live.State->Step();
	auto* Target = CastChecked<ARealmBuilding>(Live.Registry->Find(Tree));
	if (!TestTrue(TEXT("Rifle cooling down after first shot and third seat out"),
		Target->GetHealth() == 6495 && Live.State->Eliminated(2) && Live.State->TimePlayed(2) == 1))
	{
		return false;
	}
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
	FText Error;
	TArray<uint8> Entities;
	if (!TestTrue(TEXT("Capture survivors"), FRealmEntitySnapshot::Capture(*Live.Harvest, *Data, Save.Match, Entities))
		|| !TestTrue(TEXT("Write pending hits and battle history"), Live.Combat->CaptureCombat(Save.Simulation)
			&& FRealmSaveGame::Write(Slot, Save, Error) && FRealmSaveGame::Read(Slot, Read, Error)))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Lines = NewObject<URealmProductionComponent>(State);
	auto* Combat = NewObject<URealmCombatComponent>(State);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	World->GetSubsystem<URealmNavigationSubsystem>()->Configure(Data, false);
	World->GetSubsystem<URealmOrderRouter>()->Start(3, 32000.);
	if (!TestTrue(TEXT("Rebuild survivors"), FRealmEntitySnapshot::Restore(*Harvest, *Data, Read.Match, Entities)))
	{
		return false;
	}
	World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 32000.);
	Lines->Configure(Data, Harvest);
	Combat->Configure(Data, Harvest, Lines, State);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Configure(Data, 3);
	Fog->Advance();
	auto Broken = Read.Simulation;
	Broken.Pop();
	TestTrue(TEXT("Reject wrong step and truncation before changing match state"),
		!Combat->RestoreCombat(Read.Step + 1, Read.Simulation) && !Combat->RestoreCombat(Read.Step, Broken)
		&& State->Step() == 0 && !State->Eliminated(2) && Combat->RecentShots().IsEmpty());
	TArray<uint8> Again;
	if (!TestTrue(TEXT("Load twice without duplicating pending hits"),
		Combat->RestoreCombat(Read.Step, Read.Simulation) && Combat->RestoreCombat(Read.Step, Read.Simulation)
		&& State->TimePlayed(2) == 1 && State->Eliminated(2) && State->AliveCount() == 2
		&& Combat->CaptureCombat(Again) && Again == Read.Simulation && !Combat->Report(0)))
	{
		return false;
	}
	auto* LoadedTree = CastChecked<ARealmBuilding>(Registry->Find(Tree));
	for (int64 Step = 3; Step <= 23; ++Step)
	{
		Live.Combat->ResolveStep(Step);
		Combat->ResolveStep(Step);
		if (Step < 23)
		{
			TArray<uint8> Control;
			if (!TestTrue(TEXT("Same firing step, worker death and pending queue as uninterrupted play"),
				LoadedTree->GetHealth() == (Step < 21 ? 6495 : 6490) && LoadedTree->GetHealth() == Target->GetHealth()
				&& !!Registry->Find(Worker) == (Step < 5) && Live.Combat->CaptureCombat(Control)
				&& Combat->CaptureCombat(Again) && Control == Again))
			{
				return false;
			}
		}
	}
	const auto* Report = Combat->Report(0);
	const auto* Lost = Combat->Report(2);
	TestTrue(TEXT("Only last two draw, preserving kill credit before and after loading"),
		State->IsDraw() && State->Drew(0) && State->Drew(1) && !State->Drew(2) && State->TimePlayed(2) == 1
		&& Report && Report->BuildingsDestroyed == 2 && Report->UnitsDestroyed == 1 && Report->BuildingsLost == 1
		&& Lost && Lost->BuildingsLost == 1 && !Combat->CaptureCombat(Again));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveConstruction, "GardenOfRealms.Save.Construction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveConstruction::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Live(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
	FResearchMatch Loaded(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
	const auto Match = URealmMatchTravel::Duel(false, 0, 372);
	auto& Build = Live.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	auto& Restore = Loaded.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	const uint32 Id = Live.Harvest->GetCore(0);
	auto* Core = CastChecked<ARealmBuilding>(Live.Registry->Find(Id));
	auto* Copy = CastChecked<ARealmBuilding>(Loaded.Registry->Find(Id));
	const FIntPoint Cell(6, -6);
	const int32 Start = Live.Wallet->GetBalance();
	Core->ApplyDamagePoints(25);
	Copy->ApplyDamagePoints(25);
	if (!TestTrue(TEXT("Begin barracks and repair"),
		Build.Begin(0, TEXT("FED_B03"), Cell) == ERealmPlacementResult::Allowed && Build.ToggleRepair(0, Id)))
	{
		return false;
	}
	for (int32 I = 0; I < 117; ++I)
	{
		Build.AdvanceOneStep();
		Copy->AdvanceRepairLock();
	}
	TArray<uint8> Ledger, Bytes, Again;
	if (!TestTrue(TEXT("Partly paid and two steps from repair"),
		Build.Current(0) && Build.Current(0)->Paid == 117 && Core->GetHealth() == 6475
		&& FRealmProductionSnapshot::Capture(*Live.Lines, Match, Ledger)
		&& FRealmProductionSnapshot::Restore(*Loaded.Lines, Match, Ledger))
		|| !TestTrue(TEXT("Save construction and repair progress"), Build.CaptureConstruction(Bytes)))
	{
		return false;
	}
	auto Broken = Bytes;
	Broken.Pop();
	if (!TestTrue(TEXT("Reject truncation, then restore twice without payment"),
		!Restore.RestoreConstruction(Broken) && !Restore.Current(0) && Restore.RestoreConstruction(Bytes)
		&& Restore.RestoreConstruction(Bytes) && Restore.CaptureConstruction(Again) && Again == Bytes
		&& Loaded.Wallet->GetBalance() == Start - 117))
	{
		return false;
	}
	TestTrue(TEXT("Refund paid amount once"), Restore.Cancel(0) && !Restore.Cancel(0)
		&& Loaded.Wallet->GetBalance() == Start);
	if (!TestTrue(TEXT("Rewind ledger and construction for continuation"),
		FRealmProductionSnapshot::Restore(*Loaded.Lines, Match, Ledger) && Restore.RestoreConstruction(Bytes)))
	{
		return false;
	}
	int32 Built = 0;
	Restore.OnBuilt.AddLambda([&Built](ARealmBuilding*) { ++Built; });
	for (int32 Step = 118; Step <= 321; ++Step)
	{
		Build.AdvanceOneStep();
		Restore.AdvanceOneStep();
		if (!TestTrue(TEXT("Same payments, repair cadence and completion"),
			Live.Wallet->GetBalance() == Loaded.Wallet->GetBalance() && Core->GetHealth() == Copy->GetHealth()
			&& (Step != 118 || Copy->GetHealth() == 6475) && (Step != 119 || Copy->GetHealth() == 6485)
			&& Built == (Step >= 320 ? 1 : 0)))
		{
			return false;
		}
	}
	TestTrue(TEXT("One completed barracks and three repairs"), !Restore.Current(0)
		&& Restore.Check(0, TEXT("FED_B03"), Cell) == ERealmPlacementResult::Occupied
		&& Copy->GetHealth() == 6500 && Loaded.Wallet->GetBalance() == Start - 323);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveCamp, "GardenOfRealms.Save.Camp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveCamp::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Live(Data, TEXT("EMR"), NAME_None, TEXT("FED"));
	const auto Config = URealmMatchTravel::Duel(true, 0, 73);
	const uint32 Shop = Live.Building(TEXT("_B03"), FVector(1700,1000,0));
	auto* Workshop = CastChecked<ARealmBuilding>(Live.Registry->Find(Shop));
	Workshop->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("EMR_B03")).Health);
	Workshop->ApplyDamagePoints(73);
	auto* Carrier = Live.World->SpawnActor<ARealmUnit>(FVector(2400,1000,0), FRotator::ZeroRotator);
	const uint32 Beast = Carrier->Initialize(0, TEXT("EMR_U09"));
	Carrier->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("EMR_U09")).Health);
	const int32 Balance = Live.Wallet->GetBalance();
	const uint32 Job = Live.Lines->Queue(0, Shop, TEXT("EMR_U03"));
	Live.Work(60);
	if (!TestTrue(TEXT("Pack with a half-paid recruit"), Job && Live.Wallet->GetBalance() == Balance - 50
		&& Live.Civ->Workshops.Pack(Beast, Shop)))
	{
		return false;
	}

	const FIntPoint Cell(34,5);
	const FVector Drop(6000,1000,0);
	auto Resume = [&](bool bLose)
	{
		TArray<uint8> Roster, Orders;
		if (!TestTrue(TEXT("Capture travelling workshop and training queue"),
			FRealmEntitySnapshot::Capture(*Live.Harvest, *Data, Config, Roster)
			&& FRealmProductionSnapshot::Capture(*Live.Lines, Config, Orders)))
		{
			return false;
		}
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		auto* State = World->SpawnActor<ARealmGameState>();
		auto* Harvest = NewObject<URealmHarvestComponent>(State);
		auto* Lines = NewObject<URealmProductionComponent>(State);
		auto* Civ = NewObject<URealmCivilizationComponent>(State);
		auto* Combat = NewObject<URealmCombatComponent>(State);
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		Nav->Configure(Data, false);
		World->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
		auto Broken = Roster;
		Broken.Pop();
		if (!TestTrue(TEXT("Reject incomplete camp before publishing any actors"),
			!FRealmEntitySnapshot::Restore(*Harvest, *Data, Config, Broken, &Civ->Workshops)
			&& !Registry->Find(Beast) && !Civ->Workshops.Find(Beast) && !Harvest->GetEconomy(0))
			|| !TestTrue(TEXT("Recover camp roster"),
				FRealmEntitySnapshot::Restore(*Harvest, *Data, Config, Roster, &Civ->Workshops)))
		{
			return false;
		}
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Civ->Configure(Harvest, Lines);
		Combat->Configure(Data, Harvest, Lines, State);
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Configure(Data, 2);
		Fog->Advance();
		auto& Camps = Civ->Workshops;
		TArray<uint8> Again;
		if (!TestTrue(TEXT("Reconnect training to a workshop outside the target registry"),
			FRealmProductionSnapshot::Restore(*Lines, Config, Orders) && Lines->Reserved(0) == 1
			&& Camps.Paused(Shop) && !Lines->Cancel(Job)
			&& FRealmProductionSnapshot::Capture(*Lines, Config, Again) && Again == Orders))
		{
			return false;
		}
		auto* Wallet = Harvest->GetEconomy(0);
		const auto* Original = Live.Civ->Workshops.Find(Beast);
		const auto* Camp = Camps.Find(Beast);
		if (Original)
		{
			if (!TestTrue(TEXT("Retain cargo identity, damage, phase and remaining time"),
				Camp && Camp->Workshop.IsValid() && Camp->Id == Shop && Camp->Workshop->GetEntityId() == Shop
				&& Camp->Workshop->GetHealth() == Workshop->GetHealth() && Camp->Phase == Original->Phase
				&& Camp->Remaining == Original->Remaining && Camp->Cell == Original->Cell))
			{
				return false;
			}
			if (Camp->Phase == ERealmCampPhase::Packing)
			{
				TestTrue(TEXT("Still targetable while packing"), Registry->Find(Shop) == Camp->Workshop.Get());
				const int32 Left = Camp->Remaining;
				for (int32 I = 0; I < Left; ++I)
				{
					Nav->Step();
				}
			}
			TestTrue(TEXT("No phantom building"), !Registry->Find(Shop) && !Fog->CanObserve(1, Shop));
			if (bLose)
			{
				Combat->ScheduleImpact(1, Beast, 10000, 1);
				Combat->ResolveStep(1);
				return TestTrue(TEXT("Destroyed cargo releases population without refund"), !Camps.Find(Beast)
					&& !Registry->Find(Shop) && Lines->GetJobs(Shop).IsEmpty() && Lines->Reserved(0) == 0
					&& Wallet->GetBalance() == Balance - 50);
			}
			if (Camp->Phase == ERealmCampPhase::Travelling)
			{
				Registry->Find(Beast)->SetActorLocation(Drop);
				Fog->Advance();
				if (!TestTrue(TEXT("Deploy after restoring cargo"), Camps.Deploy(Beast, Cell)))
				{
					return false;
				}
			}
			const int32 Left = Camp->Remaining;
			for (int32 I = 1; I < Left; ++I)
			{
				Nav->Step();
			}
			TestNull(TEXT("No early deployment"), Registry->Find(Shop));
			Nav->Step();
		}
		const auto* Site = Cast<ARealmBuilding>(Registry->Find(Shop));
		if (!TestTrue(TEXT("Deploy original site with frozen payment"), Site && Site->GetHealth() == Workshop->GetHealth()
			&& Site->GetActorLocation().Equals(FRealmPlacement::FootprintCenter(Cell, {4,3}))
			&& !Camps.Find(Beast) && Camps.Paused(Shop) && Wallet->GetBalance() == Balance - 50))
		{
			return false;
		}
		for (int32 I = 0; I < 60; ++I)
		{
			Nav->Step();
		}
		return TestTrue(TEXT("Exactly one archer and one full payment"), Lines->Population(0) == 5
			&& Lines->Reserved(0) == 0 && Lines->GetJobs(Shop).IsEmpty() && Wallet->GetBalance() == Balance - 100);
	};

	for (int32 I = 1; I <= 240; ++I)
	{
		Live.Nav->Step();
		if (I == 120)
		{
			if (!Resume(false) || !Resume(true))
			{
				return false;
			}
			Carrier->SetActorLocation(Drop);
			Live.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
			if (!TestTrue(TEXT("Deploy in control world"), Live.Civ->Workshops.Deploy(Beast, Cell)))
			{
				return false;
			}
		}
		if ((I == 47 || I == 239 || I == 240) && !Resume(false))
		{
			return false;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveCultivation, "GardenOfRealms.Save.Cultivation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveCultivation::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Live(Data, TEXT("TAI"), NAME_None, TEXT("EMR"));
	const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, TEXT("TAI"), 0, 718);
	auto& Rules = Live.Civ->Cultivation;
	uint32 Anchor = 0;
	for (uint32 Id : Live.Registry->OwnedIds(0))
	{
		if (Live.Registry->Find(Id)->GetDefinitionId() == TEXT("TAI_B04"))
		{
			Anchor = Id;
		}
	}
	auto Spawn = [&](FName Type, FVector Offset)
	{
		auto* Unit = Live.World->SpawnActor<ARealmUnit>(FVector(900,3800,0) + Offset, FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(0, Type);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		return Id;
	};
	const uint32 First = Spawn(TEXT("TAI_U03"), {-650,0,0});
	const uint32 Second = Spawn(TEXT("TAI_U03"), {650,0,0});
	Spawn(TEXT("TAI_U03"), {0,-650,0});
	Spawn(TEXT("TAI_U03"), {-500,550,0});
	const uint32 Master = Spawn(TEXT("TAI_U13"), {500,550,0});
	auto* Fog = Live.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	Rules.AdvanceOneStep();
	for (int32 I = 0; I < 1000; ++I)
	{
		Rules.RecordEngagement(First);
		Rules.AdvanceOneStep();
	}
	auto Issue = [&](uint32 Id, FName Skill, uint32 Target = 0)
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = Skill;
		Order.TargetEntityId = Target;
		return Rules.ApplyOrder(Order, *Live.Registry->Find(Id)) == ERealmOrderResult::Accepted;
	};
	if (!TestTrue(TEXT("Storm, gathering and occupied anchor"), Anchor && Rules.Points(First) == 100
		&& Issue(Anchor, TEXT("TAI_A16")) && Issue(Master, TEXT("TAI_A13"))
		&& Issue(Anchor, TEXT("TAI_A16")) && Issue(Anchor, TEXT("TAI_A16"))
		&& Issue(First, TEXT("TAI_A16"), Anchor)))
	{
		return false;
	}
	for (int32 I = 0; I < 173; ++I)
	{
		if (I >= 164)
		{
			Rules.RecordEngagement(Second);
		}
		Rules.AdvanceOneStep();
	}
	Fog->Advance();
	TArray<uint8> Entities, Vision, Bytes;
	if (!TestTrue(TEXT("Save hidden occupant, active formation and spell recovery"),
		Rules.Remaining(Anchor) == 227 && Rules.Cooldown(Master) == 827
		&& Rules.Formation(Second) == ERealmFormationKind::Gathering && !Fog->CanObserve(0, First)
		&& FRealmEntitySnapshot::Capture(*Live.Harvest, *Data, Config, Entities) && Fog->CaptureVision(Vision))
		|| !TestTrue(TEXT("Capture cultivation timers"), Rules.CaptureCultivation(Bytes)))
	{
		return false;
	}

	auto Resume = [&](bool bDestroy)
	{
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		auto* State = World->SpawnActor<ARealmGameState>();
		auto* Harvest = NewObject<URealmHarvestComponent>(State);
		auto* Lines = NewObject<URealmProductionComponent>(State);
		auto* Civ = NewObject<URealmCivilizationComponent>(State);
		auto* Combat = NewObject<URealmCombatComponent>(State);
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		World->GetSubsystem<URealmNavigationSubsystem>()->Configure(Data, false);
		World->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
		if (!TestTrue(TEXT("Restore disciples and anchor"), FRealmEntitySnapshot::Restore(*Harvest, *Data, Config, Entities)))
		{
			return false;
		}
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Civ->Configure(Harvest, Lines);
		Combat->Configure(Data, Harvest, Lines, State);
		auto* Sight = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Sight->Configure(Data, 2);
		auto& Copy = Civ->Cultivation;
		auto Broken = Bytes;
		Broken.Pop();
		TArray<uint8> Again;
		if (!TestTrue(TEXT("Recover private state before rebuilding sight"),
			!Copy.RestoreCultivation(1175, Bytes) && !Copy.RestoreCultivation(1174, Broken)
			&& !Copy.Retreating(First) && Copy.RestoreCultivation(1174, Bytes)
			&& Copy.RestoreCultivation(1174, Bytes) && Copy.CaptureCultivation(Again) && Again == Bytes
			&& Sight->RestoreVision(Vision) && !Sight->CanObserve(0, First) && !Sight->CanObserve(1, First)
			&& Copy.Remaining(Anchor) == 227 && Copy.Formation(First) == ERealmFormationKind::None
			&& Copy.Formation(Second) == ERealmFormationKind::Gathering && Copy.Cooldown(Master) == 827
			&& Lines->Population(0) == Live.Lines->Population(0)))
		{
			return false;
		}
		if (bDestroy)
		{
			Combat->ScheduleImpact(1, Anchor, 10000, 1);
			Combat->ResolveStep(1);
			for (int32 I = 0; I < 230; ++I)
			{
				Copy.AdvanceOneStep();
			}
			Sight->Advance();
			return TestTrue(TEXT("Anchor loss releases without late promotion"), !Registry->Find(Anchor)
				&& !Copy.Retreating(First) && Copy.Points(First) == 100 && Copy.Rank(First) == 0
				&& Copy.Formation(Second) == ERealmFormationKind::None && Sight->CanObserve(0, First));
		}
		for (int32 I = 1; I <= 827; ++I)
		{
			Rules.AdvanceOneStep();
			Copy.AdvanceOneStep();
			TArray<uint8> Control;
			if (!TestTrue(TEXT("Same cultivation, cooldown and breakthrough tick as uninterrupted play"),
				Copy.Retreating(First) == (I < 227) && Copy.Cooldown(Master) == 827 - I
				&& Rules.CaptureCultivation(Control) && Copy.CaptureCultivation(Again) && Control == Again))
			{
				return false;
			}
		}
		Sight->Advance();
		const auto* Promoted = CastChecked<ARealmUnit>(Registry->Find(First));
		const auto* Original = CastChecked<ARealmUnit>(Live.Registry->Find(First));
		return TestTrue(TEXT("Single promotion with matching exit and formation"), Copy.Rank(First) == 1
			&& Copy.Points(First) == 6 && Promoted->GetMaxHealth() == Original->GetMaxHealth()
			&& Promoted->GetMaxHealth() > Data->GetCatalog().GetUnits().FindChecked(TEXT("TAI_U03")).Health
			&& Promoted->GetActorLocation().Equals(Original->GetActorLocation()) && Sight->CanObserve(0, First)
			&& Copy.Formation(First) == ERealmFormationKind::Gathering);
	};
	return Resume(true) && Resume(false);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveSouls, "GardenOfRealms.Save.Souls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveSouls::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Live(Data, TEXT("NGT"), NAME_None, TEXT("EMR"));
	const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, TEXT("NGT"), 0, 75);
	auto& Souls = Live.Civ->Souls;
	uint32 Tower = 0;
	for (uint32 Id : Live.Registry->OwnedIds(0))
	{
		if (Live.Registry->Find(Id)->GetDefinitionId() == TEXT("NGT_B04"))
		{
			Tower = Id;
		}
	}
	const uint32 Palace = Live.Building(TEXT("_B12"), FVector(-6000,0,0));
	auto* Site = CastChecked<ARealmBuilding>(Live.Registry->Find(Palace));
	Site->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B12")).Health);
	Souls.RegisterSite(Site, false);
	auto Spawn = [&](FName Type, FVector Point)
	{
		auto* Unit = Live.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(0, Type);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		return Id;
	};
	const uint32 Priest = Spawn(TEXT("NGT_U09"), {5500,0,0});
	const uint32 Queued = Spawn(TEXT("NGT_U03"), {1900,3800,0});
	const uint32 Stored = Spawn(TEXT("NGT_U04"), {-100,3800,0});
	const uint32 Carried = Spawn(TEXT("NGT_U05"), {5900,0,0});
	const uint32 Ground = Spawn(TEXT("NGT_U06"), {8000,0,0});
	const int32 Start = Live.Wallet->GetBalance();
	for (uint32 Death : {Queued, Stored, Carried, Ground})
	{
		Live.Combat->ScheduleImpact(1, Death, 10000, 1);
	}
	Live.Combat->ResolveStep(1);
	for (int32 Step = 1; Step <= 90; ++Step)
	{
		Souls.AdvanceOneStep();
		Live.Work(1);
		if (Step == 40 && !TestTrue(TEXT("Start reform at first harvest"), Souls.QueueReform(Queued, Tower)))
		{
			return false;
		}
	}
	const auto Inventory = Souls.Stored(0);
	const auto& Jobs = Live.Lines->GetJobs(Tower);
	if (!TestTrue(TEXT("Four phases including a half-paid reform"), Souls.Collect(Carried, Priest)
		&& Inventory.Num() == 1 && Inventory[0].DeathId == Stored && Jobs.Num() == 1
		&& Jobs[0].DeathId == Queued && Jobs[0].Paid == 27 && Live.Wallet->GetBalance() == Start - 27))
	{
		return false;
	}
	const uint32 Order = Jobs[0].Id;
	TArray<uint8> Entities, Production, Ledger;
	if (!TestTrue(TEXT("Capture world and half-paid queue"),
		FRealmEntitySnapshot::Capture(*Live.Harvest, *Data, Config, Entities)
		&& FRealmProductionSnapshot::Capture(*Live.Lines, Config, Production))
		|| !TestTrue(TEXT("Capture four distinct soul records"), Souls.CaptureSouls(Ledger)))
	{
		return false;
	}

	auto Resume = [&](bool bCancel)
	{
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		auto* State = World->SpawnActor<ARealmGameState>();
		auto* Harvest = NewObject<URealmHarvestComponent>(State);
		auto* Lines = NewObject<URealmProductionComponent>(State);
		auto* Civ = NewObject<URealmCivilizationComponent>(State);
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		World->GetSubsystem<URealmNavigationSubsystem>()->Configure(Data, false);
		World->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
		if (!TestTrue(TEXT("Restore lamp entity"), FRealmEntitySnapshot::Restore(*Harvest, *Data, Config, Entities)))
		{
			return false;
		}
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Civ->Configure(Harvest, Lines);
		auto& Copy = Civ->Souls;
		auto* Wallet = Harvest->GetEconomy(0);
		auto WrongSeat = Ledger;
		// Four fixed records after the version, clock, recovery counter and count.
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const int32 Offset = 20 + Index * 21;
			if (!WrongSeat.IsValidIndex(Offset + 5))
			{
				return false;
			}
			if (WrongSeat[Offset + 5] == 2)
			{
				WrongSeat[Offset + 4] = 1;
			}
		}
		auto Broken = Ledger;
		Broken.Pop();
		TArray<uint8> Again;
		if (!TestTrue(TEXT("Require matching production jobs, clock and complete ledger"),
			!Copy.RestoreSouls(90, Ledger) && FRealmProductionSnapshot::Restore(*Lines, Config, Production)
			&& !Copy.RestoreSouls(90, WrongSeat) && !Copy.RestoreSouls(89, Ledger) && !Copy.RestoreSouls(90, Broken)
			&& !Copy.Carrying(Priest) && Copy.Stored(0).IsEmpty() && Copy.Cooldown(Tower) == 40
			&& Copy.RestoreSouls(90, Ledger) && Copy.RestoreSouls(90, Ledger)
			&& Copy.CaptureSouls(Again) && Ledger == Again))
		{
			return false;
		}
		if (!TestTrue(TEXT("Correct cooldowns and unique ownership"), Copy.Cooldown(Priest) == 40
			&& Copy.Cooldown(Tower) == 30 && Copy.Cooldown(Palace) == 3510 && Copy.Carrying(Priest)
			&& Copy.Stored(1).IsEmpty() && !Copy.QueueReform(Queued, Tower) && !Copy.Collect(Carried, Priest)
			&& Lines->Reserved(0) == 1 && Wallet->GetBalance() == Start - 27))
		{
			return false;
		}
		if (bCancel)
		{
			if (!TestTrue(TEXT("Cancel once and refund only what was paid"),
				Lines->Cancel(Order) && !Lines->Cancel(Order) && Wallet->GetBalance() == Start && !Lines->Reserved(0)))
			{
				return false;
			}
			Registry->Find(Priest)->SetActorLocation(FVector(1300,3800,0));
			Copy.AdvanceOneStep();
			const auto Entries = Copy.Stored(0);
			if (!TestTrue(TEXT("Restored recovery order survives return and delivery"), !Copy.Carrying(Priest)
				&& Entries.Num() == 3 && Entries[0].DeathId == Queued && Entries[1].DeathId == Stored
				&& Entries[2].DeathId == Carried && Entries[2].Definition == TEXT("NGT_U05")
				&& Copy.QueueReform(Queued, Tower) && !Copy.QueueReform(Queued, Tower)))
			{
				return false;
			}
		}
		auto LampLife = [&]()
		{
			for (uint32 Id : Registry->OwnedIds(0))
			{
				const auto* Lamp = Cast<ARealmSoulLamp>(Registry->Find(Id));
				if (Lamp && Lamp->DeathId == Ground)
				{
					return Lamp->Remaining;
				}
			}
			return 0;
		};
		const int32 Finish = bCancel ? 100 : 50;
		const int32 Before = Lines->Population(0);
		for (int32 I = 1; I <= (bCancel ? 509 : 510); ++I)
		{
			Copy.AdvanceOneStep();
			Lines->AdvanceOneStep();
			if (!TestTrue(TEXT("Exact completion step, single recruit and lamp expiry"),
				Lines->Population(0) == Before + (I >= Finish ? 1 : 0)
				&& LampLife() == 510 - int32(bCancel) - I))
			{
				return false;
			}
		}
		return TestTrue(TEXT("No duplicate soul or charge after expiry"), Lines->GetJobs(Tower).IsEmpty()
			&& !Lines->Reserved(0) && Wallet->GetBalance() == Start - 54 && !Copy.QueueReform(Queued, Tower)
			&& !Copy.QueueReform(Ground, Tower) && Copy.Stored(0).Num() == (bCancel ? 2 : 1)
			&& Copy.CaptureSouls(Again));
	};
	return Resume(false) && Resume(true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSavePower, "GardenOfRealms.Save.Power",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSavePower::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Live(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
	const auto Config = URealmMatchTravel::Duel(false, 0, 842);
	auto& Grid = Live.Civ->Power;
	uint32 Station = 0, Factory = 0;
	for (uint32 Id : Live.Registry->OwnedIds(0))
	{
		const FName Type = Live.Registry->Find(Id)->GetDefinitionId();
		if (Type == TEXT("FED_B04"))
		{
			Station = Id;
		}
		if (Type == TEXT("FED_B07"))
		{
			Factory = Id;
		}
	}
	const uint32 Extra = Live.Building(TEXT("_B04"), FVector(-4500,0,0));
	auto* ExtraSite = CastChecked<ARealmBuilding>(Live.Registry->Find(Extra));
	ExtraSite->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("FED_B04")).Health);
	auto* Lab = CastChecked<ARealmBuilding>(Live.Registry->Find(Live.Lab));
	Live.Queue(TEXT("Age2"));
	Live.Work(1200);
	const int32 Start = Live.Wallet->GetBalance();
	Lab->ApplyDamagePoints(30);
	if (!TestTrue(TEXT("Start repair and train vehicle"), Grid.Assign(Extra, Live.Lab, true)
		&& Live.Lines->Queue(0, Factory, TEXT("FED_U06")) != 0))
	{
		return false;
	}
	for (int32 I = 1; I <= 117; ++I)
	{
		Live.Nav->Step();
		if (I == 60 && !TestTrue(TEXT("Power factory"), Grid.Assign(Station, Factory)))
		{
			return false;
		}
		if (I == 80 && !TestTrue(TEXT("Begin line change"), Grid.Switch(Factory)))
		{
			return false;
		}
	}
	TArray<uint8> Entities, Production, Power;
	if (!TestTrue(TEXT("Save two steps before repair with a suspended production line"),
		Grid.Switching(Factory) == 63 && Grid.Cooldown(Station) == 43 && Lab->GetHealth() == 1320
		&& FRealmEntitySnapshot::Capture(*Live.Harvest, *Data, Config, Entities)
		&& FRealmProductionSnapshot::Capture(*Live.Lines, Config, Production))
		|| !TestTrue(TEXT("Capture grid and switch timers"), Grid.CapturePower(Power)))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Lines = NewObject<URealmProductionComponent>(State);
	auto* Civ = NewObject<URealmCivilizationComponent>(State);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	Nav->Configure(Data, false);
	World->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
	if (!TestTrue(TEXT("Restore grid buildings"), FRealmEntitySnapshot::Restore(*Harvest, *Data, Config, Entities)))
	{
		return false;
	}
	World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Civ->Configure(Harvest, Lines);
	auto& Copy = Civ->Power;
	auto* Wallet = Harvest->GetEconomy(0);
	auto* RestoredLab = CastChecked<ARealmBuilding>(Registry->Find(Live.Lab));
	auto Broken = Power;
	Broken.Pop();
	TArray<uint8> Again;
	if (!TestTrue(TEXT("Reject corrupt data, restore twice without charging or restarting"),
		FRealmProductionSnapshot::Restore(*Lines, Config, Production)
		&& !Copy.RestorePower(118, Power) && !Copy.RestorePower(117, Broken) && Copy.Links().IsEmpty()
		&& Copy.RestorePower(117, Power) && Copy.RestorePower(117, Power)
		&& Copy.CapturePower(Again) && Power == Again && Copy.IsRepairing(Live.Lab)
		&& Copy.Rate(Factory) == 1.25f && Copy.Switching(Factory) == 63 && !Copy.Switch(Factory)
		&& Copy.Cooldown(Station) == 43 && !Copy.Assign(Station, Live.Harvest->GetStation(0))
		&& Live.Wallet->GetBalance() == Wallet->GetBalance() && Lines->Reserved(0) == 1))
	{
		return false;
	}
	const int32 Held = Wallet->GetBalance();
	const int32 Before = Lines->Population(0);
	const FName Vehicle(TEXT("FED_U06"));
	for (int32 I = 118; I <= 640; ++I)
	{
		Live.Nav->Step();
		Nav->Step();
		TArray<uint8> Control, Restored;
		if (!TestTrue(TEXT("Match every grid, payment and queue step"),
			Grid.CapturePower(Power) && Copy.CapturePower(Again) && Power == Again
			&& FRealmProductionSnapshot::Capture(*Live.Lines, Config, Control)
			&& FRealmProductionSnapshot::Capture(*Lines, Config, Restored) && Control == Restored
			&& Lab->GetHealth() == RestoredLab->GetHealth()
			&& Wallet->GetBalance() == Live.Wallet->GetBalance() && Lines->Population(0) == Live.Lines->Population(0)))
		{
			return false;
		}
		if (I == 118 || I == 119 || I == 139)
		{
			const int32 Cost = I == 118 ? 0 : I == 119 ? 2 : 3;
			TestTrue(TEXT("Restore exact repair cadence"), RestoredLab->GetHealth() == 1320 + Cost * 10
				&& Wallet->GetBalance() == Held - Cost && Copy.IsRepairing(Live.Lab) == (I < 139));
		}
		if (I == 180)
		{
			FRealmPowerGrid Boundary;
			Boundary.Configure(Harvest, Lines);
			if (!TestTrue(TEXT("Last switch step stays stopped after restore"),
				Boundary.RestorePower(I, Power) && Boundary.IsHeavy(Factory) && Boundary.Switching(Factory) == 0
				&& Boundary.ProductionRate(Factory, Vehicle) == 0 && Wallet->GetBalance() == Held - 3))
			{
				return false;
			}
			Copy = MoveTemp(Boundary);
		}
		if (I == 181)
		{
			TestTrue(TEXT("Resume on next step, then lose power"), Copy.ProductionRate(Factory, Vehicle) == 1250
				&& Copy.Assign(Station, Harvest->GetStation(0)) && Grid.Assign(Station, Live.Harvest->GetStation(0))
				&& Copy.ProductionRate(Factory, Vehicle) == 1000);
		}
	}
	return TestTrue(TEXT("One vehicle, one payment, and three repair crystals"),
		Lines->GetJobs(Factory).IsEmpty() && Lines->Population(0) == Before + 1 && !Lines->Reserved(0)
		&& Wallet->GetBalance() == Start - Data->GetCatalog().GetUnits().FindChecked(Vehicle).Cost - 3);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveElements, "GardenOfRealms.Save.Elements",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveElements::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Live(Data, TEXT("ARC"), NAME_None, TEXT("EMR"));
	auto& Field = Live.Civ->Elements;
	for (int32 I = 1; I <= 617; ++I)
	{
		if (I == 18)
		{
			auto* Tower = CastChecked<ARealmBuilding>(Live.Registry->Find(Live.Building(TEXT("_B04"), {-4500,0,0})));
			Tower->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("ARC_B04")).Health);
			Field.RegisterTower(Tower);
		}
		Field.AdvanceOneStep();
		Live.Combat->ResolveStep(I);
	}
	const FVector Ice(6000,0,0), Wet(6000,3000,0), Fire(6000,6000,0);
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		auto* Unit = Live.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		return Id;
	};
	const uint32 Chilled = Spawn(1, TEXT("EMR_U01"), Ice);
	const uint32 Target = Spawn(1, TEXT("EMR_U01"), Wet);
	const uint32 Chain = Spawn(1, TEXT("EMR_U01"), Wet + FVector(300,0,0));
	const uint32 Burning = Spawn(1, TEXT("EMR_U01"), Fire);
	const uint32 Rain = Spawn(0, TEXT("ARC_U03"), Ice);
	const uint32 Frost = Spawn(0, TEXT("ARC_U04"), Ice);
	const uint32 Storm = Spawn(0, TEXT("ARC_U03"), Wet);
	const uint32 Flame = Spawn(0, TEXT("ARC_U08"), Fire);
	const uint32 Bolt = Spawn(0, TEXT("ARC_U05"), FVector(-6000,0,0));
	auto* Fog = Live.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	auto CastAt = [&](uint32 Id, FName Skill, FVector Point)
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = Skill;
		Order.Destination = Point;
		auto* Source = Live.Registry->Find(Id);
		const bool bAccepted = Field.CastOrder(Order, *Source) == ERealmOrderResult::Accepted;
		Source->SetActorLocation(FVector(-6000,0,0));
		return bAccepted;
	};
	if (!TestTrue(TEXT("Freeze one rain field and retain another beside a fire"),
		Field.Energy(0) == 20 && CastAt(Rain, TEXT("ARC_A03"), Ice) && CastAt(Frost, TEXT("ARC_A04"), Ice)
		&& CastAt(Storm, TEXT("ARC_A03"), Wet) && CastAt(Flame, TEXT("ARC_A08"), Fire)
		&& Field.Zones().Num() == 3 && Field.Energy(0) == 7))
	{
		return false;
	}
	Fog->Advance();
	for (int32 I = 618; I <= 636; ++I)
	{
		Field.AdvanceOneStep();
		Live.Combat->ResolveStep(I);
	}
	FRealmOfflineSnapshot Save, Read;
	Save.Match = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, TEXT("ARC"), 0, 483);
	Save.Step = 636;
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
	TArray<uint8> Entities, Battle;
	FText Error;
	if (!TestTrue(TEXT("Capture entities and combat before first burn"),
		FRealmEntitySnapshot::Capture(*Live.Harvest, *Data, Save.Match, Entities) && Live.Combat->CaptureCombat(Battle))
		|| !TestTrue(TEXT("Save active surfaces and tower phases"), Field.CaptureElements(Save.Simulation)
			&& FRealmSaveGame::Write(Slot, Save, Error) && FRealmSaveGame::Read(Slot, Read, Error)))
	{
		return false;
	}

	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Lines = NewObject<URealmProductionComponent>(State);
	auto* Civ = NewObject<URealmCivilizationComponent>(State);
	auto* Combat = NewObject<URealmCombatComponent>(State);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	World->GetSubsystem<URealmNavigationSubsystem>()->Configure(Data, false);
	World->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
	if (!TestTrue(TEXT("Restore element owners"), FRealmEntitySnapshot::Restore(*Harvest, *Data, Read.Match, Entities)))
	{
		return false;
	}
	World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Civ->Configure(Harvest, Lines);
	Combat->Configure(Data, Harvest, Lines, State);
	auto* Sight = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Sight->Configure(Data, 2);
	auto& Copy = Civ->Elements;
	auto Broken = Read.Simulation;
	Broken.Pop();
	TArray<uint8> Again;
	if (!TestTrue(TEXT("Atomic restore of timed fields with no duplicated energy"),
		Combat->RestoreCombat(Read.Step, Battle) && !Copy.RestoreElements(Read.Step + 1, Read.Simulation)
		&& !Copy.RestoreElements(Read.Step, Broken) && Copy.Zones().IsEmpty() && Copy.Energy(0) == 0
		&& Copy.RestoreElements(Read.Step, Read.Simulation) && Copy.RestoreElements(Read.Step, Read.Simulation)
		&& Copy.CaptureElements(Again) && Again == Read.Simulation && Copy.Capacity(0) == 60
		&& Copy.Energy(0) == 7 && Copy.Energy(1) == 0 && Copy.LastElement(0) == TEXT("ARC_A03")
		&& Copy.Cooldown(Rain) == 281 && Copy.Cooldown(Flame) == 501 && Copy.Zones().Num() == 3
		&& Copy.MovementRate(*Registry->Find(Chilled)) == .65))
	{
		return false;
	}
	auto Strike = [&](FRealmElementField& Elements, URealmEntityRegistry* Actors, URealmFogOfWarSubsystem* View)
	{
		auto* Source = Actors->Find(Bolt);
		Source->SetActorLocation(Wet);
		View->Advance();
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = TEXT("ARC_A05");
		Order.TargetEntityId = Target;
		const bool bAccepted = Elements.CastOrder(Order, *Source) == ERealmOrderResult::Accepted;
		Source->SetActorLocation(FVector(-6000,0,0));
		View->Advance();
		return bAccepted && Elements.Energy(0) == 1 && Elements.Zones().Num() == 2;
	};
	if (!TestTrue(TEXT("Consume restored rain once"), Strike(Field, Live.Registry, Fog) && Strike(Copy, Registry, Sight)))
	{
		return false;
	}
	auto Health = [](URealmEntityRegistry* Actors, uint32 Id)
	{
		return CastChecked<ARealmUnit>(Actors->Find(Id))->GetHealth();
	};
	const int32 Base = Health(Registry, Burning);
	for (int32 I = 637; I <= 738; ++I)
	{
		Field.AdvanceOneStep();
		Copy.AdvanceOneStep();
		Live.Combat->ResolveStep(I);
		Combat->ResolveStep(I);
		TArray<uint8> Control;
		const int32 Energy = 1 + (I - 600) / 60 + (I - 617) / 60;
		if (!TestTrue(TEXT("Exact chain, burn cadence, ice expiry and independent tower production"),
			Field.CaptureElements(Control) && Copy.CaptureElements(Again) && Control == Again
			&& Copy.Energy(0) == Energy && Copy.LastElement(0) == TEXT("ARC_A05")
			&& Copy.Cooldown(Bolt) == 360 - (I - 636) && Copy.MovementRate(*Registry->Find(Chilled)) == (I < 737 ? .65 : 1.)
			&& Copy.Zones().Num() == (I < 737 ? 2 : 0) && Health(Registry, Target) == Base - 65
			&& Health(Registry, Chain) == Base - 33 && Health(Registry, Burning) == Base - 25 * ((I - 617) / 20)
			&& Health(Registry, Burning) == Health(Live.Registry, Burning)))
		{
			return false;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveStrategy, "GardenOfRealms.Save.Strategy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveStrategy::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (auto Difficulty : {ERealmAIDifficulty::Easy, ERealmAIDifficulty::Normal, ERealmAIDifficulty::Hard})
	{
		FRealmOfflineSnapshot Save, Read;
		Save.Match = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, TEXT("FED"), 0, 845);
		Save.Match.Seats[1].Difficulty = Difficulty;
		FResearchMatch Live(Data, TEXT("FED"), NAME_None, TEXT("EMR"));
		const FVector Mine(14000,2850,0);
		const FVector Bank(13500,-6000,0);
		auto* Beast = Live.World->SpawnActor<ARealmUnit>(Bank, FRotator::ZeroRotator);
		const uint32 Siege = Beast->Initialize(1, TEXT("EMR_U08"));
		Beast->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("EMR_U08")).Health);
		const auto View = FRealmSeatView::Build(1, *Live.Harvest, *Live.Lines);
		const auto* Scout = View.Own(TEXT("EMR_U02"));
		if (!TestNotNull(TEXT("Scout"), Scout))
		{
			return false;
		}
		const uint32 Patrol = Scout->Id;
		const FVector Origin = Scout->Location;
		auto* Wallet = Live.Harvest->GetEconomy(1);
		Wallet->Spend(Wallet->GetBalance());
		// Hold both units on the home bank without stopping navigation or AI updates.
		auto Hold = [=](URealmNavigationSubsystem* Nav, URealmEntityRegistry* Registry)
		{
			Nav->AfterMovement.AddLambda([=]()
			{
				Registry->Find(Patrol)->SetActorLocation(Origin);
				Registry->Find(Siege)->SetActorLocation(Bank);
			});
		};
		Hold(Live.Nav, Live.Registry);
		auto* AI = NewObject<URealmAIStrategyComponent>(Live.State);
		AI->Configure(Save.Match.Seats[1], Mine, Live.Harvest, Live.Lines);
		for (int32 I = 0; I < 100; ++I)
		{
			Live.Nav->Step();
		}
		auto Goal = [](const URealmOrderRouter* Router, uint32 Id, FVector Point)
		{
			const auto& Orders = Router->GetQueue(Id);
			return Orders.Num() == 1 && Orders[0].Destination.Equals(Point, 1.);
		};
		const FVector Main(0,15800,0), Salt(12500,4200,0);
		if (!TestTrue(TEXT("Both orders are stalled just before rerouting"),
			Goal(Live.Router, Patrol, {12500,-8200,0}) && Goal(Live.Router, Siege, Main)
			&& AI->OrdersIssued() >= 2 && !AI->RejectedOrders()))
		{
			return false;
		}
		Save.Step = Live.Nav->SimulationStep();
		TArray<uint8> Entities, Movement, Production, Vision;
		auto* Fog = Live.World->GetSubsystem<URealmFogOfWarSubsystem>();
		const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
		ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
		FText Error;
		if (!TestTrue(TEXT("Capture authoritative state before AI"),
			FRealmEntitySnapshot::Capture(*Live.Harvest, *Data, Save.Match, Entities)
			&& FRealmProductionSnapshot::Capture(*Live.Lines, Save.Match, Production)
			&& FRealmMovementSnapshot::Capture(*Live.Nav, Save.Match, Movement) && Fog->CaptureVision(Vision))
			|| !TestTrue(TEXT("Save scout waypoint and stalled column"), AI->CaptureStrategy(Save.Simulation)
				&& FRealmSaveGame::Write(Slot, Save, Error) && FRealmSaveGame::Read(Slot, Read, Error)))
		{
			return false;
		}
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		auto* State = World->SpawnActor<ARealmGameState>();
		auto* Harvest = NewObject<URealmHarvestComponent>(State);
		auto* Lines = NewObject<URealmProductionComponent>(State);
		auto* Civ = NewObject<URealmCivilizationComponent>(State);
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		auto* Sight = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Nav->Configure(Data, false);
		Router->Start(2, 26000.);
		if (!TestTrue(TEXT("Restore AI roster"), FRealmEntitySnapshot::Restore(*Harvest, *Data, Read.Match, Entities)))
		{
			return false;
		}
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Civ->Configure(Harvest, Lines);
		Sight->Configure(Data, 2);
		auto* Loaded = NewObject<URealmAIStrategyComponent>(State);
		Loaded->Configure(Read.Match.Seats[1], Mine, Harvest, Lines);
		auto Broken = Read.Simulation;
		Broken.Pop();
		TArray<uint8> Again;
		if (!TestTrue(TEXT("Bind AI to the correct step, command stream and restored private view"),
			!Loaded->RestoreStrategy(Read.Simulation)
			&& FRealmProductionSnapshot::Restore(*Lines, Read.Match, Production)
			&& FRealmMovementSnapshot::Restore(*Nav, Read.Match, Read.Step, Movement)
			&& Sight->RestoreVision(Vision) && !Loaded->RestoreStrategy(Broken) && !Loaded->OrdersIssued()
			&& Loaded->RestoreStrategy(Read.Simulation) && Loaded->RestoreStrategy(Read.Simulation)
			&& Loaded->CaptureStrategy(Again) && Again == Read.Simulation
			&& Loaded->OrdersIssued() == Router->LastConsumed(1)))
		{
			return false;
		}
		Hold(Nav, Registry);
		const uint32 Initial = Loaded->OrdersIssued();
		for (int32 Step = 101; Step <= 310; ++Step)
		{
			Live.Nav->Step();
			Nav->Step();
			TArray<uint8> Control, Original, Restored;
			if (!TestTrue(TEXT("Identical decisions, order serials and routes every step"),
				AI->CaptureStrategy(Control) && Loaded->CaptureStrategy(Again) && Control == Again
				&& FRealmMovementSnapshot::Capture(*Live.Nav, Save.Match, Original)
				&& FRealmMovementSnapshot::Capture(*Nav, Read.Match, Restored) && Original == Restored
				&& !Loaded->RejectedOrders() && Loaded->OrdersIssued() == Initial + 2 * ((Step - 10) / 100)))
			{
				AddError(FString::Printf(TEXT("Decision mismatch at step %d"), Step));
				return false;
			}
			if (Step == 110 || Step == 210 || Step == 310)
			{
				const double Y = Step == 110 ? 0. : Step == 210 ? 5800. : 16600.;
				if (!TestTrue(TEXT("Continue patrol and alternate approaches"),
					Goal(Router, Patrol, {0,Y,0}) && Goal(Router, Siege, Step == 210 ? Main : Salt)))
				{
					return false;
				}
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveSupport, "GardenOfRealms.Save.Support",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveSupport::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const FString Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI")})
	{
		const bool bDrone = Code == TEXT("FED");
		const bool bPill = Code == TEXT("TAI");
		FResearchMatch Live(Data, *Code, NAME_None, TEXT("EMR"));
		auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
		{
			auto* Unit = Live.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
			return Unit;
		};
		const uint32 Id = Spawn(0, Live.Type(TEXT("_U09")), {0,1600,0})->GetEntityId();
		auto* Patient = Spawn(0, Live.Type(TEXT("_U06")), {400,1600,0});
		Patient->ApplyDamagePoints(210);
		const int32 Wounded = Patient->GetHealth();
		auto* Spring = Live.World->SpawnActor<ARealmBuilding>(FVector(14300,3800,0), FRotator::ZeroRotator);
		Spring->Initialize(1, TEXT("EMR_B04"));
		Spring->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("EMR_B04")).Health);
		Live.Civ->Support.RegisterSpring(Spring);
		auto* Elf = Spawn(1, TEXT("EMR_U03"), {13700,3800,0});
		Elf->ApplyDamagePoints(90);
		const int32 Injured = Elf->GetHealth();
		Live.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		FRealmOrder Order;
		Order.Sequence = 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = Live.Type(TEXT("_A09"));
		Order.UnitIds = {Id};
		Order.TargetEntityId = Patient->GetEntityId();
		if (!TestTrue(TEXT("Begin support"), Live.Router->Submit(0, Order) == ERealmOrderResult::Accepted))
		{
			return false;
		}
		Live.Wallet->Spend(Live.Wallet->GetBalance() - 1);
		const int32 Tick = bDrone ? 20 : 19;
		for (int32 I = 0; I < Tick; ++I)
		{
			Live.Nav->Step();
		}
		FRealmOfflineSnapshot Save, Read;
		Save.Match = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, FName(*Code), 0, 572);
		Save.Match.Seats[1].CivilizationId = TEXT("EMR");
		Save.Step = Live.Nav->SimulationStep();
		const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
		ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
		FText Error;
		TArray<uint8> Entities, Production, Movement;
		if (!TestTrue(TEXT("Capture units and support orders"),
			FRealmEntitySnapshot::Capture(*Live.Harvest, *Data, Save.Match, Entities)
			&& FRealmProductionSnapshot::Capture(*Live.Lines, Save.Match, Production)
			&& FRealmMovementSnapshot::Capture(*Live.Nav, Save.Match, Movement))
			|| !TestTrue(TEXT("Save support timers"), Live.Civ->Support.CaptureSupport(Save.Simulation)
				&& FRealmSaveGame::Write(Slot, Save, Error) && FRealmSaveGame::Read(Slot, Read, Error)))
		{
			return false;
		}
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		auto* State = World->SpawnActor<ARealmGameState>();
		auto* Harvest = NewObject<URealmHarvestComponent>(State);
		auto* Lines = NewObject<URealmProductionComponent>(State);
		auto* Civ = NewObject<URealmCivilizationComponent>(State);
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		Nav->Configure(Data, false);
		Router->Start(2, 26000.);
		if (!TestTrue(TEXT("Restore patients"), FRealmEntitySnapshot::Restore(*Harvest, *Data, Read.Match, Entities)))
		{
			return false;
		}
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Civ->Configure(Harvest, Lines);
		auto& Loaded = Civ->Support;
		auto Broken = Read.Simulation;
		Broken.Pop();
		auto Extra = Read.Simulation;
		Extra.Add(1);
		TArray<uint8> Again;
		if (!TestTrue(TEXT("Require matching commands and preserve timers on invalid reads"),
			!Loaded.RestoreSupport(Read.Simulation) && FRealmProductionSnapshot::Restore(*Lines, Read.Match, Production)
			&& FRealmMovementSnapshot::Restore(*Nav, Read.Match, Read.Step, Movement)
			&& Loaded.RestoreSupport(Read.Simulation) && Loaded.RestoreSupport(Read.Simulation)
			&& !Loaded.RestoreSupport(Broken) && !Loaded.RestoreSupport(Extra)
			&& Loaded.CaptureSupport(Again) && Again == Read.Simulation))
		{
			return false;
		}
		auto* Wallet = Harvest->GetEconomy(0);
		auto* Other = CastChecked<ARealmUnit>(Registry->Find(Order.TargetEntityId));
		auto* InRange = CastChecked<ARealmUnit>(Registry->Find(Elf->GetEntityId()));
		TestTrue(TEXT("No heal or charge on read"), Wallet->GetBalance() == 1
			&& Other->GetHealth() == Wounded + (bPill ? 160 : 0) && InRange->GetHealth() == Injured + (bDrone ? 6 : 0));
		if (bDrone)
		{
			TestTrue(TEXT("Full unpaid pulse"), Loaded.State(Id) == ERealmSupportState::NeedsFunds);
			Wallet->Refund(1);
			Live.Wallet->Refund(1);
		}
		for (int32 Step = Tick + 1; Step <= 240; ++Step)
		{
			Live.Civ->Support.AdvanceOneStep();
			Loaded.AdvanceOneStep();
			const int32 Gain = bPill ? 160 : bDrone ? 15 : (Step / 20) * 18;
			if (!TestTrue(TEXT("No repeated payments, double spring pulses or restarted cooldown"),
				Other->GetHealth() == Patient->GetHealth() && Other->GetHealth() == Wounded + FMath::Min(210, Gain)
				&& InRange->GetHealth() == Elf->GetHealth() && InRange->GetHealth() == Injured + 6 * (Step / 20)
				&& Loaded.Cooldown(Id) == (bPill ? 240 - Step : 0)
				&& Wallet->GetBalance() == (bDrone ? 0 : 1) && Live.Wallet->GetBalance() == Wallet->GetBalance()))
			{
				AddError(FString::Printf(TEXT("%s support mismatch at %d"), *Code, Step));
				return false;
			}
		}
		if (!bPill)
		{
			Router->Retire(Id);
			TestFalse(TEXT("A canceled channel cannot be revived"), Loaded.RestoreSupport(Read.Simulation));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveWoodland, "GardenOfRealms.Save.Woodland",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveWoodland::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Live(Data, TEXT("EMR"), NAME_None, TEXT("FED"));
	FResearchMatch Loaded(Data, TEXT("EMR"), NAME_None, TEXT("FED"));
	const FVector Grove(5000,0,0);
	for (auto* Match : {&Live, &Loaded})
	{
		Match->Civ->AddWoodland(Grove, FVector::ForwardVector);
	}
	auto Spawn = [&](FResearchMatch& Match, FName Type, double Y)
	{
		auto* Unit = Match.World->SpawnActor<ARealmUnit>(Grove + FVector(0,Y,0), FRotator::ZeroRotator);
		Unit->Initialize(0, Type);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		Match.Lines->OnProduced.Broadcast(Unit);
		return Unit;
	};
	auto* Hunter = Spawn(Live, TEXT("EMR_U12"), 0.);
	auto* Other = Spawn(Loaded, TEXT("EMR_U12"), 0.);
	auto* Guard = Spawn(Live, TEXT("EMR_U04"), 300.);
	auto* Sentinel = Spawn(Loaded, TEXT("EMR_U04"), 300.);
	const uint32 Id = Hunter->GetEntityId();
	const uint32 Root = Guard->GetEntityId();
	FRealmOrder Order;
	Order.UnitIds = {Root};
	Order.Sequence = 1;
	Order.Kind = ERealmOrderKind::Ability;
	Order.DefinitionId = TEXT("EMR_A04");
	if (!TestTrue(TEXT("Begin root in woodland"), Live.Router->Submit(0, Order) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	auto* Sight = Live.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Fog = Loaded.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Hidden = [Id](const URealmFogOfWarSubsystem* View)
	{
		const auto* Own = View->Contacts(0).Find(Id);
		return Own && Own->bConcealed;
	};
	auto Advance = [](FResearchMatch& Match)
	{
		Match.Civ->AdvanceOneStep();
		Match.Civ->AdvanceRoots({});
		Match.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	};
	FRealmOfflineSnapshot Save, Read;
	Save.Match = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, TEXT("EMR"), 0, 375);
	Save.Match.Seats[1].CivilizationId = TEXT("FED");
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(Slot + TEXT("_Previous"), 0);
	};
	for (int32 Step = 1; Step <= 401; ++Step)
	{
		if (Step == 61)
		{
			Live.Civ->OnFire(Id);
			Loaded.Civ->OnFire(Id);
		}
		Advance(Live);
		if (Step < 59)
		{
			continue;
		}
		if (Step == 59 || Step == 97 || Step == 221)
		{
			// Move after the last sample. A reload must detect this on the next update.
			if (Step == 221)
			{
				Hunter->SetActorLocation(Grove + FVector(10,0,0));
				Other->SetActorLocation(Hunter->GetActorLocation());
			}
			Save.Step = Step;
			FText Error;
			TArray<uint8> Vision;
			if (!TestTrue(TEXT("Save hunter and root timers"), Live.Civ->CaptureWoodland(Step, Save.Simulation)
				&& Sight->CaptureVision(Vision) && FRealmSaveGame::Write(Slot, Save, Error)
				&& FRealmSaveGame::Read(Slot, Read, Error)))
			{
				return false;
			}
			auto Broken = Read.Simulation;
			Broken.Pop();
			TArray<uint8> Again;
			if (!TestTrue(TEXT("Restore timers without advancing or revealing anyone"),
				Loaded.Civ->RestoreWoodland(Read.Step, Read.Simulation) && Fog->RestoreVision(Vision)
				&& !Loaded.Civ->RestoreWoodland(Read.Step + 1, Read.Simulation)
				&& !Loaded.Civ->RestoreWoodland(Read.Step, Broken)
				&& Loaded.Civ->CaptureWoodland(Step, Again) && Again == Read.Simulation))
			{
				return false;
			}
		}
		else
		{
			Advance(Loaded);
		}
		const bool bHidden = Step == 60 || Step == 220 || Step == 221 || Step >= 282;
		if (!TestTrue(TEXT("Concealment, movement and recast resume on the original step"),
			Hidden(Sight) == bHidden && Hidden(Fog) == bHidden
			&& Loaded.Civ->RootSteps(Root) == FMath::Max(120 - Step, 0)
			&& Loaded.Civ->RootCooldown(Root) == FMath::Max(400 - Step, 0)
			&& Loaded.Civ->MovementRate(*Sentinel) == Live.Civ->MovementRate(*Guard)
			&& (Loaded.Civ->MovementRate(*Sentinel) > 0.) == (Step >= 120)))
		{
			AddError(FString::Printf(TEXT("Woodland mismatch at %d"), Step));
			return false;
		}
	}
	return true;
}

#endif
