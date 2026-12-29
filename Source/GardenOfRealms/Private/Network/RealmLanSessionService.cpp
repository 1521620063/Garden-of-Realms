#include "Network/RealmLanSessionService.h"

#include "Engine/Engine.h"
#include "Core/RealmMatchTravel.h"
#include "Network/RealmTravelCoordinator.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Kismet/GameplayStatics.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystemUtils.h"

namespace
{
using EAction = ERealmSessionAction;
const FName RulesKey(TEXT("GORRules"));
const FName ContentKey(TEXT("GORContent"));
}

void URealmLanSessionService::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	NetworkHandle = GEngine->OnNetworkFailure().AddWeakLambda(this,
		[this](UWorld* World, UNetDriver* Driver, ENetworkFailure::Type, const FString& Error)
		{
			if (!World && Driver)
			{
				if (const auto* Context = GEngine->GetWorldContextFromPendingNetGameNetDriver(Driver))
				{
					World = Context->World();
				}
			}
			Failed(World, Error);
		});
	TravelHandle = GEngine->OnTravelFailure().AddWeakLambda(this,
		[this](UWorld* World, ETravelFailure::Type, const FString& Error)
		{
			if (World && World == GetWorld() && State() == EAction::Room && Seats > 0)
			{
				HostTravelFailed();
				return;
			}
			Failed(World, Error);
		});
}

void URealmLanSessionService::Unbind()
{
	if (Sessions)
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
		if (Search && Search->SearchState == EOnlineAsyncTaskState::InProgress)
		{
			Sessions->CancelFindSessions();
		}
	}
	Search.Reset();
}

void URealmLanSessionService::Deinitialize()
{
	GEngine->OnNetworkFailure().Remove(NetworkHandle);
	GEngine->OnTravelFailure().Remove(TravelHandle);
	Unbind();
	if (Seats && Sessions && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
	Sessions.Reset();
	Completed.Clear();
	Super::Deinitialize();
}

bool URealmLanSessionService::Start(EAction Action)
{
	if (!Flow.Begin(Action))
	{
		Completed.Broadcast({Action, false, TEXT("请先结束当前操作"), {}});
		return false;
	}
	Message.Reset();
	if (Action == EAction::Find || Action == EAction::Host)
	{
		Rooms.Reset();
		Sessions = Online::GetSessionInterface(GetWorld(), TEXT("NULL"));
		if (!Sessions)
		{
			Finish(Action, false, TEXT("局域网服务不可用"));
			return false;
		}
	}
	return true;
}

void URealmLanSessionService::Finish(EAction Action, bool bSuccess, const FString& Reason)
{
	if (!Flow.Finish(Action, bSuccess))
	{
		return;
	}
	Unbind();
	bRetry = !bSuccess && (Action == EAction::Join || Action == EAction::Leave || Action == EAction::Host);
	Message = Reason;
	UE_LOG(LogTemp, Display, TEXT("RealmLAN action=%d success=%d rooms=%d %s"),
		int32(Action), bSuccess, Rooms.Num(), *Message);
	Completed.Broadcast({Action, bSuccess, Message, Rooms});
}

void URealmLanSessionService::Host(int32 MaxSeats)
{
	if (!Start(EAction::Host))
	{
		return;
	}
	if (MaxSeats < 2 || MaxSeats > MaxRealmSeats || Sessions->GetNamedSession(NAME_GameSession))
	{
		Finish(EAction::Host, false, TEXT("请选择 2 至 5 席，或先退出已有房间"));
		return;
	}
	// Null captures the listening port when the advertised session is created.
	if (!GetGameInstance()->EnableListenServer(true))
	{
		GetGameInstance()->EnableListenServer(false);
		Finish(EAction::Host, false, TEXT("无法监听游戏端口，请检查网络后重试"));
		return;
	}
	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = MaxSeats;
	Settings.bIsLANMatch = true;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = false;
	Settings.Set(RulesKey, RealmLanRulesVersion, EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(ContentKey, RealmContentRevision, EOnlineDataAdvertisementType::ViaOnlineService);
	Seats = MaxSeats;
	CreateHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnCreated));
	if (!Sessions->CreateSession(0, NAME_GameSession, Settings) && State() == EAction::Host)
	{
		OnCreated(NAME_GameSession, false);
	}
}

void URealmLanSessionService::OnCreated(FName Name, bool bSuccess)
{
	if (Name != NAME_GameSession || State() != EAction::Host)
	{
		return;
	}
	if (!bSuccess)
	{
		Seats = 0;
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"), true);
		Finish(EAction::Host, false, TEXT("无法创建房间，请检查网络后重试"));
		return;
	}
	FString Address;
	Sessions->GetResolvedConnectString(Name, Address);
	Finish(EAction::Host, true, Address);
}

void URealmLanSessionService::Find()
{
	if (!Start(EAction::Find))
	{
		return;
	}
	Search = MakeShared<FOnlineSessionSearch>();
	Search->bIsLanQuery = true;
	FindHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::OnFound));
	if (!Sessions->FindSessions(0, Search.ToSharedRef()))
	{
		OnFound(false);
	}
}

void URealmLanSessionService::OnFound(bool bSuccess)
{
	if (State() != EAction::Find || !Search)
	{
		return;
	}
	if (!bSuccess)
	{
		Finish(EAction::Find, false, TEXT("搜索失败，可重试或输入地址直连"));
		return;
	}
	for (const auto& Result : Search->SearchResults)
	{
		const auto& Settings = Result.Session.SessionSettings;
		FRealmSessionRoom Room;
		Room.MaxSeats = Settings.NumPublicConnections;
		if (Settings.bIsLANMatch && Settings.Get(RulesKey, Room.RulesVersion)
			&& Settings.Get(ContentKey, Room.ContentRevision)
			&& Sessions->GetResolvedConnectString(Result, NAME_GamePort, Room.Address)
			&& !Flow.Endpoint(Room.Address).IsEmpty()
			&& !Rooms.ContainsByPredicate([&Room](const auto& Other) { return Other.Address == Room.Address; }))
		{
			Rooms.Add(Room);
		}
	}
	Finish(EAction::Find, true, Rooms.IsEmpty() ? TEXT("未发现房间，可重新搜索或输入地址直连") : TEXT("请选择房间"));
}

void URealmLanSessionService::Join(const FString& Address)
{
	Connect(Address, RealmLanRulesVersion, RealmContentRevision);
}

void URealmLanSessionService::Connect(const FString& Address, int32 Rules, int32 Content)
{
	if (!Start(EAction::Join))
	{
		return;
	}
	const FString Target = Flow.Endpoint(Address);
	APlayerController* Local = GetGameInstance()->GetFirstLocalPlayerController();
	if (Target.IsEmpty() || !Local)
	{
		Finish(EAction::Join, false, TEXT("请输入主机 IPv4 地址，可附加端口"));
		return;
	}
	for (const auto& Room : Rooms)
	{
		if (Room.Address == Target && !Room.Compatible())
		{
			Finish(EAction::Join, false, TEXT("房间版本不兼容，请更新后重新搜索"));
			return;
		}
	}
	// Both discovery and manual entry use the same travel and server admission path.
	Local->ClientTravel(Target + FString::Printf(TEXT("?GORRules=%d?GORContent=%d"),
		Rules, Content), TRAVEL_Absolute);
}

void URealmLanSessionService::Arrived()
{
	Finish(EAction::Join, true, TEXT("已加入房间"));
}

void URealmLanSessionService::Failed(UWorld* World, const FString& Reason)
{
	if (!World || World != GetWorld())
	{
		return;
	}
	if (State() == EAction::Join)
	{
		Finish(EAction::Join, false, TEXT("加入失败  ") + Reason);
	}
	else if (State() == EAction::Room && Seats == 0)
	{
		Flow.Begin(EAction::Leave);
		Finish(EAction::Leave, false, TEXT("房主连接中断  ") + Reason);
	}
}

void URealmLanSessionService::HostTravelFailed()
{
	// Engine travel failure tears down the listen driver. Do not restore disconnected seats.
	auto* Instance = GetGameInstance();
	Instance->GetSubsystem<URealmMatchTravel>()->Consume(TEXT(""), false);
	auto* Travel = Instance->GetSubsystem<URealmTravelCoordinator>();
	Travel->ReturnToLobby();
	Travel->Gate = FRealmLoadGate();
	Travel->bReturning = false;
	Travel->bLoadFailed = false;
	if (State() == EAction::Room && Seats > 0)
	{
		bFailedTravel = true;
		Leave();
	}
	else if (GetWorld()->GetNetMode() == NM_ListenServer)
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"), true);
	}
}

void URealmLanSessionService::HostAborted()
{
	if (State() == EAction::Room && !Seats && Flow.Begin(EAction::Leave))
	{
		Rooms.Reset();
		Finish(EAction::Leave, false, TEXT("房主已中止会战，本局不计胜负"));
	}
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"), true);
}

void URealmLanSessionService::Leave()
{
	const EAction Previous = State();
	if (!Start(EAction::Leave))
	{
		return;
	}
	Unbind();
	if (Previous == EAction::Join)
	{
		GEngine->CancelPending(GetWorld());
	}
	Rooms.Reset();
	if (Seats && Sessions && Sessions->GetNamedSession(NAME_GameSession))
	{
		if (!Sessions->DestroySession(NAME_GameSession,
			FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::OnDestroyed)))
		{
			OnDestroyed(NAME_GameSession, false);
		}
		return;
	}
	OnDestroyed(NAME_GameSession, true);
}

void URealmLanSessionService::OnDestroyed(FName Name, bool bSuccess)
{
	if (Name != NAME_GameSession || State() != EAction::Leave)
	{
		return;
	}
	Seats = 0;
	if (GetWorld()->GetNetMode() != NM_Standalone)
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"), true);
	}
	if (bFailedTravel)
	{
		bFailedTravel = false;
		Finish(EAction::Leave, false, TEXT("地图加载失败，请检查地图后重新建房"));
		return;
	}
	Finish(EAction::Leave, bSuccess, bSuccess ? TEXT("已退出") : TEXT("销毁房间失败"));
}
