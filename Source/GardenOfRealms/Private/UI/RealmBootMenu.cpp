#include "UI/RealmBootMenu.h"

#include "SaveGame/RealmSnapshotService.h"
#include "UI/RealmSaveSlots.h"

#include "Core/RealmCatalogAsset.h"
#include "UI/RealmMatchSetup.h"
#include "UI/RealmCodex.h"
#include "UI/RealmOptions.h"
#include "Network/RealmLobbyController.h"
#include "GameFramework/PlayerController.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Colors/SSimpleGradient.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(238, 203, 143));
const FLinearColor Ivory = FLinearColor::FromSRGBColor(FColor(255, 247, 226));

TSharedRef<STextBlock> Label(const FString& Text, int32 Size, FLinearColor Color)
{
	return SNew(STextBlock)
		.Text(FText::FromString(Text))
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", Size))
		.ColorAndOpacity(Color)
		.ShadowOffset(FVector2D(1, 2))
		.ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.45f));
}

TSharedRef<SWidget> Action(const FString& Text, FOnClicked OnClick, FName Tag = NAME_None)
{
	return SNew(SButton)
		.Tag(Tag)
		.ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(FMargin(0, 9))
		.OnClicked(OnClick)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 18, 0)
			[Label(TEXT("◇"), 16, Gold)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[Label(Text, 20, Ivory)]
		];
}
}

URealmBootMenu::URealmBootMenu(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Station(TEXT("/Game/UI/T_BayStation.T_BayStation"));
	Background = Station.Object;
	static ConstructorHelpers::FClassFinder<URealmMatchSetup> Setup(TEXT("/Game/UI/WBP_MatchSetup"));
	SetupClass = Setup.Class;
	static ConstructorHelpers::FClassFinder<URealmCodex> Book(TEXT("/Game/UI/WBP_Codex"));
	CodexClass = Book.Class;
	SetIsFocusable(true);
}

void URealmBootMenu::Open(const URealmCatalogAsset* InCatalog)
{
	Catalog = InCatalog;
	AddToViewport();
}

void URealmBootMenu::OpenSetup()
{
	if (!bInSetup && SetupClass && Catalog)
	{
		if (auto* Setup = CreateWidget<URealmMatchSetup>(GetOwningPlayer(), SetupClass))
		{
			bInSetup = true;
			Setup->Open(this);
		}
	}
}

FText URealmBootMenu::OfflineNotice(const FString& Slot)
{
	return UGameplayStatics::DoesSaveGameExist(Slot, 0)
		? FText::FromString(TEXT("当前版本无法恢复此单机存档，原档已保留。"))
		: FText::FromString(TEXT("暂无单机存档，请选择「单机对战」开始新局。"));
}

void URealmBootMenu::ContinueOffline()
{
	if (!bInSetup)
	{
		const FString SaveName = URealmSnapshotService::MenuSlot();
		if (!UGameplayStatics::DoesSaveGameExist(SaveName, 0)
			&& !UGameplayStatics::DoesSaveGameExist(SaveName + TEXT("_Previous"), 0))
		{
			Notice = OfflineNotice(SaveName);
			return;
		}
		auto* Type = LoadClass<URealmSaveSlots>(nullptr, TEXT("/Game/UI/WBP_SaveSlots.WBP_SaveSlots_C"));
		if (auto* Panel = CreateWidget<URealmSaveSlots>(GetOwningPlayer(), Type ? Type : URealmSaveSlots::StaticClass()))
		{
			bInSetup = true;
			Panel->Open(this);
		}
	}
}

void URealmBootMenu::OpenLan()
{
	if (!bInSetup)
	{
		bInSetup = true;
		CastChecked<ARealmLobbyController>(GetOwningPlayer())->DisplayLobby(this);
	}
}

void URealmBootMenu::CloseSetup()
{
	bInSetup = false;
	Notice = FText::GetEmpty();
	GetOwningPlayer()->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()));
}

FReply URealmBootMenu::Practice()
{
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Practice"));
	return FReply::Handled();
}

FReply URealmBootMenu::Quit()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	return FReply::Handled();
}

void URealmBootMenu::OpenCodex()
{
	if (!bInSetup && Catalog && CodexClass)
	{
		if (auto* Book = CreateWidget<URealmCodex>(GetOwningPlayer(), CodexClass))
		{
			bInSetup = true;
			Book->Open(this, Catalog);
		}
	}
}

FReply URealmBootMenu::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (!bInSetup && Event.GetKey() == EKeys::Escape)
	{
		if (!Notice.IsEmpty())
		{
			Notice = FText::GetEmpty();
			return FReply::Handled();
		}
		return Quit();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

TSharedRef<SWidget> URealmBootMenu::RebuildWidget()
{
	Artwork.SetResourceObject(Background);
	Artwork.DrawAs = ESlateBrushDrawType::Image;
	Artwork.SetImageSize(FVector2f(1672, 941));
	TSharedRef<SVerticalBox> Main = SNew(SVerticalBox);
	Main->AddSlot().AutoHeight()[Label(TEXT("万象之庭"), 64, Ivory)];
	Main->AddSlot().AutoHeight().Padding(4, 4, 0, 12)[Label(TEXT("G A R D E N   O F   R E A L M S"), 14, Gold)];
	if (Catalog)
	{
		Main->AddSlot().AutoHeight().Padding(4, 0, 0, 8)
		[
			SNew(SBox).HeightOverride(32)
			[
				SNew(STextBlock)
				.Text_Lambda([this]() { return Notice; })
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
				.ColorAndOpacity(Gold)
				.ShadowOffset(FVector2D(1, 2))
			]
		];
		Main->AddSlot().AutoHeight()[Action(TEXT("单机对战"), FOnClicked::CreateLambda([this]()
		{
			OpenSetup();
			return FReply::Handled();
		}), TEXT("NewOffline"))];
		Main->AddSlot().AutoHeight()[Action(TEXT("继续单机"), FOnClicked::CreateLambda([this]()
		{
			ContinueOffline();
			return FReply::Handled();
		}), TEXT("ContinueOffline"))];
		Main->AddSlot().AutoHeight()[Action(TEXT("局域网对战"), FOnClicked::CreateLambda([this]()
		{
			OpenLan();
			return FReply::Handled();
		}))];
		Main->AddSlot().AutoHeight()[Action(TEXT("文明百科"), FOnClicked::CreateLambda([this]()
		{
			OpenCodex();
			return FReply::Handled();
		}))];
		Main->AddSlot().AutoHeight()[Action(TEXT("设置"), FOnClicked::CreateLambda([this]()
		{
			if (!bInSetup)
			{
				auto* Type = LoadClass<URealmOptions>(nullptr, TEXT("/Game/UI/WBP_Options.WBP_Options_C"));
				if (auto* Panel = CreateWidget<URealmOptions>(GetOwningPlayer(), Type ? Type : URealmOptions::StaticClass()))
				{
					bInSetup = true;
					Panel->Open(this);
				}
			}
			return FReply::Handled();
		}), TEXT("Options"))];
#if !UE_BUILD_SHIPPING
		Main->AddSlot().AutoHeight()[Action(TEXT("王庭迁营训练"), FOnClicked::CreateLambda([this]()
		{
			GetGameInstance()->GetSubsystem<URealmMatchTravel>()->LaunchBayPreview(2, true);
			return FReply::Handled();
		}))];
		Main->AddSlot().AutoHeight()[Action(TEXT("操作训练场"), FOnClicked::CreateUObject(this, &URealmBootMenu::Practice))];
		Main->AddSlot().AutoHeight()[Action(TEXT("采集训练场"), FOnClicked::CreateLambda([this]()
		{
			UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_HarvestTest"));
			return FReply::Handled();
		}))];
		Main->AddSlot().AutoHeight()[Action(TEXT("侦察训练场"), FOnClicked::CreateLambda([this]()
		{
			UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_ScoutTest"));
			return FReply::Handled();
		}))];
		Main->AddSlot().AutoHeight()[Action(TEXT("基地训练场"), FOnClicked::CreateLambda([this]()
		{
			UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_BuildTest"));
			return FReply::Handled();
		}))];
		Main->AddSlot().AutoHeight()[Action(TEXT("交战训练场"), FOnClicked::CreateLambda([this]()
		{
			UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_CombatTest"));
			return FReply::Handled();
		}))];
#endif
	}
	else
	{
		Main->AddSlot().AutoHeight()[Label(TEXT("未能读取文明资料，请检查游戏文件。"), 16, Gold)];
	}
	Main->AddSlot().AutoHeight()[Action(TEXT("退出游戏"), FOnClicked::CreateUObject(this, &URealmBootMenu::Quit))];

	return SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
			[ SNew(SImage).Image(&Artwork) ]
		]
		+ SOverlay::Slot()
		[
			SNew(SSimpleGradient).Orientation(Orient_Vertical)
			.StartColor(FLinearColor(0.005f, 0.017f, 0.04f, 0.95f))
			.EndColor(FLinearColor(0.005f, 0.017f, 0.04f, 0.f))
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(116, 28, 0, 106)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			.Visibility_Lambda([this]() { return bInSetup ? EVisibility::Collapsed : EVisibility::Visible; })
			[Main]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(120, 0, 0, 65)
		[Label(TEXT("白鹭湾前哨    /    自由港站台"), 14, Gold)];
}
