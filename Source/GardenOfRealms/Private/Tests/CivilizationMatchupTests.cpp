#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/RealmResearchMatch.h"

namespace
{
struct FMatchup : FResearchMatch
{
	const URealmCatalogAsset* Catalog;
	uint32 Sequence[2] = {};

	FMatchup(const URealmCatalogAsset* Data, const TCHAR* Left, const TCHAR* Right)
		: FResearchMatch(Data, Left, NAME_None, Right), Catalog(Data)
	{
	}

	uint32 Site(uint8 Seat, FName Id) const
	{
		for (uint32 Key : Registry->OwnedIds(Seat))
		{
			if (Registry->Find(Key)->GetDefinitionId() == Id)
			{
				return Key;
			}
		}
		return 0;
	}

	void Advance(int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Civ->AdvanceOneStep();
			Lines->AdvanceOneStep();
			Combat->ResolveStep(State->Step() + 1);
		}
	}

	int32 CoreLoss(uint8 Seat) const
	{
		const auto* Core = Cast<ARealmBuilding>(Registry->Find(Harvest->GetCore(Seat)));
		return Core ? Core->GetMaxHealth() - Core->GetHealth() : -1;
	}

	ARealmUnit* Spawn(uint8 Seat, FName Id, FVector Point)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Id);
		Unit->SetMaxHealth(Catalog->GetCatalog().GetUnits().FindChecked(Id).Health);
		return Unit;
	}

	bool Issue(uint8 Seat, uint32 Source, FName Skill, uint32 Target = 0, FVector Point = FVector::ZeroVector)
	{
		FRealmOrder Order;
		Order.Kind = Skill.IsNone() ? ERealmOrderKind::Move : ERealmOrderKind::Ability;
		Order.Sequence = ++Sequence[Seat];
		Order.UnitIds = {Source};
		Order.DefinitionId = Skill;
		Order.TargetEntityId = Target;
		Order.Destination = Point;
		return Router->Submit(Seat, Order) == ERealmOrderResult::Accepted;
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFederationArcaneTest, "GardenOfRealms.Matchups.FederationArcane",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmFederationArcaneTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}

	auto Run = [&](uint8 Fed, bool bWet, bool bSpread, bool bCut)
	{
		const uint8 Arc = 1 - Fed;
		FMatchup M(Data, Fed ? TEXT("ARC") : TEXT("FED"), Fed ? TEXT("FED") : TEXT("ARC"));
		const uint32 Station = M.Site(Fed, TEXT("FED_B04"));
		const uint32 Factory = M.Site(Fed, TEXT("FED_B07"));
		const FString Case = FString::Printf(TEXT("FED%d wet=%d spread=%d cut=%d"), Fed, bWet, bSpread, bCut);
		if (!TestTrue(Case + TEXT(" age two queued"), M.Lines->Queue(Fed, M.Site(Fed, TEXT("FED_B06")), TEXT("Age2")) != 0))
		{
			return;
		}
		M.Advance(1200);
		auto* Wallet = M.Harvest->GetEconomy(Fed);
		const int32 Balance = Wallet->GetBalance();
		TestTrue(Case + TEXT(" grid"), M.Issue(Fed, Station, TEXT("FED_A16"), Factory));
		const int32 GridCost = Balance - Wallet->GetBalance();
		TestEqual(Case + TEXT(" free routing"), GridCost, 0);
		if (bCut)
		{
			TestTrue(Case + TEXT(" station hit"), M.Combat->ScheduleImpact(Arc, Station, 1000, M.State->Step() + 1));
		}
		M.Advance(1);
		TestEqual(Case + TEXT(" station lost"), M.Registry->Find(Station) == nullptr, bCut);
		const int32 Before = Wallet->GetBalance();
		if (!TestTrue(Case + TEXT(" replacement queued"), M.Lines->Queue(Fed, Factory, TEXT("FED_U08")) != 0))
		{
			return;
		}
		TestEqual(Case + TEXT(" no upfront payment"), Wallet->GetBalance(), Before);

		// Reflect about the map midpoint. Keep move orders pending without stepping navigation.
		const double D = Fed ? -1. : 1.;
		const FVector Center(7000, 8000, 0);
		auto Hold = [&](uint8 Seat, FName Id, double X, double Y)
		{
			auto* Unit = M.Spawn(Seat, Id, Center + FVector(D * X, Y, 0));
			TestTrue(Case + TEXT(" pending move"), M.Issue(Seat, Unit->GetEntityId(), NAME_None, 0, Center + FVector(0,3000,0)));
			return Unit;
		};
		auto* Rain = Hold(Arc, TEXT("ARC_U03"), 750, -200);
		auto* Bolt = Hold(Arc, TEXT("ARC_U05"), 900, 200);
		const double Radius = bSpread ? 1000. : 400.;
		TArray<ARealmUnit*> Cars = {Hold(Fed, TEXT("FED_U08"), 0, 0), Hold(Fed, TEXT("FED_U08"), 0, Radius),
			Hold(Fed, TEXT("FED_U08"), 0, -Radius), Hold(Fed, TEXT("FED_U08"), Radius * .8, Radius * .6)};
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Refresh(M.State->Step(), M.Nav->RoadLayers());
		for (const auto* Car : Cars)
		{
			TestEqual(Case + TEXT(" car health"), Car->GetHealth(), 295);
			TestTrue(Case + TEXT(" visible car"), Fog->CanObserve(Arc, Car->GetEntityId()));
		}
		const auto& Field = M.Civ->Elements;
		const int32 Start = Field.Energy(Arc);
		if (bWet)
		{
			TestTrue(Case + TEXT(" rain"), M.Issue(Arc, Rain->GetEntityId(), TEXT("ARC_A03"), 0, Center));
		}
		const int32 RainPaid = Start - Field.Energy(Arc);
		TestEqual(Case + TEXT(" rain cost"), RainPaid, bWet ? 4 : 0);
		TestTrue(Case + TEXT(" lightning"), M.Issue(Arc, Bolt->GetEntityId(), TEXT("ARC_A05"), Cars[0]->GetEntityId()));
		const int32 BoltPaid = Start - RainPaid - Field.Energy(Arc);
		TestEqual(Case + TEXT(" lightning cost"), BoltPaid, 6);
		const int64 CastStep = M.State->Step();
		M.Advance(1);
		FString Hits;
		for (int32 I = 0; I < Cars.Num(); ++I)
		{
			const int32 Loss = Cars[I]->GetMaxHealth() - Cars[I]->GetHealth();
			TestEqual(Case + FString::Printf(TEXT(" car %d"), I), Loss, I == 0 ? 65 : (bWet && !bSpread ? 33 : 0));
			Hits += FString::Printf(TEXT(" %u=-%d"), Cars[I]->GetEntityId(), Loss);
		}
		M.Advance(79);
		const auto& Jobs = M.Lines->GetJobs(Factory);
		const int32 Progress = Jobs.IsEmpty() ? -1 : Jobs[0].Steps;
		TestEqual(Case + TEXT(" 80 steps of production"), Progress, bCut ? 80 : 100);
		const int32 Expected = bCut ? 97 : 121;
		const int32 Paid = Before - Wallet->GetBalance();
		TestEqual(Case + TEXT(" proportional payment"), Paid, Expected);
		TestEqual(Case + TEXT(" FED core"), M.CoreLoss(Fed), 0);
		TestEqual(Case + TEXT(" ARC core"), M.CoreLoss(Arc), 0);
		AddInfo(FString::Printf(TEXT("%s FED_A16@1200 %u->%u cost=0/%d FED_U08=%d/%d progress=%d ")
			TEXT("ARC_A03@%lld source=%u center=7000,8000 cost=%d/%d ARC_A05 source=%u cost=6/%d hits@%lld%s cores=%d,%d"),
			*Case, Station, Factory, GridCost, Expected, Paid, Progress, CastStep, bWet ? Rain->GetEntityId() : 0u,
			bWet ? 4 : 0, RainPaid, Bolt->GetEntityId(), BoltPaid, CastStep + 1, *Hits, M.CoreLoss(Fed), M.CoreLoss(Arc)));
	};
	for (uint8 Fed = 0; Fed < 2; ++Fed)
	{
		for (bool bCut : {false, true})
		{
			Run(Fed, false, false, bCut);
			Run(Fed, true, false, bCut);
			Run(Fed, true, true, bCut);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFederationTaixuTest, "GardenOfRealms.Matchups.FederationTaixu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmFederationTaixuTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}

	auto Run = [&](uint8 Fed, bool bPowered, int32 Delay)
	{
		const uint8 Tai = 1 - Fed;
		FMatchup M(Data, Fed ? TEXT("TAI") : TEXT("FED"), Fed ? TEXT("FED") : TEXT("TAI"));
		const uint32 Station = M.Site(Fed, TEXT("FED_B04"));
		const uint32 Factory = M.Site(Fed, TEXT("FED_B07"));
		const uint32 Anchor = M.Site(Tai, TEXT("TAI_B04"));
		const FString Case = FString::Printf(TEXT("FED%d powered=%d delay=%d"), Fed, bPowered, Delay);
		const double D = Fed ? -1. : 1.;
		const FVector Center(7000, 8000, 0);
		// A forward factory isolates build timing from path length and scout travel.
		M.Registry->Find(Factory)->SetActorLocation(Center + FVector(-D * 1300, -650, 0));
		M.Registry->Find(Anchor)->SetActorLocation(Center);
		const uint32 Student = M.Spawn(Tai, TEXT("TAI_U03"), Center + FVector(D * 800,0,0))->GetEntityId();
		TestTrue(Case + TEXT(" age two"), M.Lines->Queue(Fed, M.Site(Fed, TEXT("FED_B06")), TEXT("Age2")) != 0);
		const int32 Start = 9700 + Delay;
		M.Advance(Start);
		auto* Wallet = M.Harvest->GetEconomy(Fed);
		const int32 Balance = Wallet->GetBalance();
		if (bPowered)
		{
			TestTrue(Case + TEXT(" connect"), M.Issue(Fed, Station, TEXT("FED_A16"), Factory));
		}
		TestEqual(Case + TEXT(" grid cost"), Wallet->GetBalance(), Balance);
		TestTrue(Case + TEXT(" order artillery"), M.Lines->Queue(Fed, Factory, TEXT("FED_U08")) != 0);
		M.Advance(10000 - Start);
		auto& Cultivation = M.Civ->Cultivation;
		const int32 Points = Cultivation.Points(Student);
		TestEqual(Case + TEXT(" guard points"), Points, 100);
		TestTrue(Case + TEXT(" retreat"), M.Issue(Tai, Student, TEXT("TAI_A16"), Anchor));
		const int32 Exit = Start + (bPowered ? 448 : 560);
		M.Advance(Exit - 10001);
		TestEqual(Case + TEXT(" not deployed early"), M.Site(Fed, TEXT("FED_U08")), 0u);
		M.Advance(1);
		const uint32 Gun = M.Site(Fed, TEXT("FED_U08"));
		if (!TestTrue(Case + TEXT(" deployed during retreat"), Gun && Cultivation.Retreating(Student)))
		{
			return;
		}
		const int32 Paid = Balance - Wallet->GetBalance();
		TestEqual(Case + TEXT(" full price"), Paid, 680);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Refresh(M.State->Step(), M.Nav->RoadLayers());
		TestTrue(Case + TEXT(" exposed anchor"), Fog->CanObserve(Fed, Anchor) && !Fog->CanObserve(Fed, Student));
		FRealmOrder Attack;
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.Sequence = ++M.Sequence[Fed];
		Attack.UnitIds = {Gun};
		Attack.TargetEntityId = Anchor;
		TestTrue(Case + TEXT(" fire"), M.Router->Submit(Fed, Attack) == ERealmOrderResult::Accepted);
		auto Health = [&]()
		{
			const auto* Site = Cast<ARealmBuilding>(M.Registry->Find(Anchor));
			return Site ? Site->GetHealth() : 0;
		};
		TestEqual(Case + TEXT(" intact before first shot"), Health(), 950);
		M.Advance(1);
		TestEqual(Case + TEXT(" first shot"), Health(), 626);
		M.Advance(84);
		TestEqual(Case + TEXT(" second shot"), Health(), 302);
		const bool bBreak = bPowered && Delay == 0;
		if (bBreak)
		{
			M.Advance(83);
			TestTrue(Case + TEXT(" still inside"), Cultivation.Retreating(Student) && Health() == 302);
			M.Advance(1);
			TestTrue(Case + TEXT(" third shot expels disciple"), !M.Registry->Find(Anchor) && !Cultivation.Retreating(Student));
		}
		M.Advance(10400 - M.State->Step());
		const int32 Spent = Points - Cultivation.Points(Student);
		TestEqual(Case + TEXT(" remaining building health"), Health(), bBreak ? 0 : 302);
		TestEqual(Case + TEXT(" breakthrough rank"), int32(Cultivation.Rank(Student)), bBreak ? 0 : 1);
		TestEqual(Case + TEXT(" cultivation paid"), Spent, bBreak ? 0 : 100);
		TestFalse(Case + TEXT(" disciple released"), Cultivation.Retreating(Student));
		TestEqual(Case + TEXT(" FED core"), M.CoreLoss(Fed), 0);
		TestEqual(Case + TEXT(" TAI core"), M.CoreLoss(Tai), 0);
		AddInfo(FString::Printf(TEXT("%s start=%d FED_A16=%u->%u cost=0/0 FED_U08=%u cost=680/%d attack@%d target=%u ")
			TEXT("TAI_A16@10000 %u->%u cost=%d/%d hp@10400=%d rank=%d cores=%d,%d"),
			*Case, Start, bPowered ? Station : 0u, Factory, Gun, Paid, Exit, Anchor, Student, Anchor,
			bBreak ? 0 : 100, Spent, Health(), int32(Cultivation.Rank(Student)), M.CoreLoss(Fed), M.CoreLoss(Tai)));
	};
	for (uint8 Fed = 0; Fed < 2; ++Fed)
	{
		Run(Fed, false, 0);
		Run(Fed, true, 0);
		Run(Fed, true, 100);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFederationEmeraldTest, "GardenOfRealms.Matchups.FederationEmerald",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmFederationEmeraldTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}

	auto Run = [&](uint8 Fed, bool bPowered, bool bDetour, int32 Initial)
	{
		const uint8 Emr = 1 - Fed;
		FMatchup M(Data, Fed ? TEXT("EMR") : TEXT("FED"), Fed ? TEXT("FED") : TEXT("EMR"));
		M.Nav->CombatPhase.AddUObject(M.Combat, &URealmCombatComponent::ResolveStep);
		const FString Case = FString::Printf(TEXT("FED%d power=%d detour=%d hp=%d"), Fed, bPowered, bDetour, Initial);
		const double D = Fed ? 1. : -1.;
		auto Point = [D](double X, double Y = 0.) { return FVector(7000 + D * X, 8000 + Y, 0); };
		auto Building = [&](uint8 Seat, FName Id, FVector Location)
		{
			auto* Site = M.World->SpawnActor<ARealmBuilding>(Location, FRotator::ZeroRotator);
			Site->Initialize(Seat, Id);
			Site->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(Id).Health);
			return Site;
		};
		auto* Shop = Building(Emr, TEXT("EMR_B03"), Point(-3700));
		const uint32 Workshop = Shop->GetEntityId();
		const uint32 Tower = Building(Fed, TEXT("FED_B05"), Point(0, 1000))->GetEntityId();
		const uint32 Station = M.Site(Fed, TEXT("FED_B04"));
		auto* Carrier = M.Spawn(Emr, TEXT("EMR_U09"), Point(-3000));
		const uint32 Beast = Carrier->GetEntityId();
		Carrier->ApplyDamagePoints(Carrier->GetHealth() - Initial);
		auto* Wallet = M.Harvest->GetEconomy(Emr);
		const int32 Balance = Wallet->GetBalance();
		auto* GridWallet = M.Harvest->GetEconomy(Fed);
		const int32 GridBalance = GridWallet->GetBalance();
		if (bPowered)
		{
			TestTrue(Case + TEXT(" power tower"), M.Issue(Fed, Station, TEXT("FED_A16"), Tower));
		}
		auto Tick = [&](int32 Steps)
		{
			for (int32 I = 0; I < Steps; ++I)
			{
				M.Nav->Step();
			}
		};
		TestTrue(Case + TEXT(" train archer"), M.Lines->Queue(Emr, Workshop, TEXT("EMR_U03")) != 0);
		Tick(60);
		TestEqual(Case + TEXT(" half paid"), Balance - Wallet->GetBalance(), 50);
		TestTrue(Case + TEXT(" pack"), M.Issue(Emr, Beast, TEXT("EMR_A09"), Workshop));
		Tick(120);
		TestTrue(Case + TEXT(" loaded"), !M.Registry->Find(Workshop) && M.Lines->Reserved(Emr) == 1);
		TArray<int64> Hits;
		auto Travel = [&](FVector Goal)
		{
			TestTrue(Case + TEXT(" move"), M.Issue(Emr, Beast, NAME_None, 0, Goal));
			for (int32 I = 0; I < 450 && M.Registry->Find(Beast) && !M.Router->GetQueue(Beast).IsEmpty(); ++I)
			{
				const int32 HP = Carrier->GetHealth();
				M.Nav->Step();
				if (!M.Registry->Find(Beast) || Carrier->GetHealth() < HP)
				{
					Hits.Add(M.State->Step());
				}
			}
			TestTrue(Case + TEXT(" route resolved"), !M.Registry->Find(Beast) || Carrier->GetActorLocation().Equals(Goal, 1.));
		};
		if (bDetour)
		{
			Travel(Point(0, -2000));
		}
		Travel(Point(3000));
		const int32 Damage = Initial - (M.Registry->Find(Beast) ? Carrier->GetHealth() : 0);
		const int32 ExpectedHits = bDetour ? 0 : (bPowered ? 5 : 4);
		TestEqual(Case + TEXT(" hits"), Hits.Num(), ExpectedHits);
		TestEqual(Case + TEXT(" heavy armor"), Damage, ExpectedHits * 12);
		for (int32 I = 1; I < Hits.Num(); ++I)
		{
			TestEqual(Case + TEXT(" reload"), Hits[I] - Hits[I - 1], bPowered ? 16LL : 20LL);
		}
		const int64 Arrival = M.State->Step();
		const int32 GridCost = GridBalance - GridWallet->GetBalance();
		TestEqual(Case + TEXT(" supply cost"), GridCost, 0);
		TestEqual(Case + TEXT(" no transit charge"), Balance - Wallet->GetBalance(), 50);
		const bool bLost = ExpectedHits * 12 >= Initial;
		TestEqual(Case + TEXT(" intercepted"), !M.Registry->Find(Beast), bLost);
		TestEqual(Case + TEXT(" route timing"), Arrival, bLost ? 377LL : (bDetour ? 588LL : 519LL));
		const FIntPoint Cell = FRealmPlacement::Snap(Point(3700) + FVector(100,0,0));
		if (M.Registry->Find(Beast))
		{
			TestTrue(Case + TEXT(" deploy"), M.Issue(Emr, Beast, TEXT("EMR_A09"), 0, FRealmPlacement::Center(Cell)));
			Tick(120);
			TestTrue(Case + TEXT(" original workshop"), M.Registry->Find(Workshop) == Shop
				&& Shop->GetActorLocation().Equals(FRealmPlacement::FootprintCenter(Cell, {4,3})));
			TestEqual(Case + TEXT(" no deploy charge"), Balance - Wallet->GetBalance(), 50);
			Tick(60);
		}
		else
		{
			TestFalse(Case + TEXT(" lost cargo"), IsValid(Shop));
		}
		TestEqual(Case + TEXT(" archer"), M.Site(Emr, TEXT("EMR_U03")) != 0, !bLost);
		TestTrue(Case + TEXT(" released"), M.Lines->Reserved(Emr) == 0 && M.Lines->GetJobs(Workshop).IsEmpty());
		const int32 Paid = Balance - Wallet->GetBalance();
		TestEqual(Case + TEXT(" no refund or duplicate payment"), Paid, bLost ? 50 : 100);
		TestEqual(Case + TEXT(" FED core"), M.CoreLoss(Fed), 0);
		TestEqual(Case + TEXT(" EMR core"), M.CoreLoss(Emr), 0);
		AddInfo(FString::Printf(TEXT("%s FED_A16@0 %u->%u cost=0/%d EMR_A09@60 %u->%u shots=%d first=%lld loss=%d ")
			TEXT("endTravel=%lld deployed=%d cell=%d,%d EMR_U03=%d/%d cores=%d,%d"),
			*Case, bPowered ? Station : 0u, Tower, GridCost, Beast, Workshop, Hits.Num(), Hits.IsEmpty() ? 0LL : Hits[0],
			Damage, Arrival, !!M.Registry->Find(Workshop), Cell.X, Cell.Y, bLost ? 50 : 100, Paid, M.CoreLoss(Fed), M.CoreLoss(Emr)));
	};
	for (uint8 Fed = 0; Fed < 2; ++Fed)
	{
		Run(Fed, true, false, 893);
		Run(Fed, false, false, 60);
		Run(Fed, true, false, 60);
		Run(Fed, true, true, 60);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFederationNightTest, "GardenOfRealms.Matchups.FederationNight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmFederationNightTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Run = [&](uint8 Fed, bool bClear)
	{
		const uint8 Night = 1 - Fed;
		FMatchup M(Data, Fed ? TEXT("NGT") : TEXT("FED"), Fed ? TEXT("FED") : TEXT("NGT"));
		const FString Case = FString::Printf(TEXT("FED%d clear=%d"), Fed, bClear);
		const double D = Fed ? -1. : 1.;
		auto Point = [D](double X) { return FVector(7000 + D * X, 8000, 0); };
		const uint32 Tower = M.Site(Night, TEXT("NGT_B04"));
		M.Registry->Find(Tower)->SetActorLocation(Point(3600));
		auto* Miner = CastChecked<ARealmUnit>(M.Registry->Find(M.Harvest->GetWorkers(Fed)[0]));
		Miner->SetActorLocation(Point(-1500));
		const uint32 Worker = Miner->GetEntityId();
		const uint32 Gun = M.Spawn(Fed, TEXT("FED_U08"), Point(0))->GetEntityId();
		const uint32 Raider = M.Spawn(Night, TEXT("NGT_U03"), Point(-2300))->GetEntityId();
		const uint32 Dead = M.Spawn(Night, TEXT("NGT_U03"), Point(2600))->GetEntityId();
		// Neither weapon may fire before the choice. The lamp needs an allied spotter.
		TestTrue(Case + TEXT(" hold gun"), M.Issue(Fed, Gun, NAME_None, 0, Point(-500)));
		TestTrue(Case + TEXT(" hold raider"), M.Issue(Night, Raider, NAME_None, 0, Point(-1700)));
		TestTrue(Case + TEXT(" prior casualty"), M.Combat->ScheduleImpact(Fed, Dead, 999, 1));
		M.Advance(1);
		const uint32 Lamp = M.Site(Night, TEXT("SoulLamp"));
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Refresh(M.State->Step(), M.Nav->RoadLayers());
		if (!TestTrue(Case + TEXT(" distant lamp"), Lamp && !Fog->CanObserve(Fed, Lamp)))
		{
			return;
		}
		M.Spawn(Fed, TEXT("FED_U02"), Point(1900));
		Fog->Refresh(M.State->Step(), M.Nav->RoadLayers());
		TestTrue(Case + TEXT(" both targets visible"), Fog->CanObserve(Fed, Lamp) && Fog->CanObserve(Fed, Raider));
		auto Attack = [&](uint8 Seat, uint32 Source, uint32 Target)
		{
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Attack;
			Order.Sequence = ++M.Sequence[Seat];
			Order.UnitIds = {Source};
			Order.TargetEntityId = Target;
			return M.Router->Submit(Seat, Order) == ERealmOrderResult::Accepted;
		};
		TestTrue(Case + TEXT(" raid"), Attack(Night, Raider, Worker));
		TestTrue(Case + TEXT(" first priority"), Attack(Fed, Gun, bClear ? Lamp : Raider));
		M.Advance(1);
		TestEqual(Case + TEXT(" lamp remains"), !!M.Registry->Find(Lamp), !bClear);
		TestEqual(Case + TEXT(" raider remains"), !!M.Registry->Find(Raider), bClear);
		TestEqual(Case + TEXT(" simultaneous first hit"), Miner->GetHealth(), 327);
		TestTrue(Case + TEXT(" switch priority"), Attack(Fed, Gun, bClear ? Raider : Lamp));
		M.Advance(37);
		TestTrue(Case + TEXT(" no early recovery"), M.Civ->Souls.Stored(Night).IsEmpty());
		M.Advance(1);
		const auto Entries = M.Civ->Souls.Stored(Night);
		TestTrue(Case + TEXT(" original death only"), bClear ? Entries.IsEmpty()
			: Entries.Num() == 1 && Entries[0].DeathId == Dead);
		TestNull(Case + TEXT(" original lamp gone"), M.Registry->Find(Lamp));
		M.Advance(45);
		TestEqual(Case + TEXT(" before reload"), !!M.Registry->Find(Raider), bClear);
		M.Advance(1);
		TestNull(Case + TEXT(" raider stopped"), M.Registry->Find(Raider));
		const int32 Loss = Miner->GetMaxHealth() - Miner->GetHealth();
		TestEqual(Case + TEXT(" miner damage"), Loss, bClear ? 65 : 13);
		auto* Wallet = M.Harvest->GetEconomy(Night);
		const int32 Balance = Wallet->GetBalance();
		TestEqual(Case + TEXT(" reform eligibility"), M.Issue(Night, Tower, TEXT("NGT_A16"), Dead), !bClear);
		// Six seconds at 75 percent rounds up to five whole seconds.
		M.Advance(99);
		TestEqual(Case + TEXT(" no early recruit"), M.Site(Night, TEXT("NGT_U03")), 0u);
		TestEqual(Case + TEXT(" penultimate payment"), Balance - Wallet->GetBalance(), bClear ? 0 : 53);
		M.Advance(1);
		const int32 Paid = Balance - Wallet->GetBalance();
		TestEqual(Case + TEXT(" reform payment"), Paid, bClear ? 0 : 54);
		TestEqual(Case + TEXT(" reformed soldier"), M.Site(Night, TEXT("NGT_U03")) != 0, !bClear);
		TestEqual(Case + TEXT(" FED core"), M.CoreLoss(Fed), 0);
		TestEqual(Case + TEXT(" NGT core"), M.CoreLoss(Night), 0);
		AddInfo(FString::Printf(TEXT("%s gun=%u priorities=%u,%u raid=%u->%u minerLoss=%d lamp=%u stored@40=%d ")
			TEXT("NGT_A16@86 %u->%u cost=%d/%d cores=%d,%d"), *Case, Gun, bClear ? Lamp : Raider, bClear ? Raider : Lamp,
			Raider, Worker, Loss, Lamp, Entries.Num(), Tower, Dead, bClear ? 0 : 54, Paid, M.CoreLoss(Fed), M.CoreLoss(Night)));
	};
	for (uint8 Fed = 0; Fed < 2; ++Fed)
	{
		Run(Fed, true);
		Run(Fed, false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneTaixuTest, "GardenOfRealms.Matchups.ArcaneTaixu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneTaixuTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Run = [&](uint8 Arc, bool bDefense, bool bSpread)
	{
		const uint8 Tai = 1 - Arc;
		FMatchup M(Data, Arc ? TEXT("TAI") : TEXT("ARC"), Arc ? TEXT("ARC") : TEXT("TAI"));
		const FString Case = FString::Printf(TEXT("ARC%d defense=%d spread=%d"), Arc, bDefense, bSpread);
		const double D = Arc ? 1. : -1.;
		const FVector Center(7000,8000,0);
		const uint32 Anchor = M.Site(Tai, TEXT("TAI_B04"));
		M.Registry->Find(Anchor)->SetActorLocation(Center - FVector(600 * D,0,0));
		auto* Mage = M.Spawn(Arc, TEXT("ARC_U08"), Center + FVector(1000 * D,0,0));
		const uint32 Fire = Mage->GetEntityId();
		const FVector Hold = Center + FVector(0,3000,0);
		TestTrue(Case + TEXT(" hold mage"), M.Issue(Arc, Fire, NAME_None, 0, Hold));
		TArray<ARealmUnit*> Students;
		for (int32 I : {0, -1, 1})
		{
			auto* Student = M.Spawn(Tai, TEXT("TAI_U03"), Center + FVector(0,I * (bSpread ? 750. : 300.),0));
			Students.Add(Student);
			TestTrue(Case + TEXT(" hold student"), M.Issue(Tai, Student->GetEntityId(), NAME_None, 0, Hold));
		}
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Refresh(0, M.Nav->RoadLayers());
		const int32 Balance = M.Harvest->GetEconomy(Tai)->GetBalance();
		TestTrue(Case + TEXT(" sword"), M.Issue(Tai, Anchor, TEXT("TAI_A16")));
		if (bDefense)
		{
			TestTrue(Case + TEXT(" defense"), M.Issue(Tai, Anchor, TEXT("TAI_A16")));
		}
		for (auto* Student : Students)
		{
			const uint32 Id = Student->GetEntityId();
			TestTrue(Case + TEXT(" all three in formation"), bDefense ? M.Civ->Cultivation.Reduction(Id) > 0.
				: M.Civ->Cultivation.InSwordFormation(Id));
		}
		TestEqual(Case + TEXT(" free formation"), M.Harvest->GetEconomy(Tai)->GetBalance(), Balance);
		const int32 Energy = M.Civ->Elements.Energy(Arc);
		TestTrue(Case + TEXT(" fire"), M.Issue(Arc, Fire, TEXT("ARC_A08"), 0, Center));
		const int32 Paid = Energy - M.Civ->Elements.Energy(Arc);
		TestEqual(Case + TEXT(" fire cost"), Paid, 0);
		// Allow one countershot, then hold movement pending to isolate the six burns.
		const uint32 First = Students[0]->GetEntityId();
		FRealmOrder Attack;
		Attack.Sequence = ++M.Sequence[Tai];
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.UnitIds = {First};
		Attack.TargetEntityId = Fire;
		TestTrue(Case + TEXT(" counter"), M.Router->Submit(Tai, Attack) == ERealmOrderResult::Accepted);
		M.Advance(1);
		const int32 Counter = Mage->GetMaxHealth() - Mage->GetHealth();
		TestEqual(Case + TEXT(" counter damage"), Counter, bDefense ? 16 : 18);
		TestTrue(Case + TEXT(" hold again"), M.Issue(Tai, First, NAME_None, 0, Hold));
		M.Advance(18);
		TestEqual(Case + TEXT(" no early damage"), Students[0]->GetHealth(), 155);
		for (int32 Pulse = 1; Pulse <= 6; ++Pulse)
		{
			M.Advance(Pulse == 1 ? 1 : 20);
			for (int32 I = 0; I < Students.Num(); ++I)
			{
				const int32 Damage = (bSpread && I > 0) ? 0 : Pulse * (bDefense ? 21 : 25);
				TestEqual(Case + FString::Printf(TEXT(" pulse %d student %d"), Pulse, I), Students[I]->GetHealth(), 155 - Damage);
			}
		}
		TestTrue(Case + TEXT(" fire expired"), M.Civ->Elements.Zones().IsEmpty());
		TestEqual(Case + TEXT(" ARC core"), M.CoreLoss(Arc), 0);
		TestEqual(Case + TEXT(" TAI core"), M.CoreLoss(Tai), 0);
		AddInfo(FString::Printf(TEXT("%s TAI_A16@0 anchor=%u cost=0/0 counter=%d ARC_A08@0 caster=%u cost=0/%d ")
			TEXT("hp@120 %u=%d %u=%d %u=%d cores=%d,%d"), *Case, Anchor, Counter, Fire, Paid,
			First, Students[0]->GetHealth(), Students[1]->GetEntityId(), Students[1]->GetHealth(),
			Students[2]->GetEntityId(), Students[2]->GetHealth(), M.CoreLoss(Arc), M.CoreLoss(Tai)));
	};
	for (uint8 Arc = 0; Arc < 2; ++Arc)
	{
		for (bool bDefense : {false, true})
		{
			Run(Arc, bDefense, false);
			Run(Arc, bDefense, true);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneEmeraldTest, "GardenOfRealms.Matchups.ArcaneEmerald",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneEmeraldTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Run = [&](uint8 Arc, bool bFreeze, bool bBypass)
	{
		const uint8 Emr = 1 - Arc;
		FMatchup M(Data, Arc ? TEXT("EMR") : TEXT("ARC"), Arc ? TEXT("ARC") : TEXT("EMR"));
		M.Nav->CombatPhase.AddUObject(M.Combat, &URealmCombatComponent::ResolveStep);
		const FString Case = FString::Printf(TEXT("ARC%d frozen=%d bypass=%d"), Arc, bFreeze, bBypass);
		const double D = Arc ? 1. : -1.;
		auto Point = [D](double X, double Y = 0.) { return FVector(7000 + D * X, 8000 + Y, 0); };
		auto Tick = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Nav->Step();
			}
		};
		Tick(360);
		auto* Shop = M.World->SpawnActor<ARealmBuilding>(Point(-3700), FRotator::ZeroRotator);
		const uint32 Id = Shop->Initialize(Emr, TEXT("EMR_B03"));
		Shop->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("EMR_B03")).Health);
		auto* Carrier = M.Spawn(Emr, TEXT("EMR_U09"), Point(-3000));
		const uint32 Beast = Carrier->GetEntityId();
		const int32 Balance = M.Harvest->GetEconomy(Emr)->GetBalance();
		TestTrue(Case + TEXT(" train"), M.Lines->Queue(Emr, Id, TEXT("EMR_U03")) != 0);
		Tick(60);
		TestTrue(Case + TEXT(" pack"), M.Issue(Emr, Beast, TEXT("EMR_A09"), Id));
		Tick(120);
		TestNull(Case + TEXT(" workshop in transit"), M.Registry->Find(Id));
		TestTrue(Case + TEXT(" move"), M.Issue(Emr, Beast, NAME_None, 0, bBypass ? Point(0,-1100) : Point(3000)));
		Tick(120);
		const uint32 Rain = M.Spawn(Arc, TEXT("ARC_U03"), Point(-200,1000))->GetEntityId();
		const uint32 Frost = M.Spawn(Arc, TEXT("ARC_U04"), Point(200,1000))->GetEntityId();
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Refresh(M.State->Step(), M.Nav->RoadLayers());
		auto& Field = M.Civ->Elements;
		const int32 Start = Field.Energy(Arc);
		if (bFreeze)
		{
			TestTrue(Case + TEXT(" rain"), M.Issue(Arc, Rain, TEXT("ARC_A03"), 0, Point(0)));
		}
		const int32 RainPaid = Start - Field.Energy(Arc);
		TestEqual(Case + TEXT(" rain cost"), RainPaid, bFreeze ? 4 : 0);
		TestTrue(Case + TEXT(" frost"), M.Issue(Arc, Frost, TEXT("ARC_A04"), 0, Point(0)));
		const int32 FrostPaid = Start - RainPaid - Field.Energy(Arc);
		TestEqual(Case + TEXT(" frost cost"), FrostPaid, 5);
		// Withdraw both casters so the carrier crosses only the ground effect.
		TestTrue(Case + TEXT(" withdraw rain"), M.Issue(Arc, Rain, NAME_None, 0, Point(-200,5000)));
		TestTrue(Case + TEXT(" withdraw frost"), M.Issue(Arc, Frost, NAME_None, 0, Point(200,5000)));
		int32 Slowed = 0;
		bool bTurn = bBypass;
		while (M.State->Step() < 1000)
		{
			if (M.Router->GetQueue(Beast).IsEmpty())
			{
				if (!bTurn)
				{
					break;
				}
				bTurn = false;
				TestTrue(Case + TEXT(" turn"), M.Issue(Emr, Beast, NAME_None, 0, Point(3000)));
			}
			const double Rate = Field.MovementRate(*Carrier);
			if (Rate < 1.)
			{
				++Slowed;
				TestTrue(Case + TEXT(" slow strength"), FMath::IsNearlyEqual(Rate, bFreeze ? .65 : .85));
			}
			M.Nav->Step();
		}
		const int32 Arrival = int32(M.State->Step());
		TestTrue(Case + TEXT(" arrive"), Carrier->GetActorLocation().Equals(Point(3000), 1.));
		TestTrue(Case + TEXT(" exposure"), bBypass ? Slowed == 0 : Slowed > 0);
		TestEqual(Case + TEXT(" no direct hits"), Carrier->GetHealth(), 893);
		TestEqual(Case + TEXT(" paused"), Balance - M.Harvest->GetEconomy(Emr)->GetBalance(), 50);
		const FIntPoint Cell = FRealmPlacement::Snap(Point(3700) + FVector(100,0,0));
		TestTrue(Case + TEXT(" deploy"), M.Issue(Emr, Beast, TEXT("EMR_A09"), 0, FRealmPlacement::Center(Cell)));
		Tick(120);
		TestTrue(Case + TEXT(" same workshop"), M.Registry->Find(Id) == Shop
			&& Shop->GetActorLocation().Equals(FRealmPlacement::FootprintCenter(Cell, {4,3})));
		Tick(59);
		TestEqual(Case + TEXT(" no early archer"), M.Site(Emr, TEXT("EMR_U03")), 0u);
		Tick(1);
		TestTrue(Case + TEXT(" delivered archer"), M.Site(Emr, TEXT("EMR_U03")) != 0);
		const int32 Paid = Balance - M.Harvest->GetEconomy(Emr)->GetBalance();
		TestEqual(Case + TEXT(" recruitment cost"), Paid, 100);
		TestEqual(Case + TEXT(" ARC core"), M.CoreLoss(Arc), 0);
		TestEqual(Case + TEXT(" EMR core"), M.CoreLoss(Emr), 0);
		AddInfo(FString::Printf(TEXT("%s EMR_A09@420 %u->%u deploy@%d cell=%d,%d ARC_A03@660 %u cost=%d/%d ")
			TEXT("ARC_A04@660 %u cost=5/%d exposure=%d archer@%lld cost=100/%d cores=%d,%d"), *Case, Beast, Id,
			Arrival, Cell.X, Cell.Y, bFreeze ? Rain : 0u, bFreeze ? 4 : 0, RainPaid, Frost, FrostPaid, Slowed,
			M.State->Step(), Paid, M.CoreLoss(Arc), M.CoreLoss(Emr)));
		return Arrival;
	};
	for (uint8 Arc = 0; Arc < 2; ++Arc)
	{
		const int32 Dry = Run(Arc, false, false);
		const int32 Frozen = Run(Arc, true, false);
		const int32 Bypass = Run(Arc, true, true);
		TestTrue(TEXT("Ice delays deployment more than dry frost or detouring"), Frozen > Dry && Frozen > Bypass);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneNightTest, "GardenOfRealms.Matchups.ArcaneNight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneNightTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Run = [&](uint8 Arc, bool bFull, bool bSecondCaster)
	{
		const uint8 Night = 1 - Arc;
		FMatchup M(Data, Arc ? TEXT("NGT") : TEXT("ARC"), Arc ? TEXT("ARC") : TEXT("NGT"));
		const FString Case = FString::Printf(TEXT("ARC%d full=%d second=%d"), Arc, bFull, bSecondCaster);
		const double D = Arc ? 1. : -1.;
		const FVector Center(7000,8000,0);
		const FVector A = Center + FVector(0,-600,0);
		const FVector B = Center + FVector(0,600,0);
		const uint32 Tower = M.Site(Night, TEXT("NGT_B04"));
		M.Registry->Find(Tower)->SetActorLocation(Center - FVector(900 * D,0,0));
		const int32 Base = bFull ? 1800 : 0;
		M.Advance(Base);
		auto Hold = [&](uint8 Seat, FName Kind, FVector At)
		{
			const uint32 Id = M.Spawn(Seat, Kind, At)->GetEntityId();
			TestTrue(Case + TEXT(" hold"), M.Issue(Seat, Id, NAME_None, 0, Center + FVector(0,3000,0)));
			return Id;
		};
		const uint32 Fire = Hold(Arc, TEXT("ARC_U08"), Center + FVector(900 * D,-200,0));
		const uint32 Reserve = bSecondCaster ? Hold(Arc, TEXT("ARC_U08"), Center + FVector(900 * D,200,0)) : 0u;
		const uint32 Bolt = Hold(Arc, TEXT("ARC_U05"), Center + FVector(1100 * D,0,0));
		const uint32 First = Hold(Night, TEXT("NGT_U03"), A);
		const uint32 Other = Hold(Night, TEXT("NGT_U03"), B);
		const uint32 Later = Hold(Night, TEXT("NGT_U03"), A + FVector(220 * D,0,0));
		TestTrue(Case + TEXT(" two deaths then one"), M.Combat->ScheduleImpact(Arc, First, 999, Base + 1)
			&& M.Combat->ScheduleImpact(Arc, Other, 999, Base + 1) && M.Combat->ScheduleImpact(Arc, Later, 999, Base + 25));
		M.Advance(1);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Refresh(M.State->Step(), M.Nav->RoadLayers());
		auto LampOf = [&](uint32 Death)
		{
			for (uint32 Id : M.Registry->OwnedIds(Night))
			{
				const auto* Lamp = Cast<ARealmSoulLamp>(M.Registry->Find(Id));
				if (Lamp && Lamp->DeathId == Death)
				{
					return Id;
				}
			}
			return 0u;
		};
		const uint32 Left = LampOf(First);
		const uint32 Right = LampOf(Other);
		if (!TestTrue(Case + TEXT(" visible lamps"), Left && Right && Fog->CanObserve(Arc, Left) && Fog->CanObserve(Arc, Right)))
		{
			return;
		}
		const auto& Field = M.Civ->Elements;
		const int32 Energy = Field.Energy(Arc);
		TestEqual(Case + TEXT(" starting elements"), Energy, bFull ? 30 : 0);
		if (bFull)
		{
			TestFalse(Case + TEXT(" lamp is not a unit"), M.Issue(Arc, Bolt, TEXT("ARC_A05"), Left));
			TestEqual(Case + TEXT(" rejection preserves cooldown"), Field.Cooldown(Bolt), 0);
		}
		TestTrue(Case + TEXT(" cover first lamp"), M.Issue(Arc, Fire, TEXT("ARC_A08"), 0, A));
		TestFalse(Case + TEXT(" same mage cannot cover both"), M.Issue(Arc, Fire, TEXT("ARC_A08"), 0, B));
		if (bSecondCaster)
		{
			TestTrue(Case + TEXT(" another mage can"), M.Issue(Arc, Reserve, TEXT("ARC_A08"), 0, B));
		}
		const int32 Paid = Energy - Field.Energy(Arc);
		TestEqual(Case + TEXT(" no element cost"), Paid, 0);
		TestEqual(Case + TEXT(" fire cooldown"), Field.Cooldown(Fire), 520);
		M.Advance(19);
		TestTrue(Case + TEXT(" before burn"), LampOf(First) == Left && LampOf(Other) == Right);
		M.Advance(1);
		TestEqual(Case + TEXT(" first burned"), LampOf(First), 0u);
		TestEqual(Case + TEXT(" second area"), LampOf(Other), bSecondCaster ? 0u : Right);
		M.Advance(4);
		const uint32 Third = LampOf(Later);
		TestTrue(Case + TEXT(" second wave lamp"), Third != 0);
		M.Advance(15);
		const auto Stored = M.Civ->Souls.Stored(Night);
		const uint32 Recovered = bSecondCaster ? Later : Other;
		TestTrue(Case + TEXT(" recovery beats next pulse"), Stored.Num() == 1 && Stored[0].DeathId == Recovered);
		TestEqual(Case + TEXT(" later lamp at recovery"), LampOf(Later), bSecondCaster ? 0u : Third);
		M.Advance(1);
		TestEqual(Case + TEXT(" no later lamp after second pulse"), LampOf(Later), 0u);
		M.Advance(39);
		TestEqual(Case + TEXT(" no double recovery"), M.Civ->Souls.Stored(Night).Num(), 1);
		TestEqual(Case + TEXT(" ARC core"), M.CoreLoss(Arc), 0);
		TestEqual(Case + TEXT(" NGT core"), M.CoreLoss(Night), 0);
		AddInfo(FString::Printf(TEXT("%s ARC_A08@%d sources=%u,%u energy=%d cost=0/%d ARC_A05=%u lamps=%u,%u,%u ")
			TEXT("deaths=%u,%u,%u tower=%u recovered@%d=%u cores=%d,%d"), *Case, Base + 1, Fire, Reserve, Energy,
			Paid, bFull ? Bolt : 0u, Left, Right, Third, First, Other, Later, Tower, Base + 40,
			Stored.IsEmpty() ? 0u : Stored[0].DeathId, M.CoreLoss(Arc), M.CoreLoss(Night)));
	};
	for (uint8 Arc = 0; Arc < 2; ++Arc)
	{
		for (bool bFull : {false, true})
		{
			Run(Arc, bFull, false);
			Run(Arc, bFull, true);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuEmeraldTest, "GardenOfRealms.Matchups.TaixuEmerald",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuEmeraldTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Run = [&](uint8 Tai, bool bPrepared)
	{
		const uint8 Emr = 1 - Tai;
		FMatchup M(Data, Tai ? TEXT("EMR") : TEXT("TAI"), Tai ? TEXT("TAI") : TEXT("EMR"));
		const FString Case = FString::Printf(TEXT("TAI%d prepared=%d"), Tai, bPrepared);
		M.Nav->CombatPhase.AddUObject(M.Combat, &URealmCombatComponent::ResolveStep);
		auto Until = [&](int64 Step)
		{
			while (M.State->Step() < Step && !M.State->IsFinished())
			{
				M.Nav->Step();
			}
		};
		const double D = Tai ? 1. : -1.;
		auto Point = [D](double X, double Y = 0.) { return FVector(7000 + D * X, 8000 + Y, 0); };
		const uint32 Anchor = M.Site(Tai, TEXT("TAI_B04"));
		M.Registry->Find(Anchor)->SetActorLocation(Point(4000));
		const uint32 Student = M.Spawn(Tai, TEXT("TAI_U03"), Point(3400))->GetEntityId();
		auto* Worker = CastChecked<ARealmUnit>(M.Registry->Find(M.Harvest->GetWorkers(Tai)[0]));
		Worker->SetActorLocation(Point(3000,550));
		const int32 Pack = bPrepared ? 9880 : 10000;
		Until(Pack - 60);
		auto* Shop = M.World->SpawnActor<ARealmBuilding>(Point(-2200), FRotator::ZeroRotator);
		const uint32 Id = Shop->Initialize(Emr, TEXT("EMR_B03"));
		Shop->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("EMR_B03")).Health);
		auto* Carrier = M.Spawn(Emr, TEXT("EMR_U09"), Point(-1500));
		const uint32 Beast = Carrier->GetEntityId();
		auto* Wallet = M.Harvest->GetEconomy(Emr);
		const int32 Balance = Wallet->GetBalance();
		TestTrue(Case + TEXT(" archer"), M.Lines->Queue(Emr, Id, TEXT("EMR_U03")) != 0);
		Until(Pack);
		TestTrue(Case + TEXT(" pack"), M.Issue(Emr, Beast, TEXT("EMR_A09"), Id));
		Until(10000);
		auto& Training = M.Civ->Cultivation;
		const int32 Points = Training.Points(Student);
		TestEqual(Case + TEXT(" ready"), Points, 100);
		TestTrue(Case + TEXT(" retreat"), M.Issue(Tai, Student, TEXT("TAI_A16"), Anchor));
		Until(Pack + 120);
		TestTrue(Case + TEXT(" transfer"), M.Issue(Emr, Beast, NAME_None, 0, Point(1500)));
		Until(Pack + 290);
		TestTrue(Case + TEXT(" arrived"), Carrier->GetActorLocation().Equals(Point(1500), 1.));
		TestEqual(Case + TEXT(" paused payment"), Balance - Wallet->GetBalance(), 50);
		const FIntPoint Cell = FRealmPlacement::Snap(Point(2100) + FVector(100,0,0));
		TestTrue(Case + TEXT(" deploy"), M.Issue(Emr, Beast, TEXT("EMR_A09"), 0, FRealmPlacement::Center(Cell)));
		if (bPrepared)
		{
			Until(10349);
			TestEqual(Case + TEXT(" no early recruit"), M.Site(Emr, TEXT("EMR_U03")), 0u);
			// Production precedes combat, so the archer can fire on its deployment step.
			for (int32 Shot = 0; Shot < 3; ++Shot)
			{
				Until(10349 + Shot * 20);
				TestEqual(Case + TEXT(" before shot"), Worker->GetHealth(), 340 - 13 * Shot);
				M.Nav->Step();
				TestTrue(Case + TEXT(" archer present"), M.Site(Emr, TEXT("EMR_U03")) != 0);
				TestEqual(Case + TEXT(" after shot"), Worker->GetHealth(), 340 - 13 * (Shot + 1));
			}
		}
		Until(10399);
		const uint32 Archer = M.Site(Emr, TEXT("EMR_U03"));
		const int32 Loss = Worker->GetMaxHealth() - Worker->GetHealth();
		TestTrue(Case + TEXT(" still training"), Training.Retreating(Student));
		TestEqual(Case + TEXT(" front established"), Archer != 0, bPrepared);
		TestEqual(Case + TEXT(" worker hit before breakthrough"), Loss, bPrepared ? 39 : 0);
		Until(10400);
		const int32 Spent = Points - Training.Points(Student);
		TestEqual(Case + TEXT(" cultivation paid"), Spent, 100);
		TestEqual(Case + TEXT(" breakthrough"), int32(Training.Rank(Student)), 1);
		if (!bPrepared)
		{
			Until(10469);
			TestEqual(Case + TEXT(" late order still training"), M.Site(Emr, TEXT("EMR_U03")), 0u);
			Until(10470);
		}
		const int32 Paid = Balance - Wallet->GetBalance();
		TestEqual(Case + TEXT(" one payment"), Paid, 100);
		TestTrue(Case + TEXT(" original workshop and archer"), M.Registry->Find(Id) == Shop && M.Site(Emr, TEXT("EMR_U03")) != 0);
		TestEqual(Case + TEXT(" TAI core"), M.CoreLoss(Tai), 0);
		TestEqual(Case + TEXT(" EMR core"), M.CoreLoss(Emr), 0);
		AddInfo(FString::Printf(TEXT("%s TAI_A16@10000 %u->%u cost=100/%d EMR_A09@%d %u->%u deploy@%d cell=%d,%d ")
			TEXT("archer=%u cost=100/%d worker=%u loss@10399=%d cores=%d,%d"), *Case, Student, Anchor, Spent,
			Pack, Beast, Id, Pack + 290, Cell.X, Cell.Y, M.Site(Emr, TEXT("EMR_U03")), Paid, Worker->GetEntityId(),
			Loss, M.CoreLoss(Tai), M.CoreLoss(Emr)));
	};
	for (uint8 Tai = 0; Tai < 2; ++Tai)
	{
		Run(Tai, true);
		Run(Tai, false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuNightTest, "GardenOfRealms.Matchups.TaixuNight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuNightTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Run = [&](uint8 Tai, bool bRecover)
	{
		const uint8 Night = 1 - Tai;
		FMatchup M(Data, Tai ? TEXT("NGT") : TEXT("TAI"), Tai ? TEXT("TAI") : TEXT("NGT"));
		const FString Case = FString::Printf(TEXT("TAI%d recover=%d"), Tai, bRecover);
		const uint32 Anchor = M.Site(Tai, TEXT("TAI_B04"));
		const uint32 Tower = M.Site(Night, TEXT("NGT_B04"));
		const uint32 Hall = M.Site(Tai, TEXT("TAI_B07"));
		const uint32 Stable = M.Site(Night, TEXT("NGT_B07"));
		const uint32 Elite = M.Spawn(Tai, TEXT("TAI_U06"), M.Registry->Find(Anchor)->GetActorLocation() + FVector(0,800,0))->GetEntityId();
		const FVector Grave = M.Registry->Find(Tower)->GetActorLocation() + FVector(0,bRecover ? 900 : 1900,0);
		const uint32 Knight = M.Spawn(Night, TEXT("NGT_U06"), Grave)->GetEntityId();
		TestTrue(Case + TEXT(" second age"), M.Lines->Queue(Tai, M.Site(Tai, TEXT("TAI_B06")), TEXT("Age2"))
			&& M.Lines->Queue(Night, M.Site(Night, TEXT("NGT_B06")), TEXT("Age2")));
		M.Advance(10000);
		auto& Training = M.Civ->Cultivation;
		const int32 Points = Training.Points(Elite);
		TestTrue(Case + TEXT(" retreat"), M.Issue(Tai, Elite, TEXT("TAI_A16"), Anchor));
		M.Advance(400);
		const int32 Spent = Points - Training.Points(Elite);
		TestEqual(Case + TEXT(" rank cost"), Spent, 100);
		const int32 EliteHP = CastChecked<ARealmUnit>(M.Registry->Find(Elite))->GetMaxHealth();
		TestEqual(Case + TEXT(" veteran"), EliteHP, 784);
		TestTrue(Case + TEXT(" simultaneous losses"), M.Combat->ScheduleImpact(Night, Elite, 999, 10401)
			&& M.Combat->ScheduleImpact(Tai, Knight, 999, 10401));
		M.Advance(1);
		const uint32 Lamp = M.Site(Night, TEXT("SoulLamp"));
		TestTrue(Case + TEXT(" one lamp"), Lamp && !M.Site(Tai, TEXT("SoulLamp")) && !M.Registry->Find(Elite) && !M.Registry->Find(Knight));
		auto* TaiWallet = M.Harvest->GetEconomy(Tai);
		auto* NightWallet = M.Harvest->GetEconomy(Night);
		const int32 TaiStart = TaiWallet->GetBalance();
		const int32 NightStart = NightWallet->GetBalance();
		TestTrue(Case + TEXT(" replace disciple"), M.Lines->Queue(Tai, Hall, TEXT("TAI_U06")) != 0);
		if (!bRecover)
		{
			TestTrue(Case + TEXT(" replace knight"), M.Lines->Queue(Night, Stable, TEXT("NGT_U06")) != 0);
		}
		M.Advance(39);
		TestEqual(Case + TEXT(" tower collection"), M.Issue(Night, Tower, TEXT("NGT_A16"), Knight), bRecover);
		M.Advance(299);
		TestEqual(Case + TEXT(" no early knight"), M.Site(Night, TEXT("NGT_U06")), 0u);
		M.Advance(1);
		TestEqual(Case + TEXT(" reformed at 10740"), M.Site(Night, TEXT("NGT_U06")) != 0, bRecover);
		M.Advance(60);
		TestEqual(Case + TEXT(" no early disciple"), M.Site(Tai, TEXT("TAI_U06")), 0u);
		TestEqual(Case + TEXT(" before normal recruitment"), M.Site(Night, TEXT("NGT_U06")) != 0, bRecover);
		M.Advance(1);
		const uint32 NewElite = M.Site(Tai, TEXT("TAI_U06"));
		const uint32 NewKnight = M.Site(Night, TEXT("NGT_U06"));
		if (!TestTrue(Case + TEXT(" both replaced"), NewElite && NewKnight))
		{
			return;
		}
		TestEqual(Case + TEXT(" new disciple base health"), CastChecked<ARealmUnit>(M.Registry->Find(NewElite))->GetMaxHealth(), 713);
		TestEqual(Case + TEXT(" rank not inherited"), int32(Training.Rank(NewElite)), 0);
		const int32 TaiPaid = TaiStart - TaiWallet->GetBalance();
		const int32 NightPaid = NightStart - NightWallet->GetBalance();
		TestEqual(Case + TEXT(" disciple price"), TaiPaid, 515);
		TestEqual(Case + TEXT(" knight price"), NightPaid, bRecover ? 255 : 425);
		TestEqual(Case + TEXT(" TAI core"), M.CoreLoss(Tai), 0);
		TestEqual(Case + TEXT(" NGT core"), M.CoreLoss(Night), 0);
		AddInfo(FString::Printf(TEXT("%s TAI_A16@10000 %u->%u cost=100/%d veteranHP=%d lamp=%u NGT_A16@10440 %u->%u ")
			TEXT("TAI_U06=%u cost=515/%d NGT_U06=%u cost=%d/%d cores=%d,%d"), *Case, Elite, Anchor, Spent, EliteHP,
			Lamp, Tower, Knight, NewElite, TaiPaid, NewKnight, bRecover ? 255 : 425, NightPaid, M.CoreLoss(Tai), M.CoreLoss(Night)));
	};
	for (uint8 Tai = 0; Tai < 2; ++Tai)
	{
		Run(Tai, true);
		Run(Tai, false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldNightTest, "GardenOfRealms.Matchups.EmeraldNight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmEmeraldNightTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Run = [&](uint8 Emr, bool bBypass, bool bRush)
	{
		const uint8 Night = 1 - Emr;
		FMatchup M(Data, Emr ? TEXT("NGT") : TEXT("EMR"), Emr ? TEXT("EMR") : TEXT("NGT"));
		M.Nav->CombatPhase.AddUObject(M.Combat, &URealmCombatComponent::ResolveStep);
		const FString Case = FString::Printf(TEXT("EMR%d flank=%d rush=%d"), Emr, bBypass, bRush);
		const double D = Emr ? -1. : 1.;
		auto Point = [D](double X, double Y = 0.) { return FVector(7000 + D * X, 8000 + Y, 0); };
		const uint32 Tower = M.Site(Night, TEXT("NGT_B04"));
		M.Registry->Find(Tower)->SetActorLocation(Point(0,2000));
		auto* Guard = M.World->SpawnActor<ARealmBuilding>(Point(0,800), FRotator::ZeroRotator);
		Guard->Initialize(Night, TEXT("NGT_B05"));
		Guard->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B05")).Health);
		auto* Miner = CastChecked<ARealmUnit>(M.Registry->Find(M.Harvest->GetWorkers(Night)[0]));
		Miner->SetActorLocation(Point(3200));
		auto* Rider = M.Spawn(Emr, TEXT("EMR_U07"), Point(-2400));
		const uint32 Id = Rider->GetEntityId();
		const uint32 Death = M.Spawn(Night, TEXT("NGT_U03"), Point(600,1000))->GetEntityId();
		TestTrue(Case + TEXT(" casualty"), M.Combat->ScheduleImpact(Emr, Death, 999, 1));
		M.Nav->Step();
		const uint32 Lamp = M.Site(Night, TEXT("SoulLamp"));
		TestTrue(Case + TEXT(" contested ground"), Lamp != 0);
		auto* Wallet = M.Harvest->GetEconomy(Emr);
		const int32 Start = Wallet->GetBalance();
		if (bRush)
		{
			TestTrue(Case + TEXT(" rush"), M.Issue(Emr, Id, TEXT("EMR_A07")));
		}
		const int32 Paid = Start - Wallet->GetBalance();
		TestEqual(Case + TEXT(" rush free"), Paid, 0);
		auto Move = [&](FVector To)
		{
			TestTrue(Case + TEXT(" move"), M.Issue(Emr, Id, NAME_None, 0, To));
			for (int32 I = 0; I < 200 && !M.Router->GetQueue(Id).IsEmpty(); ++I)
			{
				M.Nav->Step();
			}
			TestTrue(Case + TEXT(" arrived"), Rider->GetActorLocation().Equals(To, 1.));
		};
		if (bBypass)
		{
			Move(Point(0,-1800));
		}
		Move(Point(2400));
		const int32 Loss = Rider->GetMaxHealth() - Rider->GetHealth();
		TestEqual(Case + TEXT(" tower exposure"), Loss, bBypass ? 0 : 70);
		const auto Stored = M.Civ->Souls.Stored(Night);
		TestTrue(Case + TEXT(" tower keeps lamp"), !M.Registry->Find(Lamp) && Stored.Num() == 1 && Stored[0].DeathId == Death);
		const int64 Arrival = M.State->Step();
		for (int32 I = 0; I < 2 && Miner->GetHealth() == Miner->GetMaxHealth(); ++I)
		{
			M.Nav->Step();
		}
		const int32 Hit = Miner->GetMaxHealth() - Miner->GetHealth();
		TestEqual(Case + TEXT(" raid reaches miner"), Hit, bRush ? 59 : 24);
		TestEqual(Case + TEXT(" EMR core"), M.CoreLoss(Emr), 0);
		TestEqual(Case + TEXT(" NGT core"), M.CoreLoss(Night), 0);
		AddInfo(FString::Printf(TEXT("%s EMR_A07@1 rider=%u cost=0/%d guard=%u loss=%d lamp=%u tower=%u recovered=%u ")
			TEXT("arrival=%lld miner=%u damage=%d cores=%d,%d"), *Case, Id, Paid, Guard->GetEntityId(), Loss, Lamp, Tower,
			Stored.IsEmpty() ? 0u : Stored[0].DeathId, Arrival, Miner->GetEntityId(), Hit, M.CoreLoss(Emr), M.CoreLoss(Night)));
		return Arrival;
	};
	for (uint8 Emr = 0; Emr < 2; ++Emr)
	{
		const int64 Direct = Run(Emr, false, true);
		const int64 Flank = Run(Emr, true, true);
		const int64 Walk = Run(Emr, true, false);
		TestTrue(TEXT("Rush recovers some of the detour time"), Direct < Flank && Flank < Walk);
	}
	return true;
}

#endif
