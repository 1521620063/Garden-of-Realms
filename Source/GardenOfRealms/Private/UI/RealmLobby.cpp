#include "UI/RealmLobby.h"

#include "Engine/GameInstance.h"
#include "Core/RealmMatchTravel.h"
#include "Network/RealmLanSessionService.h"
#include "Network/RealmLobbyController.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
#include "UI/RealmInsignia.h"
#include "UI/RealmSwapPanel.h"
#include "UObject/ConstructorHelpers.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace RealmLobbyUI
{
const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(243,202,137));
const FLinearColor Ivory = FLinearColor::FromSRGBColor(FColor(255,248,224));
const FLinearColor Muted = FLinearColor::FromSRGBColor(FColor(162,191,200));
const FLinearColor Ink(.008f,.022f,.034f);
const FLinearColor Teal(.036f,.091f,.114f);
const FName Codes[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};
const TCHAR* Names[] = {TEXT("曙光联邦"), TEXT("奥术议会"), TEXT("太虚仙盟"), TEXT("翡翠王庭"), TEXT("永夜帝国")};

TSharedRef<STextBlock> Label(const FString& Value, int32 Size = 16, FLinearColor Color = Ivory)
{
	return SNew(STextBlock).Text(FText::FromString(Value))
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", Size)).ColorAndOpacity(Color);
}

TSharedRef<SWidget> Button(const FString& Value, TFunction<void()> Action, bool bAccent = false)
{
	return SNew(SButton).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(0)
		.OnClicked_Lambda([Action]() { Action(); return FReply::Handled(); })
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(bAccent ? Gold : Teal).Padding(FMargin(12,10)).HAlign(HAlign_Center)
			[SNew(STextBlock).Text(FText::FromString(Value)).Justification(ETextJustify::Center)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular",16)).ColorAndOpacity(bAccent ? Ink : Ivory)]
		];
}

FString Title(FName Id)
{
	for (int32 I = 0; I < 5; ++I)
	{
		if (Codes[I] == Id)
		{
			return Names[I];
		}
	}
	return TEXT("待选择");
}
}

URealmLobby::URealmLobby(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	static ConstructorHelpers::FClassFinder<URealmSwapPanel> Panel(TEXT("/Game/UI/WBP_SwapRequest"));
	SwapClass = Panel.Class;
}

void URealmLobby::Open(URealmBootMenu* Parent)
{
	Menu = Parent;
	Controller = CastChecked<ARealmLobbyController>(GetOwningPlayer());
	Service = GetGameInstance()->GetSubsystem<URealmLanSessionService>();
	Service->Completed.AddWeakLambda(this, [this](const FRealmSessionResult&) { Refresh(); });
	Controller->Refresh.AddUObject(this, &ThisClass::Refresh);
	SetIsFocusable(true);
	AddToViewport(6);
	Controller->SetShowMouseCursor(true);
	Controller->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget())
		.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
}

void URealmLobby::ReleaseSlateResources(bool bReleaseChildren)
{
	Content.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

FReply URealmLobby::Back()
{
	if (Service->State() != ERealmSessionAction::Idle || Controller->GetNetMode() != NM_Standalone)
	{
		Service->Leave();
	}
	else if (Menu.IsValid())
	{
		Service->DismissRetry();
		Service->Completed.RemoveAll(this);
		Controller->Refresh.RemoveAll(this);
		Menu->CloseSetup();
		RemoveFromParent();
	}
	return FReply::Handled();
}

FReply URealmLobby::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	return Event.GetKey() == EKeys::Escape ? Back() : Super::NativeOnKeyDown(Geometry, Event);
}

TSharedRef<SWidget> URealmLobby::RebuildWidget()
{
	using namespace RealmLobbyUI;
	Content = SNew(SVerticalBox);
	Refresh();
	const auto* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
	return SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(FLinearColor(.004f,.012f,.021f,.68f))
		.HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(32)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBorder).BorderImage(Brush).BorderBackgroundColor(Ink).Padding(FMargin(40,32))
				[SNew(SBox).WidthOverride(760)[Content.ToSharedRef()]]
			]
		];
}

void URealmLobby::Refresh()
{
	if (!Content || !Service.IsValid() || !Controller.IsValid())
	{
		return;
	}
	Content->ClearChildren();
	if (Service->State() == ERealmSessionAction::Room || Controller->GetNetMode() != NM_Standalone)
	{
		ShowRoom();
	}
	else
	{
		ShowBrowser();
	}
}

void URealmLobby::ShowBrowser()
{
	using namespace RealmLobbyUI;
	using E = ERealmSessionAction;
	Content->AddSlot().AutoHeight()[Label(TEXT("万象之庭     /     局域网对战"), 15, Gold)];
	Content->AddSlot().AutoHeight().Padding(0,6,0,24)[Label(URealmMatchSetup::MapTitle(URealmMatchTravel::DefaultMap()), 32)];
	const bool bIdle = Service->State() == E::Idle;
	if (bIdle)
	{
		const auto Row = SNew(SHorizontalBox);
		for (int32 I = 2; I <= 5; ++I)
		{
			Row->AddSlot().FillWidth(1).Padding(0,0,6,0)
			[Button(FString::Printf(TEXT("%d 席"), I), [this,I]() { Capacity = I; Refresh(); }, Capacity == I)];
		}
		Row->AddSlot().FillWidth(2).Padding(18,0,0,0)
		[Button(TEXT("创建房间"), [this]() { Service->Host(Capacity); Refresh(); }, true)];
		Content->AddSlot().AutoHeight()[Row];
		Content->AddSlot().AutoHeight().Padding(0,28,0,10)[Label(TEXT("加入同一局域网的房间"), 15, Gold)];
		Content->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1)
			[
				SNew(SEditableTextBox).Text(FText::FromString(Address)).HintText(FText::FromString(TEXT("主机 IPv4 地址，可附加端口")))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
				.OnTextChanged_Lambda([this](const FText& Value) { Address = Value.ToString(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(6,0)[Button(TEXT("地址直连"), [this]() { Service->Join(Address); Refresh(); })]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("搜索房间"), [this]() { Service->Find(); Refresh(); }, true)]
		];
		auto List = SNew(SScrollBox);
		for (const auto& Room : Service->GetRooms())
		{
			const FString Title = FString::Printf(TEXT("%s      ·      %d 席      ·      %s"), *Room.Address, Room.MaxSeats,
				Room.Compatible() ? TEXT("加入房间") : TEXT("版本不兼容"));
			List->AddSlot().Padding(0,0,0,4)[Button(Title, [this,Room]() { Service->Join(Room.Address); Refresh(); })];
		}
		if (Service->GetRooms().IsEmpty())
		{
			Content->AddSlot().AutoHeight().Padding(0,22,0,0)
			[Label(TEXT("未搜到房间时，可向房主索取右上角的地址。"), 15, Muted)];
		}
		else
		{
			Content->AddSlot().AutoHeight().Padding(0,12,0,0)[SNew(SBox).MaxDesiredHeight(168)[List]];
		}
	}
	const FString Prompt = bIdle ? Service->Status() : Service->State() == E::Find ? TEXT("正在搜索房间…") : TEXT("正在连接…");
	auto Line = Label(Prompt, 15, Muted);
	Line->SetWrapTextAt(740);
	Content->AddSlot().AutoHeight().Padding(0,14,0,18)[Line];
	Content->AddSlot().AutoHeight().HAlign(HAlign_Left)[Button(bIdle ? TEXT("返回主菜单　Esc") : TEXT("取消　Esc"), [this]() { Back(); })];
}

void URealmLobby::ShowRoom()
{
	using namespace RealmLobbyUI;
	using Kind = ERealmControllerKind;
	const auto& View = Controller->Snapshot();
	const uint8 Self = Controller->Seat();
	const bool bHost = Self == 0;
	const bool bFull = !View.Seats.IsEmpty() && !View.Seats.ContainsByPredicate(
		[](const auto& Seat) { return Seat.CivilizationId.IsNone(); });
	if (!View.Seats.IsValidIndex(Editing) || (Self != Editing && (!bHost || View.Seats[Editing].ControllerKind != Kind::AI)))
	{
		Editing = Self;
	}
	Content->AddSlot().AutoHeight()[Label(TEXT("局域网对战     /     房间配置"), 15, Gold)];
	Content->AddSlot().AutoHeight().Padding(0,6,0,15)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1)[Label(URealmMatchSetup::MapTitle(URealmMatchTravel::DefaultMap()), 30)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(Service->Status(), 15, Muted)]
	];
	for (const auto& Seat : View.Seats)
	{
		const uint8 Id = Seat.SeatId;
		const bool bEmpty = Seat.ControllerKind == Kind::Empty;
		const bool bAI = Seat.ControllerKind == Kind::AI;
		const FString Who = Id == 0 ? TEXT("房主") : bAI ? TEXT("电脑") : bEmpty ? TEXT("空席") : TEXT("玩家");
		const FString Name = Who + (Id == Self ? TEXT("  ·  你") : TEXT(""));
		auto Row = SNew(SHorizontalBox);
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[SNew(SRealmInsignia).Seat(Id).Civilization(Seat.CivilizationId)];
		const auto Tint = Seat.CivilizationId.IsNone() ? Muted : SRealmInsignia::FactionTint(Seat.CivilizationId);
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[SNew(SBox).WidthOverride(126)[Label(bEmpty ? TEXT("等待加入") : Title(Seat.CivilizationId), 16, Tint)]];
		Row->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Label(Name, 16, Id == Editing ? Gold : Muted)];
		if (bAI)
		{
			const auto Level = URealmMatchSetup::DifficultyTitle(Seat.Difficulty);
			if (bHost && !View.bLocked)
			{
				Row->AddSlot().AutoWidth().Padding(0,0,12,0)
				[Button(Level + TEXT("　›"), [this, Id, Next = (int32(Seat.Difficulty) + 1) % 3]()
				{
					Controller->SetComputerLevel(Id, Next);
				})];
			}
			else
			{
				Row->AddSlot().AutoWidth().Padding(0,0,16,0).VAlign(VAlign_Center)[Label(Level, 15, Muted)];
			}
		}
		if (!bEmpty)
		{
			Row->AddSlot().AutoWidth().Padding(0,0,12,0).VAlign(VAlign_Center)
			[Label(Seat.bReady ? TEXT("已准备") : TEXT("未准备"), 14, Seat.bReady ? Gold : Muted)];
		}
		if (Id == Self || (bHost && bAI))
		{
			Row->AddSlot().AutoWidth().Padding(6,0)
			[Button(Editing == Id ? TEXT("选择中") : TEXT("选文明"), [this,Id]() { Editing = Id; Refresh(); }, Editing == Id)];
		}
		if (bHost && (bEmpty || bAI))
		{
			Row->AddSlot().AutoWidth()[Button(bEmpty ? TEXT("加入电脑") : TEXT("移除电脑"), [this,Id,bEmpty]()
			{
				if (bEmpty)
				{
					Editing = Id;
				}
				Controller->ConfigureAI(Id, bEmpty);
			})];
		}
		Content->AddSlot().AutoHeight().Padding(0,2)[SNew(SBox).MinDesiredHeight(44)[Row]];
	}
	if (View.Seats.IsValidIndex(Editing))
	{
		Content->AddSlot().AutoHeight().Padding(0,20,0,8)
		[Label(FString::Printf(TEXT("为第 %d 席选择文明"), Editing + 1), 15, Gold)];
		const auto Row = SNew(SHorizontalBox);
		for (int32 Index = 0; Index <= 5; ++Index)
		{
			const FName Id = Index == 5 ? FName() : Codes[Index];
			const auto* Owner = Id.IsNone() ? nullptr : View.Seats.FindByPredicate([Id](const auto& S) { return S.CivilizationId == Id; });
			const FString Text = Id.IsNone() ? TEXT("随机") : Title(Id);
			const FString Detail = Owner ? FString::Printf(TEXT("第 %d 席"), Owner->SeatId + 1) : Id.IsNone() ? TEXT("剩余文明") : TEXT("可选");
			Row->AddSlot().FillWidth(1).Padding(0,0,4,0)
			[Button(Text + TEXT("\n") + Detail, [this,Id,bFull,Target = Owner ? Owner->SeatId : MAX_uint8]()
			{
				if (bFull && Target != MAX_uint8 && Target != Editing)
				{
					Controller->AskSwap(Editing, Target);
				}
				else
				{
					Controller->Choose(Editing, Id);
				}
			}, Owner && Owner->SeatId == Editing)];
		}
		Content->AddSlot().AutoHeight()[Row];
	}
	const auto& Request = View.Swap;
	if (bHost && !View.bLocked && View.Seats.ContainsByPredicate([](const auto& Seat) { return Seat.ControllerKind == Kind::AI; }))
	{
		Content->AddSlot().AutoHeight().Padding(0,12,0,0)
		[Label(TEXT("点击电脑难度可切换档位。更改后所有玩家需重新准备。"), 14, Muted)];
	}
	ActiveSwap = nullptr;
	if (Request.Id && SwapClass && View.Seats.IsValidIndex(Request.From) && View.Seats.IsValidIndex(Request.To))
	{
		ActiveSwap = CreateWidget<URealmSwapPanel>(GetOwningPlayer(), SwapClass);
		auto MayAct = [&](uint8 Id)
		{
			return Id == Self || (bHost && View.Seats[Id].ControllerKind == Kind::AI);
		};
		const FString Prompt = FString::Printf(TEXT("第 %d 席 %s  ⇄  第 %d 席 %s　·　20 秒内确认"),
			Request.From + 1, *Title(Request.Previous), Request.To + 1, *Title(Request.Desired));
		ActiveSwap->SetRequest(Prompt, MayAct(Request.To), MayAct(Request.From), Request.Id);
		Content->AddSlot().AutoHeight().Padding(0,10,0,0)[ActiveSwap->TakeWidget()];
	}
	const FString Help = bFull ? TEXT("点击其他席位的文明发起交换，双方确认后生效。")
		: TEXT("每个文明限选一次。随机只会从空闲文明中抽取。");
	Content->AddSlot().AutoHeight().Padding(0,12,0,20)[Label(Controller->Notice().IsEmpty() ? Help : Controller->Notice(), 15, Gold)];
	const auto Footer = SNew(SHorizontalBox);
	Footer->AddSlot().AutoWidth()[Button(bHost ? TEXT("解散房间　Esc") : TEXT("退出房间　Esc"), [this]() { Back(); })];
	Footer->AddSlot().FillWidth(1.f)[SNullWidget::NullWidget];
	if (View.bLocked)
	{
		Footer->AddSlot().AutoWidth()[Label(TEXT("正在载入战场…"), 16, Gold)];
	}
	else if (View.Seats.IsValidIndex(Self))
	{
		const bool bReady = View.Seats[Self].bReady;
		Footer->AddSlot().AutoWidth()
		[Button(bReady ? TEXT("取消准备") : TEXT("准备"), [this,bReady]() { Controller->Ready(!bReady); }, !bReady)];
		if (bHost)
		{
			Footer->AddSlot().AutoWidth().Padding(8,0,0,0)[Button(TEXT("开始会战"), [this]() { Controller->Launch(); }, true)];
		}
	}
	Content->AddSlot().AutoHeight()[Footer];
}
