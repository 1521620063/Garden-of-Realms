#include "UI/RealmSwapPanel.h"

#include "Network/RealmLobbyController.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void URealmSwapPanel::SetRequest(const FString& Text, bool bCanConfirm, bool bCanCancel, uint32 Id)
{
	Prompt = Text;
	bResponder = bCanConfirm;
	bRequester = bCanCancel;
	RequestId = Id;
}

TSharedRef<SWidget> URealmSwapPanel::RebuildWidget()
{
	const auto Row = SNew(SHorizontalBox);
	Row->AddSlot().FillWidth(1.f).VAlign(VAlign_Center)
	[
		SNew(STextBlock).Text(FText::FromString(Prompt)).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15))
		.ColorAndOpacity(FLinearColor(1.f,.78f,.41f))
	];
	auto Add = [this, Row](const TCHAR* Name, bool bApprove)
	{
		Row->AddSlot().AutoWidth().Padding(6,0,0,0)
		[
			SNew(SButton).ContentPadding(FMargin(12,8))
			.OnClicked_Lambda([this,bApprove]()
			{
				if (auto* Controller = Cast<ARealmLobbyController>(GetOwningPlayer()))
				{
					Controller->AnswerSwap(RequestId, bApprove);
				}
				return FReply::Handled();
			})
			[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)).Text(FText::FromString(Name))]
		];
	};
	if (bResponder)
	{
		Add(TEXT("同意"), true);
		Add(TEXT("拒绝"), false);
	}
	else if (bRequester)
	{
		Add(TEXT("撤回"), false);
	}
	return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(.055f,.088f,.101f)).Padding(12)[Row];
}
