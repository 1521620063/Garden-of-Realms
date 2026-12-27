#include "Practice/RealmPracticeMode.h"
#include "Camera/RealmCameraPawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Practice/RealmPracticeBar.h"

ARealmPracticeMode::ARealmPracticeMode()
{
	DefaultPawnClass = ARealmCameraPawn::StaticClass();
}

void ARealmPracticeMode::StartPlay()
{
	Super::StartPlay();
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		EnableInput(Player);
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ARealmPracticeMode::ReturnToMenu);
		URealmPracticeBar* Bar = CreateWidget<URealmPracticeBar>(Player);
		Bar->AddToViewport();
		Bar->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
}

void ARealmPracticeMode::ReturnToMenu()
{
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
}
