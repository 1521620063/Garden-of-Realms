#if WITH_DEV_AUTOMATION_TESTS

#include "Network/RealmSessionService.h"
#include "Misc/AutomationTest.h"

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

#endif
