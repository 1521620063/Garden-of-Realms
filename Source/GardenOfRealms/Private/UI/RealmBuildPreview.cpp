#include "UI/RealmBuildPreview.h"

#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmEntity.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void URealmBuildPreview::Open(const URealmCatalogAsset* Data)
{
	Catalog = Data;
	AddToViewport(2);
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

TSharedRef<SWidget> URealmBuildPreview::Button(const FString& Title, FName Id)
{
	return SNew(SButton)
		.ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(FMargin(8, 9))
		.Visibility_Lambda([this, Id]()
		{
			if (Catalog && Catalog->GetCatalog().GetBuildings().Contains(Id))
			{
				const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
				const auto* Lines = Player ? Player->GetProduction() : nullptr;
				const auto& Spec = Catalog->GetCatalog().GetBuildings().FindChecked(Id);
				if (Spec.Tier > 1 && (!Player || !Lines || Lines->Age(Player->GetSeatId()) < Spec.Tier))
				{
					return EVisibility::Collapsed;
				}
			}
			return EVisibility::Visible;
		})
		.OnClicked_Lambda([this, Id]()
		{
			if (auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer()))
			{
				Player->ChooseBuilding(Id);
			}
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Text(FText::FromString(Title))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
			.ColorAndOpacity_Lambda([this, Id]()
			{
				const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
				return FSlateColor(Player && Player->BlueprintId == Id ? FLinearColor(.39f,1.f,.82f) : FLinearColor(.94f,.87f,.72f));
			})
		];
}

FString URealmBuildPreview::Status() const
{
	const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
	if (!Player || !Catalog)
	{
		return {};
	}
	const auto& Rules = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	if (const auto* Job = Rules.Current(Player->GetSeatId()))
	{
		const auto& Spec = Catalog->GetCatalog().GetBuildings().FindChecked(Job->Definition);
		return FString::Printf(TEXT("%s　%d%%\n已付 %d / %d"), *Spec.NameZh, Job->Steps * 5 / Spec.Seconds, Job->Paid, Spec.Cost);
	}
	if (const auto* Spec = Catalog->GetCatalog().GetBuildings().Find(Player->BlueprintId))
	{
		const auto Cell = Player->BuildCell();
		const FString Message = Cell ? FRealmPlacement::Message(Rules.Check(Player->GetSeatId(), Player->BlueprintId, *Cell))
			: FString(TEXT("移至施工位置"));
		return FString::Printf(TEXT("占地 %d × %d 格\n%s"), Spec->Grid.X, Spec->Grid.Y, *Message);
	}
	return TEXT("选择建筑后落位\n右键退出预览");
}

TSharedRef<SWidget> URealmBuildPreview::RebuildWidget()
{
	const auto List = SNew(SVerticalBox);
	const auto Font = FCoreStyle::GetDefaultFontStyle("Regular", 17);
	const FLinearColor Gold(.97f,.74f,.35f);
	List->AddSlot().AutoHeight().Padding(8, 6, 8, 12)
	[
		SNew(STextBlock).Font(Font).ColorAndOpacity(Gold).Text(FText::FromString(TEXT("基地施工")))
	];
	if (Catalog)
	{
		const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
		const FString Code = Player ? Player->CivilizationCode() : FString();
		TArray<int32> Choices = {2, 3, 4, 5, 6, 7};
		if (Code == TEXT("TAI"))
		{
			Choices.Append({8, 10, 11});
		}
		if (Code == TEXT("NGT"))
		{
			Choices.Append({8, 11, 12});
		}
		if (Code == TEXT("ARC"))
		{
			Choices.Add(11);
		}
		for (int32 Index : Choices)
		{
			const FName Id(*FString::Printf(TEXT("%s_B%02d"), *Code, Index));
			const auto* Spec = Catalog->GetCatalog().GetBuildings().Find(Id);
			if (Spec)
			{
				const FString Title = FString::Printf(TEXT("%s　%d　%d 秒"), *Spec->NameZh, Spec->Cost, Spec->Seconds);
				List->AddSlot().AutoHeight()[Button(Title, Id)];
			}
		}
	}
	List->AddSlot().AutoHeight().Padding(8, 12)
	[
		SNew(STextBlock).Font(Font).ColorAndOpacity(Gold)
		.Text_Lambda([this]() { return FText::FromString(Status()); })
	];
	List->AddSlot().AutoHeight()[Button(TEXT("取消在建项目"), TEXT("Cancel"))];
	List->AddSlot().AutoHeight()[Button(TEXT("切换所选建筑维修"), TEXT("Repair"))];
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(22, 0)
		[
			SNew(SBorder)
			.Visibility_Lambda([this]()
			{
				const auto* Player = Cast<ARealmPlayerController>(GetOwningPlayer());
				return Player && !Player->IsEliminated() ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(.009f,.026f,.031f,.95f))
			.Padding(FMargin(14, 16))[List]
		];
}
