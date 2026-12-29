#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmMatchTravel.h"
#include "Network/RealmTravelCoordinator.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Network/RealmLanSessionService.h"
#include "Network/RealmLobbyController.h"
#include "Tests/AutomationCommon.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmLobby.h"
#include "UI/RealmSwapPanel.h"
#include "UnrealClient.h"
#include "UI/RealmInsignia.h"

namespace
{
void CollectBadges(const TSharedRef<SWidget>& Root, TArray<TSharedRef<SRealmInsignia>>& Badges)
{
	if (Root->GetType() == TEXT("SRealmInsignia"))
	{
		Badges.Add(StaticCastSharedRef<SRealmInsignia>(Root));
		return;
	}
	auto* Children = Root->GetChildren();
	for (int32 I = 0; Children && I < Children->Num(); ++I)
	{
		CollectBadges(Children->GetChildAt(I), Badges);
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRoomMenuTest, "GardenOfRealms.Lobby.RoomMenu",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRealmCheckLobby, FAutomationTestBase*, Test, int32, Phase);

bool FRealmCheckLobby::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = Cast<ARealmLobbyController>(World->GetFirstPlayerController());
	if (!Test->TestNotNull(TEXT("Local lobby controller"), Player))
	{
		return true;
	}
	auto* Service = World->GetGameInstance()->GetSubsystem<URealmLanSessionService>();
	TArray<UUserWidget*> Widgets;
	if (Phase == 13)
	{
		Test->TestTrue(TEXT("Room closed after re-host"), World->GetNetMode() == NM_Standalone
			&& Service->State() == ERealmSessionAction::Idle && !Service->ShouldReopenBrowser());
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, URealmLobby::StaticClass(), true);
		Test->TestEqual(TEXT("Back to main menu"), Widgets.Num(), 0);
		return true;
	}
	if (Phase == 0)
	{
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, URealmBootMenu::StaticClass(), true);
		if (Test->TestEqual(TEXT("One main menu"), Widgets.Num(), 1))
		{
			CastChecked<URealmBootMenu>(Widgets[0])->OpenLan();
		}
		return true;
	}
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, URealmLobby::StaticClass(), true);
	if (Test->TestEqual(TEXT("One lobby"), Widgets.Num(), 1))
	{
		Test->TestEqual(TEXT("Lobby blueprint"), Widgets[0]->GetClass()->GetName(), FString(TEXT("WBP_Lobby_C")));
	}
	FString Prefix;
	if ((Phase == 1 || Phase == 3 || Phase == 5) && FParse::Value(FCommandLine::Get(), TEXT("RealmLobbyShot="), Prefix))
	{
		FScreenshotRequest::RequestScreenshot(Prefix + (Phase == 1 ? TEXT("-browser.png") : Phase == 3 ? TEXT("-room.png") : TEXT("-swap.png")), true, false);
	}
	if (Phase == 12)
	{
		Test->TestTrue(TEXT("Recovery browser"), Service->ShouldReopenBrowser()
			&& Service->Status().Contains(TEXT("地图加载失败")) && Service->State() == ERealmSessionAction::Idle);
		Service->Host(2);
		Test->TestTrue(TEXT("Re-host with new capacity"), Player->Snapshot().Seats.Num() == 2
			&& Player->Choice(0).IsNone() && Service->State() == ERealmSessionAction::Room);
		Service->Leave();
		return true;
	}
	if (Phase == 2)
	{
		Service->Host(5);
		Test->TestTrue(TEXT("Five seats"), Player->Seat() == 0 && Player->Snapshot().Seats.Num() == 5);
		const FName Nations[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};
		Player->Choose(0, Nations[0]);
		for (uint8 Index = 1; Index < 5; ++Index)
		{
			Player->ConfigureAI(Index, true);
			Player->Choose(Index, Nations[Index]);
			Player->SetComputerLevel(Index, Index % 3);
		}
	}
	if ((Phase == 3 || (Phase >= 7 && Phase <= 10)) && Widgets.Num() == 1 && Widgets[0]->GetCachedWidget())
	{
		TArray<TSharedRef<SRealmInsignia>> Badges;
		CollectBadges(Widgets[0]->GetCachedWidget().ToSharedRef(), Badges);
		if (Test->TestEqual(TEXT("Five visible badges"), Badges.Num(), 5))
		{
			for (uint8 I = 0; I < 5; ++I)
			{
				Test->TestEqual(TEXT("Badge seat stays in place"), Badges[I]->SeatId(), I);
				Test->TestEqual(TEXT("Badge follows accepted choice"), Badges[I]->Nation(), Player->Choice(I));
				Test->TestTrue(TEXT("Badge arranged"), Badges[I]->GetCachedGeometry().GetLocalSize().X > 0);
			}
		}
	}
	if (Phase == 3)
	{
		TSet<FName> Choices;
		for (const auto& Seat : Player->Snapshot().Seats)
		{
			Choices.Add(Seat.CivilizationId);
			if (Seat.SeatId)
			{
				Test->TestEqual(TEXT("Visible computer level"), Player->ComputerLevel(Seat.SeatId), Seat.SeatId % 3);
			}
		}
		Test->TestTrue(TEXT("Full room"), Choices.Num() == 5 && !Choices.Contains(NAME_None));
	}
	if (Phase == 4)
	{
		Player->AskSwap(0, 1);
	}
	if (Phase == 5)
	{
		Test->TestTrue(TEXT("Pending"), Player->PendingSwap() != 0);
		bool bFound = false;
		for (TObjectIterator<URealmSwapPanel> It; It; ++It)
		{
			if (It->GetWorld() == World && It->GetCachedWidget().IsValid() && It->GetClass()->GetName() == TEXT("WBP_SwapRequest_C"))
			{
				bFound = true;
			}
		}
		Test->TestTrue(TEXT("Swap blueprint"), bFound);
	}
	if (Phase >= 6 && Phase <= 10)
	{
		const uint8 Next = Phase - 5;
		if (Next < 5)
		{
			if (Next > 1)
			{
				Player->AskSwap(0, Next);
			}
			Test->TestTrue(TEXT("Host can swap with each computer"), Player->PendingSwap() != 0);
			Player->AnswerSwap(Player->PendingSwap(), true);
		}
		if (Next == 1)
		{
			Test->TestTrue(TEXT("AI confirmed"), Player->Choice(1) == TEXT("FED"));
		}
		if (Next == 5 && FParse::Value(FCommandLine::Get(), TEXT("RealmLobbyShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + TEXT("-rotated.png"), true, false);
		}
		return true;
	}
	if (Phase == 11)
	{
		const FName Rotated[] = {TEXT("NGT"), TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR")};
		for (uint8 Seat = 0; Seat < 5; ++Seat)
		{
			Test->TestEqual(TEXT("Rotated nation"), Player->Choice(Seat), Rotated[Seat]);
			Test->TestEqual(TEXT("Seat index preserved"), Player->Snapshot().Seats[Seat].SeatId, Seat);
		}
		Player->Ready(true);
		FRealmMatchConfig Locked;
		auto* Mode = World->GetAuthGameMode<ARealmGameMode>();
		if (Test->TestTrue(TEXT("Freeze with four automatic seats"), Mode && Mode->Lobby.Freeze(Locked)))
		{
			Test->TestTrue(TEXT("Civilization swap retains difficulty on seat"), Locked.Seats[1].Difficulty == ERealmAIDifficulty::Normal
				&& Locked.Seats[2].Difficulty == ERealmAIDifficulty::Hard && Locked.Seats[3].Difficulty == ERealmAIDifficulty::Easy);
			FString Rejection;
			const FString Options = FString::Printf(TEXT("?GORRules=%d?GORContent=%d"), RealmLanRulesVersion, RealmContentRevision);
			Mode->PreLogin(Options, TEXT("127.0.0.1"), FUniqueNetIdRepl(), Rejection);
			Test->TestEqual(TEXT("Reject compatible late login before travel"), Rejection, FString(TEXT("房间已锁定")));
			Test->AddInfo(FString::Printf(TEXT("Late PreLogin returned %s"), *Rejection));
			auto* Travel = World->GetGameInstance()->GetSubsystem<URealmTravelCoordinator>();
			auto* Match = World->GetGameInstance()->GetSubsystem<URealmMatchTravel>();
			Travel->Saved = Mode->Lobby;
			Travel->Gate.Begin(Locked, FPlatformTime::Seconds());
			Match->Prepare(Locked);
			GEngine->BroadcastTravelFailure(World, ETravelFailure::LoadMapFailure, TEXT("Test host load failure"));
			Test->TestFalse(TEXT("Discard failed map handoff"), Match->Consume(TEXT("L_BAY"), true).IsSet());
			Test->TestTrue(TEXT("Clear load gate and ready flags"), !Travel->Saved.Snapshot().bLocked
				&& !Travel->Saved.Seats()[0].bReady && Travel->Gate.Phase(FPlatformTime::Seconds()) == ERealmLoadPhase::Idle);
			Test->TestTrue(TEXT("Host can retry after failed travel"), Service->State() != ERealmSessionAction::Room);
		}
		if (Service->State() == ERealmSessionAction::Room)
		{
			Service->Leave();
		}
	}
	return true;
}

bool FRealmRoomMenuTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	for (int32 Phase = 0; Phase <= 13; ++Phase)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
		ADD_LATENT_AUTOMATION_COMMAND(FRealmCheckLobby(this, Phase));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	return true;
}

#endif
