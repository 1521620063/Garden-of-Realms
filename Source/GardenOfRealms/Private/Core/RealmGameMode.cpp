#include "Core/RealmGameMode.h"

#include "Core/RealmCatalogAsset.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UI/RealmBootMenu.h"

void ARealmGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	bEntry = UGameplayStatics::GetCurrentLevelName(this, true) == TEXT("L_Boot");
	TArray<FString> Errors;
	Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (bEntry)
	{
		DefaultPawnClass = nullptr;
		HUDClass = nullptr;
	}
	else if (!Catalog)
	{
		ErrorMessage = FString::Join(Errors, TEXT("\n"));
	}
}

void ARealmGameMode::StartPlay()
{
	Super::StartPlay();
	if (!bEntry)
	{
		return;
	}
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->IsLocalController())
	{
		URealmBootMenu* Menu = CreateWidget<URealmBootMenu>(Player);
		Menu->Open(Catalog);
		Player->SetShowMouseCursor(true);
		Player->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Menu->TakeWidget())
			.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
	}
}
