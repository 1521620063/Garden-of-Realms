#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Commands/RealmOrderRouter.h"
#include "Containers/Ticker.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmHarvestComponent.h"
#include "Economy/RealmEconomyComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Network/RealmLanSessionService.h"
#include "Network/RealmLobbyController.h"
#include "Network/RealmTravelCoordinator.h"

namespace
{
void FinishFixture(UWorld* World)
{
	auto* Mode = World ? World->GetAuthGameMode<ARealmGameMode>() : nullptr;
	const auto* Config = Mode ? Mode->GetMatchConfig() : nullptr;
	if (!Config || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	const uint8 Last = Config->Seats.Num() - 1;
	auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
	auto* Harvest = Mode->FindComponentByClass<URealmHarvestComponent>();
	const auto Step = World->GetGameState<ARealmGameState>()->Step();
	if (World->WorldType == EWorldType::PIE && FParse::Param(FCommandLine::Get(), TEXT("RealmReportPIE")))
	{
		Harvest->GetEconomy(0)->Refund(17);
		Harvest->GetEconomy(1)->Refund(39);
	}
	for (uint8 Seat = 0; Seat < Last; ++Seat)
	{
		Combat->ScheduleImpact(Last, Harvest->GetCore(Seat), 10000, Step + 1);
	}
}

FAutoConsoleCommandWithWorld FinishCommand(TEXT("Realm.TestFinish"), TEXT("Resolve simultaneous core losses in a LAN fixture"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&FinishFixture));

void CheckReport(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || !FParse::Param(FCommandLine::Get(), TEXT("RealmReportPIE")))
	{
		return;
	}
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	auto* Mode = World->GetAuthGameMode<ARealmGameMode>();
	const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	const int32 Seat = Player ? Player->GetSeatId() : INDEX_NONE;
	const auto* Stats = Player ? (Combat ? Combat->Report(Seat) : Player->GetPrivateReport()) : nullptr;
	if (!Stats || !Player->HasResult() || !Stats->bFullHistory || Stats->Refunded != (Seat == 0 ? 17 : 39)
		|| Stats->Income != Stats->CoreIncome + Stats->Collected || Stats->BuildingsLost != 1)
	{
		UE_LOG(LogTemp, Error, TEXT("GARDEN report failed seat=%d"), Seat);
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("GARDEN report passed seat=%d refund=%lld income=%lld"), Seat, Stats->Refunded, Stats->Income);
}

FAutoConsoleCommandWithWorld ReportCommand(TEXT("Realm.TestReport"), TEXT("Check private result in rematch PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&CheckReport));

void RunRematchPeer(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::Game || Args.Num() < 4)
	{
		return;
	}
	const bool bHost = Args[0] == TEXT("Host");
	const int32 Count = FCString::Atoi(*Args[1]);
	const int32 Humans = FCString::Atoi(*Args[2]);
	const int32 Rounds = FCString::Atoi(*Args[3]);
	if ((!bHost && Args.Num() != 5) || Count < 2 || Count > 5 || Humans < 2 || Humans > Count || Rounds < 1)
	{
		return;
	}
	const FString Address = bHost ? FString() : Args[4];
	auto* Service = World->GetGameInstance()->GetSubsystem<URealmLanSessionService>();
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(Service,
		[Service, Start, Address, Count, Humans, Rounds, bHost, Phase = 0, Played = 0, Next = Start, Seat = MAX_uint8](float) mutable
		{
			const double Now = FPlatformTime::Seconds();
			auto Fail = [Phase, Played](const TCHAR* Reason)
			{
				UE_LOG(LogTemp, Error, TEXT("RematchPeer failed phase=%d played=%d %s"), Phase, Played, Reason);
				FPlatformMisc::RequestExit(false);
				return false;
			};
			if (Now - Start > 85. + 18. * Rounds)
			{
				return Fail(TEXT("timeout"));
			}
			auto* Level = Service->GetWorld();
			if (!Level || !Level->HasBegunPlay() || Now < Next)
			{
				return true;
			}
			auto* Local = Service->GetGameInstance()->GetFirstLocalPlayerController();
			const FName Codes[] = {TEXT("FED"), TEXT("EMR"), TEXT("ARC"), TEXT("TAI"), TEXT("NGT")};
			if (auto* Room = Cast<ARealmLobbyController>(Local))
			{
				if (!Phase)
				{
					bHost ? Service->Host(Count) : Service->Join(Address);
					++Phase;
					return true;
				}
				const auto& Snapshot = Room->Snapshot();
				if (Snapshot.Seats.Num() != Count || Snapshot.bLocked || Room->Seat() >= Humans)
				{
					return true;
				}
				if (Phase == 4 || Phase == 5)
				{
					if (Room->Seat() != Seat || Room->IsSeatReady(Seat) || Room->Notice().Contains(TEXT("失败")))
					{
						return Fail(TEXT("stale occupant or ready flag"));
					}
					for (int32 I = 0; I < Count; ++I)
					{
						if (Room->Choice(I) != Codes[I])
						{
							return Fail(TEXT("lost choice"));
						}
					}
					UE_LOG(LogTemp, Display, TEXT("RematchPeer return=%d seat=%d revision=%u"), Played, Seat, Snapshot.Revision);
					Phase = 1;
					Next = Now + (Played == Rounds && bHost ? 2. : .35);
					return true;
				}
				if (Phase != 1)
				{
					return true;
				}
				if (Played == Rounds)
				{
					UE_LOG(LogTemp, Display, TEXT("RematchPeer passed seats=%d humans=%d rounds=%d seat=%d"), Count, Humans, Played, Seat);
					FPlatformMisc::RequestExit(false);
					return false;
				}
				Next = Now + .35;
				Seat = Room->Seat();
				if (bHost && Room->Choice(0).IsNone())
				{
					Room->Choose(0, Codes[0]);
					for (uint8 I = Humans; I < Count; ++I)
					{
						Room->ConfigureAI(I, true);
						Room->Choose(I, Codes[I]);
					}
				}
				else if (!bHost && Room->Choice(Seat).IsNone())
				{
					Room->Choose(Seat, Codes[Seat]);
				}
				else if (!bHost && !Room->IsSeatReady(Seat))
				{
					Room->Ready(true);
				}
				else if (bHost)
				{
					for (uint8 I = 1; I < Humans; ++I)
					{
						if (!Room->IsSeatReady(I))
						{
							return true;
						}
					}
					Room->Ready(true);
					Room->Launch();
					Phase = 2;
				}
				return true;
			}
			auto* PC = Cast<ARealmPlayerController>(Local);
			const auto* State = Level->GetGameState<ARealmGameState>();
			if (!PC || PC->Countdown() || !State || !State->Step())
			{
				return true;
			}
			if (Phase <= 2 && PC->BattleView().Step)
			{
				const auto& View = PC->BattleView();
				const auto* Station = View.Own(View.Type(TEXT("_B02")));
				if (View.Seat != Seat || View.Civilization != Codes[Seat] || View.Balance < 2000 || !View.Technologies.IsEmpty()
					|| !Station || !Station->Jobs.IsEmpty() || State->AliveCount() != Count || !State->Takeovers().IsEmpty()
					|| PC->HasResult() || PC->IsEliminated() || PC->GetPrivateReport())
				{
					return Fail(TEXT("stale battle state"));
				}
				FRealmOrder Order;
				Order.Kind = ERealmOrderKind::Produce;
				Order.Sequence = 1;
				Order.UnitIds = {Station->Id};
				Order.DefinitionId = View.Type(TEXT("_U01"));
				PC->ServerSubmitOrder(Order);
				Phase = 3;
				Next = Now + .25;
				return true;
			}
			if (Phase == 3 && bHost && !State->IsFinished())
			{
				auto* Mode = Level->GetAuthGameMode<ARealmGameMode>();
				for (uint8 I = 0; I < Humans; ++I)
				{
					const auto View = Mode->BuildSeatView(I);
					const auto* Station = View.Own(View.Type(TEXT("_B02")));
					if (!Station || Station->Jobs.Num() != 1 || Station->Jobs[0].Paid <= 0 ||
						Level->GetSubsystem<URealmOrderRouter>()->LastConsumed(I) != 1)
					{
						return true;
					}
				}
				FinishFixture(Level);
				Next = Now + .05;
				return true;
			}
			if (Phase == 3 && State->IsFinished() && PC->HasResult())
			{
				if (State->Winner() != Count - 1 || (!bHost && !PC->GetPrivateReport()))
				{
					return Fail(TEXT("incorrect result"));
				}
				++Played;
				UE_LOG(LogTemp, Display, TEXT("RematchPeer round=%d seat=%d winner=%d step=%lld"), Played, Seat, State->Winner(), State->Step());
				Phase = 4;
				Next = Now;
				return true;
			}
			if (Phase == 4 && bHost && !PC->ReturnAfterResult())
			{
				return Fail(TEXT("return denied"));
			}
			if (Phase == 4 && bHost)
			{
				Phase = 5;
			}
			return true;
		}), .05f);
}

FAutoConsoleCommandWithWorldAndArgs RematchPeer(TEXT("Realm.TestRematch"), TEXT("Host/Client seats humans rounds [address]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunRematchPeer));
}

#endif
