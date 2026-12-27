#if WITH_DEV_AUTOMATION_TESTS

#include "Network/RealmLobbyState.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmUniqueLobbyTest, "GardenOfRealms.Lobby.ChooseUniqueCivilization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmUniqueLobbyTest::RunTest(const FString& Parameters)
{
	using R = ERealmLobbyResult;
	for (int32 Count = 2; Count <= 5; ++Count)
	{
		FRealmLobbyState Lobby;
		Lobby.Open(Count, 1227);
		TestEqual(TEXT("First guest joins"), Lobby.JoinHuman(), uint8(1));
		TestTrue(TEXT("Previous selection"), Lobby.TryChoose(1, TEXT("ARC"), Lobby.Revision()) == R::Accepted);
		const uint32 Shared = Lobby.Revision();
		const auto First = Lobby.TryChoose(0, TEXT("FED"), Shared);
		const auto Second = Lobby.TryChoose(1, TEXT("FED"), Shared);
		const int32 Accepted = int32(First == R::Accepted) + int32(Second == R::Accepted);
		TestTrue(TEXT("Owner and old choice"), Second == R::Occupied && Lobby.Seats()[1].CivilizationId == TEXT("ARC"));
		TestTrue(TEXT("Unoccupied stale request"), Lobby.TryChoose(1, TEXT("NGT"), Shared) == R::Stale);
		TestTrue(TEXT("Cannot control host"), Lobby.ChooseFor(1, 0, TEXT("EMR"), Lobby.Revision()) == R::Denied);
		TestTrue(TEXT("Cannot evict player"), Lobby.SetAI(0, 1, true, Lobby.Revision()) == R::Denied);
		TestTrue(TEXT("Invalid civilization"), Lobby.TryChoose(1, TEXT("XXX"), Lobby.Revision()) == R::Invalid);
		for (uint8 Index = 2; Index < Count; ++Index)
		{
			TestTrue(TEXT("Host controls AI"), Lobby.SetAI(0, Index, true, Lobby.Revision()) == R::Accepted);
			const FName Choice = Index == 2 ? FName(TEXT("TAI")) : Index == 3 ? FName(TEXT("EMR")) : FName();
			TestTrue(TEXT("Assign computer"), Lobby.ChooseFor(0, Index, Choice, Lobby.Revision()) == R::Accepted);
		}
		TSet<FName> Unique;
		for (const auto& Seat : Lobby.Seats())
		{
			Unique.Add(Seat.CivilizationId);
		}
		TestTrue(TEXT("Unique"), Accepted == 1 && Unique.Num() == Count && !Unique.Contains(NAME_None));
		if (Count == 5)
		{
			TestTrue(TEXT("Last AI gets NGT"), Lobby.Seats()[4].CivilizationId == TEXT("NGT"));
			TestTrue(TEXT("Guest cannot release computer"), Lobby.SetAI(1, 4, false, Lobby.Revision()) == R::Denied);
			TestTrue(TEXT("Release computer"), Lobby.SetAI(0, 4, false, Lobby.Revision()) == R::Accepted);
			TestTrue(TEXT("Guest claims NGT"), Lobby.TryChoose(1, TEXT("NGT"), Lobby.Revision()) == R::Accepted);
		}
		const FName Last = Lobby.Seats()[1].CivilizationId;
		Lobby.Leave(1);
		TestTrue(TEXT("Release guest"), Lobby.TryChoose(0, Last, Lobby.Revision()) == R::Accepted);
	}
	return true;
}

#endif
