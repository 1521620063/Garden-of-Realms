#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmMatchRules.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Navigation/RealmTideSubsystem.h"
#include "Serialization/Csv/CsvParser.h"
#include "Core/RealmMatchTravel.h"
#include "Tests/RealmMatrix.h"
#include "Tests/RealmOfflineWorld.h"
#include "Units/RealmUnit.h"

namespace RealmMatrix
{
	bool Load(TArray<FRealmMatrixCase>& Cases)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Docs/Data/TestMatrix.csv"))))
		{
			return false;
		}
		const FCsvParser Csv(MoveTemp(Text));
		const auto& Rows = Csv.GetRows();
		if (Rows.IsEmpty() || Rows[0].Num() != 14)
		{
			return false;
		}
		const TCHAR* Header[] = {TEXT("CaseId"), TEXT("MapId"), TEXT("LayoutId"), TEXT("SeatCount"), TEXT("Combination"),
			TEXT("Spawn0"), TEXT("Spawn1"), TEXT("Spawn2"), TEXT("Spawn3"), TEXT("Spawn4"), TEXT("ConfigStatus"),
			TEXT("PlannedMatches"), TEXT("SeedRange"), TEXT("MatchStatus")};
		for (int32 I = 0; I < Rows[0].Num(); ++I)
		{
			if (FCString::Strcmp(Rows[0][I], Header[I]) != 0)
			{
				return false;
			}
		}
		for (int32 Index = 1; Index < Rows.Num(); ++Index)
		{
			const auto& Row = Rows[Index];
			if (Row.Num() != Rows[0].Num() || FCString::Strlen(Row[3]) != 1 || Row[3][0] < '2' || Row[3][0] > '5'
				|| FCString::Strcmp(Row[1], TEXT("OPEN")) != 0 || FString(Row[2]) != FString(TEXT("OPEN_")) + Row[3])
			{
				return false;
			}
			FRealmMatrixCase& Case = Cases.AddDefaulted_GetRef();
			Case.Id = Row[0];
			Case.Combination = Row[4];
			Case.PlannedMatches = Row[11];
			Case.SeedRange = Row[12];
			auto& Config = Case.Config;
			Config.MapId = FName(Row[1]);
			Config.LayoutId = FName(Row[2]);
			Config.Seed = 2177;
			Config.Seats.SetNum(Row[3][0] - '0');
			for (int32 I = 0; I < 5; ++I)
			{
				Case.Spawns.Add(Row[5 + I]);
				if (Config.Seats.IsValidIndex(I))
				{
					auto& Seat = Config.Seats[I];
					Seat.CivilizationId = FName(Row[5 + I]);
					Seat.ControllerKind = I == 0 ? ERealmControllerKind::Human : ERealmControllerKind::AI;
					Seat.bReady = true;
				}
			}
		}
		return true;
	}

	static const TArray<FString> Civilizations = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};

	static bool ValidateCase(const FRealmMatrixCase& Case, const FRealmMatchConfig& Config)
	{
		if (Config.MapId != TEXT("OPEN") || FRealmMatchRules::Validate(Config) != ERealmConfigResult::Valid || Case.Spawns.Num() != 5)
		{
			return false;
		}
		for (const auto& Seat : Config.Seats)
		{
			if (Seat.CivilizationId != FName(*Case.Spawns[Seat.SpawnIndex]))
			{
				return false;
			}
		}
		for (int32 I = Config.Seats.Num(); I < Case.Spawns.Num(); ++I)
		{
			if (Case.Spawns[I] != TEXT("-"))
			{
				return false;
			}
		}
		return true;
	}

	// Generate ordered assignments independently of the CSV, including rows with zero scheduled battles.
	static void Enumerate(int32 Count, TArray<FString>& Order, TArray<TArray<FString>>& Out)
	{
		if (Order.Num() == Count)
		{
			Out.Add(Order);
			return;
		}
		for (const auto& Id : Civilizations)
		{
			if (!Order.Contains(Id))
			{
				Order.Add(Id);
				Enumerate(Count, Order, Out);
				Order.Pop();
			}
		}
	}

	bool ValidateMatrix(const TArray<FRealmMatrixCase>& Cases, FString& Invalid)
	{
		TMap<FString, const FRealmMatrixCase*> Rows;
		for (const auto& Case : Cases)
		{
			Invalid = Case.Id;
			if (Rows.Contains(Case.Id) || !ValidateCase(Case, Case.Config))
			{
				return false;
			}
			Rows.Add(Case.Id, &Case);
		}
		for (int32 Count = 2; Count <= 5; ++Count)
		{
			TArray<FString> Order;
			TArray<TArray<FString>> Expected;
			Enumerate(Count, Order, Expected);
			for (int32 I = 0; I < Expected.Num(); ++I)
			{
				Invalid = FString::Printf(TEXT("OPEN_%d_%03d"), Count, I + 1);
				const FRealmMatrixCase* Row = nullptr;
				if (!Rows.RemoveAndCopyValue(Invalid, Row) || Row->Config.Seats.Num() != Count
					|| TArray<FString>(Row->Spawns.GetData(), Count) != Expected[I])
				{
					return false;
				}
				const auto Group = Civilizations.FilterByPredicate([&](const FString& Id) { return Expected[I].Contains(Id); });
				if (Row->Combination != FString::Join(Group, TEXT("|")))
				{
					return false;
				}
			}
		}
		Invalid = TEXT("Extra row");
		return Rows.IsEmpty();
	}

	// Every ordered pair has two flanks. Every start must also reach every mine and return.
	static int32 CheckOpenRoutes(FAutomationTestBase& Test, const URealmCatalogAsset& Catalog)
	{
		int32 Paths = 0;
		for (int32 N = 2; N <= MaxRealmSeats; ++N)
		{
			FRealmLayoutData Sites;
			if (!Test.TestTrue(TEXT("OPEN route fixture"), URealmLayout::LoadForMatch(
				URealmMatchTravel::Skirmish(TEXT("OPEN"), N, TEXT("FED"), 0, 2177), Sites) && Sites.bOpenField))
			{
				return 0;
			}
			FOfflineWorld Game(Catalog);
			Game.Nav->Configure(&Catalog, false);
			Game.Nav->ConfigureOpenField(Sites);
			const auto& Graph = *Game.Nav->Bay();
			auto Clear = [&](FVector From, const FVector& Goal, const FRealmPath& Path)
			{
				if (Path.Points.IsEmpty() || !Path.Points.Last().Location.Equals(Goal, .1))
				{
					return false;
				}
				for (const auto& Point : Path.Points)
				{
					if (Point.Layer != 0 || Point.Location.ContainsNaN() || !FMath::IsNearlyZero(Point.Location.Z)
						|| FMath::Max(FMath::Abs(Point.Location.X), FMath::Abs(Point.Location.Y)) > Sites.HalfExtent)
					{
						return false;
					}
					for (const FVector& Rock : Sites.Rocks)
					{
						if (FMath::PointDistToSegment(Rock, From, Point.Location) <= FRealmRoadGraph::RockRadius)
						{
							return false;
						}
					}
					From = Point.Location;
				}
				return true;
			};
			const int32 Before = Paths;
			for (int32 Start = 0; Start < N; ++Start)
			{
				const FVector& Home = Sites.Starts[Start];
				for (const bool bHeavy : {false, true})
				{
					const auto Mobility = bHeavy ? ERealmMobility::Heavy : ERealmMobility::Light;
					for (int32 Rival = 0; Rival < N; ++Rival)
					{
						if (Start == Rival)
						{
							continue;
						}
						for (int32 Side : {-1, 1})
						{
							const FVector Offset(1050. * Side, 0., 0.);
							const auto Path = Graph.ProtectedRoute(Start, Rival, Side, Mobility, FRealmTideState{});
							if (!Clear(Home + Offset, Sites.Starts[Rival] + Offset, Path))
							{
								Test.AddError(FString::Printf(TEXT("OPEN_%d blocked flank %d -> %d side=%d heavy=%d"), N, Start, Rival, Side, bHeavy));
								return 0;
							}
							++Paths;
						}
					}
					for (const auto* Mines : {&Sites.NearMines, &Sites.Expansions, &Sites.RichMines})
					{
						for (const FVector& Mine : *Mines)
						{
							if (!Clear(Home, Mine, Graph.Route(Home, Mine, 0, 0, bHeavy))
								|| !Clear(Mine, Home, Graph.Route(Mine, Home, 0, 0, bHeavy)))
							{
								Test.AddError(FString::Printf(TEXT("OPEN_%d unreachable mine %s from %d heavy=%d"), N, *Mine.ToString(), Start, bHeavy));
								return 0;
							}
							Paths += 2;
						}
					}
				}
			}
			Test.AddInfo(FString::Printf(TEXT("OPEN_%d ground routes=%d"), N, Paths - Before));
			// Exercise the unit-level planner for a light, heavy and flying unit from each faction.
			const FName Types[] = {
				TEXT("FED_U01"), TEXT("FED_U06"), TEXT("FED_U09"),
				TEXT("ARC_U01"), TEXT("ARC_U06"), TEXT("ARC_U10"),
				TEXT("TAI_U01"), TEXT("TAI_U06"), TEXT("TAI_U10"),
				TEXT("EMR_U01"), TEXT("EMR_U06"), TEXT("EMR_U10"),
				TEXT("NGT_U01"), TEXT("NGT_U06"), TEXT("NGT_U10"),
			};
			const ERealmMobility Classes[] = {ERealmMobility::Light, ERealmMobility::Heavy, ERealmMobility::Air};
			const int32 UnitStart = Paths;
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Types); ++Index)
			{
				auto* Unit = Game.World->SpawnActor<ARealmUnit>();
				const uint32 Id = Unit->Initialize(0, Types[Index]);
				const auto Mobility = Classes[Index % UE_ARRAY_COUNT(Classes)];
				const bool bAir = Mobility == ERealmMobility::Air;
				const auto* Spec = Catalog.GetCatalog().GetUnits().Find(Types[Index]);
				if (!Test.TestTrue(Types[Index].ToString(), Id && Spec && (Spec->Movement == TEXT("空")) == bAir
					&& (Spec->Movement == TEXT("大型地面")) == (Mobility == ERealmMobility::Heavy)))
				{
					return 0;
				}
				for (int32 A = 0; A < N; ++A)
				{
					const FVector Offset(1050., 0., bAir ? 1200. : 0.);
					const FVector From = Sites.Starts[A] + Offset;
					Unit->SetActorLocation(From);
					for (int32 B = 0; B < N; ++B)
					{
						if (A == B)
						{
							continue;
						}
						const FVector Goal = Sites.Starts[B] + Offset;
						const auto Path = Game.Nav->Plan(Id, Goal, 0);
						if (!bAir && !Game.Nav->Plan(Id, Goal, 1).Points.IsEmpty())
						{
							Test.AddError(TEXT("OPEN must reject a ground request for the old bridge layer"));
							return 0;
						}
						const bool bArrives = bAir
							? Path.Points.Num() == 1 && !Path.Points[0].Layer && Path.Points[0].Location.Equals(Goal, .1)
							: Clear(From, Goal, Path);
						const bool bConnected = Graph.CanReach(A, B, Mobility, {});
						if (!bArrives || Path.bAir != bAir || !bConnected)
						{
							Test.AddError(FString::Printf(TEXT("OPEN_%d blocked unit %s %d -> %d planned=%d arrived=%d connected=%d"),
								N, *Types[Index].ToString(), A, B, Path.Points.Num(), bArrives, bConnected));
							return 0;
						}
						++Paths;
					}
				}
			}
			Test.AddInfo(FString::Printf(TEXT("OPEN_%d unit routes=%d"), N, Paths - UnitStart));
		}
		return Paths;
	}

	static bool CheckOpening(FAutomationTestBase& Test, const FRealmMatrixCase& Case, const URealmCatalogAsset& Data)
	{
		const auto& Config = Case.Config;
		const int32 Count = Config.Seats.Num();
		FRealmLayoutData Sites;
		FOfflineWorld Game(Data);
		if (!Test.TestTrue(Case.Id + TEXT(" initialize"), URealmLayout::LoadForMatch(Config, Sites) && Game.Start(Config)))
		{
			return false;
		}
		const auto* Registry = Game.World->GetSubsystem<URealmEntityRegistry>();
		const auto& Harvest = Game.Match.Harvest;
		const auto& Rules = Game.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		const auto Tide = Game.World->GetSubsystem<URealmTideSubsystem>()->Evaluate(0);
		bool bValid = Test.TestTrue(Case.Id + TEXT(" starting state"), Game.Match.Strategies.Num() == Count - 1
			&& Sites.bOpenField && Game.Nav->Bay()->IsOpenField() && Tide.StepsLeft == 0
			&& Rules.ExpansionSites().Num() == Count && !Tide.bOpen && !Tide.bWarning && !Game.Nav->Bay()->IsOldRoadOpen());
		for (const auto& Seat : Config.Seats)
		{
			const uint8 Id = Seat.SeatId;
			const auto& Origin = Sites.Starts[Seat.SpawnIndex];
			const int32 MineSide = Sites.NearMines[Seat.SpawnIndex].Y > Origin.Y ? 1 : -1;
			const FString& Civ = Case.Spawns[Seat.SpawnIndex];
			const FString Label = Case.Id + TEXT(" ") + Civ;
			const auto* Wallet = Harvest.GetEconomy(Id);
			const auto Owned = Registry->OwnedIds(Id);
			const auto Workers = Harvest.GetWorkers(Id);
			const auto Home = FRealmPlacement::Snap(Origin);
			const FName Barracks(*(Civ + TEXT("_B03")));
			for (int32 Side : {-1, 1})
			{
				const FIntPoint Exit = Home + FIntPoint(Side * 8, 0);
				bValid &= Test.TestTrue(Label + TEXT(" protected exit ") + Exit.ToString(),
					Rules.Check(Id, Barracks, Exit) == ERealmPlacementResult::ProtectedExit);
			}
			bValid &= Test.TestTrue(Label + TEXT(" economy"), Wallet && Wallet->GetBalance() == 2000
				&& Wallet->GetIncome() == 0 && Owned.Num() == 5 && Workers.Num() == 2);
			auto Matches = [&](uint32 EntityId, const TCHAR* Suffix, const FVector& Offset)
			{
				const auto* Entity = Registry->Find(EntityId);
				return Entity && Entity->GetOwnerSeat() == Id && Entity->GetDefinitionId() == FName(*(Civ + Suffix))
					&& Entity->GetActorLocation().Equals(Origin + Offset, .1);
			};
			bValid &= Test.TestTrue(Label + TEXT(" core and refinery"), Matches(Harvest.GetCore(Id), TEXT("_B01"), {})
				&& Matches(Harvest.GetStation(Id), TEXT("_B02"), {0., MineSide * 1300., 0.}));
			for (int32 X : {-300, 300})
			{
				bValid &= Test.TestTrue(Label + TEXT(" harvester"), Workers.ContainsByPredicate([&](uint32 Unit)
				{
					return Matches(Unit, TEXT("_U01"), FVector(X, MineSide * 2850., 0.));
				}));
			}
			bValid &= Test.TestTrue(Label + TEXT(" scout"), Owned.ContainsByPredicate([&](uint32 Unit)
			{
				const int32 ScoutSide = Sites.Expansions[Seat.SpawnIndex].X > Origin.X ? 1 : -1;
				return Matches(Unit, TEXT("_U02"), {ScoutSide * 1050., 0., 0.});
			}));
		}

		const auto Deposits = Registry->OwnedIds(MAX_uint8);
		bValid &= Test.TestEqual(Case.Id + TEXT(" deposits"), Deposits.Num(), 3 * Count);
		auto VerifyMines = [&](const TArray<FVector>& Positions, int32 Stock)
		{
			for (const FVector& Point : Positions)
			{
				bValid &= Test.TestTrue(Case.Id + TEXT(" deposit ") + Point.ToString(), Deposits.ContainsByPredicate([&](uint32 Id)
				{
					const auto* Mine = Cast<ARealmDeposit>(Registry->Find(Id));
					return Mine && Mine->GetActorLocation().Equals(Point, .1) && Harvest.Stock(Id) == Stock;
				}));
			}
		};
		VerifyMines(Sites.NearMines, 12000);
		VerifyMines(Sites.Expansions, 9000);
		VerifyMines(Sites.RichMines, 18000);
		return bValid;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmUniqueLayoutsTest, "GardenOfRealms.RealmMatrix.UniqueLayouts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmUniqueLayoutsTest::RunTest(const FString& Parameters)
{
	using namespace RealmMatrix;
	TArray<FRealmMatrixCase> Cases;
	if (!TestTrue(TEXT("Load TestMatrix.csv"), Load(Cases)))
	{
		return false;
	}
	FString Invalid;
	if (!ValidateMatrix(Cases, Invalid))
	{
		AddError(TEXT("Invalid matrix entry ") + Invalid);
		return false;
	}
	if (!TestEqual(TEXT("Planned configurations"), Cases.Num(), 320))
	{
		return false;
	}
	auto Reject = [&](const TCHAR* Reason, auto Mutate)
	{
		auto Bad = Cases;
		Mutate(Bad);
		TestFalse(Reason, ValidateMatrix(Bad, Invalid));
	};
	Reject(TEXT("Duplicate name"), [](auto& Rows) { Rows[1].Id = Rows[0].Id; });
	Reject(TEXT("Missing permutation replaced by a legal duplicate"), [](auto& Rows)
	{
		Rows[1].Spawns = Rows[0].Spawns;
		Rows[1].Config = Rows[0].Config;
		Rows[1].Combination = Rows[0].Combination;
	});
	Reject(TEXT("Swapped case identifiers"), [](auto& Rows) { Swap(Rows[0].Id, Rows[1].Id); });
	Reject(TEXT("Wrong group"), [](auto& Rows) { Rows[0].Combination = Rows[1].Combination; });
	Reject(TEXT("Occupied spare slot"), [](auto& Rows) { Rows[0].Spawns[4] = TEXT("NGT"); });
	Reject(TEXT("Duplicate civilization"), [](auto& Rows)
	{
		auto& Seats = Rows[0].Config.Seats;
		Seats[1].CivilizationId = Seats[0].CivilizationId;
		Rows[0].Spawns[1] = Rows[0].Spawns[0];
	});
	Reject(TEXT("Legacy map with matching legacy layout"), [](auto& Rows)
	{
		Rows[0].Config.MapId = TEXT("BAY");
		Rows[0].Config.LayoutId = TEXT("BAY_2");
	});
	Reject(TEXT("Wrong map"), [](auto& Rows) { Rows[0].Config.MapId = TEXT("SEA"); });
	Reject(TEXT("Wrong seat count"), [](auto& Rows) { Rows[0].Config.Seats.Pop(); });
	Reject(TEXT("Missing row"), [](auto& Rows) { Rows.Pop(); });
	Reject(TEXT("Wrong layout"), [](auto& Rows) { Rows[0].Config.LayoutId = TEXT("OPEN_3"); });
	Reject(TEXT("Wrong spawn mapping"), [](auto& Rows)
	{
		auto& Seats = Rows[0].Config.Seats;
		Swap(Seats[0].SpawnIndex, Seats[1].SpawnIndex);
	});
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	TSet<FString> Groups;
	TSet<FName> Layouts;
	int32 Initialized = 0;
	int32 Seats = 0;
	for (const auto& Case : Cases)
	{
		const double Begin = FPlatformTime::Seconds();
		if (!CheckOpening(*this, Case, *Catalog))
		{
			return false;
		}
		Groups.Add(Case.Combination);
		Layouts.Add(Case.Config.LayoutId);
		Seats += Case.Config.Seats.Num();
		++Initialized;
		AddInfo(FString::Printf(TEXT("Matrix %s seed=%d seats=%d revision=%d ms=%.3f"), *Case.Id,
			Case.Config.Seed, Case.Config.Seats.Num(), Case.Config.ContentRevision, (FPlatformTime::Seconds() - Begin) * 1000.));
	}
	const int32 Paths = CheckOpenRoutes(*this, *Catalog);
	AddInfo(FString::Printf(TEXT("Matrix layouts=%d groups=%d initialized=%d seats=%d paths=%d"),
		Layouts.Num(), Groups.Num(), Initialized, Seats, Paths));
	return TestTrue(TEXT("Matrix"), Layouts.Num() == 4 && Groups.Num() == 26 && Initialized == 320 && Seats == 1300 && Paths == 1408);
}

#endif
