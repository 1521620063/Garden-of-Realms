#include "UI/RealmSaveSlots.h"

#include "Core/RealmCatalogAsset.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "SaveGame/RealmMatchSnapshot.h"
#include "SaveGame/RealmSnapshotService.h"
#include "Styling/CoreStyle.h"
#include "UI/RealmBootMenu.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void URealmSaveSlots::Open(URealmBootMenu* Menu)
{
	ParentMenu = Menu;
	SetIsFocusable(true);
	AddToViewport(5);
	GetOwningPlayer()->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()));
}

void URealmSaveSlots::Cancel()
{
	if (!bLoading)
	{
		RemoveFromParent();
		if (ParentMenu.IsValid())
		{
			ParentMenu->CloseSetup();
		}
	}
}

FReply URealmSaveSlots::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape)
	{
		if (!Event.IsRepeat())
		{
			Cancel();
		}
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void URealmSaveSlots::Load(bool bPrevious)
{
	if (!bLoading)
	{
		auto* Service = GetGameInstance()->GetSubsystem<URealmSnapshotService>();
		bLoading = Service->RestoreGeneration(URealmSnapshotService::MenuSlot(), Notice, bPrevious);
	}
}

TSharedRef<SWidget> URealmSaveSlots::RebuildWidget()
{
	const auto Gold = FLinearColor::FromSRGBColor({247,208,142});
	const auto Ivory = FLinearColor::FromSRGBColor({241,241,222});
	const auto Dim = FLinearColor::FromSRGBColor({176,196,194});
	const auto* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	auto Label = [](FString Caption, int32 Size, FLinearColor Color, bool bBold = false)
	{
		return SNew(STextBlock).Text(FText::FromString(Caption)).ColorAndOpacity(Color)
			.Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
	};
	auto List = SNew(SVerticalBox);
	List->AddSlot().AutoHeight().Padding(0,0,0,8)[Label(TEXT("继续单机"), 30, Gold, true)];
	List->AddSlot().AutoHeight().Padding(0,0,0,22)
		[Label(TEXT("选择要继续的会战。读取备份会保留当前存档。"), 16, Dim)];

	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const FString Name = URealmSnapshotService::MenuSlot();
	for (bool bPrevious : {false, true})
	{
		FRealmOfflineSnapshot Save;
		FText Error;
		const bool bExists = UGameplayStatics::DoesSaveGameExist(bPrevious ? Name + TEXT("_Previous") : Name, 0);
		const bool bReadable = bExists && Data && FRealmSaveGame::Read(Name, Save, Error, bPrevious)
			&& FRealmMatchSnapshot::Validate(*Data, Save);
		FString Detail;
		if (bReadable)
		{
			static const TMap<FName, FString> Factions = {
				{TEXT("FED"), TEXT("曙光联邦")}, {TEXT("ARC"), TEXT("奥术议会")}, {TEXT("TAI"), TEXT("太虚仙盟")},
				{TEXT("EMR"), TEXT("翡翠王庭")}, {TEXT("NGT"), TEXT("永夜帝国")}
			};
			const int64 Seconds = Save.Step / 20;
			Detail = FString::Printf(TEXT("白鹭湾前哨　 ·　%s　 ·　%d 席　 ·　%02lld:%02lld"),
				*Factions.FindRef(Save.Match.Seats[0].CivilizationId), Save.Match.Seats.Num(), Seconds / 60, Seconds % 60);
		}
		else if (!bExists)
		{
			Detail = bPrevious ? TEXT("再次保存后，这里会保留上一次进度。") : TEXT("尚无当前存档。");
		}
		else
		{
			Detail = Error.IsEmpty() ? TEXT("此存档无法恢复，原档已保留。") : Error.ToString();
		}

		auto Row = SNew(SHorizontalBox);
		Row->AddSlot().FillWidth(1).VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0,0,0,7)
			[Label(bPrevious ? TEXT("上一份备份") : TEXT("当前存档"), 20, bReadable ? Ivory : Dim, true)]
			+ SVerticalBox::Slot().AutoHeight()
			[Label(Detail, 15, !bReadable && bExists ? FLinearColor::FromSRGBColor({255,167,139}) : Dim)]
		];
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SButton).Tag(bPrevious ? TEXT("LoadPrevious") : TEXT("LoadCurrent"))
			.IsEnabled(bReadable).ButtonStyle(FCoreStyle::Get(), "NoBorder").ContentPadding(0)
			.OnClicked_Lambda([this, bPrevious]() { Load(bPrevious); return FReply::Handled(); })
			[
				SNew(SBorder).BorderImage(White).Padding(FMargin(20,10)).HAlign(HAlign_Center)
				.BorderBackgroundColor(bReadable ? Gold : FLinearColor(.03f,.07f,.08f))
				[Label(bReadable ? TEXT("继续") : TEXT("不可用"), 16, bReadable ? FLinearColor(.01f,.03f,.04f) : Dim, true)]
			]
		];
		List->AddSlot().AutoHeight().Padding(0,0,0,12)
		[
			SNew(SBorder).BorderImage(White).Padding(FMargin(22,18))
			.BorderBackgroundColor(bReadable ? FLinearColor(.026f,.075f,.09f) : FLinearColor(.018f,.044f,.055f))[Row]
		];
	}
	List->AddSlot().AutoHeight()
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)).ColorAndOpacity(Ivory)
		.Text_Lambda([this]() { return Notice; })
	];
	List->AddSlot().AutoHeight().HAlign(HAlign_Left)
	[
		SNew(SButton).Tag(TEXT("CancelLoad")).ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(FMargin(0,8)).OnClicked_Lambda([this]() { Cancel(); return FReply::Handled(); })
		[Label(TEXT("返回主菜单　 Esc"), 16, Gold)]
	];
	return SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.003f,.009f,.014f,.75f))
		.Padding(24).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBox).WidthOverride(730)
				[
					SNew(SBorder).BorderImage(White).BorderBackgroundColor(Gold).Padding(2)
					[
						SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.01f,.029f,.04f))
						.Padding(FMargin(38,32))[List]
					]
				]
			]
		];
}
