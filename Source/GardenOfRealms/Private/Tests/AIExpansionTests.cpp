#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmDifficulties.h"
#include "AI/RealmEconomyPlanner.h"
#include "Core/RealmCatalogAsset.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmIdleHaulerTest, "GardenOfRealms.AI.IdleHauler",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmIdleHaulerTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	using K = ERealmOrderKind;
	FRealmSeatView View;
	View.Seat = 1;
	View.Civilization = TEXT("FED");
	View.Core = 1;
	const FVector NearMine(0., 3800., 0.);
	const FVector Expansion(8500., 6000., 0.);
	auto Add = [&](FName Type, FVector Point, uint8 Owner)
	{
		auto& Item = View.Entities.AddDefaulted_GetRef();
		Item.Id = View.Entities.Num();
		Item.Owner = Owner;
		Item.Definition = Type;
		Item.Location = Point;
		Item.bIdle = true;
	};
	Add(TEXT("FED_B01"), FVector::ZeroVector, View.Seat);
	Add(TEXT("FED_B02"), FVector(0., 1400., 0.), View.Seat);
	Add(TEXT("FED_U01"), NearMine, View.Seat);
	Add(TEXT("FED_U01"), NearMine, View.Seat);
	Add(TEXT("CrystalDeposit"), NearMine, MAX_uint8);
	Add(TEXT("CrystalDeposit"), Expansion, MAX_uint8);
	auto& First = View.Entities[2];
	auto& Local = View.Entities[4];
	auto& Remote = View.Entities[5];
	auto Plan = [&]()
	{
		return FRealmEconomyPlanner::Choose(View, NearMine, 20, FRealmAIProfile{}, Data->GetCatalog());
	};
	Remote.Stock = 9000;
	Remote.bRemembered = true;
	TestTrue(TEXT("Do not target remembered stock"), Plan().IsEmpty());
	Local.Stock = 100;
	auto Orders = Plan();
	TestTrue(TEXT("Work the visible near mine"), Orders.Num() == 2 && Orders[0].Kind == K::Interact
		&& Orders[0].TargetEntityId == Local.Id && Orders[1].TargetEntityId == Local.Id);
	First.CarriedCrystals = 25;
	Orders = Plan();
	TestTrue(TEXT("Return even a partial load before seeking more ore"), Orders.Num() == 2
		&& Orders[0].Kind == K::Interact && Orders[0].TargetEntityId == View.Entities[1].Id);
	First.CarriedCrystals = 0;
	Local.Stock = 0;
	Remote.bRemembered = false;
	Orders = Plan();
	TestTrue(TEXT("Use newly visible stock"), Orders.Num() == 2 && Orders[0].Kind == K::Interact
		&& Orders[0].TargetEntityId == Remote.Id && Orders[1].TargetEntityId == Remote.Id);
	auto Explore = [&]()
	{
		return FRealmEconomyPlanner::Choose(View, NearMine, 20, FRealmAIProfile{}, Data->GetCatalog(), false, Expansion);
	};
	Remote.bRemembered = true;
	Local.bRemembered = true;
	TestTrue(TEXT("Losing sight of a mine does not prove depletion"), Explore().IsEmpty());
	Local.bRemembered = false;
	Orders = Explore();
	if (!TestTrue(TEXT("Send just one empty worker by coordinates"), Orders.Num() == 1
		&& Orders[0].Kind == K::Move && !Orders[0].TargetEntityId && Orders[0].UnitIds.Num() == 1
		&& Orders[0].UnitIds[0] == First.Id && FVector::Dist2D(Orders[0].Destination, Expansion) <= 600.))
	{
		return false;
	}
	First.bIdle = false;
	First.OrderKind = K::Move;
	First.Goal = Orders[0].Destination;
	TestTrue(TEXT("No second probe while the first is on its way"), Explore().IsEmpty());
	First.bIdle = true;
	First.OrderKind = K::Stop;
	First.Location = Expansion;
	Remote.bRemembered = false;
	Remote.Stock = 0;
	TestTrue(TEXT("Do not shuttle between depleted sites"), Explore().IsEmpty());
	Local.bRemembered = true;
	TestTrue(TEXT("Do not pull the scout off an empty site when local vision lapses"), Explore().IsEmpty());
	Local.bRemembered = false;
	Remote.bRemembered = true;
	First.Location = NearMine;
	View.Entities[1].Owner = 0;
	View.Balance = 400;
	Orders = Explore();
	TestTrue(TEXT("Rebuild before scouting"), Orders.Num() == 1 && Orders[0].Kind == K::Build
		&& Orders[0].DefinitionId == TEXT("FED_B02"));
	View.Entities[1].Owner = View.Seat;
	View.Balance = 0;
	const FVector RichSite(-15000., 24000., 0.);
	auto Seek = [&]()
	{
		return FRealmEconomyPlanner::Choose(View, NearMine, 20, FRealmAIProfile{}, Data->GetCatalog(), false,
			Expansion, RichSite);
	};
	First.Location = Expansion;
	Remote.bRemembered = false;
	auto& Second = View.Entities[3];
	Orders = Seek();
	TestTrue(TEXT("Send the empty hauler at home, preserving expansion sight"), Orders.Num() == 1
		&& Orders[0].UnitIds.Contains(Second.Id) && Orders[0].Kind == K::Move && !Orders[0].TargetEntityId
		&& FVector::Dist2D(Orders[0].Destination, RichSite) <= 600.);
	Second.bIdle = false;
	Second.OrderKind = K::Move;
	Second.Goal = RichSite;
	TestTrue(TEXT("Do not send another probe"), Seek().IsEmpty());
	Second.bIdle = true;
	Second.OrderKind = K::Stop;
	First.bIdle = false;
	Second.CarriedCrystals = 50;
	Orders = Seek();
	TestTrue(TEXT("Unload before the rich mine journey"), Orders.Num() == 1 && Orders[0].Kind == K::Interact
		&& Orders[0].TargetEntityId == View.Entities[1].Id);
	Second.CarriedCrystals = 0;
	Remote.bRemembered = true;
	Orders = Seek();
	TestTrue(TEXT("A missing expansion contact still requires a visit"), Orders.Num() == 1
		&& Orders[0].Kind == K::Move && FVector::Dist2D(Orders[0].Destination, Expansion) <= 600.);
	Remote.bRemembered = false;
	Local.bRemembered = true;
	TestTrue(TEXT("Require visible local depletion too"), Seek().IsEmpty());
	Local.bRemembered = false;
	Add(TEXT("CrystalDeposit"), RichSite, MAX_uint8);
	TestTrue(TEXT("Do not cycle between three exhausted deposits"), Seek().IsEmpty());
	View.Entities.Last().Stock = 100;
	Orders = Seek();
	TestTrue(TEXT("Collect visible rich ore without probing"), Orders.Num() == 1 && Orders[0].Kind == K::Interact
		&& Orders[0].TargetEntityId == View.Entities.Last().Id);
	return true;
}

#if WITH_EDITOR

#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAIRichMineTest, "GardenOfRealms.AI.OpenRichMineAfterDepletion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAIRichMineTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (int32 Spawn = 0; Spawn < 2; ++Spawn)
	{
		const auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 2, TEXT("EMR"), 1 - Spawn, 2177);
		constexpr uint8 Seat = 1;
		FRealmLayoutData Layout;
		FOfflineWorld Game(*Data);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
		ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
		if (!TestTrue(TEXT("Load both OPEN directions"), URealmLayout::LoadForMatch(Config, Layout)
			&& Game.Start(Config) && Config.Seats[Seat].SpawnIndex == Spawn && Game.Match.Strategies.Num() == 1))
		{
			return false;
		}
		auto& Harvest = Game.Match.Harvest;
		auto* Wallet = Harvest.GetEconomy(Seat);
		auto* Registry = Game.World->GetSubsystem<URealmEntityRegistry>();
		auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
		auto* Fog = Game.World->GetSubsystem<URealmFogOfWarSubsystem>();
		const FVector RichSite = Layout.RichMines[Spawn];
		uint32 Local = 0, Expansion = 0, Rich = 0;
		for (TActorIterator<ARealmDeposit> Mine(Game.World); Mine; ++Mine)
		{
			const FVector Site = Mine->GetActorLocation();
			if (Site.Equals(Layout.NearMines[Spawn], 1.))
			{
				Local = Mine->GetEntityId();
				Mine->Remaining = 0;
			}
			if (Site.Equals(Layout.Expansions[Spawn], 1.))
			{
				Expansion = Mine->GetEntityId();
				Mine->Remaining = 0;
			}
			if (Site.Equals(RichSite, 1.))
			{
				Rich = Mine->GetEntityId();
			}
		}
		const auto View = FRealmSeatView::Build(Seat, Harvest, Game.Match.Production);
		const auto* Scout = View.Own(TEXT("FED_U02"));
		if (!TestTrue(TEXT("No accidental reveal from scout or army"), Scout && Registry->Find(Scout->Id)->Destroy()
			&& Wallet->Spend(Wallet->GetBalance() - 250)))
		{
			return false;
		}
		Fog->RefreshCurrent();
		if (!TestTrue(TEXT("Only the depleted near mine is known"), Local && Expansion && Rich
			&& Fog->CanObserve(Seat, Local) && !Fog->CanObserve(Seat, Expansion)
			&& !Fog->CanObserve(Seat, Rich) && Harvest.Stock(Rich) == 18000))
		{
			return false;
		}
		int32 SawEmpty = 0, Probed = 0, Targeted = 0, Loaded = 0;
		TSet<uint32> Probes;
		bool bBlindTarget = false;
		for (int32 Step = 1; Step <= 7500 && !Wallet->GetCollected(); ++Step)
		{
			Game.Nav->Step();
			const bool bVisible = Fog->CanObserve(Seat, Rich);
			if (!SawEmpty && Fog->CanObserve(Seat, Expansion) && Harvest.Stock(Expansion) == 0)
			{
				SawEmpty = Step;
			}
			for (uint32 Id : Harvest.GetWorkers(Seat))
			{
				const auto& Queue = Router->GetQueue(Id);
				if (Queue.IsEmpty())
				{
					continue;
				}
				const auto& Order = Queue[0];
				if (!bVisible && Order.Kind == ERealmOrderKind::Move && !Order.TargetEntityId
					&& FVector::Dist2D(Order.Destination, RichSite) <= 600.)
				{
					Probes.Add(Id);
					if (!Probed)
					{
						Probed = Step;
					}
				}
				if (Order.Kind == ERealmOrderKind::Interact && Order.TargetEntityId == Rich)
				{
					if (!Targeted)
					{
						Targeted = Step;
						bBlindTarget = !bVisible;
					}
					if (!Loaded && Harvest.Cargo(Id) > 0)
					{
						Loaded = Step;
					}
				}
			}
		}
		AddInfo(FString::Printf(TEXT("OPEN spawn=%d empty=%d probe=%d target=%d load=%d step=%lld stock=%d collected=%lld"),
			Spawn, SawEmpty, Probed, Targeted, Loaded, Game.Nav->SimulationStep(), Harvest.Stock(Rich), Wallet->GetCollected()));
		TestTrue(TEXT("Only one hauler probes after observing the second empty deposit"),
			SawEmpty > 0 && Probed >= SawEmpty && Probes.Num() == 1);
		TestTrue(TEXT("Target rich ore only after acquiring sight"), !bBlindTarget && Probed > 0 && Targeted > Probed);
		TestTrue(TEXT("Load and deliver rich ore"), Targeted > 0 && Loaded > Targeted && Harvest.Stock(Rich) < 18000
			&& Wallet->GetCollected() >= 100);
		TestEqual(TEXT("Every order accepted"), Game.Match.Strategies[0]->RejectedOrders(), 0u);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAIExpansionTest, "GardenOfRealms.AI.ExpandAfterDepletion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAIExpansionTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (int32 Spawn = 0; Spawn < 2; ++Spawn)
	{
		const auto Config = URealmMatchTravel::Duel(true, 1 - Spawn, 2177);
		constexpr uint8 Seat = 1;
		FRealmLayoutData Layout;
		FOfflineWorld Game(*Data);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
		ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
		if (!TestTrue(TEXT("Federation AI on each bank"), URealmLayout::LoadForMatch(Config, Layout)
			&& Game.Start(Config) && Config.Seats[Seat].SpawnIndex == Spawn && Game.Match.Strategies.Num() == 1))
		{
			return false;
		}
		auto& Harvest = Game.Match.Harvest;
		auto* Wallet = Harvest.GetEconomy(Seat);
		auto* Registry = Game.World->GetSubsystem<URealmEntityRegistry>();
		auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
		auto* Fog = Game.World->GetSubsystem<URealmFogOfWarSubsystem>();
		uint32 Local = 0;
		uint32 Expansion = 0;
		for (TActorIterator<ARealmDeposit> Mine(Game.World); Mine; ++Mine)
		{
			if (Mine->GetActorLocation().Equals(Layout.NearMines[Spawn], 1.))
			{
				Local = Mine->GetEntityId();
				Mine->Remaining = 0;
			}
			if (Mine->GetActorLocation().Equals(Layout.Expansions[Spawn], 1.))
			{
				Expansion = Mine->GetEntityId();
			}
		}
		// No scout or army can reveal the mine by chance. Leave just enough for the third worker.
		const auto View = FRealmSeatView::Build(Seat, Harvest, Game.Match.Production);
		const auto* Scout = View.Own(TEXT("FED_U02"));
		if (!TestTrue(TEXT("Isolate the convoy"), Scout && Registry->Find(Scout->Id)->Destroy()
			&& Wallet->Spend(Wallet->GetBalance() - 250)))
		{
			return false;
		}
		Fog->RefreshCurrent();
		if (!TestTrue(TEXT("Empty local mine in sight, stocked expansion in fog"),
			Fog->CanObserve(Seat, Local) && Harvest.Stock(Local) == 0 && Harvest.Stock(Expansion) == 9000
			&& !Fog->CanObserve(Seat, Expansion) && Harvest.GetStation(Seat) != 0))
		{
			return false;
		}
		bool bExplored = false;
		bool bGatheredInSight = false;
		bool bLoaded = false;
		for (int32 Step = 0; Step < 2200 && !Wallet->GetCollected(); ++Step)
		{
			Game.Nav->Step();
			const bool bVisible = Fog->CanObserve(Seat, Expansion);
			for (uint32 Worker : Harvest.GetWorkers(Seat))
			{
				const auto& Queue = Router->GetQueue(Worker);
				if (Queue.IsEmpty())
				{
					continue;
				}
				const auto& Order = Queue[0];
				bExplored |= !bVisible && Order.Kind == ERealmOrderKind::Move && !Order.TargetEntityId
					&& FVector::Dist2D(Order.Destination, Layout.Expansions[Spawn]) <= 1100.;
				if (Order.Kind == ERealmOrderKind::Interact && Order.TargetEntityId == Expansion)
				{
					bGatheredInSight |= bExplored && bVisible;
					bLoaded |= bGatheredInSight && Harvest.Cargo(Worker) > 0;
				}
			}
		}
		AddInfo(FString::Printf(TEXT("Spawn %d after %lld steps, expansion stock %d, collected %lld"),
			Spawn, Game.Nav->SimulationStep(), Harvest.Stock(Expansion), Wallet->GetCollected()));
		TestTrue(TEXT("Move by coordinates into sight range before targeting the mine"), bExplored && bGatheredInSight);
		TestTrue(TEXT("Load from the expansion and deliver to the refinery"),
			bLoaded && Harvest.Stock(Expansion) < 9000 && Wallet->GetCollected() >= 100);
		TestEqual(TEXT("All AI orders accepted"), Game.Match.Strategies[0]->RejectedOrders(), 0u);
	}
	return true;
}

#endif

#endif
