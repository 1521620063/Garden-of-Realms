#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/RealmResearchMatch.h"
#include "Tests/RealmOfflineWorld.h"
#include "Core/RealmMatchTravel.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Network/RealmSeatView.h"
#include "Units/RealmUnit.h"

namespace
{
void StrikeGuestGolem(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	const auto* State = World->GetGameState<ARealmGameState>();
	auto* Mode = World->GetAuthGameMode();
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	if (!State || !Combat)
	{
		return;
	}
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("ARC_U06"))
		{
			Combat->ScheduleImpact(0, It->GetEntityId(), 25, State->Step() + 1);
			Combat->ScheduleImpact(0, It->GetEntityId(), 25, State->Step() + 2);
			return;
		}
	}
}

FAutoConsoleCommandWithWorld GolemTarget(TEXT("Realm.TestRuneArmor"), TEXT("Schedule two 25 point hits against a guest golem in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StrikeGuestGolem));

void SpawnCanopyTarget(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Plane = Data ? Data->GetCatalog().FindUnit(TEXT("FED_U10")) : nullptr;
	for (TActorIterator<ARealmBuilding> It(World); Plane && It; ++It)
	{
		if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("NGT_B09"))
		{
			const FVector Position = It->GetActorLocation() + FVector(0,600,1200);
			auto* Air = World->SpawnActor<ARealmUnit>(Position, FRotator::ZeroRotator);
			Air->Initialize(0, TEXT("FED_U10"));
			Air->SetMaxHealth(Plane->Health);
			UE_LOG(LogTemp, Display, TEXT("Canopy PIE target %u health %d"), Air->GetEntityId(), Air->GetHealth());
			return;
		}
	}
}

FAutoConsoleCommandWithWorld CanopyTarget(TEXT("Realm.TestCanopyTarget"), TEXT("Spawn a Federation interceptor near the guest spire in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&SpawnCanopyTarget));

}

namespace
{
bool CheckResearchInBattle(FAutomationTestBase& Test, const URealmCatalogAsset& Data, const TCHAR* Code)
{
	const auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, FName(Code), 0, 791);
	FOfflineWorld Live(Data);
	if (!Test.TestTrue(TEXT("Start research battle"), Live.Start(Config)))
	{
		return false;
	}
	auto& Lines = Live.Match.Production;
	auto& Harvest = Live.Match.Harvest;
	auto* Registry = Live.World->GetSubsystem<URealmEntityRegistry>();
	Harvest.GetEconomy(0)->Refund(50000);
	auto Facility = [&](const TCHAR* Suffix, int32 X)
	{
		const FName Type(*(FString(Code) + Suffix));
		const auto Point = Registry->Find(Harvest.GetCore(0))->GetActorLocation() + FVector(X,0,0);
		auto* Site = Live.World->SpawnActor<ARealmBuilding>(Point, FRotator::ZeroRotator);
		const uint32 Id = Site->Initialize(0, Type);
		Site->SetMaxHealth(Data.GetCatalog().GetBuildings().FindChecked(Type).Health);
		return Id;
	};
	const uint32 Lab = Facility(TEXT("_B06"), 2400);
	Facility(TEXT("_B07"), -2400);
	Live.Nav->Step();
	auto Work = [&](FName Id, int32 Steps)
	{
		if (!Test.TestTrue(*Id.ToString(), Lines.Queue(0, Lab, Id) != 0))
		{
			return false;
		}
		// Prepare long orders on the production clock. Resolve the final payment in a full battle step.
		for (int32 I = 1; I < Steps; ++I)
		{
			Lines.AdvanceOneStep();
		}
		return true;
	};
	TArray<FName> Completed;
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(Slot + TEXT("_Previous"), 0);
	};
	for (int32 Tier = 1; Tier <= 3; ++Tier)
	{
		if (Tier > 1)
		{
			if (!Work(Tier == 2 ? TEXT("Age2") : TEXT("Age3"), Tier == 2 ? 1200 : 1800))
			{
				return false;
			}
			Live.Nav->Step();
		}
		for (int32 Branch = 0; Branch < 4; ++Branch)
		{
			const FName Id(*FString::Printf(TEXT("%s_T%02d"), Code, 3 * Branch + Tier));
			if (!Work(Id, Data.GetCatalog().GetTechnologies().FindChecked(Id).Seconds * 20))
			{
				return false;
			}
			Live.Nav->Step();
			Completed.Add(Id);
		}
		if (Tier == 3 && !Test.TestTrue(TEXT("Target completed lab"),
			Live.Match.Combat.ScheduleImpact(1, Lab, 100000, Live.Nav->SimulationStep() + 1)))
		{
			return false;
		}
		FRealmOfflineSnapshot Input, Read, Baseline, Resumed;
		FText Error;
		FOfflineWorld Loaded(Data);
		if (!Test.TestTrue(*FString::Printf(TEXT("%s tier %d battle file"), Code, Tier),
			Live.Match.Capture(Config, Input) && FRealmSaveGame::Write(Slot, Input, Error)
			&& FRealmSaveGame::Read(Slot, Read, Error) && Loaded.Match.RestoreFresh(Read)
			&& Loaded.Match.Capture(Read.Match, Resumed) && Resumed.Simulation == Input.Simulation))
		{
			return false;
		}
		Live.Nav->Step();
		Loaded.Nav->Step();
		const auto& Copy = Loaded.Match.Production;
		const auto* Research = Copy.ResearchFor(0);
		auto* Other = Loaded.World->GetSubsystem<URealmEntityRegistry>();
		if (!Test.TestTrue(TEXT("Same simulation after reload"), Live.Match.Capture(Config, Baseline)
			&& Loaded.Match.Capture(Read.Match, Resumed) && Resumed.Simulation == Baseline.Simulation)
			|| !Test.TestTrue(TEXT("Keep each tier and completed studies after losing the lab"),
				Research && Copy.Age(0) == Tier && Copy.Capacity(0) == 35 + 15 * Tier
				&& Copy.Studies(0) == Completed.Num() && (Other->Find(Lab) == nullptr) == (Tier == 3)))
		{
			return false;
		}
		for (FName Tech : Completed)
		{
			Test.TestTrue(*Tech.ToString(), Copy.HasTechnology(0, Tech));
		}
		const FName Nation(Code);
		const int32 Capacity = Nation == TEXT("FED") ? 120 : Nation == TEXT("TAI") ? 125
			: Nation == TEXT("EMR") ? 115 : Nation == TEXT("NGT") ? 130 : 100;
		Test.TestEqual(TEXT("Recovered cargo capacity"), Research->CargoLimit(), Tier >= 2 ? Capacity : 100);
		Test.TestEqual(TEXT("Recovered loading time"), Research->LoadSteps(true),
			Nation == TEXT("ARC") ? 100 : Nation == TEXT("EMR") && Tier == 3 ? 84 : 120);
		if (Nation == TEXT("FED") && Tier >= 2)
		{
			const auto* Station = Cast<ARealmBuilding>(Other->Find(Harvest.GetStation(0)));
			const int32 Base = Data.GetCatalog().GetBuildings().FindChecked(TEXT("FED_B02")).Health;
			Test.TestTrue(TEXT("Station bonus applied once"), Station && Station->GetMaxHealth() == (Base * 125 + 50) / 100);
		}
	}
	Test.AddInfo(FString::Printf(TEXT("Research battle %s: 3 files, 12 studies, lab destroyed"), Code));
	return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmThreeTiers, "GardenOfRealms.Technology.ThreeTiers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmThreeTiers::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	int32 DistinctApplied = 0;
	int32 FinalCapacity = 0;
	for (const TCHAR* Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")})
	{
		FResearchMatch M(Data, Code);
		const FName First = M.Type(TEXT("_T01"));
		const FName Second = M.Type(TEXT("_T02"));
		TestEqual(TEXT("Initial capacity"), M.Lines->Capacity(0), 50);
		TestEqual(TEXT("Skip prerequisite"), M.Queue(Second), uint32(0));
		const int32 Start = M.Wallet->GetBalance();
		const uint32 Canceled = M.Queue(First);
		M.Work(200);
		TestTrue(TEXT("Refund exactly once"), M.Wallet->GetBalance() == Start - 125 && M.Lines->Cancel(Canceled)
			&& !M.Lines->Cancel(Canceled) && M.Wallet->GetBalance() == Start && !M.Lines->HasTechnology(0, First));
		for (int32 Tier = 1; Tier <= 3; ++Tier)
		{
			if (Tier > 1)
			{
				const int32 Before = M.Wallet->GetBalance();
				const FName Age = Tier == 2 ? TEXT("Age2") : TEXT("Age3");
				TestTrue(TEXT("Queue one age upgrade"), M.Queue(Age) && !M.Queue(Age));
				M.Work(Tier == 2 ? 1199 : 1799);
				TestEqual(TEXT("No early capacity"), M.Lines->Capacity(0), Tier == 2 ? 50 : 65);
				M.Work(1);
				TestEqual(TEXT("Upgrade price"), Before - M.Wallet->GetBalance(), Tier == 2 ? 900 : 1800);
				TestEqual(TEXT("New capacity"), M.Lines->Capacity(0), Tier == 2 ? 65 : 80);
				TestFalse(TEXT("Age upgrade is not a technology"), M.Lines->HasTechnology(0, Age));
			}
			if (Tier == 2)
			{
				TestTrue(TEXT("Destroy lab with a paid order"), M.Queue(Second) != 0);
				M.Work(350);
				M.Lines->LoseFacility(M.Lab);
				M.Registry->Find(M.Lab)->Destroy();
				M.Lab = M.Building(TEXT("_B06"), FVector(2400,0,0));
				TestTrue(TEXT("Keep completed studies only"), M.Lines->HasTechnology(0, First)
					&& !M.Lines->HasTechnology(0, Second) && !M.Queue(First) && M.Lines->Capacity(0) == 65);
			}
			TArray<FName> Orders;
			for (int32 Branch = 0; Branch < 4; ++Branch)
			{
				const FName Tech = M.Type(*FString::Printf(TEXT("_T%02d"), Branch * 3 + Tier));
				TestTrue(*Tech.ToString(), M.Queue(Tech) != 0 && !M.Queue(Tech));
				Orders.Add(Tech);
			}
			for (const auto Tech : Orders)
			{
				const auto& Row = Data->GetCatalog().GetTechnologies().FindChecked(Tech);
				const int32 Before = M.Wallet->GetBalance();
				M.Work(Row.Seconds * 20 - 1);
				TestFalse(TEXT("No early unlock"), M.Lines->HasTechnology(0, Tech));
				M.Work(1);
				TestEqual(TEXT("Exact serial charge"), Before - M.Wallet->GetBalance(), Row.Cost);
				DistinctApplied += TestTrue(TEXT("Unique completion"), M.Lines->HasTechnology(0, Tech) && !M.Queue(Tech));
			}
			const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
			FRealmResearch Restored;
			TestTrue(TEXT("Restore replaces rather than stacks"), Restored.Restore(Data->GetCatalog(), View.Civilization, View.Age, View.Technologies)
				&& Restored.Restore(Data->GetCatalog(), View.Civilization, View.Age, View.Technologies)
				&& Restored.Capacity() == M.Lines->Capacity(0) && Restored.Studies() == Tier * 4 && Restored.HasCompleted(First));
			TestTrue(TEXT("Reject invalid research without changing valid state"),
				!Restored.Restore(Data->GetCatalog(), View.Civilization, 2, {Second})
				&& !Restored.Restore(Data->GetCatalog(), View.Civilization, 1, {First, First})
				&& !Restored.Restore(Data->GetCatalog(), View.Civilization, 4, {})
				&& !Restored.Restore(Data->GetCatalog(), View.Civilization, 1, {M.Code == TEXT("FED") ? FName(TEXT("ARC_T01")) : FName(TEXT("FED_T01"))})
				&& !Restored.Restore(Data->GetCatalog(), View.Civilization, 1, {First, Second})
				&& Restored.Studies() == Tier * 4 && Restored.Capacity() == M.Lines->Capacity(0));
			TestTrue(TEXT("Public age and own studies agree"), View.Age == Tier && View.Technologies.Num() == Tier * 4
				&& M.Lines->Studies(0) == Tier * 4 && !M.Lines->Studies(1));
		}
		FinalCapacity = M.Lines->Capacity(0);
		if (!CheckResearchInBattle(*this, *Data, Code))
		{
			return false;
		}
	}
	TestTrue(TEXT("Research"), DistinctApplied == 60 && FinalCapacity == 80);
	AddInfo(FString::Printf(TEXT("Distinct completions %d, capacity %d"), DistinctApplied, FinalCapacity));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmResearchEconomy, "GardenOfRealms.Technology.HarvestEffects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmResearchEconomy::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")})
	{
		FResearchMatch M(Data, Code);
		const bool bFed = M.Code == TEXT("FED");
		const bool bArc = M.Code == TEXT("ARC");
		const bool bTai = M.Code == TEXT("TAI");
		const bool bEmr = M.Code == TEXT("EMR");
		const bool bNgt = M.Code == TEXT("NGT");
		const int32 Capacity = bFed ? 120 : bTai ? 125 : bEmr ? 115 : bNgt ? 130 : 100;
		const uint32 Id = M.Harvest->GetWorkers(0)[0];
		auto* Worker = CastChecked<ARealmUnit>(M.Registry->Find(Id));
		const uint32 Mine = M.Harvest->AddDeposit(FVector(0,3800,0), 100 + Capacity + 17, 0);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		M.Civ->AddWoodland(FVector(0,3000,0), FVector(0,1,0));
		auto Study = [&](FName Tech, int32 Steps)
		{
			TestTrue(*Tech.ToString(), M.Queue(Tech) != 0);
			M.Work(Steps);
		};
		FRealmOrder Gather;
		Gather.Kind = ERealmOrderKind::Interact;
		Gather.UnitIds = {Id};
		Gather.TargetEntityId = Mine;
		Gather.Sequence = 1;
		TestTrue(TEXT("Harvest"), M.Router->Submit(0, Gather) == ERealmOrderResult::Accepted);
		auto Load = [&](int32 Steps, int32 Expected)
		{
			Worker->SetActorLocation(FVector(-300,3250,0));
			for (int32 I = 1; I < Steps; ++I)
			{
				M.Harvest->AdvanceOneStep();
			}
			TestEqual(TEXT("No early cargo"), M.Harvest->Cargo(Id), 0);
			M.Harvest->AdvanceOneStep();
			TestEqual(*FString::Printf(TEXT("%s cargo"), Code), M.Harvest->Cargo(Id), Expected);
		};
		auto Deliver = [&](int32 Steps, int32 Expected)
		{
			Worker->SetActorLocation(FVector(0,1850,0));
			for (int32 I = 1; I < Steps; ++I)
			{
				M.Harvest->AdvanceOneStep();
			}
			TestTrue(TEXT("Still unloading"), M.Harvest->Cargo(Id) > 0);
			const int32 Before = M.Wallet->GetBalance();
			M.Harvest->AdvanceOneStep();
			const int32 Gain = M.Wallet->GetBalance() - Before;
			TestTrue(*FString::Printf(TEXT("%s single payout %d"), Code, Expected), !M.Harvest->Cargo(Id)
				&& (Gain == Expected || Gain == Expected + (bTai ? 3 : 2)));
		};
		Load(120, 100);
		TestTrue(TEXT("Base return speed"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Worker), bTai ? 1.1 : bEmr ? 1.15 : 1.));
		auto Hit = [&](int32 Loss)
		{
			const int32 HP = Worker->GetHealth();
			M.Combat->ScheduleImpact(1, Id, 100, M.State->Step() + 1);
			M.Combat->ResolveStep(M.State->Step() + 1);
			TestEqual(TEXT("Cargo damage reduction"), HP - Worker->GetHealth(), Loss);
		};
		if (bNgt)
		{
			Hit(90);
		}
		Study(M.Type(TEXT("_T01")), 400);
		Study(TEXT("Age2"), 1200);
		Study(M.Type(TEXT("_T02")), 700);
		Study(TEXT("Age3"), 1800);
		Study(M.Type(TEXT("_T03")), 1100);
		TestEqual(TEXT("No retroactive cargo"), M.Harvest->Cargo(Id), 100);
		TestTrue(TEXT("Previous trip remains full"), M.Harvest->FullLoad(Id));
		auto CheckCargo = [&](int32 Expected, bool bFull)
		{
			const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
			const auto* Item = View.Entities.FindByPredicate([Id](const auto& Row) { return Row.Id == Id; });
			TestTrue(M.Code + TEXT(" selected cargo and original fill state"),
				Item && Item->CarriedCrystals == Expected && Item->bFullAtLoading == bFull);
			TestTrue(TEXT("Second worker is empty"), View.Entities.ContainsByPredicate([&](const auto& Row)
			{
				return Row.Id != Id && Row.Owner == 0 && Row.Definition == Worker->GetDefinitionId()
					&& !Row.CarriedCrystals && !Row.bFullAtLoading;
			}));
		};
		CheckCargo(100, true);
		auto* Watcher = M.World->SpawnActor<ARealmUnit>(FVector(0,3250,0), FRotator::ZeroRotator);
		Watcher->Initialize(1, TEXT("FED_U01"));
		Watcher->SetMaxHealth(340);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		const auto Other = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
		const auto* Contact = Other.Entities.FindByPredicate([Id](const auto& Row) { return Row.Id == Id; });
		TestTrue(TEXT("Visible worker keeps shipment private"), Contact && !Contact->bRemembered
			&& !Contact->CarriedCrystals && !Contact->bFullAtLoading);
		TestTrue(TEXT("Return speed"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Worker), bArc || bTai ? 1.2 : bEmr ? 1.25 : 1.));
		if (bNgt)
		{
			Hit(80);
			Worker->RestoreHealth(170);
			auto* Gun = M.World->SpawnActor<ARealmUnit>(FVector(-600,3250,0), FRotator::ZeroRotator);
			Gun->Initialize(1, TEXT("FED_U08"));
			M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
			const int32 HP = Worker->GetHealth();
			M.Combat->ResolveStep(M.State->Step() + 1);
			TestEqual(TEXT("Round siege vs light armor only after full-load mitigation"), HP - Worker->GetHealth(), 133);
		}
		if (bTai)
		{
			FRealmOrder Move;
			Move.Kind = ERealmOrderKind::Move;
			Move.UnitIds = {Id};
			Move.Destination = FVector(1200,600,0);
			Move.Sequence = 2;
			TestTrue(TEXT("Redirect loaded worker"), M.Router->Submit(0, Move) == ERealmOrderResult::Accepted);
			TestEqual(TEXT("Manual move is not a return trip"), M.Civ->MovementRate(*Worker), 1.);
			Gather.Sequence = 3;
			TestTrue(TEXT("Resume return trip"), M.Router->Submit(0, Gather) == ERealmOrderResult::Accepted);
			TestTrue(TEXT("Resumed speed"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Worker), 1.2));
		}
		const int32 Unload = bFed ? 20 : bArc || bEmr ? 30 : 40;
		Deliver(Unload, bArc ? 110 : 100);
		Worker->SetActorLocation(FVector(-300,3250,0));
		TestTrue(TEXT("Outbound speed"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Worker), bFed ? 1.15 : bEmr ? 1.25 : 1.));
		if (bEmr)
		{
			auto* Deposit = M.Registry->Find(Mine);
			Deposit->SetActorLocation(FVector(-300,3800,0));
			TestFalse(TEXT("Mine outside unmodified spring"), M.Civ->Support.CoversDeposit(0, *Deposit));
			Study(TEXT("EMR_T10"), 400);
			TestTrue(TEXT("Extended spring reaches mine"), M.Civ->Support.CoversDeposit(0, *Deposit));
			Worker->ApplyDamagePoints(50);
			const int32 HP = Worker->GetHealth();
			for (int32 Distance : {1201, 1200})
			{
				Worker->SetActorLocation(FVector(900 - Distance,3800,0));
				for (int32 I = 0; I < 20; ++I)
				{
					M.Civ->Support.AdvanceOneStep();
				}
				TestEqual(TEXT("Spring heals through 12m inclusive"), Worker->GetHealth() - HP, Distance == 1200 ? 6 : 0);
			}
			Deposit->SetActorLocation(FVector(0,3800,0));
		}
		const int32 Duration = bArc ? 100 : bEmr ? 84 : 120;
		Load(Duration, Capacity);
		CheckCargo(Capacity, true);
		Deliver(Unload, Capacity + (bArc ? 10 : 0));
		CheckCargo(0, false);
		Load(Duration, 17);
		CheckCargo(17, false);
		TestFalse(TEXT("Tail is not a full load"), M.Harvest->FullLoad(Id));
		if (bArc)
		{
			TestEqual(TEXT("Partial load gets no movement bonus"), M.Civ->MovementRate(*Worker), 1.);
		}
		if (bNgt)
		{
			Hit(100);
		}
		Deliver(Unload, 17);
		TestEqual(TEXT("No extra crystals in mine"), M.Harvest->Stock(Mine), 0);
		const int32 Money = M.Wallet->GetBalance();
		for (int32 Step = 0; Step < 20; ++Step)
		{
			M.Harvest->AdvanceOneStep();
		}
		TestEqual(TEXT("Tier three core income"), M.Wallet->GetBalance() - Money, bTai ? 3 : 2);
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *M.Type(TEXT("_A01")).ToString()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmResearchHealth, "GardenOfRealms.Technology.HealthEffects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmResearchHealth::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED"), TEXT("NGT")})
	{
		FResearchMatch M(Data, Code);
		const bool bFed = M.Code == TEXT("FED");
		const uint32 School = M.Building(TEXT("_B03"), FVector(-2500,-2000,0));
		auto Train = [&]()
		{
			ARealmUnit* Unit = nullptr;
			const auto Handle = M.Lines->OnProduced.AddLambda([&](ARealmUnit* Recruit) { Unit = Recruit; });
			TestTrue(TEXT("Recruit infantry"), M.Lines->Queue(0, School, M.Type(TEXT("_U03"))) != 0);
			M.Work(240);
			M.Lines->OnProduced.Remove(Handle);
			return Unit;
		};
		auto* Soldier = Train();
		if (!TestNotNull(TEXT("First unit"), Soldier))
		{
			continue;
		}
		Soldier->SetActorLocation(FVector(0,-2600,0));
		Soldier->ApplyDamagePoints(bFed ? 90 : 82);
		const FName SiteId = M.Type(bFed ? TEXT("_B07") : TEXT("_B04"));
		ARealmBuilding* Site = nullptr;
		for (uint32 Id : M.Registry->OwnedIds(0))
		{
			auto* Entity = M.Registry->Find(Id);
			if (Entity->GetDefinitionId() == SiteId)
			{
				Site = Cast<ARealmBuilding>(Entity);
			}
		}
		if (!TestNotNull(TEXT("Existing building"), Site))
		{
			continue;
		}
		Site->ApplyDamagePoints(Site->GetHealth() / 2);
		TestTrue(TEXT("Research armor"), M.Queue(M.Type(TEXT("_T07"))) != 0);
		M.Work(399);
		TestEqual(TEXT("No early armor"), Soldier->GetMaxHealth(), bFed ? 135 : 123);
		M.Work(1);
		const int32 Final = bFed ? 149 : 141;
		TestEqual(TEXT("New health cap"), Soldier->GetMaxHealth(), Final);
		TestEqual(TEXT("Preserve third health"), Soldier->GetHealth(), bFed ? 50 : 47);
		for (const TCHAR* Suffix : {TEXT("_U04"), TEXT("_U05"), TEXT("_U06")})
		{
			const FName Id = M.Type(Suffix);
			const int32 Base = Data->GetCatalog().FindUnit(Id)->Health;
			int32 Health = Base;
			int32 Limit = Base;
			const auto* Research = M.Lines->ResearchFor(0);
			Research->ApplyHealth(Id, Base, 0, Health, Limit);
			const int32 Expected = Id == M.Type(TEXT("_U04")) ? (bFed ? 138 : 131)
				: bFed && Id == TEXT("FED_U05") ? 127 : Base;
			TestTrue(*Id.ToString(), Limit == Expected && Health == Expected);
			Health = 0;
			Limit = Base;
			Research->ApplyHealth(Id, Base, 0, Health, Limit);
			TestEqual(TEXT("No revival on research"), Health, 0);
		}
		auto* Recruit = Train();
		TestTrue(TEXT("New recruit inherits armor"), Recruit && Recruit->GetHealth() == Final && Recruit->GetMaxHealth() == Final);
		TestTrue(TEXT("Second age"), M.Queue(TEXT("Age2")) != 0);
		M.Work(1200);
		TestTrue(TEXT("Research building reinforcement"), M.Queue(M.Type(TEXT("_T08"))) != 0);
		M.Work(700);
		TestEqual(TEXT("No stacking on later studies"), Soldier->GetMaxHealth(), Final);
		TestEqual(TEXT("Building half health"), Site->GetHealth(), bFed ? 1313 : 570);
		TestTrue(TEXT("Research leaves repair lock intact"), Site->RepairLocked());
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Refresh(10, {});
		const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Item = View.Entities.FindByPredicate([Site](const auto& Row) { return Row.Id == Site->GetEntityId(); });
		TestTrue(TEXT("Replicate building health cap"), Item && Item->MaxHealth == (bFed ? 2625 : 1140) && Item->Health == Site->GetHealth());
		auto& Rules = M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		const FName NewId = M.Type(bFed ? TEXT("_B02") : TEXT("_B11"));
		TestTrue(TEXT("Third age"), M.Queue(TEXT("Age3")) != 0);
		M.Work(1800);
		for (int32 X = -12; !Rules.Current(0) && X < 12; ++X)
		{
			for (int32 Y = -12; !Rules.Current(0) && Y < 12; ++Y)
			{
				Rules.Begin(0, NewId, {X,Y});
			}
		}
		ARealmBuilding* Built = nullptr;
		const auto Handle = Rules.OnBuilt.AddLambda([&](ARealmBuilding* NewSite) { Built = NewSite; });
		for (int32 I = 0; I < 1300 && Rules.Current(0); ++I)
		{
			Rules.AdvanceOneStep();
		}
		Rules.OnBuilt.Remove(Handle);
		TestTrue(TEXT("Later construction inherits reinforcement"), Built && Built->GetHealth() == (bFed ? 1875 : 2760));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmResearchFire, "GardenOfRealms.Technology.FederationWeapons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmResearchFire::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("FED"));
	auto Study = [&](FName Id, int32 Steps)
	{
		TestTrue(*Id.ToString(), M.Queue(Id) != 0);
		M.Work(Steps);
		TestTrue(TEXT("Completed"), M.Lines->GetJobs(M.Lab).IsEmpty());
	};
	const FVector Origin(0,-8500,0);
	auto Unit = [&](uint8 Seat, FName Definition, double X)
	{
		auto* Actor = M.World->SpawnActor<ARealmUnit>(Origin + FVector(X,0,0), FRotator::ZeroRotator);
		Actor->Initialize(Seat, Definition);
		Actor->SetMaxHealth(10000);
		return Actor;
	};
	auto Advance = [&](int32 Steps)
	{
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		for (int32 I = 0; I < Steps; ++I)
		{
			M.Combat->ResolveStep(M.State->Step() + 1);
		}
	};
	auto Expect = [&](ARealmUnit* Target, int32 Steps, int32 Expected, const TCHAR* Label)
	{
		const int32 Before = Target->GetHealth();
		Advance(Steps);
		TestEqual(Label, Before - Target->GetHealth(), Expected);
	};
	auto* Gunner = Unit(0, TEXT("FED_U03"), 0.);
	auto* Light = Unit(1, TEXT("ARC_U01"), 800.);
	auto* Other = Unit(1, TEXT("ARC_U01"), 1000.);
	Expect(Light, 21, 28, TEXT("Baseline two shots"));
	Study(TEXT("FED_T04"), 400);
	Expect(Light, 20, 14, TEXT("First shot after study"));
	Expect(Light, 19, 0, TEXT("No faster reload"));
	Expect(Light, 1, 16, TEXT("Pulse applies on second shot"));
	Expect(Light, 20, 16, TEXT("Pulse does not stack"));
	FRealmOrder Attack;
	Attack.Kind = ERealmOrderKind::Attack;
	Attack.UnitIds = {Gunner->GetEntityId()};
	auto Focus = [&](ARealmUnit* Enemy)
	{
		++Attack.Sequence;
		Attack.TargetEntityId = Enemy->GetEntityId();
		TestTrue(TEXT("Manual focus fire"), M.Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
	};
	Focus(Other);
	Advance(1);
	Focus(Light);
	Expect(Light, 19, 14, TEXT("Switching away and back during reload breaks the sequence"));
	M.Router->Complete(Gunner->GetEntityId());
	Expect(Light, 20, 16, TEXT("Continued fire on same target"));
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->SetConcealed(Light->GetEntityId(), true);
	Fog->SetConcealed(Other->GetEntityId(), true);
	Advance(1);
	Fog->SetConcealed(Light->GetEntityId(), false);
	Fog->SetConcealed(Other->GetEntityId(), false);
	Expect(Light, 19, 14, TEXT("Reacquired target starts at base damage"));
	Other->SetActorLocation(Origin + FVector(600,0,0));
	Expect(Other, 20, 14, TEXT("Changing target clears pulse"));
	Expect(Other, 20, 16, TEXT("New target earns pulse"));
	Other->SetActorLocation(Origin + FVector(1800,0,0));
	Light->SetActorLocation(Origin + FVector(2000,0,0));
	Advance(1);
	Other->SetActorLocation(Origin + FVector(600,0,0));
	Expect(Other, 19, 14, TEXT("Interrupted fire clears pulse"));
	Gunner->Destroy();
	Other->Destroy();
	Study(TEXT("Age2"), 1200);
	Study(TEXT("FED_T05"), 700);
	auto* Tank = Unit(0, TEXT("FED_U06"), 0.);
	auto* Heavy = Unit(1, TEXT("ARC_U06"), 1200.);
	Expect(Heavy, 1, 127, TEXT("Railgun against heavy armor"));
	Heavy->Destroy();
	Light->SetActorLocation(Origin + FVector(900,0,0));
	Expect(Light, 40, 82, TEXT("No railgun bonus against light armor"));
	Tank->Destroy();
	Light->Destroy();
	Study(TEXT("FED_T07"), 400);
	Study(TEXT("FED_T08"), 700);
	Study(TEXT("Age3"), 1800);
	auto* Spotter = Unit(0, TEXT("FED_U01"), 2150.);
	auto* Bomber = Unit(0, TEXT("FED_U11"), 0.);
	auto* Target = Unit(1, TEXT("ARC_U01"), 1600.);
	Expect(Target, 1, 0, TEXT("No extended range before T06"));
	Study(TEXT("FED_T06"), 1100);
	Expect(Target, 1, 138, TEXT("Bomber at sixteen meters"));
	Bomber->Destroy();
	auto* Mech = Unit(0, TEXT("FED_U14"), 0.);
	Target->SetActorLocation(Origin + FVector(2301,0,0));
	Expect(Target, 1, 0, TEXT("Mech out of range by one centimeter"));
	Target->SetActorLocation(Origin + FVector(2300,0,0));
	Expect(Target, 1, 135, TEXT("Mech at twenty-three meters"));
	Mech->Destroy();
	Target->Destroy();
	const uint32 Tower = M.Building(TEXT("_B09"), Origin);
	CastChecked<ARealmBuilding>(M.Registry->Find(Tower))->SetMaxHealth(1000);
	auto* Plane = Unit(1, TEXT("ARC_U10"), 2700.);
	Expect(Plane, 1, 0, TEXT("Base defense cannot reach plane"));
	Study(TEXT("FED_T09"), 1100);
	Plane->SetActorLocation(Origin + FVector(2701,0,0));
	Expect(Plane, 1, 0, TEXT("Air defense outside upgraded range"));
	Spotter->SetActorLocation(FVector::ZeroVector);
	Plane->SetActorLocation(Origin + FVector(2700,0,0));
	Expect(Plane, 1, 0, TEXT("Extended range does not reveal targets"));
	Spotter->SetActorLocation(Origin + FVector(2150,0,0));
	Expect(Plane, 1, 69, TEXT("Spotted plane at twenty-seven meters"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneDefenses, "GardenOfRealms.Technology.ArcaneDefenses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneDefenses::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("ARC"));
	auto Study = [&](FName Id, int32 Steps)
	{
		TestTrue(*Id.ToString(), M.Queue(Id) != 0);
		M.Work(Steps);
	};
	auto Advance = [&](int32 Steps)
	{
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		for (int32 I = 0; I < Steps; ++I)
		{
			M.Combat->ResolveStep(M.State->Step() + 1);
		}
	};
	auto Unit = [&](uint8 Seat, FName Definition, FVector Position)
	{
		auto* Actor = M.World->SpawnActor<ARealmUnit>(Position, FRotator::ZeroRotator);
		Actor->Initialize(Seat, Definition);
		Actor->SetMaxHealth(Data->GetCatalog().FindUnit(Definition)->Health);
		return Actor;
	};
	const FVector Point(0,-7000,0);
	auto* Mage = Unit(0, TEXT("ARC_U03"), Point);
	const uint32 Id = Mage->GetEntityId();
	auto Hit = [&](int32 Amount)
	{
		TestTrue(TEXT("Confirmed damage"), M.Combat->ScheduleImpact(1, Id, Amount, M.State->Step() + 1));
	};
	Study(TEXT("ARC_T07"), 400);
	Hit(15);
	Advance(1);
	TestEqual(TEXT("Barrier absorbs damage first"), Mage->GetHealth(), 122);
	TestEqual(TEXT("Partial shield remains"), Mage->GetShield(), 10);
	const auto OwnView = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Row = OwnView.Own(TEXT("ARC_U03"));
	TestTrue(TEXT("Shield in seat view"), Row && Row->Shield == 10 && Row->ShieldCapacity == 25);
	for (FName Type : {FName(TEXT("ARC_U04")), FName(TEXT("ARC_U05")), FName(TEXT("ARC_U06"))})
	{
		auto* Recruit = Unit(0, Type, FVector(-6000,-6000,0));
		Recruit->ApplyResearch(*M.Lines->ResearchFor(0), 0);
		TestEqual(TEXT("Only basic infantry get the barrier"), Recruit->GetShield(), Type == TEXT("ARC_U06") ? 0 : 25);
		Recruit->Destroy();
	}
	Study(TEXT("Age2"), 1200);
	Hit(5);
	Hit(12);
	Advance(1);
	TestEqual(TEXT("Two hits share remaining barrier without age refill"), Mage->GetHealth(), 115);
	Advance(199);
	Hit(1);
	Advance(1);
	TestEqual(TEXT("Regenerate on step 200"), Mage->GetHealth(), 115);
	TestEqual(TEXT("Restored before incoming hit"), Mage->GetShield(), 24);
	Hit(24);
	Advance(1);
	Advance(180);
	auto* Decoy = Unit(1, TEXT("FED_U01"), Point + FVector(650,0,0));
	Advance(1);
	TestTrue(TEXT("Outgoing fire delays regeneration"), Decoy->GetHealth() < Decoy->GetMaxHealth());
	Decoy->Destroy();
	Advance(19);
	Hit(5);
	Advance(1);
	TestEqual(TEXT("No early regeneration after attacking"), Mage->GetHealth(), 110);
	Study(TEXT("ARC_T08"), 700);
	ARealmBuilding* Tower = nullptr;
	for (uint32 Key : M.Registry->OwnedIds(0))
	{
		auto* Site = M.Registry->Find(Key);
		if (Site->GetDefinitionId() == TEXT("ARC_B04"))
		{
			Tower = Cast<ARealmBuilding>(Site);
		}
	}
	if (!TestNotNull(TEXT("Element tower"), Tower))
	{
		return false;
	}
	const int32 HP = Tower->GetHealth();
	auto* Gun = Unit(1, TEXT("FED_U08"), Tower->GetActorLocation() + FVector(500,0,0));
	Advance(1);
	TestEqual(TEXT("Siege reduced on B04"), HP - Tower->GetHealth(), 259);
	Gun->Destroy();
	M.Combat->ScheduleImpact(1, Tower->GetEntityId(), 100, M.State->Step() + 1);
	Advance(1);
	TestEqual(TEXT("Fixed damage bypasses siege-only mitigation"), HP - Tower->GetHealth(), 359);
	Study(TEXT("Age3"), 1800);
	Study(TEXT("ARC_T09"), 1100);
	const FVector Sky(8100,9000,0);
	const uint32 Spire = M.Building(TEXT("_B09"), Sky);
	CastChecked<ARealmBuilding>(M.Registry->Find(Spire))->SetMaxHealth(1000);
	auto* Plane = Unit(1, TEXT("FED_U10"), Sky + FVector(600,0,1300));
	Advance(1);
	TestTrue(TEXT("Air defense slow"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Plane), .85));
	Advance(20);
	TestTrue(TEXT("Second hit refreshes without stacking"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Plane), .85));
	const auto AirView = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* ObservedPlane = AirView.Own(TEXT("FED_U10"));
	TestTrue(TEXT("Plane owner sees refreshed timer"), ObservedPlane && ObservedPlane->StarSlowSteps == 40);
	Plane->SetActorLocation(FVector(14000,0,1300));
	Advance(39);
	TestTrue(TEXT("Slow active on step 39"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Plane), .85));
	Advance(1);
	TestEqual(TEXT("Slow ends after forty steps"), M.Civ->MovementRate(*Plane), 1.);
	TestNotNull(TEXT("Shield visible in snapshot"), FRealmObservedEntity::StaticStruct()->FindPropertyByName(TEXT("Shield")));
	Advance(137);
	TestTrue(TEXT("Ready for lethal threshold check"), Mage->GetShield() == 25 && Mage->GetHealth() == 110);
	Hit(134);
	Advance(1);
	TestTrue(TEXT("Shield prevents premature death"), M.Registry->Find(Id) && Mage->GetHealth() == 1);
	Hit(1);
	Advance(1);
	TestNull(TEXT("Lethal overflow retires unit once"), M.Registry->Find(Id));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWindArrows, "GardenOfRealms.Technology.WindArrows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmWindArrows::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("EMR"));
	const FVector Center(0,-7500,0);
	M.Civ->AddWoodland(Center, FVector::ForwardVector);
	TestFalse(TEXT("Same height on a different road layer"), M.Civ->InWoodland(Center, 1));
	auto* Archer = M.World->SpawnActor<ARealmUnit>(Center, FRotator::ZeroRotator);
	Archer->Initialize(0, TEXT("EMR_U03"));
	Archer->SetMaxHealth(142);
	auto* Target = M.World->SpawnActor<ARealmUnit>();
	Target->Initialize(1, TEXT("FED_U01"));
	Target->SetMaxHealth(340);
	auto* Scout = M.Registry->Find(M.Harvest->GetWorkers(0)[0]);
	Scout->SetActorLocation(Center + FVector(1550,0,0));
	auto Fire = [&](FVector Offset, double Range)
	{
		Archer->SetActorLocation(Center + Offset);
		Target->SetActorLocation(Center + Offset + FVector(Range,0,0));
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		M.Combat->ResolveStep(M.State->Step() + 1);
	};
	Fire(FVector::ZeroVector, 1201.);
	TestEqual(TEXT("No bonus before research"), Target->GetHealth(), 340);
	TestTrue(TEXT("Study wind arrows"), M.Queue(TEXT("EMR_T04")) != 0);
	M.Work(400);
	Fire(FVector(751,0,0), 1201.);
	Fire(FVector(0,0,800), 1201.);
	Fire(FVector(750,0,0), 1501.);
	TestEqual(TEXT("Road outside trees, upper deck and beyond 15 m"), Target->GetHealth(), 340);
	Scout->SetActorLocation(FVector::ZeroVector);
	Fire(FVector(750,0,0), 1500.);
	TestEqual(TEXT("Range does not grant sight"), Target->GetHealth(), 340);
	Scout->SetActorLocation(Center + FVector(1550,0,0));
	Fire(FVector(750,0,0), 1500.);
	TestTrue(TEXT("Spotter enables a shot at both inclusive boundaries"), Target->GetHealth() < 340);
	Target->SetActorLocation(Center + FVector(1000,0,0));
	M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	const auto EnemyView = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Visible = EnemyView.Entities.FindByPredicate([Archer](const auto& Item) { return Item.Id == Archer->GetEntityId(); });
	TestTrue(TEXT("Visible archer keeps terrain flag private"), Visible && !Visible->bRemembered && !Visible->bInWoodland);
	const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Row = View.Own(TEXT("EMR_U03"));
	TestTrue(TEXT("Archer owner sees the terrain flag"), Row && Row->bInWoodland);
	const int32 Remaining = Target->GetHealth();
	for (int32 I = 0; I < 20; ++I)
	{
		Fire(FVector(751,0,0), 1201.);
	}
	TestEqual(TEXT("Leaving woodland removes the bonus"), Target->GetHealth(), Remaining);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCourtDefenses, "GardenOfRealms.Technology.CourtDefenses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCourtDefenses::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("EMR"));
	M.Nav->CombatPhase.AddUObject(M.Combat, &URealmCombatComponent::ResolveStep);
	auto Step = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			M.Nav->Step();
		}
	};
	auto Study = [&](FName Id, int32 Steps)
	{
		TestTrue(*Id.ToString(), M.Queue(Id) != 0);
		M.Work(Steps);
	};
	const FVector Start(0,-7000,0);
	auto* Guard = M.World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
	const uint32 Id = Guard->Initialize(0, TEXT("EMR_U04"));
	Guard->SetMaxHealth(131);
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	uint32 Sequence = 0;
	auto Root = [&](uint32 Source, uint32 Target = 0, uint8 Layer = 0)
	{
		FRealmOrder Order;
		Order.Sequence = ++Sequence;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = TEXT("EMR_A04");
		Order.UnitIds = {Source};
		Order.TargetEntityId = Target;
		Order.RoadLayer = Layer;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	TestFalse(TEXT("Cannot root a worker"), Root(M.Harvest->GetWorkers(0)[0]));
	TestFalse(TEXT("Cannot root another target"), Root(Id, Id));
	TestFalse(TEXT("Wrong road layer"), Root(Id, 0, 1));
	TestTrue(TEXT("Root self"), Root(Id));
	TestFalse(TEXT("No immediate recast"), Root(Id));
	FRealmOrder Move;
	Move.Sequence = ++Sequence;
	Move.UnitIds = {Id};
	Move.Destination = Start + FVector(1200,0,0);
	TestTrue(TEXT("Movement waits for release"), M.Router->Submit(0, Move) == ERealmOrderResult::Accepted);
	auto Hit = [&]()
	{
		TestTrue(TEXT("Hit scheduled"), M.Combat->ScheduleImpact(1, Id, 20, M.State->Step() + 1));
		Step(1);
	};
	Hit();
	TestEqual(TEXT("Base 35 percent mitigation"), Guard->GetHealth(), 118);
	Step(118);
	Hit();
	TestTrue(TEXT("Still rooted and protected on step 120"), Guard->GetActorLocation().Equals(Start) && Guard->GetHealth() == 105);
	AddInfo(TEXT("AbilityEffect: EMR_A04"));
	Hit();
	TestTrue(TEXT("Mobile and unprotected on step 121"), !Guard->GetActorLocation().Equals(Start) && Guard->GetHealth() == 85);
	Step(278);
	TestFalse(TEXT("Cooldown not finished after 399 steps"), Root(Id));
	Study(TEXT("EMR_T07"), 400);
	Step(1);
	TestTrue(TEXT("Ready at step 400"), Root(Id));
	Hit();
	TestEqual(TEXT("Upgraded 45 percent mitigation"), Guard->GetHealth(), 74);
	const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Row = View.Own(TEXT("EMR_U04"));
	TestTrue(TEXT("Private cooldown"), Row && Row->AbilityCooldown == 399 && Row->RootSteps == 119);
	auto* Spotter = M.Registry->Find(M.Harvest->GetWorkers(1)[0]);
	Spotter->SetActorLocation(Guard->GetActorLocation());
	Fog->Advance();
	const auto EnemyView = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Visible = EnemyView.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	TestTrue(TEXT("Reveal root but not cooldown"), Visible && Visible->RootSteps == 119 && Visible->AbilityCooldown == 0);
	Spotter->SetActorLocation(FVector(14000,0,0));

	Study(TEXT("Age2"), 1200);
	const uint32 Workshop = M.Building(TEXT("_B03"), FVector(1700,1000,0));
	auto* Carrier = M.World->SpawnActor<ARealmUnit>(FVector(2400,1000,0), FRotator::ZeroRotator);
	const uint32 Beast = Carrier->Initialize(0, TEXT("EMR_U09"));
	Carrier->SetMaxHealth(893);
	TestTrue(TEXT("Pack before upgrade"), M.Civ->Workshops.Pack(Beast, Workshop));
	Step(120);
	TestEqual(TEXT("No innate shield"), Carrier->GetShield(), 0);
	Study(TEXT("EMR_T08"), 700);
	TestEqual(TEXT("Loaded mid-research"), Carrier->GetShield(), 200);
	Spotter->SetActorLocation(Carrier->GetActorLocation());
	Fog->Advance();
	const auto CargoView = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* SeenBeast = CargoView.Entities.FindByPredicate([Beast](const auto& Item) { return Item.Id == Beast; });
	TestTrue(TEXT("Public shield, private cargo"), SeenBeast && SeenBeast->Shield == 200 && SeenBeast->CampPhase == MAX_uint8);
	Spotter->SetActorLocation(FVector(14000,0,0));
	Carrier->ApplyDamagePoints(65);
	Study(TEXT("Age3"), 1800);
	Step(201);
	TestTrue(TEXT("No idle or age refill"), Carrier->GetShield() == 135 && Carrier->GetHealth() == 893);
	const FIntPoint Cell(9,5);
	TestTrue(TEXT("Start deploying"), M.Civ->Workshops.Deploy(Beast, Cell));
	auto* Blocker = M.World->SpawnActor<ARealmUnit>(FRealmPlacement::Center(Cell), FRotator::ZeroRotator);
	Blocker->Initialize(0, TEXT("EMR_U02"));
	Step(120);
	TestEqual(TEXT("Blocked deployment retains current shield"), Carrier->GetShield(), 135);
	Blocker->Destroy();
	TestTrue(TEXT("Retry deployment"), M.Civ->Workshops.Deploy(Beast, Cell));
	Step(120);
	TestTrue(TEXT("Deployment removes shield"), !Carrier->GetShield() && !Carrier->GetShieldCapacity());
	TestFalse(TEXT("Workshop still resuming"), M.Civ->Workshops.Pack(Beast, Workshop));
	Step(1);
	TestTrue(TEXT("Pack after upgrade"), M.Civ->Workshops.Pack(Beast, Workshop));
	Step(119);
	TestEqual(TEXT("No shield until cargo is loaded"), Carrier->GetShield(), 0);
	Step(1);
	TestEqual(TEXT("New load grants full shield"), Carrier->GetShield(), 200);
	Carrier->ApplyDamagePoints(211);
	Step(201);
	TestTrue(TEXT("Exhausted shield stays empty"), Carrier->GetShield() == 0 && Carrier->GetHealth() == 882);

	const FVector Tree(8500,8500,0);
	M.Building(TEXT("_B09"), Tree);
	auto* Enemy = M.World->SpawnActor<ARealmUnit>(Tree + FVector(500,0,0), FRotator::ZeroRotator);
	const uint32 Hidden = Enemy->Initialize(1, TEXT("FED_U01"));
	Fog->SetConcealed(Hidden, true);
	Fog->Advance();
	TestFalse(TEXT("No detection before research"), Fog->CanObserve(0, Hidden));
	TestFalse(TEXT("Base tower sight"), Fog->Visible(0, Tree + FVector(1201,0,0), 0));
	Study(TEXT("EMR_T09"), 1100);
	Fog->Advance();
	TestTrue(TEXT("Wind tree detects at five metres"), Fog->CanObserve(0, Hidden));
	TestTrue(TEXT("Sight includes 17 m"), Fog->Visible(0, Tree + FVector(1700,0,0), 0));
	TestFalse(TEXT("Sight stops beyond 17 m"), Fog->Visible(0, Tree + FVector(1701,0,0), 0));
	TestFalse(TEXT("Sight stays on one layer"), Fog->Visible(0, Tree, 1));
	Enemy->SetActorLocation(Tree + FVector(501,0,0));
	Fog->Advance();
	TestFalse(TEXT("Detection stops beyond 5 m"), Fog->CanObserve(0, Hidden));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuDefenses, "GardenOfRealms.Technology.TaixuDefenses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuDefenses::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("TAI"));
	auto Study = [&](FName Id, int32 Steps)
	{
		TestTrue(*Id.ToString(), M.Queue(Id) != 0);
		M.Work(Steps);
	};
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Data->GetCatalog().FindUnit(Type)->Health);
		return Unit;
	};
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Advance = [&](int32 Steps)
	{
		Fog->Advance();
		for (int32 I = 0; I < Steps; ++I)
		{
			M.Civ->AdvanceOneStep();
			M.Combat->ResolveStep(M.State->Step() + 1);
		}
	};
	const FVector Center(0,-8000,0);
	const uint32 Anchor = M.Building(TEXT("_B04"), Center);
	const uint32 TowerId = M.Building(TEXT("_B05"), Center + FVector(1000,0,0));
	auto* Tower = M.Registry->Find(TowerId);
	Spawn(0, TEXT("TAI_U03"), Center + FVector(-200,0,0));
	Spawn(0, TEXT("TAI_U03"), Center + FVector(-400,0,0));
	auto* Third = Spawn(0, TEXT("TAI_U03"), Center + FVector(-600,0,0));
	auto* Tank = Spawn(1, TEXT("FED_U01"), Center + FVector(2000,0,0));
	Fog->Advance();
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Ability;
	Order.DefinitionId = TEXT("TAI_A16");
	Order.UnitIds = {Anchor};
	auto Toggle = [&]()
	{
		++Order.Sequence;
		TestTrue(TEXT("Toggle formation"), M.Router->Submit(0, Order) == ERealmOrderResult::Accepted);
	};
	Toggle();
	auto Shot = [&](int32 Steps)
	{
		const int32 Before = Tank->GetHealth();
		Advance(Steps);
		return Before - Tank->GetHealth();
	};
	TestEqual(TEXT("Unresearched sword formation"), Shot(1), 35);
	Study(TEXT("TAI_T07"), 400);
	Study(TEXT("Age2"), 1200);
	Study(TEXT("TAI_T08"), 700);
	TestEqual(TEXT("Sword formation includes tower at ten metres"), Shot(20), 42);
	Toggle();
	TestEqual(TEXT("Defense formation also empowers tower"), Shot(20), 42);
	Toggle();
	TestEqual(TEXT("Gathering formation empowers tower"), Shot(20), 42);
	Tower->SetActorLocation(Center + FVector(1001,0,0));
	TestEqual(TEXT("One centimetre outside"), Shot(20), 35);
	Study(TEXT("TAI_T10"), 400);
	auto FinishAndShoot = [&]()
	{
		Advance(19);
		M.Civ->AdvanceOneStep();
		M.Work(1);
		const int32 Before = Tank->GetHealth();
		M.Combat->ResolveStep(M.State->Step() + 1);
		return Before - Tank->GetHealth();
	};
	Tower->SetActorLocation(Center + FVector(1200,0,0));
	Study(TEXT("TAI_T11"), 699);
	TestEqual(TEXT("Expanded radius applies on research completion"), FinishAndShoot(), 42);
	const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Row = View.Own(TEXT("TAI_B05"));
	TestTrue(TEXT("Radius and formation update together"), View.Technologies.Contains(TEXT("TAI_T11"))
		&& Row && Row->Formation == uint8(ERealmFormationKind::Gathering));
	const auto Enemy = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Observed = Enemy.Entities.FindByPredicate([TowerId](const auto& E) { return E.Id == TowerId; });
	TestTrue(TEXT("Enemy sees tower without formation"), Observed && !Observed->Formation && !Enemy.Technologies.Contains(TEXT("TAI_T11")));
	Third->SetActorLocation(Center + FVector(-1800,0,0));
	TestEqual(TEXT("Tower cannot replace a missing disciple"), Shot(20), 35);
	const uint32 School = M.Building(TEXT("_B03"), Center + FVector(0,-1400,0));
	TestTrue(TEXT("Recruit replacement disciple"), M.Lines->Queue(0, School, TEXT("TAI_U03")) != 0);
	M.Work(119);
	TestEqual(TEXT("Formation resumes on recruit deployment"), FinishAndShoot(), 42);
	Tank->Destroy();
	Study(TEXT("Age3"), 1800);
	const FVector Sky(8500,8500,0);
	M.Building(TEXT("_B09"), Sky);
	auto* Air = Spawn(1, TEXT("FED_U10"), Sky + FVector(600,0,1200));
	auto Flak = [&](int32 Steps)
	{
		const int32 Before = Air->GetHealth();
		Advance(Steps);
		return Before - Air->GetHealth();
	};
	Air->ApplyStarSlow();
	TestEqual(TEXT("No air bonus before research"), Flak(1), 69);
	Study(TEXT("TAI_T09"), 1100);
	TestEqual(TEXT("Already slowed aircraft"), Flak(20), 86);
	TestEqual(TEXT("Expired slow"), Flak(20), 69);
	Air->RestoreHealth(315);
	Air->ApplyStarSlow();
	TestEqual(TEXT("Refreshed slow"), Flak(20), 86);
	TestEqual(TEXT("Slow expiring on this shot cannot amplify it"), Flak(20), 69);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightCanopy, "GardenOfRealms.Technology.NightCanopy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightCanopy::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}

	FResearchMatch M(Data, TEXT("NGT"));
	const FVector Center(0,-8000,0);
	// Force the newer tower into an earlier registry slot. This test world never begins play.
	auto* Placeholder = M.Registry->Find(M.Building(TEXT("_B03"), Center + FVector(0,-2000,0)));
	const uint32 Left = M.Building(TEXT("_B09"), Center + FVector(-300,0,0));
	Placeholder->EndPlay(EEndPlayReason::Destroyed);
	Placeholder->Destroy();
	const uint32 Right = M.Building(TEXT("_B09"), Center + FVector(300,0,0));
	auto Spawn = [&](int32 Health)
	{
		auto* Air = M.World->SpawnActor<ARealmUnit>(Center + FVector(0,600,1200), FRotator::ZeroRotator);
		Air->Initialize(1, TEXT("FED_U10"));
		Air->SetMaxHealth(Health);
		return Air;
	};
	auto AdvanceTo = [&](int64 End)
	{
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		while (M.State->Step() < End)
		{
			M.Civ->AdvanceOneStep();
			M.Combat->ResolveStep(M.State->Step() + 1);
		}
	};
	auto Fired = [&](uint32 Id)
	{
		return M.Combat->RecentShots().ContainsByPredicate([&](const auto& Shot)
		{
			return Shot.Step == M.State->Step() && Shot.Source == Id;
		});
	};
	Spawn(1);
	AdvanceTo(1);
	TestTrue(TEXT("Unresearched simultaneous volley"), Fired(Left) && Fired(Right));
	auto Study = [&](FName Id, int32 Steps)
	{
		TestTrue(*Id.ToString(), M.Queue(Id) != 0);
		M.Work(Steps);
	};
	Study(TEXT("NGT_T07"), 400);
	Study(TEXT("Age2"), 1200);
	Study(TEXT("NGT_T08"), 700);
	Study(TEXT("Age3"), 1800);
	Study(TEXT("NGT_T09"), 1100);
	auto* Plane = Spawn(1);
	AdvanceTo(20);
	if (!TestTrue(TEXT("No retroactive acceleration"), IsValid(Plane)))
	{
		return false;
	}
	TestTrue(TEXT("Other source has lethal hit first"), M.Combat->ScheduleImpact(0, Plane->GetEntityId(), 1, 21));
	AdvanceTo(21);
	TestTrue(TEXT("Towers also hit the doomed plane"), Fired(Left) && Fired(Right));
	Spawn(70);
	AdvanceTo(41);
	TestTrue(TEXT("No credit for overkill"), Fired(Left) && Fired(Right));
	Spawn(1);
	AdvanceTo(55);
	TestFalse(TEXT("Neither tower ready after 14 steps"), Fired(Left) || Fired(Right));
	AdvanceTo(56);
	// The first shot leaves 1 HP. The higher-ID tower should land the lethal shot.
	const uint32 Killer = Right;
	const uint32 Other = Left;
	if (!TestTrue(TEXT("Only the second tower shortens its interval to 15"), Fired(Killer) && !Fired(Other)))
	{
		return false;
	}
	auto CheckTimers = [&](int32 Remaining)
	{
		const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Fast = View.Entities.FindByPredicate([Killer](const auto& E) { return E.Id == Killer; });
		const auto* Slow = View.Entities.FindByPredicate([Other](const auto& E) { return E.Id == Other; });
		TestTrue(TEXT("Only killer shows remaining time"), Fast && Slow && Fast->CanopySteps == Remaining && !Slow->CanopySteps);
	};
	CheckTimers(100);
	auto* Target = Spawn(315);
	AdvanceTo(61);
	TestTrue(TEXT("Other tower still needs 20 steps"), Fired(Other) && !Fired(Killer));
	CheckTimers(95);
	const auto Enemy = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Seen = Enemy.Entities.FindByPredicate([Killer](const auto& E) { return E.Id == Killer; });
	TestTrue(TEXT("Enemy cannot read canopy timer"), Seen && !Seen->CanopySteps);
	Target->Destroy();
	AdvanceTo(141);
	Spawn(315);
	AdvanceTo(142);
	TestTrue(TEXT("Both ready after idle"), Fired(Killer) && Fired(Other));
	AdvanceTo(155);
	CheckTimers(1);
	AdvanceTo(156);
	CheckTimers(0);
	AdvanceTo(157);
	TestTrue(TEXT("Second kill refreshed duration without stacking"), Fired(Killer) && !Fired(Other));
	AdvanceTo(172);
	TestFalse(TEXT("No accelerated interval for a shot after expiry"), Fired(Killer));
	AdvanceTo(177);
	TestTrue(TEXT("Normal 20-step interval restored"), Fired(Killer));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightMilitary, "GardenOfRealms.Technology.NightMilitary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightMilitary::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"));
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Data->GetCatalog().FindUnit(Type)->Health);
		return Unit;
	};
	auto Study = [&](FName Id, int32 Steps)
	{
		TestTrue(*Id.ToString(), M.Queue(Id) != 0);
		M.Work(Steps);
	};
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Advance = [&](int32 Steps)
	{
		Fog->Advance();
		for (int32 I = 0; I < Steps; ++I)
		{
			M.Civ->AdvanceOneStep();
			M.Combat->ResolveStep(M.State->Step() + 1);
		}
	};
	const FVector Center(0,-8000,0);
	auto* Soldier = Spawn(0, TEXT("NGT_U03"), Center);
	const uint32 SoldierId = Soldier->GetEntityId();
	Spawn(0, TEXT("NGT_U03"), Center + FVector(-360,0,0));
	auto* Mate = Spawn(0, TEXT("NGT_U03"), Center + FVector(0,360,0));
	auto* Truck = Spawn(1, TEXT("FED_U01"), Center + FVector(1200,0,0));
	auto Volley = [&](int32 Steps, int32 Received, int32 Dealt)
	{
		const int32 HP = Soldier->GetHealth();
		const int32 EnemyHP = Truck->GetHealth();
		TestTrue(TEXT("Incoming hit"), M.Combat->ScheduleImpact(1, SoldierId, 20, M.State->Step() + Steps));
		Advance(Steps);
		TestEqual(TEXT("Shield wall mitigation"), HP - Soldier->GetHealth(), Received);
		AddInfo(TEXT("AbilityEffect: NGT_A03"));
		TestEqual(TEXT("Only the central soldier is in range"), EnemyHP - Truck->GetHealth(), Dealt);
	};
	Volley(1, 18, 13);
	Study(TEXT("NGT_T04"), 400);
	Volley(20, 18, 15);
	Mate->SetActorLocation(Center + FVector(0,361,0));
	Spawn(0, TEXT("NGT_U01"), Center + FVector(0,-300,0));
	Volley(20, 20, 13);
	Mate->SetActorLocation(Center + FVector(0,360,0));
	TestTrue(TEXT("Lethal hit on flank"), M.Combat->ScheduleImpact(1, Mate->GetEntityId(), 500, M.State->Step() + 20));

	Volley(20, 18, 15);
	TestFalse(TEXT("Loss of a flank immediately clears the wall"), Soldier->InShieldWall());
	Volley(20, 20, 13);
	Truck->Destroy();

	const FVector Camp(-8000,8000,0);
	auto* Knight = Spawn(0, TEXT("NGT_U06"), Camp);
	const uint32 Id = Knight->GetEntityId();
	Fog->Advance();
	uint32 Sequence = 0;
	auto Guard = [&](uint32 Source, uint32 Target = 0, uint8 Layer = 0)
	{
		FRealmOrder Order;
		Order.Sequence = ++Sequence;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = TEXT("NGT_A06");
		Order.UnitIds = {Source};
		Order.TargetEntityId = Target;
		Order.RoadLayer = Layer;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	TestFalse(TEXT("Wrong caster"), Guard(SoldierId));
	TestFalse(TEXT("No external target"), Guard(Id, SoldierId));
	TestFalse(TEXT("No cross-layer cast"), Guard(Id, 0, 1));
	TestTrue(TEXT("Black armor"), Guard(Id));
	auto* Scout = M.Registry->Find(M.Harvest->GetWorkers(1)[0]);
	Scout->SetActorLocation(Camp + FVector(600,0,0));
	Fog->Advance();
	const auto GuardView = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Active = GuardView.Own(TEXT("NGT_U06"));
	TestTrue(TEXT("Owner sees shield duration and cooldown"), Active && Active->Shield == 160
		&& Active->GuardSteps == 140 && Active->AbilityCooldown == 500);
	const auto Opponent = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Observed = Opponent.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	TestTrue(TEXT("Enemy sees shield without private timers"), Observed && Observed->Shield == 160
		&& !Observed->GuardSteps && !Observed->AbilityCooldown);
	Scout->SetActorLocation(FVector(14000,0,0));
	TestFalse(TEXT("No immediate recast"), Guard(Id));
	TestEqual(TEXT("Initial shield"), Knight->GetShield(), 160);
	AddInfo(TEXT("AbilityEffect: NGT_A06"));
	Study(TEXT("Age2"), 1200);
	Study(TEXT("NGT_T05"), 700);
	TestEqual(TEXT("No retroactive refill"), Knight->GetShield(), 160);
	TestTrue(TEXT("Final protected step"), M.Combat->ScheduleImpact(1, Id, 150, M.State->Step() + 140));
	Advance(140);
	TestTrue(TEXT("Shield expires after absorbing last hit"), Knight->GetShieldCapacity() == 0 && Knight->GetHealth() == 564);
	Advance(359);
	TestFalse(TEXT("Not ready after 499 steps"), Guard(Id));
	Advance(1);
	TestTrue(TEXT("Ready at 500 steps"), Guard(Id));
	TestEqual(TEXT("Upgraded shield"), Knight->GetShield(), 225);
	TestTrue(TEXT("Break shield"), M.Combat->ScheduleImpact(1, Id, 240, M.State->Step() + 1));
	Advance(1);
	TestTrue(TEXT("Only overflow reaches health"), Knight->GetHealth() == 549 && Knight->GetShieldCapacity() == 0);
	Advance(200);
	TestEqual(TEXT("Broken shield does not regenerate"), Knight->GetShield(), 0);

	Study(TEXT("Age3"), 1800);
	const FVector Siege(8000,-8000,0);
	auto* Giant = Spawn(0, TEXT("NGT_U14"), Siege);
	auto* Site = M.World->SpawnActor<ARealmBuilding>(Siege + FVector(900,0,0), FRotator::ZeroRotator);
	Site->Initialize(1, TEXT("FED_B03"));
	Site->SetMaxHealth(1100);
	Advance(1);
	TestEqual(TEXT("Normal armor piercing shot"), Site->GetHealth(), 1005);
	Study(TEXT("NGT_T06"), 1100);
	Advance(52);
	TestEqual(TEXT("Oath multiplies before rounding"), Site->GetHealth(), 886);
	Site->Destroy();
	auto* Vehicle = Spawn(1, TEXT("FED_U01"), Giant->GetActorLocation() + FVector(800,0,0));
	Advance(52);
	TestEqual(TEXT("No bonus against units"), Vehicle->GetHealth(), 213);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneMilitary, "GardenOfRealms.Technology.ArcaneMilitary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneMilitary::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("ARC"));
	M.Nav->CombatPhase.AddUObject(M.Combat, &URealmCombatComponent::ResolveStep);
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Step = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			M.Nav->Step();
		}
	};
	auto Study = [&](FName Id, int32 Steps)
	{
		TestTrue(*Id.ToString(), M.Queue(Id) != 0);
		M.Work(Steps);
	};
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		auto* Actor = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Actor->Initialize(Seat, Type);
		Actor->SetMaxHealth(Data->GetCatalog().FindUnit(Type)->Health);
		return Actor;
	};
	uint32 Sequence = 0;
	auto CastSpell = [&](ARealmUnit* Caster, FName Skill, FVector Point = FVector::ZeroVector, uint8 Layer = 0)
	{
		FRealmOrder Order;
		Order.Sequence = ++Sequence;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = Skill;
		Order.UnitIds = {Caster->GetEntityId()};
		Order.Destination = Point;
		Order.RoadLayer = Layer;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	const FVector Camp(0,-8500,0);
	auto* Golem = Spawn(0, TEXT("ARC_U06"), Camp);
	Fog->Advance();
	auto Strike = [&](int32 Steps, int32 Damage)
	{
		const int32 Before = Golem->GetHealth();
		TestTrue(TEXT("Schedule strike"), M.Combat->ScheduleImpact(1, Golem->GetEntityId(), 25, M.State->Step() + Steps));
		Step(Steps);
		TestEqual(TEXT("Rune mitigation"), Before - Golem->GetHealth(), Damage);
		AddInfo(TEXT("AbilityEffect: ARC_A06"));
	};
	TestFalse(TEXT("Cannot arm a point"), CastSpell(Golem, TEXT("ARC_A06"), Camp));
	TestTrue(TEXT("Arm runes"), CastSpell(Golem, TEXT("ARC_A06")));
	TestFalse(TEXT("No second charge"), CastSpell(Golem, TEXT("ARC_A06")));
	Strike(110, 25);
	const auto RuneView = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Runes = RuneView.Own(TEXT("ARC_U06"));
	TestTrue(TEXT("Active runes replace primed state"), Runes && !Runes->bRunesArmed && Runes->RuneSteps == 100 && Runes->AbilityCooldown == 390);
	Strike(1, 20);
	Study(TEXT("ARC_T04"), 400);
	Study(TEXT("Age2"), 1200);
	Study(TEXT("ARC_T05"), 700);
	Strike(99, 20);
	Strike(1, 25);
	Step(288);
	TestFalse(TEXT("Not ready on step 499"), CastSpell(Golem, TEXT("ARC_A06")));
	Step(1);
	TestTrue(TEXT("Ready at 25 seconds"), CastSpell(Golem, TEXT("ARC_A06")));
	Strike(1, 25);
	Strike(140, 20);
	Strike(1, 25);

	const FVector Center(7000,-9000,0);
	auto* Mage = Spawn(0, TEXT("ARC_U13"), Center);
	auto* Edge = Spawn(1, TEXT("FED_U01"), Center + FVector(600,0,0));
	auto* Outside = Spawn(1, TEXT("FED_U01"), Center + FVector(601,0,0));
	auto* Air = Spawn(1, TEXT("FED_U10"), Center + FVector(200,0,1200));
	auto* Friendly = Spawn(0, TEXT("ARC_U01"), Center + FVector(-200,0,0));
	Fog->Advance();
	TestFalse(TEXT("Wrong caster"), CastSpell(Golem, TEXT("ARC_A13"), Center));
	TestFalse(TEXT("Wrong layer"), CastSpell(Mage, TEXT("ARC_A13"), Center, 1));
	TestFalse(TEXT("Out of range"), CastSpell(Mage, TEXT("ARC_A13"), Center + FVector(1601,0,0)));
	TestTrue(TEXT("Bind ground"), CastSpell(Mage, TEXT("ARC_A13"), Center));
	TestFalse(TEXT("Bind on cooldown"), CastSpell(Mage, TEXT("ARC_A13"), Center));
	TestEqual(TEXT("At six metres"), M.Civ->MovementRate(*Edge), 0.);
	const auto EnemyView = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Bound = EnemyView.Entities.FindByPredicate([Edge](const auto& Row) { return Row.Id == Edge->GetEntityId(); });
	TestTrue(TEXT("Target receives bind duration"), Bound && Bound->BindSteps == 40);
	TestEqual(TEXT("Beyond six metres"), M.Civ->MovementRate(*Outside), 1.);
	TestEqual(TEXT("Air unaffected"), M.Civ->MovementRate(*Air), 1.);
	TestEqual(TEXT("Friendly unaffected"), M.Civ->MovementRate(*Friendly), 1.);
	FRealmOrder Walk;
	Walk.Sequence = 1;
	Walk.UnitIds = {Edge->GetEntityId()};
	const FVector Start = Edge->GetActorLocation();
	Walk.Destination = Start + FVector(1300,0,0);
	TestTrue(TEXT("Movement queued"), M.Router->Submit(1, Walk) == ERealmOrderResult::Accepted);
	Step(40);
	TestTrue(TEXT("Immobile for all 40 steps"), Edge->GetActorLocation().Equals(Start));
	AddInfo(TEXT("AbilityEffect: ARC_A13"));
	Step(1);
	TestTrue(TEXT("Resumes original route"), Edge->GetActorLocation().X > Start.X);
	Study(TEXT("Age3"), 1800);
	Study(TEXT("ARC_T06"), 1100);
	auto* Second = Spawn(0, TEXT("ARC_U13"), Center + FVector(-300,0,0));
	Outside->SetActorLocation(Center + FVector(800,0,0));
	auto* Far = Spawn(1, TEXT("FED_U01"), Center + FVector(801,0,0));
	Fog->Advance();
	TestTrue(TEXT("Expanded spell"), CastSpell(Second, TEXT("ARC_A13"), Center));
	TestEqual(TEXT("At eight metres"), M.Civ->MovementRate(*Outside), 0.);
	TestEqual(TEXT("Beyond eight metres"), M.Civ->MovementRate(*Far), 1.);
	TestEqual(TEXT("Full bind cooldown"), M.Civ->Elements.Cooldown(Second->GetEntityId()), 760);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuMilitary, "GardenOfRealms.Technology.TaixuMilitary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuMilitary::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("TAI"));
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		auto* Actor = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Actor->Initialize(Seat, Type);
		Actor->SetMaxHealth(Data->GetCatalog().FindUnit(Type)->Health);
		return Actor;
	};
	auto Study = [&](FName Id, int32 Steps)
	{
		TestTrue(*Id.ToString(), M.Queue(Id) != 0);
		M.Work(Steps);
	};
	uint32 Sequence[2] = {};
	auto HoldFire = [&](ARealmUnit* Actor)
	{
		const uint8 Seat = Actor->GetOwnerSeat();
		FRealmOrder Move;
		Move.Sequence = ++Sequence[Seat];
		Move.UnitIds = {Actor->GetEntityId()};
		Move.Destination = Actor->GetActorLocation() + FVector(0,2000,0);
		TestTrue(TEXT("Hold fire while marching"), M.Router->Submit(Seat, Move) == ERealmOrderResult::Accepted);
	};
	auto CastSkill = [&](ARealmEntity* Actor, FName Skill, uint32 Target = 0, FVector Point = FVector::ZeroVector)
	{
		FRealmOrder Order;
		Order.Sequence = ++Sequence[0];
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = Skill;
		Order.UnitIds = {Actor->GetEntityId()};
		Order.Destination = Point;
		Order.TargetEntityId = Target;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	auto Advance = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			M.Civ->AdvanceOneStep();
			M.Combat->ResolveStep(M.State->Step() + 1);
		}
	};
	const FVector Origin(0,-8000,0);
	auto* Blade = Spawn(0, TEXT("TAI_U03"), Origin);
	auto* Edge = Spawn(1, TEXT("FED_U01"), Origin + FVector(800,0,0));
	auto* First = Spawn(1, TEXT("FED_U01"), Origin + FVector(200,0,0));
	auto* Second = Spawn(1, TEXT("FED_U01"), Origin + FVector(400,0,0));
	auto* Third = Spawn(1, TEXT("FED_U01"), Origin + FVector(600,0,0));
	auto* Side = Spawn(1, TEXT("FED_U01"), Origin + FVector(100,106,0));
	auto* Far = Spawn(1, TEXT("FED_U01"), Origin + FVector(801,0,0));
	auto* Air = Spawn(1, TEXT("FED_U10"), Origin + FVector(100,0,1200));
	auto* Ally = Spawn(0, TEXT("TAI_U01"), Origin + FVector(150,0,0));
	auto* Hidden = Spawn(1, TEXT("FED_U01"), Origin + FVector(120,0,0));
	Fog->SetConcealed(Hidden->GetEntityId(), true);
	Fog->Advance();
	HoldFire(Blade);
	const FName Wave(TEXT("TAI_A03"));
	const FVector Aim = Origin + FVector(800,0,0);
	TestFalse(TEXT("Zero direction"), CastSkill(Blade, Wave, 0, Origin));
	TestFalse(TEXT("Wrong caster"), CastSkill(Ally, Wave, 0, Aim));
	TestTrue(TEXT("Launch wave"), CastSkill(Blade, Wave, 0, Aim));
	Advance(1);
	for (auto* Target : {First, Second, Third})
	{
		TestEqual(TEXT("Nearest three"), Target->GetHealth(), 320);
		AddInfo(TEXT("AbilityEffect: TAI_A03"));
	}
	TestEqual(TEXT("Fourth excluded before upgrade"), Edge->GetHealth(), 340);
	Study(TEXT("TAI_T04"), 400);
	Advance(318);
	TestFalse(TEXT("Still cooling down"), CastSkill(Blade, Wave, 0, Aim));
	Advance(1);
	TestTrue(TEXT("Ready at 16 seconds"), CastSkill(Blade, Wave, 0, Aim));
	Advance(1);
	TestEqual(TEXT("Fourth included at eight metres"), Edge->GetHealth(), 320);
	for (auto* Target : {Side, Far, Air, Ally, Hidden})
	{
		TestEqual(TEXT("Outside wave"), Target->GetHealth(), Target->GetMaxHealth());
	}

	const FVector Camp(7000,-8000,0);
	auto* Breaker = Spawn(0, TEXT("TAI_U04"), Camp);
	auto* Tank = Spawn(1, TEXT("FED_U06"), Camp + FVector(1601,0,0));
	auto* Light = Spawn(1, TEXT("FED_U01"), Camp + FVector(500,0,0));
	Fog->Advance();
	HoldFire(Breaker);
	HoldFire(Tank);
	const FName Fracture(TEXT("TAI_A04"));
	auto Break = [&]() { return CastSkill(Breaker, Fracture, Tank->GetEntityId()); };
	TestFalse(TEXT("Light armor"), CastSkill(Breaker, Fracture, Light->GetEntityId()));
	TestFalse(TEXT("Unobserved target"), Break());
	Spawn(0, TEXT("TAI_U01"), Camp + FVector(900,400,0));
	Fog->Advance();
	TestTrue(TEXT("Spotter reveals distant tank"), Fog->CanObserve(0, Tank->GetEntityId()));
	TestFalse(TEXT("Beyond weapon range"), Break());
	Tank->SetActorLocation(Camp + FVector(1600,0,0));
	Fog->Advance();
	Fog->SetConcealed(Tank->GetEntityId(), true);
	Fog->Advance();
	TestFalse(TEXT("Concealed tank in range"), Break());
	Fog->SetConcealed(Tank->GetEntityId(), false);
	Fog->Advance();
	TestTrue(TEXT("Break heavy armor"), Break());
	const auto Defender = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Broken = Defender.Own(TEXT("FED_U06"));
	TestTrue(TEXT("Defender sees debuff duration"), Broken && Broken->ArmorBreakSteps == 100);
	const auto Attacker = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Ready = Attacker.Own(TEXT("TAI_U04"));
	TestTrue(TEXT("Attacker sees cooldown"), Ready && Ready->AbilityCooldown == 380);
	TestFalse(TEXT("Cooldown applies"), Break());
	auto Strike = [&](int32 Count, int32 Expected)
	{
		const int32 Before = Tank->GetHealth();
		TestTrue(TEXT("Schedule tank hit"), M.Combat->ScheduleImpact(0, Tank->GetEntityId(), 20, M.State->Step() + Count));
		Advance(Count);
		TestEqual(TEXT("Damage at duration boundary"), Before - Tank->GetHealth(), Expected);
		AddInfo(TEXT("AbilityEffect: TAI_A04"));
	};
	Strike(1, 23);
	Study(TEXT("Age2"), 1200);
	Study(TEXT("TAI_T05"), 700);
	Strike(99, 23);
	Strike(1, 20);
	Advance(278);
	TestFalse(TEXT("Step 379"), Break());
	Advance(1);
	TestTrue(TEXT("Ready after 19 seconds"), Break());
	Strike(140, 23);
	Strike(1, 20);

	const FVector Center(-7000,-8000,0);
	auto* Anchor = M.Registry->Find(M.Building(TEXT("_B04"), Center));
	auto* Guard = Spawn(0, TEXT("TAI_U10"), Center + FVector(600,0,1200));
	auto* Lord = Spawn(0, TEXT("TAI_U14"), Center + FVector(1000,0,0));
	Spawn(0, TEXT("TAI_U03"), Center - FVector(600,0,0));
	Fog->Advance();
	TestFalse(TEXT("Lord cannot fill third slot"), CastSkill(Anchor, TEXT("TAI_A16")));
	auto* Member = Spawn(0, TEXT("TAI_U03"), Center - FVector(0,600,0));
	Fog->Advance();
	TestTrue(TEXT("Three disciples"), CastSkill(Anchor, TEXT("TAI_A16")));
	auto CheckPower = [&](double GuardPower, double LordPower)
	{
		TestTrue(TEXT("Guard damage"), FMath::IsNearlyEqual(M.Civ->Cultivation.DamageFactor(Guard->GetEntityId()), GuardPower));
		TestTrue(TEXT("Lord damage"), FMath::IsNearlyEqual(M.Civ->Cultivation.DamageFactor(Lord->GetEntityId()), LordPower));
	};
	CheckPower(1.15, 1.);
	Study(TEXT("Age3"), 1800);
	Study(TEXT("TAI_T06"), 1100);
	CheckPower(1.15 * 1.12, 1.12);
	TestTrue(TEXT("Defense formation"), CastSkill(Anchor, TEXT("TAI_A16")));
	CheckPower(1.12, 1.12);
	TestEqual(TEXT("No disciple protection for lord"), M.Civ->Cultivation.Reduction(Lord->GetEntityId()), 0.);
	Lord->SetActorLocation(Center + FVector(1001,0,0));
	Advance(1);
	CheckPower(1.12, 1.);
	Member->SetActorLocation(Center - FVector(0,1300,0));
	Advance(1);
	CheckPower(1., 1.);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldMilitary, "GardenOfRealms.Technology.EmeraldMilitary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmEmeraldMilitary::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("EMR"));
	M.Nav->CombatPhase.AddUObject(M.Combat, &URealmCombatComponent::ResolveStep);
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Step = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			M.Nav->Step();
		}
	};
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		auto* Actor = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Actor->Initialize(Seat, Type);
		Actor->SetMaxHealth(Data->GetCatalog().FindUnit(Type)->Health);
		return Actor;
	};
	auto Research = [&](FName Tech, int32 Steps)
	{
		TestTrue(*Tech.ToString(), M.Queue(Tech) != 0);
		M.Work(Steps);
	};
	uint32 Sequence[2] = {};
	auto Cast = [&](ARealmUnit* Unit, FName Ability, uint32 Target = 0, uint8 Layer = 0)
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = Ability;
		Order.UnitIds = {Unit->GetEntityId()};
		Order.TargetEntityId = Target;
		Order.RoadLayer = Layer;
		Order.Sequence = ++Sequence[Unit->GetOwnerSeat()];
		return M.Router->Submit(Unit->GetOwnerSeat(), Order) == ERealmOrderResult::Accepted;
	};
	const FName Rush(TEXT("EMR_A07"));
	const FName Stomp(TEXT("EMR_A14"));
	const FVector Start(0,-8000,0);
	auto* Rider = Spawn(0, TEXT("EMR_U07"), Start);
	auto* Cart = Spawn(1, TEXT("FED_U01"), Start + FVector(800,0,0));
	Fog->Advance();
	TestFalse(TEXT("Wrong owner"), Cast(Rider, Stomp));
	TestFalse(TEXT("Self cast takes no target"), Cast(Rider, Rush, Cart->GetEntityId()));
	TestTrue(TEXT("Charge"), Cast(Rider, Rush));
	TestEqual(TEXT("Charge speed"), M.Civ->MovementRate(*Rider), 1.3);
	Step(1);
	TestEqual(TEXT("One bonus strike"), Cart->GetHealth(), 281);
	AddInfo(TEXT("AbilityEffect: EMR_A07"));
	Step(15);
	TestEqual(TEXT("Ordinary second strike"), Cart->GetHealth(), 257);
	TestEqual(TEXT("Speed persists after first attack"), M.Civ->MovementRate(*Rider), 1.3);
	Cart->SetActorLocation(Start + FVector(3000,0,0));
	Fog->Advance();
	Research(TEXT("EMR_T04"), 400);
	Research(TEXT("Age2"), 1200);
	Research(TEXT("EMR_T05"), 700);
	Step(103);
	TestEqual(TEXT("Still charging at 119"), M.Civ->MovementRate(*Rider), 1.3);
	Step(1);
	TestEqual(TEXT("Speed ends at 120"), M.Civ->MovementRate(*Rider), 1.);
	Step(319);
	TestFalse(TEXT("Active cooldown unchanged"), Cast(Rider, Rush));
	Step(1);
	TestTrue(TEXT("Ready at 22 seconds"), Cast(Rider, Rush));
	Step(120);
	Cart->SetActorLocation(Start + FVector(800,0,0));
	Fog->Advance();
	Step(1);
	TestEqual(TEXT("Unspent first strike outlasts speed"), Cart->GetHealth(), 198);
	Cart->SetActorLocation(Start + FVector(3000,0,0));
	Fog->Advance();
	Step(198);
	TestFalse(TEXT("Upgraded step 319"), Cast(Rider, Rush));
	Step(1);
	TestTrue(TEXT("Upgraded step 320"), Cast(Rider, Rush));

	const FVector Center(8000,-8000,0);
	auto* Mammoth = Spawn(0, TEXT("EMR_U14"), Center);
	auto* Tank = Spawn(1, TEXT("FED_U06"), Center + FVector(600,0,0));
	auto* Walker = Spawn(1, TEXT("FED_U01"), Center - FVector(500,0,0));
	auto* Mage = Spawn(1, TEXT("ARC_U06"), Center + FVector(0,550,0));
	auto* Outside = Spawn(1, TEXT("FED_U01"), Center + FVector(0,601,0));
	auto* Air = Spawn(1, TEXT("FED_U10"), Center + FVector(0,300,1200));
	auto* Friend = Spawn(0, TEXT("EMR_U01"), Center - FVector(0,300,0));
	auto* Hidden = Spawn(1, TEXT("FED_U01"), Center + FVector(300,0,0));
	Fog->SetConcealed(Hidden->GetEntityId(), true);
	Fog->Advance();
	auto Walk = [&](ARealmUnit* Unit)
	{
		FRealmOrder Order;
		Order.Sequence = ++Sequence[Unit->GetOwnerSeat()];
		Order.UnitIds = {Unit->GetEntityId()};
		Order.Destination = Unit->GetActorLocation() - FVector(2000,0,0);
		TestTrue(TEXT("Queue march"), M.Router->Submit(Unit->GetOwnerSeat(), Order) == ERealmOrderResult::Accepted);
	};
	Walk(Mammoth);
	Walk(Walker);
	const FVector Before = Walker->GetActorLocation();
	TestFalse(TEXT("Wrong layer"), Cast(Mammoth, Stomp, 0, 1));
	TestTrue(TEXT("Stomp"), Cast(Mammoth, Stomp));
	const auto Attacking = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Beast = Attacking.Own(TEXT("EMR_U14"));
	TestTrue(TEXT("Stomp cooldown replicated"), Beast && Beast->AbilityCooldown == 700);
	const auto Defending = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Stunned = Defending.Own(TEXT("FED_U06"));
	TestTrue(TEXT("Defender sees full stun"), Stunned && Stunned->StunSteps == 20);
	TestFalse(TEXT("No immediate repeat"), Cast(Mammoth, Stomp));
	TestFalse(TEXT("Cannot arm runes while stunned"), Cast(Mage, TEXT("ARC_A06")));
	TestEqual(TEXT("At six metres"), M.Civ->MovementRate(*Tank), 0.);
	for (auto* Excluded : {Outside, Air, Friend, Hidden})
	{
		TestEqual(TEXT("Unaffected speed"), M.Civ->MovementRate(*Excluded), 1.);
	}
	Step(1);
	TestEqual(TEXT("Stomp ignores armor"), Tank->GetHealth(), 510);
	for (auto* Excluded : {Outside, Air, Friend, Hidden})
	{
		TestEqual(TEXT("Unaffected health"), Excluded->GetHealth(), Excluded->GetMaxHealth());
	}
	Step(19);
	TestTrue(TEXT("March suspended"), Before.Equals(Walker->GetActorLocation()));
	TestEqual(TEXT("No retaliation for 20 steps"), Mammoth->GetHealth(), Mammoth->GetMaxHealth());
	AddInfo(TEXT("AbilityEffect: EMR_A14"));
	TestTrue(TEXT("Can arm runes after stun"), Cast(Mage, TEXT("ARC_A06")));
	Step(1);
	TestTrue(TEXT("Resumes queued march"), Walker->GetActorLocation().X < Before.X);
	TestTrue(TEXT("Retaliates after stun"), Mammoth->GetHealth() < Mammoth->GetMaxHealth());
	Research(TEXT("Age3"), 1800);
	Research(TEXT("EMR_T06"), 1100);
	const FVector Far(-9000,-8000,0);
	auto* Second = Spawn(0, TEXT("EMR_U14"), Far);
	auto* Edge = Spawn(1, TEXT("FED_U01"), Far + FVector(800,0,0));
	auto* Beyond = Spawn(1, TEXT("FED_U01"), Far - FVector(801,0,0));
	Fog->Advance();
	Walk(Second);
	TestTrue(TEXT("Expanded stomp"), Cast(Second, Stomp));
	Step(1);
	TestEqual(TEXT("Eight metres"), Edge->GetHealth(), 230);
	TestEqual(TEXT("Over eight metres"), Beyond->GetHealth(), 340);
	return true;
}

#endif
