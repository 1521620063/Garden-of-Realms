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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmLobbySwapTest, "GardenOfRealms.Lobby.SwapAtCapacity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmLobbySwapTest::RunTest(const FString& Parameters)
{
	using R = ERealmLobbyResult;
	FRealmLobbyState Lobby;
	Lobby.Open(5, 1227);
	Lobby.JoinHuman();
	const FName Ids[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};
	for (uint8 I = 0; I < 5; ++I)
	{
		if (I > 1)
		{
			Lobby.SetAI(0, I, true, Lobby.Revision());
		}
		Lobby.ChooseFor(I == 1 ? 1 : 0, I, Ids[I], Lobby.Revision());
	}
	auto Ask = [&](uint8 Target)
	{
		TestTrue(TEXT("Request"), Lobby.RequestSwap(1, 1, Target, Lobby.Revision()) == R::Accepted);
		return Lobby.Snapshot().Swap.Id;
	};
	const uint32 Revision = Lobby.Revision();
	const uint32 Declined = Ask(0);
	TestTrue(TEXT("Busy"), Lobby.RequestSwap(0, 0, 1, Revision) != R::Accepted);
	TestTrue(TEXT("No self-confirm"), Lobby.ConfirmSwap(Declined, 1, Revision) == R::Denied);
	TestTrue(TEXT("Reject"), Lobby.DeclineSwap(Declined, 0) == R::Accepted);
	TestTrue(TEXT("No replay after rejection"), Lobby.ConfirmSwap(Declined, 0, Revision) != R::Accepted);
	const uint32 Timed = Ask(0);
	TestFalse(TEXT("Not early"), Lobby.ExpireSwap(Lobby.Snapshot().Swap.Deadline - .01));
	TestTrue(TEXT("Expires at twenty seconds"), Lobby.ExpireSwap(Lobby.Snapshot().Swap.Deadline));
	TestTrue(TEXT("Expired"), Lobby.ConfirmSwap(Timed, 0, Revision) != R::Accepted);
	TestTrue(TEXT("Intact"), Lobby.Seats()[0].CivilizationId == Ids[0] && Lobby.Seats()[1].CivilizationId == Ids[1]);
	const uint32 Both = Ask(0);
	TestTrue(TEXT("Stale"), Lobby.ConfirmSwap(Both, 0, Revision - 1) != R::Accepted);
	TestTrue(TEXT("Confirm"), Lobby.ConfirmSwap(Both, 0, Revision) == R::Accepted);
	TestTrue(TEXT("Only once"), Lobby.ConfirmSwap(Both, 0, Revision) != R::Accepted);
	TSet<FName> Unique;
	int32 Changed = 0;
	for (const auto& Seat : Lobby.Seats())
	{
		Unique.Add(Seat.CivilizationId);
		Changed += Seat.CivilizationId != Ids[Seat.SeatId];
	}
	TestTrue(TEXT("Atomic"), Unique.Num() == 5 && Changed == 2 && Lobby.Seats()[0].CivilizationId == Ids[1]);
	const uint32 Computer = Ask(4);
	TestTrue(TEXT("AI represented by host"), Lobby.ConfirmSwap(Computer, 0, Lobby.Revision()) == R::Accepted
		&& Lobby.Seats()[1].CivilizationId == Ids[4] && Lobby.Seats()[4].CivilizationId == Ids[0]);
	const uint32 Config = Ask(0);
	Lobby.SetAI(0, 3, false, Lobby.Revision());
	TestTrue(TEXT("Config change invalidates"), Lobby.ConfirmSwap(Config, 0, Lobby.Revision()) != R::Accepted);
	TestTrue(TEXT("Must be full"), Lobby.RequestSwap(1, 1, 0, Lobby.Revision()) != R::Accepted);
	Lobby.SetAI(0, 3, true, Lobby.Revision());
	Lobby.ChooseFor(0, 3, Ids[3], Lobby.Revision());
	const uint32 Gone = Ask(0);
	Lobby.Leave(1);
	Lobby.JoinHuman();
	Lobby.TryChoose(1, Ids[4], Lobby.Revision());
	TestTrue(TEXT("New occupant cannot inherit request"), Lobby.ConfirmSwap(Gone, 0, Lobby.Revision()) != R::Accepted
		&& Lobby.Seats()[1].CivilizationId == Ids[4]);
	return true;
}

#endif
