#if WITH_DEV_AUTOMATION_TESTS

#include "Network/RealmLanSessionService.h"
#include "Network/RealmLobbyController.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
// Opt-in paired game processes. No address is contacted unless this command is run.
void RunRealmPeer(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::Game || Args.Num() < 1)
	{
		return;
	}
	const bool bHost = Args[0] == TEXT("Host");
	const FString Address = Args.Num() > 1 ? Args[1] : TEXT("127.0.0.1:7777");
	auto* Service = World->GetGameInstance()->GetSubsystem<URealmLanSessionService>();
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(Service,
		[Service, Start, Address, bHost, Phase = 0, Next = Start](float) mutable
		{
			const double Now = FPlatformTime::Seconds();
			if (Now < Next)
			{
				return true;
			}
			UWorld* Level = Service->GetWorld();
			if (!Level || !Level->HasBegunPlay())
			{
				return true;
			}
			using E = ERealmSessionAction;
			bool bDone = false;
			auto* Player = Cast<ARealmLobbyController>(Level->GetFirstPlayerController());
			if (bHost)
			{
				switch (Phase)
				{
				case 0:
					Service->Host(6);
					if (Service->State() == E::Idle)
					{
						Service->Host(5);
						++Phase;
					}
					break;
				case 1:
					if (Service->State() == E::Room && !FRealmSessionFlow::Endpoint(Service->Status()).IsEmpty())
					{
						Service->Leave();
						++Phase;
					}
					break;
				case 2:
					if (Level->GetNetMode() == NM_Standalone && Service->State() == E::Idle)
					{
						Service->Host(5);
						++Phase;
					}
					break;
				case 3:
				case 5:
					if (Level->GetNumPlayerControllers() == 2 && Player && Player->Choice(1) == TEXT("ARC"))
					{
						UE_LOG(LogTemp, Display, TEXT("RealmPeer player arrived phase=%d"), Phase);
						++Phase;
					}
					break;
				case 4:
				case 6:
					if (Level->GetNumPlayerControllers() == 1 && Player && Player->Choice(1).IsNone())
					{
						++Phase;
					}
					break;
				case 7:
					Service->Leave();
					++Phase;
					break;
				case 8:
					bDone = Level->GetNetMode() == NM_Standalone && Service->State() == E::Idle;
					break;
				}
			}
			else
			{
				switch (Phase)
				{
				case 0:
					Service->TestIncompatibleJoin(Address);
					Next = Now + 3.;
					++Phase;
					break;
				case 1:
					if (Level->GetNetMode() == NM_Standalone && Service->State() == E::Idle
						&& Service->Status().Contains(TEXT("版本不一致")))
					{
						Service->Find();
						Service->Leave();
						Service->Find();
						++Phase;
					}
					break;
				case 2:
					if (Service->State() == E::Idle && Service->GetRooms().Num() == 1)
					{
						const auto Room = Service->GetRooms()[0];
						if (Room.MaxSeats == 5 && Room.Compatible() && Room.Address == Address)
						{
							Service->Join(Room.Address);
							++Phase;
						}
					}
					break;
				case 3:
				case 6:
					if (Level->GetNetMode() == NM_Client && Service->State() == E::Room && Player && Player->Seat() == 1)
					{
						Player->Choose(1, TEXT("ARC"));
						Next = Now + 1.;
						++Phase;
					}
					break;
				case 4:
				case 7:
					if (!Player || Player->Choice(1) != TEXT("ARC"))
					{
						break;
					}
					UE_LOG(LogTemp, Display, TEXT("RealmPeer guest confirmed ARC phase=%d"), Phase);
					Service->Leave();
					Next = Now + 1.;
					++Phase;
					break;
				case 5:
					if (Level->GetNetMode() == NM_Standalone && Service->State() == E::Idle)
					{
						Service->Join(Address);
						++Phase;
					}
					break;
				case 8:
					bDone = Level->GetNetMode() == NM_Standalone && Service->State() == E::Idle;
					break;
				}
			}
			if (!bDone && Now - Start < (bHost ? 70. : 38.))
			{
				return true;
			}
			UE_LOG(LogTemp, Display, TEXT("RealmPeer done=%d phase=%d"), bDone, Phase);
			FPlatformMisc::RequestExit(false);
			return false;
		}), .1f);
}

FAutoConsoleCommandWithWorldAndArgs RealmPeer(TEXT("Realm.TestLAN"), TEXT("Run in two game processes, Host or Client <expected-ip:port>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunRealmPeer));
}

#endif
