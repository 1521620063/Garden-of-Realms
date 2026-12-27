#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmMatchRules.h"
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
	Full.MapId = TEXT("BAY");
	Full.LayoutId = TEXT("BAY_5");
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
	Expect(TEXT("Capacity"), EResult::InvalidLayout, [](auto& C) { C.LayoutId = TEXT("BAY_4"); });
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
	TestEqual(TEXT("Planned configurations"), Rows.Num() - 1, 1600);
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

#endif
