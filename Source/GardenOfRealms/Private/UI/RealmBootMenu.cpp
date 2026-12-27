#include "UI/RealmBootMenu.h"

#include "Core/RealmCatalogAsset.h"
#include "UI/RealmMatchSetup.h"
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
constexpr int32 CivilizationCount = 5;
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

TSharedRef<SWidget> Action(const FString& Text, FOnClicked OnClick)
{
	return SNew(SButton)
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

FReply URealmBootMenu::Browse(int32 Direction)
{
	Civilization = (Civilization + Direction + CivilizationCount) % CivilizationCount;
	return FReply::Handled();
}

FReply URealmBootMenu::Home()
{
	Civilization = INDEX_NONE;
	return FReply::Handled();
}

FReply URealmBootMenu::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape)
	{
		return Civilization == INDEX_NONE ? Quit() : Home();
	}
	if (Civilization != INDEX_NONE && (Event.GetKey() == EKeys::Left || Event.GetKey() == EKeys::Right))
	{
		return Browse(Event.GetKey() == EKeys::Left ? -1 : 1);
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
	Main->AddSlot().AutoHeight().Padding(4, 4, 0, 60)[Label(TEXT("G A R D E N   O F   R E A L M S"), 14, Gold)];
	if (Catalog)
	{
		Main->AddSlot().AutoHeight()[Action(TEXT("单机对战"), FOnClicked::CreateLambda([this]()
		{
			OpenSetup();
			return FReply::Handled();
		}))];
		Main->AddSlot().AutoHeight()[Action(TEXT("局域网对战"), FOnClicked::CreateLambda([this]()
		{
			OpenLan();
			return FReply::Handled();
		}))];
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
		Main->AddSlot().AutoHeight()[Action(TEXT("文明图鉴"), FOnClicked::CreateUObject(this, &URealmBootMenu::Browse, 1))];
	}
	else
	{
		Main->AddSlot().AutoHeight()[Label(TEXT("未能读取文明资料，请检查游戏文件。"), 16, Gold)];
	}
	Main->AddSlot().AutoHeight()[Action(TEXT("退出游戏"), FOnClicked::CreateUObject(this, &URealmBootMenu::Quit))];

	TSharedRef<SOverlay> Pages = SNew(SOverlay);
	Pages->AddSlot().VAlign(VAlign_Center)
	[
		SNew(SBox).Visibility_Lambda([this]() { return !bInSetup && Civilization == INDEX_NONE ? EVisibility::Visible : EVisibility::Collapsed; })
		[Main]
	];
	if (Catalog)
	{
		static const TCHAR* Names[] = {TEXT("曙光联邦"), TEXT("奥术议会"), TEXT("太虚仙盟"), TEXT("翡翠王庭"), TEXT("永夜帝国")};
		static const TCHAR* Ids[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};
		const auto& Abilities = Catalog->GetCatalog().GetAbilities();
		for (int32 Index = 0; Index < CivilizationCount; ++Index)
		{
			const FString Id(Ids[Index]);
			TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
			Page->AddSlot().AutoHeight()[Label(FString::Printf(TEXT("文明图鉴     /     0%d   —   05"), Index + 1), 15, Gold)];
			Page->AddSlot().AutoHeight().Padding(0, 14, 0, 12)[Label(Names[Index], 40, Ivory)];
			for (const TCHAR* Suffix : {TEXT("_A16"), TEXT("_A17")})
			{
				const auto& Ability = Abilities.FindChecked(FName(*(Id + Suffix)));
				Page->AddSlot().AutoHeight().Padding(0, 18, 0, 6)[Label(Ability.NameZh, 19, Gold)];
				TSharedRef<STextBlock> Description = Label(Ability.EffectZh, 16, Ivory);
				Description->SetWrapTextAt(425.f);
				Page->AddSlot().AutoHeight()[Description];
			}
			Page->AddSlot().AutoHeight().Padding(0, 28, 0, 0)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 30, 0)
				[Action(TEXT("下一文明"), FOnClicked::CreateUObject(this, &URealmBootMenu::Browse, 1))]
				+ SHorizontalBox::Slot().AutoWidth()
				[Action(TEXT("返回"), FOnClicked::CreateUObject(this, &URealmBootMenu::Home))]
			];
			Pages->AddSlot().VAlign(VAlign_Center)
			[
				SNew(SBox).Visibility_Lambda([this, Index]() { return Civilization == Index ? EVisibility::Visible : EVisibility::Collapsed; })
				[Page]
			];
		}
	}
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
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(116, 0, 0, 0)
		[Pages]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(120, 0, 0, 65)
		[Label(TEXT("白鹭湾前哨    /    自由港站台"), 14, Gold)];
}
