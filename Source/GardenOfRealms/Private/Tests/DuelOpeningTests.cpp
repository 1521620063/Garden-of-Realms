#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AI/RealmEconomyPlanner.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayOpeningVision, "GardenOfRealms.OpenMap.DuelHarvestCover",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayOpeningVision::RunTest(const FString& Parameters)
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
		constexpr uint8 Observer = 1;
		constexpr uint8 Defender = 0;
		FRealmLayoutData Layout;
		FOfflineWorld Game(*Data);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
		ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
		if (!TestTrue(TEXT("Swap the same scout between opposite sites"), URealmLayout::LoadForMatch(Config, Layout)
			&& Game.Start(Config) && Config.Seats[Defender].SpawnIndex == 1 - Spawn))
		{
			return false;
		}
		const auto& Harvest = Game.Match.Harvest;
		const auto View = FRealmSeatView::Build(Observer, Harvest, Game.Match.Production);
		const auto* Scout = View.Own(TEXT("FED_U02"));
		auto* Registry = Game.World->GetSubsystem<URealmEntityRegistry>();
		auto* Fog = Game.World->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto Workers = Harvest.GetWorkers(Defender);
		const uint32 Core = Harvest.GetCore(Defender);
		const uint32 Station = Harvest.GetStation(Defender);
		if (!TestTrue(TEXT("Opening economy and scout ready"), Scout && Core && Station && Workers.Num() == 2
			&& !Fog->CanObserve(Observer, Core) && !Fog->CanObserve(Observer, Station)))
		{
			return false;
		}
		const auto Home = Registry->Find(Core)->GetActorLocation();
		const auto Approach = (Layout.Starts[Spawn] - Home).GetSafeNormal2D();
		auto* Spotter = Registry->Find(Scout->Id);
		for (double Range : {3300., 2100., -3300.})
		{
			Spotter->SetActorLocation(Home + Approach * Range);
			Fog->RefreshCurrent();
			const bool bCore = Fog->CanObserve(Observer, Core);
			const bool bStation = Fog->CanObserve(Observer, Station);
			const int32 Seen = int32(Fog->CanObserve(Observer, Workers[0])) + int32(Fog->CanObserve(Observer, Workers[1]));
			const FString Label = FString::Printf(TEXT("Bank %d at %.0f cm"), 1 - Spawn, Range);
			AddInfo(FString::Printf(TEXT("%s core=%d station=%d workers=%d"), *Label, int32(bCore), int32(bStation), Seen));
			TestEqual(Label + TEXT(" core visible within scout sight"), bCore, Range == 2100.);
			TestEqual(Label + TEXT(" station behind the core"), bStation, Range < 0.);
			TestEqual(Label + TEXT(" convoy behind the core"), Seen, Range < 0. ? 2 : 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDuelLaunch, "GardenOfRealms.OpenMap.DuelLaunch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmDuelLaunch::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (int32 Spawn = 0; Spawn < 2; ++Spawn)
	{
		const auto Config = URealmMatchTravel::Duel(false, Spawn, 2177);
		FRealmLayoutData Layout;
		FOfflineWorld Game(*Data);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
		ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
		if (!TestTrue(TEXT("Play FED at each site"), URealmLayout::LoadForMatch(Config, Layout)
			&& Game.Start(Config) && Config.Seats[0].SpawnIndex == Spawn))
		{
			return false;
		}
		auto& Lines = Game.Match.Production;
		const auto& Harvest = Game.Match.Harvest;
		const uint32 Core = Harvest.GetCore(0);
		const uint32 Station = Harvest.GetStation(0);
		auto* Registry = Game.World->GetSubsystem<URealmEntityRegistry>();
		const auto Start = Layout.Starts[Spawn];
		const auto Rear = (Layout.NearMines[Spawn] - Start).GetSafeNormal2D();
		const FString Bank = FString::Printf(TEXT("Spawn %d "), Spawn);
		if (!TestTrue(Bank + TEXT("queue a worker and a scout"), Lines.Queue(0, Station, TEXT("FED_U01")) != 0
			&& Lines.Queue(0, Core, TEXT("FED_U02")) != 0))
		{
			return false;
		}
		for (const auto Facility : {Core, Station})
		{
			auto* Actor = Registry->Find(Facility);
			FRealmBlockout::Dress(Actor, Data);
			const auto* Spec = Data->GetCatalog().FindBuilding(Actor->GetDefinitionId());
			const auto LocalExit = FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector);
			const auto Exit = Actor->GetActorTransform().TransformPosition(LocalExit);
			TestTrue(Bank + TEXT("building faces its working exit"),
				Exit.Equals(Start + Rear * (Facility == Station ? 1950. : -850.), .1));
		}
		const auto Before = Registry->OwnedIds(0);
		const int32 Duration = FMath::Max(Lines.GetJobs(Station)[0].Duration, Lines.GetJobs(Core)[0].Duration);
		for (int32 I = 0; I < Duration; ++I)
		{
			Lines.AdvanceOneStep();
		}
		auto Released = [&](uint32 Facility, FName Type, FVector Expected)
		{
			const auto& Queue = Lines.GetJobs(Facility);
			if (!Queue.IsEmpty())
			{
				const auto& Job = Queue[0];
				AddInfo(FString::Printf(TEXT("%s%s paid=%d/%d steps=%d/%d"), *Bank, *Type.ToString(),
					Job.Paid, Job.Cost, Job.Steps, Job.Duration));
			}
			const bool bSpawned = Registry->OwnedIds(0).ContainsByPredicate([&](uint32 Id)
			{
				const auto* Unit = Registry->Find(Id);
				return !Before.Contains(Id) && Unit && Unit->GetDefinitionId() == Type
					&& Unit->GetActorLocation().Equals(Expected, .1);
			});
			TestTrue(Bank + Type.ToString() + TEXT(" clears its production queue"), Queue.IsEmpty());
			TestTrue(Bank + Type.ToString() + TEXT(" starts at the outward-facing exit"), bSpawned);
		};
		Released(Station, TEXT("FED_U01"), Start + Rear * 1950.);
		Released(Core, TEXT("FED_U02"), Start - Rear * 850.);
		TestEqual(Bank + TEXT("third worker registered"), Harvest.GetWorkers(0).Num(), 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDuelRebuild, "GardenOfRealms.OpenMap.DuelRefineryRebuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmDuelRebuild::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (int32 Spawn = 0; Spawn < 2; ++Spawn)
	{
		const auto Config = URealmMatchTravel::Duel(false, Spawn, 2177);
		FRealmLayoutData Layout;
		FOfflineWorld Game(*Data);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
		ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
		if (!TestTrue(TEXT("Load both starts"), URealmLayout::LoadForMatch(Config, Layout) && Game.Start(Config)))
		{
			return false;
		}

		const auto Home = Layout.Starts[Spawn];
		const auto Rear = (Layout.NearMines[Spawn] - Home).GetSafeNormal2D();
		const auto Mine = Layout.NearMines[Spawn];
		const FString Bank = FString::Printf(TEXT("Spawn %d "), Spawn);
		TestTrue(Bank + TEXT("mine is 36 metres behind the core"), Mine.Equals(Home + Rear * 3600., .1));
		auto& Harvest = Game.Match.Harvest;
		auto& Lines = Game.Match.Production;
		auto* Registry = Game.World->GetSubsystem<URealmEntityRegistry>();
		auto& Rules = Game.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		const uint32 Original = Harvest.GetStation(0);
		auto* Lost = Registry->Find(Original);
		if (!TestTrue(Bank + TEXT("lose the original refinery"), Lost && Lost->Destroy() && Harvest.NeedsStation(0)))
		{
			return false;
		}

		// An even footprint is centred between grid cells. Pick a legal replacement pad beside the original centre.
		const FName Type = TEXT("FED_B02");
		const auto* Spec = Data->GetCatalog().FindBuilding(Type);
		if (!TestNotNull(Bank + TEXT("refinery definition"), Spec))
		{
			return false;
		}
		const auto* Bay = Game.Nav->Bay();
		const auto Sites = FRealmEconomyPlanner::Sites(Home, Type, Bay->MineSide(Home), Spec->Grid);
		if (!TestTrue(Bank + TEXT("AI has a replacement pad"), !Sites.IsEmpty()))
		{
			return false;
		}
		const FIntPoint Pad = Sites[0];
		const auto Site = FRealmPlacement::FootprintCenter(Pad, Spec->Grid);
		TestTrue(Bank + TEXT("AI prefers the original pad"), Site.Equals(Home + Rear * 1300., 100.));
		TestEqual(Bank + TEXT("expansion deposits keep their orientation"), Bay->MineSide(Layout.Expansions[Spawn]), 1);
		TestTrue(Bank + TEXT("a remote refinery retains its standard exit"),
			FRealmPlacement::ExitPoint(*Spec, Layout.Expansions[Spawn], false, Bay)
			.Equals(Layout.Expansions[Spawn] + FVector(0., 650., 0.), .1));
		if (!TestTrue(Bank + TEXT("rebuild on the mine side"), Rules.Begin(0, Type, Pad) == ERealmPlacementResult::Allowed))
		{
			return false;
		}
		for (int32 Step = 0; Step < Spec->Seconds * 20; ++Step)
		{
			Rules.AdvanceOneStep();
		}
		const uint32 Station = Harvest.GetStation(0);
		const auto* Rebuilt = Registry->Find(Station);
		if (!TestTrue(Bank + TEXT("rebuild registers a new station"), Station != Original && Rebuilt
			&& Site.Equals(Rebuilt->GetActorLocation(), .1) && Lines.Queue(0, Station, TEXT("FED_U01")) != 0))
		{
			return false;
		}
		const int32 Duration = Lines.GetJobs(Station)[0].Duration;
		for (int32 Step = 0; Step < Duration; ++Step)
		{
			Lines.AdvanceOneStep();
		}
		const auto Workers = Harvest.GetWorkers(0);
		const auto* Recruit = Workers.Num() == 3 ? Registry->Find(Workers.Last()) : nullptr;
		TestTrue(Bank + TEXT("replacement launches its worker toward the mine"),
			Lines.GetJobs(Station).IsEmpty() && Recruit && Recruit->GetActorLocation().Equals(Site + Rear * 650., .1));
		if (!Recruit)
		{
			return false;
		}
		const auto View = FRealmSeatView::Build(0, Harvest, Lines);
		const auto* Deposit = View.Entities.FindByPredicate([Mine](const auto& Item)
		{
			return Item.Stock > 0 && Item.Location.Equals(Mine, 1.);
		});
		if (!TestNotNull(Bank + TEXT("visible near mine"), Deposit))
		{
			return false;
		}
		auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Interact;
		Order.UnitIds = {Recruit->GetEntityId()};
		Order.TargetEntityId = Deposit->Id;
		Order.Sequence = 1;
		if (!TestTrue(Bank + TEXT("dispatch the new worker"), Router->Submit(0, Order) == ERealmOrderResult::Accepted))
		{
			return false;
		}
		auto* Wallet = Harvest.GetEconomy(0);
		bool bLoaded = false;
		for (int32 Step = 0; Step < 800 && !Wallet->GetCollected(); ++Step)
		{
			Game.Nav->Step();
			bLoaded |= Harvest.Cargo(Recruit->GetEntityId()) > 0;
		}
		TestTrue(Bank + TEXT("new worker delivers to the mine-facing dock"), bLoaded && Wallet->GetCollected() > 0
			&& Recruit->GetActorLocation().Equals(Site + Rear * 550., 1.));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenProductionMirror, "GardenOfRealms.OpenMap.ProductionMirror",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOpenProductionMirror::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto Config = URealmMatchTravel::Duel(false, 0, 2177);
	FOfflineWorld Game(*Data);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
	if (!TestTrue(TEXT("Start duel"), Game.Start(Config)))
	{
		return false;
	}
	const auto* Bay = Game.Nav->Bay();
	const auto Starts = Bay->PublicStarts();
	for (FName Type : {FName(TEXT("FED_B03")), FName(TEXT("FED_B07")), FName(TEXT("FED_B08"))})
	{
		const auto* Spec = Data->GetCatalog().FindBuilding(Type);
		if (!TestNotNull(TEXT("Production building"), Spec))
		{
			return false;
		}
		TArray<FVector> Sites, Exits;
		for (const FVector Home : Starts)
		{
			const auto Cells = FRealmEconomyPlanner::Sites(Home, Type, Bay->MineSide(Home), Spec->Grid);
			if (!TestFalse(TEXT("At least one building site"), Cells.IsEmpty()))
			{
				return false;
			}
			const FVector Site = FRealmPlacement::FootprintCenter(Cells[0], Spec->Grid);
			Sites.Add(Site);
			Exits.Add(FRealmPlacement::ExitPoint(*Spec, Site, false, Bay));
		}
		TestTrue(Type.ToString() + TEXT(" mirrored centres"), Sites[0].Equals(-Sites[1], .1));
		TestTrue(Type.ToString() + TEXT(" mirrored exits"), Exits[0].Equals(-Exits[1], .1));
	}
	return true;
}

#endif
