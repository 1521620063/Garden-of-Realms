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

#endif
