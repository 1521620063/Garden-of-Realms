#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmMatchTravel.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTravelTest, "GardenOfRealms.Match.TravelGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTravelTest::RunTest(const FString& Parameters)
{
	auto* Travel = NewObject<URealmMatchTravel>(NewObject<UGameInstance>());
	const FString Bay(TEXT("L_BAY"));
	FRealmMatchConfig Config;
	Config.MapId = TEXT("BAY");
	Config.LayoutId = TEXT("BAY_2");
	Config.Seats.SetNum(2);
	Config.Seats[0].CivilizationId = TEXT("FED");
	Config.Seats[0].ControllerKind = ERealmControllerKind::Human;
	Config.Seats[1].CivilizationId = TEXT("EMR");
	Config.Seats[1].ControllerKind = ERealmControllerKind::AI;

	TestFalse(TEXT("No pending match"), Travel->Consume(Bay, true).IsSet());
	Travel->Prepare(Config);
	TestFalse(TEXT("Missing catalog"), Travel->Consume(Bay, false).IsSet());
	TestFalse(TEXT("Failed launch also consumes configuration"), Travel->Consume(Bay, true).IsSet());
	Travel->Prepare(Config);
	TestFalse(TEXT("Wrong level"), Travel->Consume(TEXT("L_SEA"), true).IsSet());
	Travel->Prepare(Config);
	TestTrue(TEXT("Authorized"), Travel->Consume(Bay, true).IsSet());
	TestFalse(TEXT("No replay"), Travel->Consume(Bay, true).IsSet());
	Config.Seats[1].CivilizationId = TEXT("FED");
	Travel->Prepare(Config);
	TestFalse(TEXT("Duplicate civilization"), Travel->Consume(Bay, true).IsSet());
	return true;
}

#endif
