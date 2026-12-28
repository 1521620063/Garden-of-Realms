#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Network/RealmSeatView.h"
#include "Units/RealmUnit.h"

namespace
{
struct FResearchMatch
{
	UWorld* World;
	ARealmGameState* State;
	URealmHarvestComponent* Harvest;
	URealmProductionComponent* Lines;
	URealmCivilizationComponent* Civ;
	URealmCombatComponent* Combat;
	URealmNavigationSubsystem* Nav;
	URealmOrderRouter* Router;
	URealmEntityRegistry* Registry;
	URealmEconomyComponent* Wallet;
	FString Code;
	uint32 Lab;

	FName Type(const TCHAR* Suffix) const { return FName(*(Code + Suffix)); }

	uint32 Building(const TCHAR* Suffix, FVector Point)
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Point, FRotator::ZeroRotator);
		return Site->Initialize(0, Type(Suffix));
	}

	FResearchMatch(const URealmCatalogAsset* Data, const TCHAR* Faction) : Code(Faction)
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		State = World->SpawnActor<ARealmGameState>();
		Harvest = NewObject<URealmHarvestComponent>(State);
		Lines = NewObject<URealmProductionComponent>(State);
		Civ = NewObject<URealmCivilizationComponent>(State);
		Combat = NewObject<URealmCombatComponent>(State);
		Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		Router = World->GetSubsystem<URealmOrderRouter>();
		Registry = World->GetSubsystem<URealmEntityRegistry>();
		Nav->Configure(Data, false);
		Router->Start(2, 26000.);
		FRealmSeat Seat;
		Seat.ControllerKind = ERealmControllerKind::Human;
		Seat.CivilizationId = FName(Faction);
		Harvest->OpenSeat(Seat, FVector::ZeroVector);
		Seat.SeatId = 1;
		Seat.CivilizationId = Code == TEXT("FED") ? TEXT("ARC") : TEXT("FED");
		Harvest->OpenSeat(Seat, FVector(14000,0,0));
		Wallet = Harvest->GetEconomy(0);
		Wallet->Refund(50000);
		Lab = Building(TEXT("_B06"), FVector(2400,0,0));
		Building(TEXT("_B07"), FVector(-2400,0,0));
		Building(TEXT("_B04"), FVector(900,3800,0));
		World->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
		Lines->Configure(Data, Harvest);
		Civ->Configure(Harvest, Lines);
		Combat->Configure(Data, Harvest, Lines, State);
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Configure(Data, 2);
		Fog->Advance();
	}

	~FResearchMatch() { World->DestroyWorld(false); }

	void Work(int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Lines->AdvanceOneStep();
		}
	}

	uint32 Queue(FName Id) { return Lines->Queue(0, Lab, Id); }
};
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
		Deliver(Unload, Capacity + (bArc ? 10 : 0));
		Load(Duration, 17);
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
	}
	return true;
}

#endif
