#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmTypes.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFiveSeatsTest, "GardenOfRealms.Bootstrap.FiveSeats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmFiveSeatsTest::RunTest(const FString& Parameters)
{
	const FRealmMatchConfig Config;
	TestEqual(TEXT("MaxSeats"), MaxRealmSeats, 5);
	TestEqual(TEXT("Default lobby size"), Config.Seats.Num(), 5);
	TestTrue(TEXT("Versioned rules"), Config.RulesVersion > 0 && Config.ContentRevision > 0);
	for (int32 Index = 0; Index < Config.Seats.Num(); ++Index)
	{
		const FRealmSeat& Seat = Config.Seats[Index];
		TestEqual(TEXT("Seat index"), int32(Seat.SeatId), Index);
		TestEqual(TEXT("Spawn index"), int32(Seat.SpawnIndex), Index);
		TestTrue(TEXT("No controller"), Seat.ControllerKind == ERealmControllerKind::Empty);
		TestTrue(TEXT("No civilization"), Seat.CivilizationId.IsNone());
		TestFalse(TEXT("Not ready"), Seat.bReady);
	}
	return true;
}

#endif
