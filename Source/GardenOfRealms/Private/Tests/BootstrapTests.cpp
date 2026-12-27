#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEntryTest, "GardenOfRealms.Bootstrap.OpenEntryMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmEntryTest::RunTest(const FString& Parameters)
{
	const UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE)
		{
			World = Context.World();
			break;
		}
		if (Context.WorldType == EWorldType::Editor)
		{
			World = Context.World();
		}
	}
	if (!TestNotNull(TEXT("Startup world"), World))
	{
		return false;
	}
	const FString WorldName = UGameplayStatics::GetCurrentLevelName(World, true);
	TestEqual(TEXT("Boot"), WorldName, FString(TEXT("L_Boot")));
	return true;
}

#endif
