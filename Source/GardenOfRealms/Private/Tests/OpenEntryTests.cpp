#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmMatchTravel.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Network/RealmLobbyState.h"
#include "Network/RealmTravelCoordinator.h"
#include "UI/RealmMatchSetup.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenEntryTest, "GardenOfRealms.OpenMap.SingleAndLanEntry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenEntryTest::RunTest(const FString& Parameters)
{
	auto* Panel = NewObject<URealmMatchSetup>();
	TestTrue(TEXT("New offline match starts on OPEN"), Panel->SelectedConfig(13).MapId == TEXT("OPEN"));
	TestTrue(TEXT("Quick duel starts on OPEN"), URealmMatchTravel::Duel(false, 0, 13).LayoutId == TEXT("OPEN_2"));
	TestTrue(TEXT("Large map has a title"), !URealmMatchSetup::MapTitle(TEXT("OPEN")).IsEmpty());
	TestTrue(TEXT("Large map level exists"), FPackageName::DoesPackageExist(TEXT("/Game/Maps/L_OPEN")));
	for (int32 Count = 2; Count <= MaxRealmSeats; ++Count)
	{
		const FName Layout(*FString::Printf(TEXT("OPEN_%d"), Count));
		if (!TestTrue(TEXT("Select large map"), Panel->SelectBattle(TEXT("OPEN"), Count, TEXT("FED"), Count - 1)))
		{
			return false;
		}
		const auto Offline = Panel->SelectedConfig(13);
		TestTrue(TEXT("Selected spawn carried into the right layout"), Offline.MapId == TEXT("OPEN")
			&& Offline.LayoutId == Layout && Offline.Seats[0].SpawnIndex == Count - 1);
		TestTrue(TEXT("Preview reflects the large field"), Panel->Preview().HalfExtent == 60000.
			&& Panel->Preview().Starts.Num() == Count && Panel->Preview().RichMines.Num() == Count);

		FRealmLobbyState Lobby;
		Lobby.Open(Count, 13);
		Lobby.JoinHuman();
		Lobby.TryChoose(0, TEXT("FED"), Lobby.Revision());
		Lobby.TryChoose(1, TEXT("EMR"), Lobby.Revision());
		for (int32 Index = 2; Index < Count; ++Index)
		{
			Lobby.SetAI(0, Index, true, Lobby.Revision());
			Lobby.ChooseFor(0, Index, NAME_None, Lobby.Revision());
		}
		Lobby.SetReady(0, true, Lobby.Revision());
		Lobby.SetReady(1, true, Lobby.Revision());
		FRealmMatchConfig Network;
		TestTrue(TEXT("LAN locks the same battlefield"), Lobby.Freeze(Network)
			&& Network.MapId == Offline.MapId && Network.LayoutId == Layout);
		FRealmLoadGate Gate;
		TestTrue(TEXT("Both clients can acknowledge the OPEN layout"), Gate.Begin(Network, 1.)
			&& Gate.Acknowledge(0, 2.) && Gate.Acknowledge(1, 3.) && Gate.Phase(6.) == ERealmLoadPhase::Playing);
	}
#if !UE_BUILD_SHIPPING
	TestTrue(TEXT("Explicit BAY preview for regression"), Panel->SelectBattle(TEXT("BAY"), 2, TEXT("FED"), 0)
		&& Panel->Preview().HalfExtent != 60000.);
	TestTrue(TEXT("Same seat count reloads the correct preview"), Panel->SelectBattle(TEXT("OPEN"), 2, TEXT("FED"), 0)
		&& Panel->Preview().HalfExtent == 60000.);
#endif
	return true;
}

#endif
