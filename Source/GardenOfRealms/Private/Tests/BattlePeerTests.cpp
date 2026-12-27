#if WITH_DEV_AUTOMATION_TESTS

#include "Commands/RealmPlayerController.h"
#include "Core/RealmEntity.h"
#include "Core/RealmGameState.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Network/RealmLanSessionService.h"
#include "Network/RealmLobbyController.h"
#include "Units/RealmUnit.h"
#include "UnrealClient.h"

namespace
{
void RunBattlePeer(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::Game || Args.IsEmpty())
	{
		return;
	}
	const bool bHost = Args[0] == TEXT("Host");
	if (!bHost && Args.Num() != 2)
	{
		return;
	}
	const FString Address = bHost ? FString() : Args[1];
	auto* Service = World->GetGameInstance()->GetSubsystem<URealmLanSessionService>();
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(Service,
		[Service, Start, Address, bHost, Phase = 0, Next = Start, Home = FVector::ZeroVector, Own = 0u, Enemy = 0u](float) mutable
		{
			const double Now = FPlatformTime::Seconds();
			if (Now - Start > 66.)
			{
				UE_LOG(LogTemp, Error, TEXT("BattlePeer timeout phase=%d"), Phase);
				FPlatformMisc::RequestExit(false);
				return false;
			}
			auto* Level = Service->GetWorld();
			if (!Level || !Level->HasBegunPlay() || Now < Next)
			{
				return true;
			}
			auto* Local = Service->GetGameInstance()->GetFirstLocalPlayerController();
			auto* Lobby = Cast<ARealmLobbyController>(Local);
			if (Phase == 0 && Lobby)
			{
				bHost ? Service->Host(2) : Service->Join(Address);
				++Phase;
				return true;
			}
			if (Lobby && Phase == 1 && Lobby->Snapshot().Seats.Num() == 2)
			{
				if (bHost && !Lobby->Choice(0).IsNone() && Lobby->IsSeatReady(1))
				{
					Lobby->Ready(true);
					Lobby->Launch();
					++Phase;
				}
				else if (bHost && Lobby->Choice(0).IsNone())
				{
					Lobby->Choose(0, TEXT("FED"));
				}
				else if (!bHost && Lobby->Seat() == 1 && Lobby->Choice(0) == TEXT("FED"))
				{
					if (Lobby->Choice(1).IsNone())
					{
						Lobby->Choose(1, TEXT("EMR"));
					}
					else if (!Lobby->IsSeatReady(1))
					{
						Lobby->Ready(true);
						++Phase;
					}
				}
				Next = Now + .25;
				return true;
			}
			auto* PC = Cast<ARealmPlayerController>(Local);
			const auto* Public = Level->GetGameState<ARealmGameState>();
			if (!PC || PC->Countdown() || !Public || Public->AliveCount() != 2 || !PC->BattleView().Step)
			{
				return true;
			}
			const auto& View = PC->BattleView();
			auto* Registry = Level->GetSubsystem<URealmEntityRegistry>();
			const auto* Scout = View.Own(bHost ? TEXT("FED_U02") : TEXT("EMR_U02"));
			const auto* Refinery = View.Own(bHost ? TEXT("FED_B02") : TEXT("EMR_B02"));
			if (!Scout || !Refinery || PC->GetSeatId() != (bHost ? 0 : 1))
			{
				return true;
			}
			auto Capture = [bHost](const FString& State)
			{
				FString Path;
				if (FParse::Value(FCommandLine::Get(), TEXT("RealmPeerShot="), Path))
				{
					FScreenshotRequest::RequestScreenshot(Path + (bHost ? TEXT("-host-") : TEXT("-guest-")) + State + TEXT(".png"), true, false);
				}
			};
			if (Phase == 2)
			{
				Own = Scout->Id;
				Home = Scout->Location;
				UE_LOG(LogTemp, Display, TEXT("BattlePeer started seat=%d own=%u wallet=%d visible=%d alive=%d"), View.Seat, Own, View.Balance, View.Entities.Num(), Public->AliveCount());
				if (!bHost)
				{
					FVector2D Pixel;
					PC->ProjectWorldLocationToScreen(Refinery->Location, Pixel);
					PC->SelectScreen(Pixel, Pixel, false, false);
					if (!PC->OrderProduction(TEXT("EMR_U01")))
					{
						return true;
					}
				}
				Next = Now + (bHost ? 2.5 : .6);
				++Phase;
				return true;
			}
			if (Phase == 3 && bHost)
			{
				for (TActorIterator<ARealmUnit> It(Level); It; ++It)
				{
					if (It->GetDefinitionId() == TEXT("EMR_U02"))
					{
						Enemy = It->GetEntityId();
						Registry->Find(Own)->SetActorLocation(It->GetActorLocation() + FVector(0,650,0));
						++Phase;
						Next = Now + 1.8;
						return true;
					}
				}
			}
			if (!bHost && Phase == 3 && !Refinery->Jobs.IsEmpty() && View.Balance < 2000)
			{
				UE_LOG(LogTemp, Display, TEXT("BattlePeer private production=%s wallet=%d"), *Refinery->Jobs[0].Definition.ToString(), View.Balance);
				Capture(TEXT("production"));
				const auto* Core = View.Own(TEXT("EMR_B01"));
				FVector2D Pixel;
				if (!Core || !PC->ProjectWorldLocationToScreen(Core->Location, Pixel))
				{
					return true;
				}
				PC->ChooseBuilding(TEXT("EMR_B04"));
				PC->ConfirmBuilding(Pixel);
				if (PC->BlueprintId.IsNone() || !PC->GetSelectionMessage().Contains(TEXT("等待房主确认")))
				{
					UE_LOG(LogTemp, Error, TEXT("BattlePeer unexpected early build confirmation"));
					FPlatformMisc::RequestExit(false);
					return false;
				}
				Next = Now + .25;
				Phase = 10;
				return true;
			}
			if (Phase == 10)
			{
				if (PC->BlueprintId != TEXT("EMR_B04") || !PC->GetSelectionMessage().Contains(TEXT("目的地不可用")))
				{
					return true;
				}
				UE_LOG(LogTemp, Display, TEXT("BattlePeer rejected occupied core, preview retained"));
				Phase = 4;
			}
			if (Phase == 4)
			{
				const auto* Opponent = View.Entities.FindByPredicate([bHost](const auto& Item)
				{
					return Item.Definition == (bHost ? TEXT("EMR_U02") : TEXT("FED_U02"));
				});
				if (!Opponent || !Opponent->Jobs.IsEmpty() || !Opponent->Waypoints.IsEmpty() || !Registry->Find(Opponent->Id))
				{
					return true;
				}
				Enemy = Opponent->Id;
				for (const auto& Item : View.Entities)
				{
					if (Item.Owner != View.Seat && (!Item.Jobs.IsEmpty() || !Item.Waypoints.IsEmpty()))
					{
						UE_LOG(LogTemp, Error, TEXT("BattlePeer other seat's queue leaked"));
						FPlatformMisc::RequestExit(false);
						return false;
					}
				}
				UE_LOG(LogTemp, Display, TEXT("BattlePeer contact enemy=%u visible=%d wallet=%d"), Enemy, View.Entities.Num(), View.Balance);
				if (!bHost)
				{
					FRealmOrder Order;
					Order.Sequence = 3;
					Order.Kind = ERealmOrderKind::Stop;
					Order.UnitIds = {Enemy};
					PC->ServerSubmitOrder(Order);
					PC->ServerSubmitOrder(Order);
				}
				else
				{
					Capture(TEXT("away"));
				}
				++Phase;
				Next = Now + .5;
				return true;
			}
			if (Phase == 5)
			{
				if (bHost)
				{
					Registry->Find(Own)->SetActorLocation(Home);
				}
				else
				{
					Capture(TEXT("contact"));
				}
				++Phase;
				Next = Now + .8;
				return true;
			}
			if (Phase == 6 && !View.Entities.ContainsByPredicate([Enemy](const auto& Row) { return Row.Id == Enemy || Row.ShotTargets.Contains(Enemy); })
				&& (bHost ? Registry->Find(Enemy) && Registry->Find(Enemy)->IsHidden() : !Registry->Find(Enemy)))
			{
				UE_LOG(LogTemp, Display, TEXT("BattlePeer hidden enemy=%u visible=%d wallet=%d"), Enemy, View.Entities.Num(), View.Balance);
				Capture(TEXT("hidden"));
				++Phase;
				Next = Now + (bHost ? 5. : 1.);
				return true;
			}
			if (Phase == 7 && !bHost)
			{
				// Sequence 3 was consumed by the deliberate replay. A fresh request must still work.
				FRealmOrder Order;
				Order.Sequence = 4;
				Order.Kind = ERealmOrderKind::Move;
				Order.UnitIds = {Own};
				Order.Destination = Home + FVector(0,-1200.,0);
				PC->ServerSubmitOrder(Order);
				++Phase;
				Next = Now + .5;
				return true;
			}
			if ((Phase == 7 && bHost) || (Phase == 8 && FVector::Dist2D(Scout->Location, Home) > 180.))
			{
				UE_LOG(LogTemp, Display, TEXT("BattlePeer passed seat=%d"), View.Seat);
				FPlatformMisc::RequestExit(false);
				return false;
			}
			return true;
		}), .1f);
}

FAutoConsoleCommandWithWorldAndArgs BattlePeer(TEXT("Realm.TestBattle"), TEXT("Run paired battle visibility fixture"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunBattlePeer));
}

#endif
