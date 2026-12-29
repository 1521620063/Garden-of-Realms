#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmLayout.h"
#include "Core/RealmMatchRules.h"
#include "Core/RealmMatchTravel.h"
#include "Misc/AutomationTest.h"
#include "Network/RealmLobbyState.h"
#include "UI/RealmMatchSetup.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMatchFlowTest, "GardenOfRealms.UI.MatchFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmMatchFlowTest::RunTest(const FString& Parameters)
{
	using D = ERealmAIDifficulty;
	using R = ERealmLobbyResult;
	auto* Setup = NewObject<URealmMatchSetup>();
	TSet<FName> Maps;
	TSet<FName> Layouts;
	for (int32 Count = 2; Count <= MaxRealmSeats; ++Count)
	{
		for (D Level : {D::Easy, D::Normal, D::Hard})
		{
			TestTrue(TEXT("Select difficulty"), Setup->SelectDifficulty(Level));
			TestTrue(TEXT("Select battlefield"), Setup->SelectBattle(TEXT("BAY"), Count, TEXT("NGT"), Count - 1));
			const auto Config = Setup->SelectedConfig(123);
			FRealmLayoutData Data;
			if (!TestTrue(TEXT("No campaign gate"), URealmLayout::LoadForMatch(Config, Data) && Config.Seats.Num() == Count))
			{
				return false;
			}
			Maps.Add(Config.MapId);
			Layouts.Add(Config.LayoutId);
			TestTrue(TEXT("Human seat holds position"), Config.Seats[0].ControllerKind == ERealmControllerKind::Human
				&& Config.Seats[0].SpawnIndex == Count - 1 && Config.Seats[0].Difficulty == D::Normal);
			for (int32 I = 1; I < Count; ++I)
			{
				TestTrue(TEXT("Opponent difficulty retained"), Config.Seats[I].ControllerKind == ERealmControllerKind::AI
					&& Config.Seats[I].Difficulty == Level);
			}
			TestTrue(TEXT("Preview matches actual layout"), Setup->Preview().Starts == Data.Starts
				&& Setup->Preview().RichMines == Data.RichMines && Setup->Preview().Expansions == Data.Expansions
				&& Setup->Preview().NearMines == Data.NearMines);
		}
	}
	TestTrue(TEXT("Menus"), Maps.Num() == 1 && Layouts.Num() == 4);
	TestFalse(TEXT("Reject invalid level"), Setup->SelectDifficulty(static_cast<D>(255)));
	TestFalse(TEXT("Reject retired map"), Setup->SelectBattle(TEXT("SEA"), 2, TEXT("FED"), 0));
	TestTrue(TEXT("Failed changes preserve selection"), Setup->SelectedConfig(123).Seats[1].Difficulty == D::Hard
		&& Setup->Preview().Starts.Num() == 5);

	FRealmLobbyState Lobby;
	Lobby.Open(5, 2026);
	Lobby.JoinHuman();
	for (uint8 I = 0; I < 5; ++I)
	{
		if (I >= 2)
		{
			Lobby.SetAI(0, I, true, Lobby.Revision());
		}
		Lobby.ChooseFor(I == 1 ? 1 : 0, I, NAME_None, Lobby.Revision());
	}
	auto Ready = [&]()
	{
		Lobby.SetReady(0, true, Lobby.Revision());
		Lobby.SetReady(1, true, Lobby.Revision());
	};
	Ready();
	const auto Revision = Lobby.Revision();
	TestTrue(TEXT("Only host sets AI"), Lobby.SetDifficulty(1, 2, D::Hard, Revision) == R::Denied);
	TestTrue(TEXT("Cannot tune human"), Lobby.SetDifficulty(0, 1, D::Hard, Revision) == R::Denied);
	TestTrue(TEXT("Invalid enum"), Lobby.SetDifficulty(0, 2, static_cast<D>(99), Revision) == R::Invalid);
	TestTrue(TEXT("Stale request"), Lobby.SetDifficulty(0, 2, D::Hard, Revision - 1) == R::Stale);
	TestTrue(TEXT("No-op preserves ready"), Lobby.SetDifficulty(0, 2, D::Normal, Revision) == R::Accepted
		&& Lobby.Revision() == Revision && Lobby.Seats()[0].bReady && Lobby.Seats()[1].bReady);
	TestTrue(TEXT("Change clears all human confirmations"), Lobby.SetDifficulty(0, 2, D::Hard, Revision) == R::Accepted
		&& !Lobby.Seats()[0].bReady && !Lobby.Seats()[1].bReady && Lobby.Seats()[2].bReady);
	FRealmMatchConfig Frozen;
	TestFalse(TEXT("Cannot launch before both players confirm"), Lobby.Freeze(Frozen));
	Lobby.SetDifficulty(0, 3, D::Easy, Lobby.Revision());
	Lobby.SetDifficulty(0, 4, D::Hard, Lobby.Revision());
	Lobby.SetAI(0, 4, false, Lobby.Revision());
	Lobby.SetAI(0, 4, true, Lobby.Revision());
	Lobby.ChooseFor(0, 4, NAME_None, Lobby.Revision());
	Ready();
	if (!TestTrue(TEXT("Lock room"), Lobby.Freeze(Frozen)))
	{
		return false;
	}
	TestTrue(TEXT("Difficulty stays with each seat"), Frozen.Seats[2].Difficulty == D::Hard
		&& Frozen.Seats[3].Difficulty == D::Easy && Frozen.Seats[4].Difficulty == D::Normal);
	TestTrue(TEXT("Locked"), Lobby.SetDifficulty(0, 2, D::Easy, Lobby.Revision()) == R::Locked);
	return true;
}

#endif
