#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Commands/RealmOrderRouter.h"
#include "Containers/Ticker.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmGameState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Network/RealmLanSessionService.h"
#include "Network/RealmLobbyController.h"

namespace
{
void RunDisconnectPeer(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::Game || Args.Num() < 2)
	{
		return;
	}
	const bool bHost = Args[0] == TEXT("Host");
	const FString Scenario = Args[1];
	if ((!bHost && Args.Num() != 3) || (Scenario != TEXT("Takeover") && Scenario != TEXT("Abort") && Scenario != TEXT("Lost") && Scenario != TEXT("Surrender")))
	{
		return;
	}
	const FString Address = bHost ? FString() : Args[2];
	auto* Service = World->GetGameInstance()->GetSubsystem<URealmLanSessionService>();
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(Service,
		[Service, Start, Address, bHost, Scenario, Phase = 0, Next = Start, Job = 0u](float) mutable
		{
			const double Now = FPlatformTime::Seconds();
			auto Done = [bHost, &Scenario]()
			{
				UE_LOG(LogTemp, Display, TEXT("DisconnectPeer passed %s host=%d"), *Scenario, bHost);
				FPlatformMisc::RequestExit(false);
				return false;
			};
			if (Now - Start > 80.)
			{
				UE_LOG(LogTemp, Error, TEXT("DisconnectPeer timeout phase=%d"), Phase);
				FPlatformMisc::RequestExit(false);
				return false;
			}
			auto* Level = Service->GetWorld();
			if (!Level || !Level->HasBegunPlay() || Now < Next)
			{
				return true;
			}
			auto* Local = Service->GetGameInstance()->GetFirstLocalPlayerController();
			if (auto* Room = Cast<ARealmLobbyController>(Local))
			{
				if (Phase == 0)
				{
					bHost ? Service->Host(5) : Service->Join(Address);
					++Phase;
				}
				else if (Phase == 1 && Room->Snapshot().Seats.Num() == 5)
				{
					if (bHost && Room->Choice(0).IsNone())
					{
						Room->Choose(0, TEXT("FED"));
						const FName Bots[] = {TEXT("ARC"), TEXT("TAI"), TEXT("NGT")};
						for (uint8 Seat = 2; Seat < 5; ++Seat)
						{
							Room->ConfigureAI(Seat, true);
							Room->Choose(Seat, Bots[Seat - 2]);
						}
					}
					else if (bHost && Room->IsSeatReady(1))
					{
						Room->Ready(true);
						Room->Launch();
						++Phase;
					}
					else if (!bHost && Room->Choice(4) == TEXT("NGT") && Room->Seat() == 1)
					{
						if (Room->Choice(1).IsNone())
						{
							Room->Choose(1, TEXT("EMR"));
						}
						else if (Room->IsSeatReady(1))
						{
							++Phase;
						}
						else
						{
							Room->Ready(true);
						}
					}
				}
				else if (Phase >= 2 && Level->GetNetMode() == NM_Standalone && Service->State() == ERealmSessionAction::Idle)
				{
					if (bHost || Scenario == TEXT("Takeover") || Scenario == TEXT("Surrender") || (Service->ShouldReopenBrowser()
						&& Service->Status().Contains(Scenario == TEXT("Abort") ? TEXT("中止会战") : TEXT("房主连接中断"))))
					{
						return Done();
					}
				}
				Next = Now + .2;
				return true;
			}
			auto* PC = Cast<ARealmPlayerController>(Local);
			const auto* State = Level->GetGameState<ARealmGameState>();
			if (!PC || PC->Countdown() || !State || !State->Step())
			{
				return true;
			}
			Phase = FMath::Max(Phase, 2);
			if (Scenario == TEXT("Surrender"))
			{
				if (!bHost && Phase == 2 && PC->BattleView().Step && PC->Surrender())
				{
					++Phase;
				}
				else if (!bHost && Phase == 3 && PC->IsEliminated() && PC->BattleView().Entities.IsEmpty())
				{
					PC->RequestExit();
					PC->RequestExit();
					++Phase;
				}
				else if (bHost && State->Eliminated(1) && Level->GetNumPlayerControllers() == 1
					&& State->Step() > State->TimePlayed(1) + 20 && State->AliveCount() == 4 && State->Takeovers().IsEmpty())
				{
					return Done();
				}
				return true;
			}
			if (Scenario != TEXT("Takeover"))
			{
				if (State->IsFinished() || State->Winner() != INDEX_NONE)
				{
					UE_LOG(LogTemp, Error, TEXT("DisconnectPeer unexpected result"));
					FPlatformMisc::RequestExit(false);
					return false;
				}
				if (bHost && Phase == 2 && State->Step() > 40)
				{
					if (Scenario == TEXT("Lost"))
					{
						return Done();
					}
					PC->RequestExit();
					PC->RequestExit();
					++Phase;
				}
				return true;
			}
			if (!bHost)
			{
				const auto* Station = PC->BattleView().Own(TEXT("EMR_B02"));
				if (Station && Phase == 2)
				{
					FRealmOrder Order;
					Order.Kind = ERealmOrderKind::Produce;
					Order.Sequence = 407;
					Order.UnitIds = {Station->Id};
					Order.DefinitionId = TEXT("EMR_U01");
					PC->ServerSubmitOrder(Order);
					Next = Now + .6;
					++Phase;
				}
				else if (Station && Phase == 3 && !Station->Jobs.IsEmpty() && Station->Jobs[0].Paid > 0)
				{
					UE_LOG(LogTemp, Display, TEXT("DisconnectPeer leaving job=%u paid=%d"), Station->Jobs[0].Id, Station->Jobs[0].Paid);
					PC->RequestExit();
					PC->RequestExit();
					++Phase;
				}
				return true;
			}
			auto* Mode = Level->GetAuthGameMode<ARealmGameMode>();
			if (Phase == 2)
			{
				PC->Surrender();
				++Phase;
			}
			if (Phase == 3 && PC->IsEliminated() && State->AliveCount() == 4)
			{
				const auto View = Mode->BuildSeatView(1);
				const auto* Station = View.Own(TEXT("EMR_B02"));
				if (Station && !Station->Jobs.IsEmpty())
				{
					const auto& Item = Station->Jobs[0];
					if (State->Takeovers().IsEmpty())
					{
						Job = Item.Id;
					}
					else if (State->Takeovers().Num() == 1 && State->Takeovers()[0] == 1 && Item.Id == Job
						&& Item.Paid > 0 && Level->GetSubsystem<URealmOrderRouter>()->LastConsumed(1) > 407)
					{
						UE_LOG(LogTemp, Display, TEXT("DisconnectPeer AI job=%u paid=%d balance=%d sequence=%u"),
							Item.Id, Item.Paid, View.Balance, Level->GetSubsystem<URealmOrderRouter>()->LastConsumed(1));
						for (uint8 Seat = 2; Seat < 5; ++Seat)
						{
							Mode->FindComponentByClass<URealmCombatComponent>()->Surrender(Seat);
						}
						++Phase;
					}
				}
			}
			if (Phase == 4 && State->IsFinished() && State->Winner() == 1)
			{
				UE_LOG(LogTemp, Display, TEXT("DisconnectPeer winner=1"));
				return Done();
			}
			return true;
		}), .05f);
}

FAutoConsoleCommandWithWorldAndArgs DisconnectPeer(TEXT("Realm.TestDisconnect"), TEXT("Host or Client, Takeover/Abort/Lost/Surrender, optional address"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunDisconnectPeer));
}

#endif
