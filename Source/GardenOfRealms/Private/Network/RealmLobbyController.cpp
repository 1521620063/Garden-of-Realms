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

void ARealmLobbyController::ConfigureAI(uint8 Target, bool bEnabled)
{
	ServerAI(Target, bEnabled, LocalView.Revision);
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
	case ERealmLobbyResult::Invalid: return TEXT("无法识别该文明");
	case ERealmLobbyResult::Locked: return TEXT("房间已锁定");
	default: return {};
	}
}
