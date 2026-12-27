#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Core/RealmGameMode.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Network/RealmLanSessionService.h"
#include "Network/RealmLobbyController.h"
#include "Tests/AutomationCommon.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmLobby.h"
#include "UI/RealmSwapPanel.h"
#include "UnrealClient.h"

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
	if (Phase == 2)
	{
		Service->Host(5);
		Test->TestTrue(TEXT("Five seats"), Player->Seat() == 0 && Player->Snapshot().Seats.Num() == 5);
		Player->Choose(0, TEXT("FED"));
		for (uint8 Index = 1; Index < 5; ++Index)
		{
			Player->ConfigureAI(Index, true);
			Player->Choose(Index, NAME_None);
		}
	}
	if (Phase == 3)
	{
		TSet<FName> Choices;
		for (const auto& Seat : Player->Snapshot().Seats)
		{
			Choices.Add(Seat.CivilizationId);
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
	if (Phase == 6)
	{
		Player->AnswerSwap(Player->PendingSwap(), true);
		Test->TestTrue(TEXT("AI confirmed"), Player->Choice(1) == TEXT("FED"));
		Player->Ready(true);
		FRealmMatchConfig Locked;
		auto* Mode = World->GetAuthGameMode<ARealmGameMode>();
		if (Test->TestTrue(TEXT("Freeze with four automatic seats"), Mode && Mode->Lobby.Freeze(Locked)))
		{
			FString Rejection;
			const FString Options = FString::Printf(TEXT("?GORRules=%d?GORContent=%d"), RealmRulesVersion, RealmContentRevision);
			Mode->PreLogin(Options, TEXT("127.0.0.1"), FUniqueNetIdRepl(), Rejection);
			Test->TestEqual(TEXT("Reject compatible late login before travel"), Rejection, FString(TEXT("房间已锁定")));
			Test->AddInfo(FString::Printf(TEXT("Late PreLogin returned %s"), *Rejection));
		}
		Service->Leave();
	}
	return true;
}

bool FRealmRoomMenuTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	for (int32 Phase = 0; Phase <= 6; ++Phase)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
		ADD_LATENT_AUTOMATION_COMMAND(FRealmCheckLobby(this, Phase));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	return true;
}

#endif
