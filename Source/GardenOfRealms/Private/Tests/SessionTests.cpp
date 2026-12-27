#if WITH_DEV_AUTOMATION_TESTS

#include "Network/RealmSessionService.h"
#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Network/RealmTravelCoordinator.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSessionRetryTest, "GardenOfRealms.Session.DiscoveryAndRetry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmSessionRetryTest::RunTest(const FString& Parameters)
{
	using E = ERealmSessionAction;
	FRealmSessionFlow Flow;
	TestTrue(TEXT("Create fails"), Flow.Begin(E::Host) && Flow.Finish(E::Host, false));
	TestTrue(TEXT("Empty discovery completes"), Flow.Begin(E::Find) && Flow.Finish(E::Find, true));
	TestTrue(TEXT("Cancel discovery"), Flow.Begin(E::Find) && Flow.Begin(E::Leave));
	TestFalse(TEXT("Drop late response"), Flow.Finish(E::Find, true));
	TestTrue(TEXT("Destroyed"), Flow.Finish(E::Leave, true));
	FRealmSessionRoom Room{TEXT("192.168.1.7:7777"), 5, RealmRulesVersion, RealmContentRevision + 1};
	const bool bJoinedIncompatible = Room.Compatible() || Flow.Accepts(FString::Printf(
		TEXT("?GORRules=%d?GORContent=%d"), Room.RulesVersion, Room.ContentRevision));
	--Room.ContentRevision;
	const bool bJoinedAfterRetry = Room.Compatible() && Flow.Accepts(FString::Printf(
		TEXT("?GORRules=%d?GORContent=%d"), Room.RulesVersion, Room.ContentRevision))
		&& Flow.Begin(E::Join) && Flow.Finish(E::Join, true) && Flow.State() == E::Room;
	TestTrue(TEXT("Retry"), bJoinedAfterRetry && !bJoinedIncompatible);
	TestFalse(TEXT("No double host"), Flow.Begin(E::Host));
	TestTrue(TEXT("Leave then recreate"), Flow.Begin(E::Leave) && Flow.Finish(E::Leave, true)
		&& Flow.Begin(E::Host) && Flow.Finish(E::Host, true));
	TestFalse(TEXT("Reject missing revision"), Flow.Accepts(TEXT("?GORRules=1")));
	TestTrue(TEXT("IPv4 direct"), Flow.Endpoint(TEXT(" 127.0.0.1 ")) == TEXT("127.0.0.1:7777")
		&& Flow.Endpoint(Room.Address) == Room.Address);
	for (const TCHAR* Bad : {TEXT(""), TEXT("1.2.3.4:0"), TEXT("localhost?listen"), TEXT("127.0.0.1:65536"),
		TEXT("127.0.0.1?GORRules=2"), TEXT("256.0.0.1"), TEXT("127.0.0.1:3.5")})
	{
		TestTrue(TEXT("Reject malformed endpoint"), Flow.Endpoint(Bad).IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRematchTest, "GardenOfRealms.Session.TwentyRematches",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmRematchTest::RunTest(const FString& Parameters)
{
	auto* Travel = NewObject<URealmTravelCoordinator>(NewObject<UGameInstance>());
	auto& Room = Travel->Saved;
	Room.Open(5, 1227);
	Room.TryChoose(0, TEXT("FED"), Room.Revision());
	Room.JoinHuman();
	Room.TryChoose(1, TEXT("EMR"), Room.Revision());
	for (uint8 Seat = 2; Seat < 5; ++Seat)
	{
		Room.SetAI(0, Seat, true, Room.Revision());
		Room.ChooseFor(0, Seat, NAME_None, Room.Revision());
	}
	const auto Original = Room.Snapshot();
	TSet<int32> Seeds;
	int32 RoundCount = 0;
	for (uint32 Round = 1; Round <= 20; ++Round)
	{
		const auto OldRevision = Room.Revision();
		Room.SetReady(0, true, Room.Revision());
		Room.SetReady(1, true, Room.Revision());
		FRealmMatchConfig Config;
		if (!TestTrue(TEXT("Lock room"), Room.Freeze(Config)))
		{
			break;
		}
		const double Now = Round * 120.;
		Seeds.Add(Config.Seed);
		Travel->Round = Round;
		Travel->bReturning = false;
		TestTrue(TEXT("New gate"), Travel->Gate.Begin(Config, Now));
		TestFalse(TEXT("Late failure ignored"), Travel->ConfirmLoad(Round - 1, 1, false, Now + 1.));
		TestTrue(TEXT("Fresh confirmations"), !Travel->bLoadFailed && Travel->ConfirmLoad(Round, 0, true, Now + 1.)
			&& Travel->ConfirmLoad(Round, 1, true, Now + 2.) && Travel->Gate.Phase(Now + 6.) == ERealmLoadPhase::Playing);
		Travel->ReturnToLobby();
		const auto Returned = Room.Revision();
		Travel->ReturnToLobby();
		if (!TestTrue(TEXT("Reset once"), Travel->bReturning && !Room.Snapshot().bLocked
			&& Returned == Room.Revision() && Travel->Gate.Phase(Now + 7.) == ERealmLoadPhase::Idle))
		{
			break;
		}
		TestTrue(TEXT("Old ready rejected"), Room.SetReady(1, true, OldRevision) == ERealmLobbyResult::Stale);
		for (const auto& Seat : Room.Seats())
		{
			TestTrue(TEXT("Preserve occupants and choices only"), Seat.CivilizationId == Original.Seats[Seat.SeatId].CivilizationId
				&& Seat.ControllerKind == Original.Seats[Seat.SeatId].ControllerKind
				&& Seat.bReady == (Seat.ControllerKind == ERealmControllerKind::AI));
		}
		++RoundCount;
	}
	TestTrue(TEXT("Twenty clean returns"), RoundCount == 20 && Seeds.Num() == 20);
	return true;
}

#endif
