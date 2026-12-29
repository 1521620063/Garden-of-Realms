#pragma once

#include "Widgets/Input/SButton.h"

inline bool ClickRosterButton(const TSharedRef<SWidget>& Widget, FName Tag)
{
	if (!Widget->GetVisibility().IsVisible() || !Widget->IsEnabled())
	{
		return false;
	}
	if (Widget->GetType() == TEXT("SButton") && Widget->GetTag() == Tag)
	{
		StaticCastSharedRef<SButton>(Widget)->SimulateClick();
		return true;
	}
	auto* Children = Widget->GetChildren();
	for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
	{
		if (ClickRosterButton(Children->GetChildAt(Index), Tag))
		{
			return true;
		}
	}
	return false;
}
