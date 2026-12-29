#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "UI/RealmUserSettings.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmOptions.h"
#include "Tests/AutomationCommon.h"
#include "Tests/RealmWidgetTest.h"
#include "UnrealClient.h"

namespace
{
void ChangeAudioPIE(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmAudioPIE")))
	{
		return;
	}
	auto* Settings = World->GetGameInstance()->GetSubsystem<URealmUserSettings>();
	Settings->Options.bMuted = Args[0] == TEXT("Mute");
	Settings->Options.Effects = Args[0] == TEXT("Half") ? 50 : 100;
	Settings->OnOptionsApplied.Broadcast();
}

FAutoConsoleCommandWithWorldAndArgs AudioProbe(TEXT("Realm.TestAudio"), TEXT("Set local PIE station volume"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ChangeAudioPIE));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPersistLocalOptions, "GardenOfRealms.Settings.PersistLocalOptions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmPersistLocalOptions::RunTest(const FString& Parameters)
{
	auto MakeSettings = []() { return NewObject<URealmUserSettings>(NewObject<UGameInstance>()); };
	auto* Settings = MakeSettings();
	auto& Local = Settings->Options;
	const FString Path = FPaths::CreateTempFilename(*FPaths::ProjectSavedDir(), TEXT("RealmOptions"), TEXT(".ini"));
	TestFalse(TEXT("Reject unknown action"), Settings->TryBind(TEXT("Missing"), EKeys::R));
	for (const FKey& Key : {EKeys::Escape, EKeys::One, EKeys::Left, EKeys::RightMouseButton, EKeys::LeftShift, EKeys::W, EKeys::D})
	{
		TestFalse(TEXT("Keep menu, camera and command controls reachable"), Settings->TryBind(TEXT("Guard"), Key));
	}
	TestTrue(TEXT("Rebind guard"), Settings->TryBind(TEXT("Guard"), EKeys::G));
	const bool bConflictReported = !Settings->TryBind(TEXT("AttackMove"), EKeys::G) && Local.Guard == EKeys::G && Local.AttackMove == EKeys::A;
	TestTrue(TEXT("Reuse freed key"), Settings->TryBind(TEXT("AttackMove"), EKeys::H));
	TestTrue(TEXT("Bind stop"), Settings->TryBind(TEXT("Stop"), EKeys::F));
	TestTrue(TEXT("Freed keys no longer issue orders"), !Local.IsCommand(EKeys::S) && !Local.IsCommand(EKeys::A));
	Local.CameraPercent = 150;
	Local.bEdgeScroll = false;
	Local.bShowTips = false;
	Local.bColorAssist = Local.bReduceFlashes = Local.bReduceMotion = Local.bMuted = true;
	Local.Music = 35;
	Local.Effects = 55;
	Local.Voice = 75;
	Local.Ambience = 15;
	TestTrue(TEXT("Write temporary profile"), Settings->SaveOptions(Path));
	Settings->ResetInputDefaults();
	const bool bRestored = Local.Guard == EKeys::H && Local.AttackMove == EKeys::A && Local.Stop == EKeys::S
		&& Local.CameraPercent == 100 && Local.bEdgeScroll && Local.bMuted && Local.Music == 35;
	auto* Restart = MakeSettings();
	const auto& Loaded = Restart->Options;
	const bool bPersisted = Restart->ReadOptions(Path) && Loaded.AttackMove == EKeys::H && Loaded.Guard == EKeys::G
		&& Loaded.Stop == EKeys::F && Loaded.CameraPercent == 150 && !Loaded.bEdgeScroll && !Loaded.bShowTips
		&& Loaded.bMuted && Loaded.Music == 35 && Loaded.Effects == 55 && Loaded.Voice == 75 && Loaded.Ambience == 15
		&& Loaded.bColorAssist && Loaded.bReduceMotion && Loaded.bReduceFlashes;
	TestTrue(TEXT("Options"), bConflictReported && bRestored && bPersisted);
	TestTrue(TEXT("Mute silences all groups"), Loaded.Gain(&FRealmLocalOptions::Music) == 0.f
		&& Loaded.Gain(&FRealmLocalOptions::Effects) == 0.f && Loaded.Gain(&FRealmLocalOptions::Voice) == 0.f
		&& Loaded.Gain(&FRealmLocalOptions::Ambience) == 0.f);
	Restart->Options.bMuted = false;
	TestTrue(TEXT("Unmute restores each group"), FMath::IsNearlyEqual(Loaded.Gain(&FRealmLocalOptions::Music), .35f)
		&& FMath::IsNearlyEqual(Loaded.Gain(&FRealmLocalOptions::Effects), .55f)
		&& FMath::IsNearlyEqual(Loaded.Gain(&FRealmLocalOptions::Voice), .75f)
		&& FMath::IsNearlyEqual(Loaded.Gain(&FRealmLocalOptions::Ambience), .15f));
	TestTrue(TEXT("Write damaged profile"), FFileHelper::SaveStringToFile(
		TEXT("[Realm]\nAttackMove=Escape\nGuard=S\nStop=S\nCameraPercent=-10\nMusic=475\n"), *Path));
	Restart->ReadOptions(Path);
	TestTrue(TEXT("Unsafe mappings and values fall back"), Loaded.Guard == EKeys::H && Loaded.Stop == EKeys::S
		&& Loaded.AttackMove == EKeys::A && Loaded.CameraPercent >= 50 && Loaded.CameraPercent <= 200
		&& Loaded.Music >= 0 && Loaded.Music <= 100);
	TestTrue(TEXT("Remove temporary profile"), IFileManager::Get().Delete(*Path));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOptionsMenuTest, "GardenOfRealms.Settings.OptionsMenu",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRealmCheckOptions, FAutomationTestBase*, Test, int32, Phase);

bool FRealmCheckOptions::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	const auto& Current = URealmUserSettings::For(World);
	TArray<UUserWidget*> Menus;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Menus, URealmBootMenu::StaticClass(), true);
	if (!Test->TestEqual(TEXT("One boot menu"), Menus.Num(), 1))
	{
		return true;
	}
	TArray<UUserWidget*> Panels;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmOptions::StaticClass(), true);
	const bool bWrite = FParse::Param(FCommandLine::Get(), TEXT("RealmWriteOptions"))
		&& FPaths::GetCleanFilename(URealmUserSettings::LocalPath()).StartsWith(TEXT("OptionsTest-"));
	const bool bRead = FParse::Param(FCommandLine::Get(), TEXT("RealmReadOptions"));
	auto Verify = [&]()
	{
		Test->TestTrue(TEXT("Saved settings active"), Current.Guard == EKeys::G && Current.AttackMove == EKeys::R
			&& Current.Stop == EKeys::F && Current.CameraPercent == 110 && !Current.bEdgeScroll);
		Test->TestTrue(TEXT("Independent levels survive mute and restart"), Current.bMuted && Current.Music == 90
			&& Current.Effects == 80 && Current.Voice == 90 && Current.Ambience == 70);
	};
	if (Phase == 0 || Phase == 3)
	{
		Test->TestTrue(TEXT("No duplicate options"), Panels.IsEmpty());
		Test->TestTrue(TEXT("Click settings"), ClickRosterButton(Menus[0]->GetCachedWidget().ToSharedRef(), TEXT("Options")));
		if (bRead)
		{
			Verify();
		}
		return true;
	}
	if (Phase == 8)
	{
		Test->TestTrue(TEXT("Return to boot menu"), Panels.IsEmpty());
		if (bRead || bWrite)
		{
			Verify();
		}
		return true;
	}
	if (!Test->TestEqual(TEXT("One settings panel"), Panels.Num(), 1))
	{
		return true;
	}
	auto* Panel = CastChecked<URealmOptions>(Panels[0]);
	const auto Root = Panel->GetCachedWidget().ToSharedRef();
	auto Click = [&](FName Tag) { Test->TestTrue(Tag.ToString(), ClickRosterButton(Root, Tag)); };
	auto Shot = [](const TCHAR* Suffix)
	{
		FString Prefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmOptionsShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + Suffix + TEXT(".png"), true, false);
		}
	};
	if (Phase == 1)
	{
		Test->TestEqual(TEXT("Settings blueprint"), Panel->GetClass()->GetName(), FString(TEXT("WBP_Options_C")));
		Click(TEXT("Defaults"));
		Click(TEXT("AttackMove"));
		Panel->HandleKey(EKeys::S);
		Shot(TEXT("-conflict"));
	}
	else if (Phase == 2)
	{
		Panel->HandleKey(EKeys::Escape);
		Test->TestTrue(TEXT("Esc cancels conflict first"), Panel->IsInViewport());
		Panel->HandleKey(EKeys::Escape);
	}
	else if (Phase == 4)
	{
		if (bWrite)
		{
			Click(TEXT("Defaults"));
			Click(TEXT("AttackMove"));
			Panel->HandleKey(EKeys::R);
			Click(TEXT("Stop"));
			Panel->HandleKey(EKeys::F);
			Click(TEXT("Guard"));
			Panel->HandleKey(EKeys::G);
			Click(TEXT("Faster"));
			Click(TEXT("EdgeScroll"));
			Test->TestTrue(TEXT("Draft leaves live keys alone"), Current.AttackMove == EKeys::A && Current.CameraPercent == 100);
		}
		Shot(TEXT("-keys"));
	}
	else if (Phase == 5)
	{
		Click(TEXT("AudioTab"));
	}
	else if (Phase == 6)
	{
		if (bWrite)
		{
			Click(TEXT("Mute"));
			Click(TEXT("EffectsDown"));
			Click(TEXT("Defaults"));
			Click(TEXT("MusicUp"));
			Click(TEXT("EffectsDown"));
			Click(TEXT("EffectsDown"));
			Click(TEXT("VoiceDown"));
			Click(TEXT("AmbienceDown"));
			Click(TEXT("Mute"));
			Test->TestTrue(TEXT("Draft leaves sound alone"), !Current.bMuted && Current.Effects == 100);
		}
		else if (bRead)
		{
			Click(TEXT("Mute"));
			Click(TEXT("EffectsUp"));
		}
		Shot(TEXT("-audio"));
	}
	else
	{
		Click(bWrite ? TEXT("Apply") : TEXT("Cancel"));
	}
	return true;
}

bool FRealmOptionsMenuTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	for (int32 I = 0; I <= 8; ++I)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
		ADD_LATENT_AUTOMATION_COMMAND(FRealmCheckOptions(this, I));
	}
	return true;
}

#endif
