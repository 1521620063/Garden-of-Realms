#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "UI/RealmUserSettings.h"
#include "UI/RealmBattleVisuals.h"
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
	const FRealmBattleVisuals Aids{Loaded};
	const FRealmLocalOptions Standard;
	const FRealmBattleVisuals DefaultView{Standard};
	for (const float Scale : {.66f, .72f, 1.f, 1.5f, 2.f})
	{
		const float CardTop = FRealmBattleVisuals::WarningCenterMin(Scale) - 16.f;
		TestTrue(TEXT("Offscreen attack caption clears the tide banner at low and high DPI"),
			CardTop > 92.f * Scale + FMath::Max(32.8f, 40.f * Scale));
	}
	TestTrue(TEXT("Static indicators retain source-to-target order over time"),
		Aids.LinkPosition(0, 1.) < Aids.LinkPosition(1, 1.) && Aids.LinkPosition(1, 1.) < Aids.LinkPosition(2, 1.)
		&& Aids.LinkPosition(0, 1.) == Aids.LinkPosition(0, 3.5)
		&& DefaultView.LinkPosition(0, 1.) != DefaultView.LinkPosition(0, 3.5));
	TestTrue(TEXT("Dim shots stay visible"), Aids.Shot().A > 0.f && Aids.Shot().A < DefaultView.Shot().A
		&& Aids.Shot().GetLuminance() < DefaultView.Shot().GetLuminance());
	TestTrue(TEXT("Assist distinguishes sides and all three gate states"),
		Aids.Side(true) != Aids.Side(false) && Aids.Gate(true, false) != Aids.Gate(false, false)
		&& Aids.Gate(false, true) != Aids.Gate(false, false) && Aids.Gate(false, true) != Aids.Gate(true, false));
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
		Test->TestTrue(TEXT("Saved visual aids survive restart and cancellation"),
			Current.bColorAssist && Current.bReduceFlashes && Current.bReduceMotion);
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
	if (Phase == 10)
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
	else if (Phase == 7)
	{
		Click(TEXT("AccessTab"));
	}
	else if (Phase == 8)
	{
		if (bWrite)
		{
			Click(TEXT("ColorAssist"));
			Click(TEXT("Defaults"));
			Click(TEXT("ColorAssist"));
			Click(TEXT("ReduceFlashes"));
			Click(TEXT("ReduceMotion"));
			Test->TestTrue(TEXT("Draft preserves the live presentation"),
				!Current.bColorAssist && !Current.bReduceFlashes && !Current.bReduceMotion);
		}
		else if (bRead)
		{
			Click(TEXT("Defaults"));
		}
		Shot(TEXT("-access"));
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
	for (int32 I = 0; I <= 10; ++I)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
		ADD_LATENT_AUTOMATION_COMMAND(FRealmCheckOptions(this, I));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDisplayTest, "GardenOfRealms.Settings.Display",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCheckRealmDisplay, FAutomationTestBase*, Test, int32, Phase);

bool FCheckRealmDisplay::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* View = World->GetGameViewport();
	if (!Test->TestNotNull(TEXT("Client viewport owner"), View) || !Test->TestNotNull(TEXT("Client viewport"), View->Viewport))
	{
		return true;
	}
	const bool bRestart = FParse::Param(FCommandLine::Get(), TEXT("RealmReadDisplay"));
	const FIntPoint Original(1024, 768);
	const FIntPoint Selected(1280, 720);
	auto Size = [&](FIntPoint Expected)
	{
		const auto Actual = View->Viewport->GetSizeXY();
		Test->AddInfo(FString::Printf(TEXT("Display phase %d actual %s expected %s"), Phase, *Actual.ToString(), *Expected.ToString()));
		Test->TestEqual(TEXT("Actual rendered viewport"), Actual, Expected);
	};
	auto Click = [&](UClass* Type, FName Tag)
	{
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, Type, true);
		Test->TestTrue(Tag.ToString(), Widgets.Num() == 1 && ClickRosterButton(Widgets[0]->GetCachedWidget().ToSharedRef(), Tag));
	};
	auto Option = [&](FName Tag) { Click(URealmOptions::StaticClass(), Tag); };
	auto Shot = [](const TCHAR* Suffix)
	{
		FString Prefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmDisplayShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + Suffix + TEXT(".png"), true, false);
		}
	};
	switch (Phase)
	{
	case 0:
		Size(bRestart ? Selected : Original);
		Click(URealmBootMenu::StaticClass(), TEXT("Options"));
		break;
	case 1:
		Option(TEXT("DisplayTab"));
		break;
	case 2:
		if (bRestart)
		{
			Shot(TEXT("-restored"));
		}
		else
		{
			Option(TEXT("Larger"));
			Size(Original);
			Shot(TEXT("-draft"));
		}
		break;
	case 3:
		if (bRestart)
		{
			Option(TEXT("Smaller"));
		}
		Option(TEXT("Apply"));
		break;
	case 4:
		Size(bRestart ? Original : Selected);
		Shot(TEXT("-preview"));
		break;
	case 5:
		if (!bRestart)
		{
			TArray<UUserWidget*> Panels;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmOptions::StaticClass(), true);
			if (Test->TestEqual(TEXT("Preview keeps settings open"), Panels.Num(), 1))
			{
				CastChecked<URealmOptions>(Panels[0])->HandleKey(EKeys::Escape);
			}
		}
		break;
	case 6:
		Size(bRestart ? Selected : Original);
		if (bRestart)
		{
			Option(TEXT("Cancel"));
		}
		else
		{
			Option(TEXT("Larger"));
			Option(TEXT("Apply"));
		}
		break;
	case 7:
		Size(Selected);
		if (!bRestart)
		{
			Option(TEXT("Apply"));
		}
		break;
	case 8:
		Size(Selected);
		Test->TestEqual(TEXT("Only confirmed resolution persists"), UGameUserSettings::GetGameUserSettings()->GetLastConfirmedScreenResolution(), Selected);
		Click(URealmBootMenu::StaticClass(), TEXT("Options"));
		break;
	case 9:
		Option(TEXT("Cancel"));
		break;
	}
	return true;
}

bool FRealmDisplayTest::RunTest(const FString& Parameters)
{
	const bool bRead = FParse::Param(FCommandLine::Get(), TEXT("RealmReadDisplay"));
	if (!bRead && !FParse::Param(FCommandLine::Get(), TEXT("RealmWriteDisplay")))
	{
		AddInfo(TEXT("Run with RealmWriteDisplay or RealmReadDisplay to resize a standalone window."));
		return true;
	}
	if (!FPaths::GetCleanFilename(URealmUserSettings::LocalPath()).StartsWith(TEXT("OptionsTest-"))
		|| !FPaths::GeneratedConfigDir().Contains(TEXT("DisplayTest-")))
	{
		AddError(FString::Printf(TEXT("Display change requires isolated profiles. Config directory %s"), *FPaths::GeneratedConfigDir()));
		return false;
	}
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	for (int32 Phase = 0; Phase <= 9; ++Phase)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(bRead && Phase == 6 ? 13.f : .55f));
		ADD_LATENT_AUTOMATION_COMMAND(FCheckRealmDisplay(this, Phase));
	}
	return true;
}

#endif
