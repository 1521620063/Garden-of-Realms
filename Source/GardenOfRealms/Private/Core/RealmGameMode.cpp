#include "Core/RealmGameMode.h"

#include "Core/RealmCatalogAsset.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UI/RealmBootMenu.h"

void ARealmGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	const FString Level = UGameplayStatics::GetCurrentLevelName(this, true);
	bEntry = Level == TEXT("L_Boot");
	TArray<FString> Errors;
	Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (URealmMatchTravel* Travel = GetGameInstance()->GetSubsystem<URealmMatchTravel>())
	{
		Match = Travel->Consume(Level, Catalog != nullptr);
	}
	if (!Match)
	{
		DefaultPawnClass = nullptr;
		HUDClass = nullptr;
	}
	if (!bEntry && !Match)
	{
		ErrorMessage = Catalog ? TEXT("Missing or invalid match configuration") : FString::Join(Errors, TEXT("\n"));
		UE_LOG(LogGameMode, Warning, TEXT("Rejected match on %s: %s"), *Level, *ErrorMessage);
	}
}

void ARealmGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (Match)
	{
		Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	}
}

void ARealmGameMode::StartPlay()
{
	// UWorld does not abort initialization on InitGame's error string.
	if (!bEntry && !Match)
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
		return;
	}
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
