#include "Network/RealmLobbyController.h"

#include "Core/RealmGameMode.h"
#include "Engine/GameInstance.h"
#include "Network/RealmLanSessionService.h"
#include "UI/RealmLobby.h"

ARealmLobbyController::ARealmLobbyController()
{
	static ConstructorHelpers::FClassFinder<URealmLobby> Panel(TEXT("/Game/UI/WBP_Lobby"));
	LobbyClass = Panel.Class;
}

void ARealmLobbyController::DisplayLobby(URealmBootMenu* Parent)
{
	if (auto* Panel = CreateWidget<URealmLobby>(this, LobbyClass))
	{
		Panel->Open(Parent);
	}
}

void ARealmLobbyController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController() && GetNetMode() == NM_Client)
	{
		GetGameInstance()->GetSubsystem<URealmLanSessionService>()->Arrived();
		DisplayLobby(nullptr);
	}
}

void ARealmLobbyController::Choose(uint8 Target, FName Civilization)
{
	ServerChoose(Target, Civilization, LocalView.Revision);
}

void ARealmLobbyController::Ready(bool bReady)
{
	ServerReady(bReady, LocalView.Revision);
}

bool ARealmLobbyController::IsSeatReady(uint8 Target) const
{
	return LocalView.Seats.IsValidIndex(Target) && LocalView.Seats[Target].bReady;
}

void ARealmLobbyController::Launch()
{
	ServerLaunch(LocalView.Revision);
}

void ARealmLobbyController::ServerReady_Implementation(bool bReady, uint32 Revision)
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>())
	{
		Mode->PublishLobby(this, Mode->Lobby.SetReady(AssignedSeat, bReady, Revision));
	}
}

void ARealmLobbyController::ServerLaunch_Implementation(uint32 Revision)
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>())
	{
		if (AssignedSeat != 0)
		{
			Mode->PublishLobby(this, ERealmLobbyResult::Denied);
		}
		else if (!Mode->LaunchLobby(Revision))
		{
			Mode->PublishLobby(this, ERealmLobbyResult::NotReady);
		}
	}
}

void ARealmLobbyController::ConfigureAI(uint8 Target, bool bEnabled)
{
	ServerAI(Target, bEnabled, LocalView.Revision);
}

int32 ARealmLobbyController::ComputerLevel(uint8 Target) const
{
	return LocalView.Seats.IsValidIndex(Target) && LocalView.Seats[Target].ControllerKind == ERealmControllerKind::AI
		? int32(LocalView.Seats[Target].Difficulty) : INDEX_NONE;
}

void ARealmLobbyController::SetComputerLevel(uint8 Target, int32 Level)
{
	// Only the listen host can change this setting. Guests receive the published snapshot.
	if (!HasAuthority() || AssignedSeat != 0)
	{
		Last = ERealmLobbyResult::Denied;
		Refresh.Broadcast();
		return;
	}
	if (auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>())
	{
		const auto Result = Level >= 0 && Level <= int32(ERealmAIDifficulty::Hard)
			? Mode->Lobby.SetDifficulty(AssignedSeat, Target, ERealmAIDifficulty(Level), LocalView.Revision)
			: ERealmLobbyResult::Invalid;
		Mode->PublishLobby(this, Result);
	}
}

void ARealmLobbyController::ServerChoose_Implementation(uint8 Target, FName Civilization, uint32 Revision)
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>())
	{
		Mode->PublishLobby(this, Mode->Lobby.ChooseFor(AssignedSeat, Target, Civilization, Revision));
	}
}

void ARealmLobbyController::ServerAI_Implementation(uint8 Target, bool bEnabled, uint32 Revision)
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>())
	{
		Mode->PublishLobby(this, Mode->Lobby.SetAI(AssignedSeat, Target, bEnabled, Revision));
	}
}

void ARealmLobbyController::AskSwap(uint8 From, uint8 To)
{
	ServerRequestSwap(From, To, LocalView.Revision);
}

void ARealmLobbyController::AnswerSwap(int64 RequestId, bool bConfirm)
{
	if (RequestId > 0 && RequestId <= MAX_uint32)
	{
		ServerAnswerSwap(uint32(RequestId), bConfirm, LocalView.Revision);
	}
}

void ARealmLobbyController::ServerRequestSwap_Implementation(uint8 From, uint8 To, uint32 Revision)
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>())
	{
		Mode->PublishLobby(this, Mode->Lobby.RequestSwap(AssignedSeat, From, To, Revision));
	}
}

void ARealmLobbyController::ServerAnswerSwap_Implementation(uint32 RequestId, bool bConfirm, uint32 Revision)
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>())
	{
		const auto Result = bConfirm ? Mode->Lobby.ConfirmSwap(RequestId, AssignedSeat, Revision)
			: Mode->Lobby.DeclineSwap(RequestId, AssignedSeat);
		Mode->PublishLobby(this, Result);
	}
}

void ARealmLobbyController::ClientLobby_Implementation(const FRealmLobbySnapshot& View, uint8 SeatId, ERealmLobbyResult Result)
{
	AssignedSeat = SeatId;
	LocalView = View;
	Last = Result;
	Refresh.Broadcast();
}

FName ARealmLobbyController::Choice(uint8 Target) const
{
	return LocalView.Seats.IsValidIndex(Target) ? LocalView.Seats[Target].CivilizationId : NAME_None;
}

FString ARealmLobbyController::Notice() const
{
	switch (Last)
	{
	case ERealmLobbyResult::Occupied: return TEXT("该文明已有归属，原选择已保留");
	case ERealmLobbyResult::Stale: return TEXT("房间配置已更新，请重新选择");
	case ERealmLobbyResult::Denied: return TEXT("无法更改该席位");
	case ERealmLobbyResult::Invalid: return TEXT("请先选择有效文明");
	case ERealmLobbyResult::NotReady: return TEXT("请确认布局可用、席位已满、交换已结束且所有玩家已准备");
	case ERealmLobbyResult::LoadFailed: return TEXT("战场加载失败或超时，请检查连接与地图后重新准备");
	case ERealmLobbyResult::Locked: return TEXT("房间已锁定");
	case ERealmLobbyResult::Busy: return TEXT("已有交换申请，请等待处理");
	case ERealmLobbyResult::Expired: return TEXT("申请超时，双方保留原文明");
	default: return {};
	}
}
