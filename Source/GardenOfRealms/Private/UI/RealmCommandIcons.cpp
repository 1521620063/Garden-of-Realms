#include "UI/RealmCommandIcons.h"

#include "Blueprint/UserWidget.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Widgets/Images/SImage.h"

URealmCommandIcons* URealmCommandIcons::ForPanel(const UUserWidget& Panel, const URealmCatalogAsset* Asset)
{
	const auto* Player = Cast<ARealmPlayerController>(Panel.GetOwningPlayer());
	if (!Player || !Asset)
	{
		return nullptr;
	}
	auto* Icons = Player->GetWorld()->GetSubsystem<URealmCommandIcons>();
	if (!Icons || !Icons->Brushes.IsEmpty())
	{
		return Icons;
	}

	const FName Nation(*Player->CivilizationCode());
	const auto& Data = Asset->GetCatalog();
	auto AddPurchases = [&](const auto& Items)
	{
		for (const auto& Pair : Items)
		{
			if (Pair.Value.CivilizationId == Nation)
			{
				Icons->Add(Pair.Key, Pair.Value.IconKey);
			}
		}
	};
	AddPurchases(Data.GetUnits());
	AddPurchases(Data.GetBuildings());
	AddPurchases(Data.GetTechnologies());
	for (const auto& Pair : Data.GetAbilities())
	{
		if (Pair.Value.CivilizationId == Nation && GetDefault<URealmCivilizationComponent>()->HasAbilityOrder(Pair.Key))
		{
			Icons->Add(Pair.Key, FName(*(Pair.Key.ToString() + TEXT("_Icon"))));
		}
	}
	return Icons;
}

void URealmCommandIcons::Add(FName Id, FName Key)
{
	const FString Path = FString::Printf(TEXT("/Game/UI/Icons/%s.%s"), *Key.ToString(), *Key.ToString());
	if (auto* Texture = LoadObject<UTexture2D>(nullptr, *Path))
	{
		Brushes.Add(Id, FDeferredCleanupSlateBrush::CreateBrush(Texture, FVector2f(32.f, 32.f)));
	}
}

TSharedRef<SWidget> URealmCommandIcons::Fixed(FName Id) const
{
	const auto Brush = Brushes.FindRef(Id);
	if (!Brush)
	{
		return SNullWidget::NullWidget;
	}
	return SNew(SImage).Tag(TEXT("RealmCommandIcon")).Visibility(EVisibility::HitTestInvisible)
		.Image_Lambda([Brush]() { return Brush->GetSlateBrush(); });
}

TSharedRef<SWidget> URealmCommandIcons::Selected(TAttribute<FName> Id) const
{
	// Collapse when the selection changes to an automatic ability or disappears.
	return SNew(SImage).Tag(TEXT("RealmCommandIcon"))
		.Visibility_Lambda([Weak = MakeWeakObjectPtr(this), Id]()
		{
			const auto* Icons = Weak.Get();
			return Icons && Icons->Brushes.Contains(Id.Get()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		.Image_Lambda([Weak = MakeWeakObjectPtr(this), Id]() -> const FSlateBrush*
		{
			const auto* Icons = Weak.Get();
			return Icons ? FDeferredCleanupSlateBrush::TrySlateBrush(Icons->Brushes.FindRef(Id.Get())) : nullptr;
		});
}
