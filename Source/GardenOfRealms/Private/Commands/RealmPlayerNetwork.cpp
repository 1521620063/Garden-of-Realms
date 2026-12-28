#include "Commands/RealmPlayerController.h"

#include "Buildings/RealmPlacement.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmGameState.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmPlayerState.h"
#include "Core/RealmEntity.h"
#include "Core/RealmCatalogAsset.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Practice/RealmPracticeBar.h"
#include "UI/RealmBuildPreview.h"
#include "UI/RealmProductionBar.h"

URealmProductionComponent* ARealmPlayerController::GetProduction() const
{
	const auto* Mode = GetWorld()->GetAuthGameMode();
	return Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : RemoteProduction.Get();
}

int32 ARealmPlayerController::ObservedStudies() const
{
	const auto* Lines = GetProduction();
	return Lines && !bEliminated ? Lines->Studies(Seat) : 0;
}

ERealmOrderResult ARealmPlayerController::SubmitBound(const FRealmOrder& Order)
{
	if (GetNetMode() != NM_Standalone)
	{
		const auto* State = GetWorld()->GetGameState<ARealmGameState>();
		const auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>();
		const auto* Identity = GetPlayerState<ARealmPlayerState>();
		if (!HasAuthority() || !Identity || Identity->GetSeatId() != Seat || !State
			|| !Mode || Mode->IsAborting() || !State->IsAlive(Seat) || State->IsFinished())
		{
			return ERealmOrderResult::Inactive;
		}
	}
	return GetWorld()->GetSubsystem<URealmOrderRouter>()->Submit(Seat, Order);
}

ERealmOrderResult ARealmPlayerController::SubmitLocal(const FRealmOrder& Order)
{
	if (HasAuthority())
	{
		return SubmitBound(Order);
	}
	if (Remaining != 0 || !RemoteProduction || bEliminated)
	{
		return ERealmOrderResult::Inactive;
	}
	if (Order.Kind == ERealmOrderKind::Build)
	{
		PendingBuild = Order.Sequence;
		Rejection.Reset();
	}
	ServerSubmitOrder(Order);
	return ERealmOrderResult::Pending;
}

void ARealmPlayerController::ServerSubmitOrder_Implementation(const FRealmOrder& Order)
{
	const auto Result = SubmitBound(Order);
#if WITH_DEV_AUTOMATION_TESTS
	if (FParse::Param(FCommandLine::Get(), TEXT("RealmBattleLog")))
	{
		UE_LOG(LogTemp, Display, TEXT("BattlePeer order seat=%d seq=%u result=%d"), Seat, Order.Sequence, int32(Result));
	}
#endif
	ClientOrderReceipt(Order.Sequence, Order.Kind, Result);
}

void ARealmPlayerController::ClientOrderReceipt_Implementation(uint32 Sequence, ERealmOrderKind Kind, ERealmOrderResult Result)
{
	if (bEliminated || Sequence <= LastReceipt)
	{
		return;
	}
	LastReceipt = Sequence;
	if (Kind == ERealmOrderKind::Build && PendingBuild == Sequence)
	{
		PendingBuild = 0;
		if (Result == ERealmOrderResult::Accepted)
		{
			BlueprintId = NAME_None;
			Rejection.Reset();
		}
	}
	if (Result == ERealmOrderResult::Accepted && Kind == ERealmOrderKind::Ability)
	{
		Rejection.Reset();
	}
	if (Result != ERealmOrderResult::Accepted)
	{
		Rejection = RealmOrderMessage(Result, Kind);
		RejectionUntil = GetWorld()->GetRealTimeSeconds() + 2.;
	}
	if (Sequence == NextSequence - 1)
	{
		GroupMessage = RealmOrderMessage(Result, Kind);
	}
}

void ARealmPlayerController::SendView(const FRealmSeatView& View)
{
	if (IsLocalController())
	{
		LocalView = View;
		return;
	}
	// Keep just one complete snapshot in flight. Rebuild from current vision after the acknowledgement.
	PendingStep = View.Step;
	ClientSeatView(View);
}

void ARealmPlayerController::ServerViewReceived_Implementation(int64 Step)
{
	if (PendingStep == Step)
	{
		PendingStep = 0;
	}
}

void ARealmPlayerController::ClientSeatView_Implementation(const FRealmSeatView& View)
{
	if (bEliminated)
	{
		ServerViewReceived(View.Step);
		return;
	}
	if (!RemoteCatalog || HasAuthority() || View.Seat != Seat || View.Step <= LocalView.Step)
	{
		return;
	}
	LocalView = View;
	if (auto* Bay = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay())
	{
		Bay->SetOldRoad(View.bOldRoadOpen);
	}
	GetWorld()->GetSubsystem<URealmEntityRegistry>()->ApplyView(View, RemoteCatalog);
	GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->ApplyView(View, RemoteCatalog);
	GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.ApplyView(View);
	const bool bFirst = !RemoteProduction;
	if (bFirst)
	{
		RemoteProduction = NewObject<URealmProductionComponent>(this);
	}
	RemoteProduction->ApplyView(View);
	if (bFirst)
	{
		auto* Bar = CreateWidget<URealmPracticeBar>(this);
		Bar->AddToViewport();
		Bar->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (auto* Preview = LoadClass<URealmBuildPreview>(nullptr, TEXT("/Game/UI/WBP_BuildPreview.WBP_BuildPreview_C")))
		{
			CreateWidget<URealmBuildPreview>(this, Preview)->Open(RemoteCatalog);
		}
		if (auto* Lines = LoadClass<URealmProductionBar>(nullptr, TEXT("/Game/UI/WBP_ProductionBar.WBP_ProductionBar_C")))
		{
			CreateWidget<URealmProductionBar>(this, Lines)->Open(RemoteCatalog, RemoteProduction);
		}
	}
	ServerViewReceived(View.Step);
}

void ARealmPlayerController::LoseCommand()
{
	if (bEliminated)
	{
		return;
	}
	bEliminated = true;
	FlushPressedKeys();
	Selection.Replace(Seat, {});
	LocalView = FRealmSeatView();
	LocalView.Seat = Seat;
	if (!HasAuthority() && RemoteCatalog)
	{
		GetWorld()->GetSubsystem<URealmEntityRegistry>()->ApplyView(LocalView, RemoteCatalog);
		GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->ApplyView(LocalView, RemoteCatalog);
		GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.ApplyView(LocalView);
		if (RemoteProduction)
		{
			RemoteProduction->ApplyView(LocalView);
		}
	}
}
