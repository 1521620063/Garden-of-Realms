#include "UI/RealmResult.h"

#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmGameMode.h"
#include "Core/RealmGameState.h"
#include "Core/RealmTypes.h"
#include "UI/RealmMatchSetup.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameInstance.h"
#include "Network/RealmLanSessionService.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

FRealmResultSummary::FRealmResultSummary(const ARealmGameState& State)
{
	TArray<FString> Drawn;
	TMap<int64, TArray<FString>> Losses;
	for (uint8 Id = 0; Id < MaxRealmSeats; ++Id)
	{
		if (State.Drew(Id))
		{
			Drawn.Add(FString::FromInt(Id + 1));
		}
		else if (State.Eliminated(Id))
		{
			Losses.FindOrAdd(State.TimePlayed(Id)).Add(FString::FromInt(Id + 1));
		}
	}
	Outcome = State.IsDraw()
		? FString::Printf(TEXT("第 %s 席平局"), *FString::Join(Drawn, TEXT("、")))
		: FString::Printf(TEXT("第 %d 席获胜"), State.Winner() + 1);
	Losses.KeySort([](int64 A, int64 B) { return A < B; });
	TArray<FString> Groups;
	for (const auto& Loss : Losses)
	{
		Groups.Add(FString::Join(Loss.Value, TEXT("、")));
	}
	LossOrder = FString::Join(Groups, TEXT(" → "));
}

bool URealmResult::Rematch()
{
	auto* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ARealmGameMode>() : nullptr;
	if (GetWorld() && GetWorld()->GetNetMode() == NM_ListenServer)
	{
		auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
		return Player && Player->ReturnAfterResult();
	}
	return Mode && Mode->RestartDuel();
}

void URealmResult::ExitResult()
{
	if (GetWorld()->GetNetMode() == NM_Standalone)
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
	}
	else
	{
		GetGameInstance()->GetSubsystem<URealmLanSessionService>()->Leave();
	}
}

FReply URealmResult::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::R && Rematch())
	{
		return FReply::Handled();
	}
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Enter)
	{
		ExitResult();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

TSharedRef<SWidget> URealmResult::RebuildWidget()
{
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	const auto* State = GetWorld() ? GetWorld()->GetGameState<ARealmGameState>() : nullptr;
	if (!State || !Player)
	{
		return SNullWidget::NullWidget;
	}
	const uint8 Seat = Player->GetSeatId();
	const FString Outcome = State->Drew(Seat) ? TEXT("平局") :
		State->Winner() == Seat ? TEXT("胜利") : TEXT("战败");
	const int32 Seconds = int32(State->TimePlayed(Seat) / 20);
	const FString Line = FString::Printf(TEXT("存活时间　%02d:%02d　　剩余席位　%d"), Seconds / 60, Seconds % 60, State->AliveCount());
	const auto* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FLinearColor Gold(.98f,.73f,.37f);
	const FLinearColor Ivory(.96f,.92f,.79f);
	const FLinearColor Mint(.36f,1.f,.79f);
	auto Label = [](const FString& Text, int32 Size, FLinearColor Color)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(FCoreStyle::GetDefaultFontStyle("Regular", Size)).ColorAndOpacity(Color);
	};
	const auto Body = SNew(SVerticalBox);
	const auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>();
	const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	const auto* Config = Mode && Mode->IsDuel() ? Mode->GetMatchConfig() : nullptr;
	if (Config)
	{
		const auto* Human = Config->Seats.FindByPredicate([Seat](const auto& Entry) { return Entry.SeatId == Seat; });
		if (Human)
		{
			const FString Name = URealmMatchSetup::FactionTitle(Human->CivilizationId);
			Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,8)
				[Label(FString::Printf(TEXT("%s    /    %s    /    %s"), *URealmMatchSetup::MapTitle(Config->MapId),
					*Name, *URealmMatchSetup::SpawnTitle(Config->Seats.Num(), Human->SpawnIndex)), 15, Gold)];
		}
	}
	Body->AddSlot().AutoHeight().HAlign(HAlign_Center)[Label(Outcome, 40, Gold)];
	Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,12,0,18)[Label(Line, 17, Ivory)];
	const auto NetMode = GetWorld()->GetNetMode();
	if (!Config || Config->Seats.Num() > 2)
	{
		const FRealmResultSummary Summary(*State);
		Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,14)[Label(Summary.Outcome, 18, Mint)];
		if (!Summary.LossOrder.IsEmpty())
		{
			const FString Sequence = TEXT("出局顺序（席位）　") + Summary.LossOrder;
			Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,14)[Label(Sequence, 15, Ivory)];
		}
	}
	if (const auto* Stats = Combat ? Combat->Report(Seat) : Player->GetPrivateReport())
	{
		auto Row = [&](const FString& Key, const FString& Value)
		{
			Body->AddSlot().AutoHeight().Padding(0,2)
			[
				SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(.025f,.065f,.078f)).Padding(FMargin(20,9))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)[Label(Key, 16, Ivory)]
					+ SHorizontalBox::Slot().AutoWidth()[Label(Value, 16, Mint)]
				]
			];
		};
		Row(TEXT("庭晶收入"), FString::Printf(TEXT("%lld"), Stats->Income));
		Row(TEXT("训练单位"), FString::FromInt(Stats->Produced));
		Row(TEXT("战损"), FString::Printf(TEXT("单位 %d　建筑 %d"), Stats->UnitsLost, Stats->BuildingsLost));
		Row(TEXT("击毁"), FString::Printf(TEXT("单位 %d　建筑 %d"), Stats->UnitsDestroyed, Stats->BuildingsDestroyed));
		Row(TEXT("研究进展"), FString::Printf(TEXT("时代 %d　科技 %d"), Stats->Age, Stats->Studies));
	}
	const auto Actions = SNew(SHorizontalBox);
	if (NetMode == NM_Client)
	{
		Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,16,0,0)
			[Label(TEXT("等待房主带队回到原房间"), 16, Ivory)];
	}
	if (Config || NetMode == NM_ListenServer)
	{
		Actions->AddSlot().AutoWidth().Padding(0,0,32,0)
		[
			SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder")
			.OnClicked_Lambda([this]() { Rematch(); return FReply::Handled(); })
			[Label(Config ? TEXT("再战一局　R") : TEXT("返回房间　R"), 18, Gold)]
		];
	}
	Actions->AddSlot().AutoWidth()
	[
		SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.OnClicked_Lambda([this]()
		{
			ExitResult();
			return FReply::Handled();
		})
		[Label(NetMode == NM_ListenServer ? TEXT("解散房间　Esc") : TEXT("返回主菜单　Esc"), 18, Mint)]
	];
	Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,24,0,0)[Actions];
	return SNew(SOverlay)
		+ SOverlay::Slot()
		[SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(0.f,.004f,.008f,.44f))]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(18)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(.008f,.024f,.032f,.98f)).Padding(36)
				[SNew(SBox).WidthOverride(440)[Body]]
			]
		];
}
