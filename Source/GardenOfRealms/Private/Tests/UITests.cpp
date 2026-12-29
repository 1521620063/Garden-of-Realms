#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Commands/RealmPlayerController.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchRules.h"
#include "Core/RealmMatchTravel.h"
#include "Misc/AutomationTest.h"
#include "Network/RealmLobbyState.h"
#include "Network/RealmSeatView.h"
#include "Practice/RealmPracticeBar.h"
#include "UI/RealmHUDViewModel.h"
#include "UI/RealmSidebar.h"
#include "Tests/AutomationCommon.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMinimap.h"
#include "UI/RealmCodex.h"
#include "UI/RealmMatchSetup.h"
#include "UnrealClient.h"
#include "Tests/RealmWidgetTest.h"
#include "HAL/IConsoleManager.h"
#include "Widgets/Text/STextBlock.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
namespace
{
void CheckGroupInPIE(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	TArray<UUserWidget*> Widgets;
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, URealmMinimap::StaticClass(), true);
	if (!Player || Widgets.Num() != 1 || !Widgets[0]->IsVisible())
	{
		UE_LOG(LogTemp, Error, TEXT("Missing active minimap"));
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const auto& Contacts = World->GetSubsystem<URealmFogOfWarSubsystem>()->Contacts(Seat);
	int32 OwnCount = 0;
	int32 Mines = 0;
	for (const auto& Entry : Contacts)
	{
		const auto& Marker = Entry.Value;
		const auto* Row = Player->BattleView().Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Entry.Key; });
		if (!Row || Marker.bRemembered || Marker.Owner != Row->Owner)
		{
			UE_LOG(LogTemp, Error, TEXT("Unexpected minimap contact for seat %d"), Seat);
			return;
		}
		OwnCount += Marker.bOwned && Marker.Owner == Seat;
		Mines += !Marker.bOwned && Marker.Owner == MAX_uint8 && Row->Definition == TEXT("CrystalDeposit");
	}
	if (OwnCount != 5 || !Mines || Contacts.Num() != OwnCount + Mines)
	{
		UE_LOG(LogTemp, Error, TEXT("Unexpected initial minimap contacts for seat %d, owned %d mines %d"), Seat, OwnCount, Mines);
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("Minimap seat %d has five owned contacts and %d neutral mines"), Seat, Mines);
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, URealmPracticeBar::StaticClass(), true);
	if (Widgets.Num() == 1 && Widgets[0]->GetCachedWidget()
		&& ClickRosterButton(Widgets[0]->GetCachedWidget().ToSharedRef(), FName(*Args[0])))
	{
		UE_LOG(LogTemp, Display, TEXT("Clicked selection group %s"), *Args[0]);
		return;
	}
	UE_LOG(LogTemp, Error, TEXT("Missing selection group %s"), *Args[0]);
}

FAutoConsoleCommandWithWorldAndArgs GroupChoice(TEXT("Realm.TestGroupChoice"), TEXT("Click a selection group in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CheckGroupInPIE));
}
#endif

namespace
{
bool HasMenuText(const TSharedRef<SWidget>& Widget, const FString& Expected)
{
	if (!Widget->GetVisibility().IsVisible())
	{
		return false;
	}
	if (Widget->GetType() == TEXT("STextBlock")
		&& StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString().Contains(Expected))
	{
		return true;
	}
	auto* Children = Widget->GetChildren();
	for (int32 I = 0; Children && I < Children->Num(); ++I)
	{
		if (HasMenuText(Children->GetChildAt(I), Expected))
		{
			return true;
		}
	}
	return false;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMatchFlowTest, "GardenOfRealms.UI.MatchFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmMatchFlowTest::RunTest(const FString& Parameters)
{
	using D = ERealmAIDifficulty;
	using R = ERealmLobbyResult;
	auto* Setup = NewObject<URealmMatchSetup>();
	TSet<FName> Maps;
	TSet<FName> Layouts;
	for (int32 Count = 2; Count <= MaxRealmSeats; ++Count)
	{
		for (D Level : {D::Easy, D::Normal, D::Hard})
		{
			TestTrue(TEXT("Select difficulty"), Setup->SelectDifficulty(Level));
			TestTrue(TEXT("Select battlefield"), Setup->SelectBattle(TEXT("BAY"), Count, TEXT("NGT"), Count - 1));
			const auto Config = Setup->SelectedConfig(123);
			FRealmLayoutData Data;
			if (!TestTrue(TEXT("No campaign gate"), URealmLayout::LoadForMatch(Config, Data) && Config.Seats.Num() == Count))
			{
				return false;
			}
			Maps.Add(Config.MapId);
			Layouts.Add(Config.LayoutId);
			TestTrue(TEXT("Human seat holds position"), Config.Seats[0].ControllerKind == ERealmControllerKind::Human
				&& Config.Seats[0].SpawnIndex == Count - 1 && Config.Seats[0].Difficulty == D::Normal);
			for (int32 I = 1; I < Count; ++I)
			{
				TestTrue(TEXT("Opponent difficulty retained"), Config.Seats[I].ControllerKind == ERealmControllerKind::AI
					&& Config.Seats[I].Difficulty == Level);
			}
			TestTrue(TEXT("Preview matches actual layout"), Setup->Preview().Starts == Data.Starts
				&& Setup->Preview().RichMines == Data.RichMines && Setup->Preview().Expansions == Data.Expansions
				&& Setup->Preview().NearMines == Data.NearMines);
		}
	}
	TestTrue(TEXT("Menus"), Maps.Num() == 1 && Layouts.Num() == 4);
	const auto* MenuClass = LoadClass<URealmBootMenu>(nullptr, TEXT("/Game/UI/WBP_MainMenu.WBP_MainMenu_C"));
	TestTrue(TEXT("Continue available on the main menu"), MenuClass && MenuClass->FindFunctionByName(TEXT("ContinueOffline")));
	const FString Slot = TEXT("RealmMenuTest_") + FGuid::NewGuid().ToString();
	TestTrue(TEXT("Empty slot directs player to new game"), URealmBootMenu::OfflineNotice(Slot).ToString().Contains(TEXT("单机对战"))
		&& !UGameplayStatics::DoesSaveGameExist(Slot, 0));
	const TArray<uint8> Invalid = {0x01, 0x02, 0x03};
	if (TestTrue(TEXT("Write isolated fixture"), UGameplayStatics::SaveDataToSlot(Invalid, Slot, 0)))
	{
		TestTrue(TEXT("Unavailable save explained"), URealmBootMenu::OfflineNotice(Slot).ToString().Contains(TEXT("原档已保留")));
		TArray<uint8> After;
		TestTrue(TEXT("Preserve unreadable bytes"), UGameplayStatics::LoadDataFromSlot(After, Slot, 0) && After == Invalid);
		TestTrue(TEXT("Remove fixture"), UGameplayStatics::DeleteGameInSlot(Slot, 0));
	}
	TestFalse(TEXT("Reject invalid level"), Setup->SelectDifficulty(static_cast<D>(255)));
	TestFalse(TEXT("Reject retired map"), Setup->SelectBattle(TEXT("SEA"), 2, TEXT("FED"), 0));
	TestTrue(TEXT("Failed changes preserve selection"), Setup->SelectedConfig(123).Seats[1].Difficulty == D::Hard
		&& Setup->Preview().Starts.Num() == 5);

	FRealmLobbyState Lobby;
	Lobby.Open(5, 2026);
	Lobby.JoinHuman();
	for (uint8 I = 0; I < 5; ++I)
	{
		if (I >= 2)
		{
			Lobby.SetAI(0, I, true, Lobby.Revision());
		}
		Lobby.ChooseFor(I == 1 ? 1 : 0, I, NAME_None, Lobby.Revision());
	}
	auto Ready = [&]()
	{
		Lobby.SetReady(0, true, Lobby.Revision());
		Lobby.SetReady(1, true, Lobby.Revision());
	};
	Ready();
	const auto Revision = Lobby.Revision();
	TestTrue(TEXT("Only host sets AI"), Lobby.SetDifficulty(1, 2, D::Hard, Revision) == R::Denied);
	TestTrue(TEXT("Cannot tune human"), Lobby.SetDifficulty(0, 1, D::Hard, Revision) == R::Denied);
	TestTrue(TEXT("Invalid enum"), Lobby.SetDifficulty(0, 2, static_cast<D>(99), Revision) == R::Invalid);
	TestTrue(TEXT("Stale request"), Lobby.SetDifficulty(0, 2, D::Hard, Revision - 1) == R::Stale);
	TestTrue(TEXT("No-op preserves ready"), Lobby.SetDifficulty(0, 2, D::Normal, Revision) == R::Accepted
		&& Lobby.Revision() == Revision && Lobby.Seats()[0].bReady && Lobby.Seats()[1].bReady);
	TestTrue(TEXT("Change clears all human confirmations"), Lobby.SetDifficulty(0, 2, D::Hard, Revision) == R::Accepted
		&& !Lobby.Seats()[0].bReady && !Lobby.Seats()[1].bReady && Lobby.Seats()[2].bReady);
	FRealmMatchConfig Frozen;
	TestFalse(TEXT("Cannot launch before both players confirm"), Lobby.Freeze(Frozen));
	Lobby.SetDifficulty(0, 3, D::Easy, Lobby.Revision());
	Lobby.SetDifficulty(0, 4, D::Hard, Lobby.Revision());
	Lobby.SetAI(0, 4, false, Lobby.Revision());
	Lobby.SetAI(0, 4, true, Lobby.Revision());
	Lobby.ChooseFor(0, 4, NAME_None, Lobby.Revision());
	Ready();
	if (!TestTrue(TEXT("Lock room"), Lobby.Freeze(Frozen)))
	{
		return false;
	}
	TestTrue(TEXT("Difficulty stays with each seat"), Frozen.Seats[2].Difficulty == D::Hard
		&& Frozen.Seats[3].Difficulty == D::Easy && Frozen.Seats[4].Difficulty == D::Normal);
	TestTrue(TEXT("Locked"), Lobby.SetDifficulty(0, 2, D::Easy, Lobby.Revision()) == R::Locked);

	auto* HUD = NewObject<URealmHUDViewModel>();
	FRealmSeatView View;
	View.Seat = 1;
	View.Core = 3;
	View.Civilization = TEXT("FED");
	View.Balance = 230;
	View.Cargo = 41;
	View.FreePopulation = 7;
	View.Age = 2;
	auto AddContact = [&View](uint32 Id, uint8 Owner, FName Type)
	{
		auto& Item = View.Entities.AddDefaulted_GetRef();
		Item.Id = Id;
		Item.Owner = Owner;
		Item.Definition = Type;
	};
	AddContact(3, 1, TEXT("FED_B01"));
	AddContact(5, 1, TEXT("FED_U01"));
	AddContact(7, 1, TEXT("FED_U02"));
	AddContact(9, 0, TEXT("ARC_U01"));
	HUD->Refresh(View);
	TestTrue(TEXT("Local totals"), HUD->Resources.Contains(TEXT("庭晶 230")) && HUD->Resources.Contains(TEXT("在途 41"))
		&& HUD->Resources.Contains(TEXT("空余人口 7")) && HUD->Resources.Contains(TEXT("时代 2")));
	TestTrue(TEXT("Empty selection"), HUD->Selection({}).Contains(TEXT("未选择")));
	TestTrue(TEXT("Mixed own types"), HUD->Selection({5,7}).Contains(TEXT("混选")));
	TestTrue(TEXT("Other seats excluded"), HUD->Selection({5,9}) == HUD->Selection({5}) && HUD->Selection({9}) == HUD->Selection({}));
	AddContact(11, 1, TEXT("FED_U01"));
	View.Entities[1].Health = 123;
	View.Entities[1].MaxHealth = 340;
	View.Entities[2].Health = 70;
	View.Entities[2].MaxHealth = 125;
	View.Entities.Last().Health = 340;
	View.Entities.Last().MaxHealth = 340;
	HUD->Refresh(View);
	const auto Mixed = HUD->Groups({7,11,9,5,5,42});
	TestTrue(TEXT("Stable mixed groups exclude enemies, missing and duplicate ids"), Mixed.Num() == 2
		&& Mixed[0].Definition == TEXT("FED_U01") && Mixed[0].Count == 2
		&& Mixed[0].Health == 463 && Mixed[0].MaxHealth == 680
		&& Mixed[1].Definition == TEXT("FED_U02") && Mixed[1].Count == 1
		&& Mixed[1].Health == 70 && Mixed[1].MaxHealth == 125);
	TestTrue(TEXT("Empty groups"), HUD->Groups({}).IsEmpty());
	View.bNeedsStation = true;
	View.Entities[2].bRemembered = true;
	View.Entities[3].bPowered = true;
	HUD->Refresh(View);
	TestTrue(TEXT("Remembered and enemy contacts excluded from groups"), HUD->Groups({7,9}).IsEmpty());
	TestTrue(TEXT("No remembered selection or enemy power"), HUD->Selection({5,7}) == HUD->Selection({5})
		&& HUD->Special.Contains(TEXT("供电 0")));
	TestTrue(TEXT("Station loss retains balance"), HUD->Resources.Contains(TEXT("重建处理站")) && HUD->Resources.Contains(TEXT("230")));

	FRealmProductionJob Job;
	Job.Duration = 20;
	Job.bNeedsFunds = true;
	TestTrue(TEXT("Insufficient crystals"), HUD->Blocker(Job).Contains(TEXT("庭晶不足")));
	Job.Population = 1;
	TestTrue(TEXT("Population before funds"), HUD->Blocker(Job).Contains(TEXT("人口")));
	Job.bReserved = true;
	Job.bPaused = true;
	TestTrue(TEXT("Pause overrides stale shortage"), HUD->Blocker(Job).Contains(TEXT("暂停")));
	Job.bPaused = false;
	Job.bNeedsFunds = false;
	TestTrue(TEXT("Changing line"), HUD->Blocker(Job, true).Contains(TEXT("换线")));
	TestTrue(TEXT("No bonus preserves production"), HUD->Blocker(Job).IsEmpty()
		&& HUD->PowerHint(TEXT("FED_B07"), false).Contains(TEXT("基础速率")) && HUD->PowerHint(TEXT("ARC_B07"), false).IsEmpty());
	Job.Steps = Job.Duration;
	TestTrue(TEXT("Blocked exit"), HUD->Blocker(Job).Contains(TEXT("出口受阻")));

	TSet<FColor> SeatColors;
	for (uint8 Index = 0; Index < MaxRealmSeats; ++Index)
	{
		View.Seat = Index;
		FLinearColor FixedSeatColor;
		TSet<FColor> Accents;
		TSet<FString> Titles;
		for (FName Nation : {FName(TEXT("FED")), FName(TEXT("ARC")), FName(TEXT("TAI")), FName(TEXT("EMR")), FName(TEXT("NGT"))})
		{
			View.Civilization = Nation;
			HUD->Refresh(View);
			if (Accents.IsEmpty())
			{
				FixedSeatColor = HUD->SeatColor;
			}
			TestTrue(TEXT("Civilization never changes seat color"), HUD->SeatColor == FixedSeatColor);
			Accents.Add(HUD->Accent.ToFColorSRGB());
			Titles.Add(HUD->Nation);
			SeatColors.Add(HUD->SeatColor.ToFColorSRGB());
			TestTrue(TEXT("Identity after swap"), HUD->Seat == Index && HUD->Civilization == Nation && !HUD->Nation.IsEmpty());
		}
		TestTrue(TEXT("Five themes, seat color fixed"), Accents.Num() == 5 && Titles.Num() == 5 && SeatColors.Num() == Index + 1);
	}
	HUD->Refresh(FRealmSeatView());
	TestTrue(TEXT("No stale group after defeat"), HUD->Groups({5,11}).IsEmpty());
	TestTrue(TEXT("Clear on defeat"), HUD->Resources.IsEmpty() && HUD->Special.IsEmpty() && HUD->Nation.IsEmpty()
		&& HUD->Selection({5}).IsEmpty());
	TestNotNull(TEXT("Battle widget"), LoadClass<URealmPracticeBar>(nullptr, TEXT("/Game/UI/WBP_BattleHUD.WBP_BattleHUD_C"), nullptr, LOAD_NoWarn));
	TArray<FString> Errors;
	const auto* Asset = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Sidebar catalog"), Asset))
	{
		return false;
	}
	using P = ERealmPanel;
	for (FName Nation : {FName(TEXT("FED")), FName(TEXT("ARC")), FName(TEXT("TAI")), FName(TEXT("EMR")), FName(TEXT("NGT"))})
	{
		const auto Entries = FRealmSidebar::Items(*Asset, Nation);
		TSet<ERealmPanel> Tabs;
		TSet<FName> Choices;
		for (const auto& Item : Entries)
		{
			Tabs.Add(Item.Panel);
			Choices.Add(Item.Id);
			if (const auto* Unit = Asset->GetCatalog().FindUnit(Item.Id))
			{
				TestTrue(TEXT("Correct facility and movement"), Unit->CivilizationId == Nation
					&& Unit->ProducerId == Item.Source && Item.Panel == (Unit->Movement == TEXT("空") ? P::Air : P::Ground));
			}
		}
		TestEqual(TEXT("Six permanent tabs"), Tabs.Num(), 6);
		TestTrue(TEXT("Unique actions including both ages and building skills"),
			Choices.Num() == Entries.Num() && Choices.Num() == (Nation == TEXT("FED") ? 43 : 42));
		for (const auto& Pair : Asset->GetCatalog().GetUnits())
		{
			if (Pair.Value.CivilizationId == Nation)
			{
				TestTrue(*Pair.Value.NameZh, Choices.Contains(Pair.Key));
			}
		}
		for (const auto& Pair : Asset->GetCatalog().GetTechnologies())
		{
			if (Pair.Value.CivilizationId == Nation)
			{
				TestTrue(*Pair.Value.NameZh, Choices.Contains(Pair.Key));
			}
		}
		if (Nation != TEXT("FED") || Entries.IsEmpty())
		{
			continue;
		}
		FRealmSidebar State;
		auto Reason = [&](FName Id)
		{
			const auto* Item = Entries.FindByPredicate([Id](const auto& Entry) { return Entry.Id == Id; });
			return Item ? State.Requirement(*Asset, *Item) : FString(TEXT("Missing"));
		};
		TestTrue(TEXT("Needs barracks"), Reason(TEXT("FED_U03")).Contains(TEXT("联邦兵营")));
		State.Sources.Add(TEXT("FED_B03"), 7);
		State.Owned.Add(TEXT("FED_B03"), 1);
		TestTrue(TEXT("Production without selection"), Reason(TEXT("FED_U03")).IsEmpty());
		TestTrue(TEXT("Missing second prerequisite"), Reason(TEXT("FED_B06")).Contains(TEXT("聚变供能站")));
		TestTrue(TEXT("Age locked"), Reason(TEXT("FED_U09")).Contains(TEXT("时代")));
		State.Age = 3;
		State.Sources.Add(TEXT("FED_B11"), 9);
		TestTrue(TEXT("Ultimate needs relay"), Reason(TEXT("FED_U15")).Contains(TEXT("轨道中继器")));
		State.Owned.Add(TEXT("FED_B12"), 1);
		TestTrue(TEXT("Unlocked ultimate"), Reason(TEXT("FED_U15")).IsEmpty());
		State.Queued.Add(TEXT("FED_U15"));
		TestFalse(TEXT("Queued limit"), Reason(TEXT("FED_U15")).IsEmpty());
		State.Sources.Add(TEXT("FED_B06"), 10);
		TestTrue(TEXT("Prior study required"), Reason(TEXT("FED_T02")).Contains(Asset->GetCatalog().GetTechnologies().FindChecked(TEXT("FED_T01")).NameZh));
		State.Researched.Add(TEXT("FED_T01"));
		TestTrue(TEXT("Research chain opens"), Reason(TEXT("FED_T02")).IsEmpty() && !Reason(TEXT("FED_T01")).IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCodexTest, "GardenOfRealms.UI.Codex",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCodexTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto* Book = NewObject<URealmCodex>();
	Book->Populate(Data);
	TestEqual(TEXT("Eight chapters and five homelands"), Book->Entries().Num(), 13);
	TSet<FName> Nations;
	TSet<FString> Titles;
	for (int32 I = 0; I < Book->Entries().Num(); ++I)
	{
		const auto& Entry = Book->Entries()[I];
		TestTrue(TEXT("Direct navigation without unlock"), Book->SelectEntry(I) && Book->SelectedIndex() == I);
		TestTrue(TEXT("Readable history"), !Entry.Title.IsEmpty() && !Entry.Subtitle.IsEmpty() && Entry.Story.Len() > 60);
		Titles.Add(Entry.Title);
		if (!Entry.Civilization.IsNone())
		{
			Nations.Add(Entry.Civilization);
			for (const TCHAR* Suffix : {TEXT("_A16"), TEXT("_A17")})
			{
				const auto* Ability = Data->GetCatalog().GetAbilities().Find(FName(*(Entry.Civilization.ToString() + Suffix)));
				TestTrue(TEXT("Live ability descriptions"), Ability && Entry.Rules.Contains(Ability->NameZh)
					&& Entry.Rules.Contains(Ability->EffectZh));
			}
		}
	}
	TestTrue(TEXT("Five unique civilizations"), Nations.Num() == 5 && Nations.Contains(TEXT("FED")) && Nations.Contains(TEXT("ARC"))
		&& Nations.Contains(TEXT("TAI")) && Nations.Contains(TEXT("EMR")) && Nations.Contains(TEXT("NGT")));
	TestTrue(TEXT("Complete story"), Titles.Num() == 13 && Titles.Contains(TEXT("第七站台")) && Titles.Contains(TEXT("万象归途")));
	const int32 Previous = Book->SelectedIndex();
	TestTrue(TEXT("Bad index preserves page"), !Book->SelectEntry(-1) && !Book->SelectEntry(13) && Book->SelectedIndex() == Previous);
	TestNotNull(TEXT("Cookable codex widget"), LoadClass<URealmCodex>(nullptr, TEXT("/Game/UI/WBP_Codex.WBP_Codex_C"), nullptr, LOAD_NoWarn));
	TestNotNull(TEXT("Cookable main menu"), LoadClass<URealmBootMenu>(nullptr, TEXT("/Game/UI/WBP_MainMenu.WBP_MainMenu_C"), nullptr, LOAD_NoWarn));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmReadCodexTest, "GardenOfRealms.UI.ReadCodex",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FReadRealmCodex, FAutomationTestBase*, Test, int32, Phase);

bool FReadRealmCodex::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	TArray<UUserWidget*> Panels;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmBootMenu::StaticClass(), true);
	if (!Test->TestEqual(TEXT("One menu"), Panels.Num(), 1))
	{
		return true;
	}
	auto* Menu = CastChecked<URealmBootMenu>(Panels[0]);
	TArray<UUserWidget*> Books;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Books, URealmCodex::StaticClass(), true);
	auto Shot = [](const TCHAR* Suffix)
	{
		FString Prefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmBookShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + Suffix + TEXT(".png"), true, false);
		}
	};
	if (Phase == -1)
	{
		Test->TestEqual(TEXT("Main menu class"), Menu->GetClass()->GetName(), FString(TEXT("WBP_MainMenu_C")));
		const auto Root = Menu->GetCachedWidget().ToSharedRef();
		Test->TestTrue(TEXT("Continue action"), ClickRosterButton(Root, TEXT("ContinueOffline")));
		Test->TestTrue(TEXT("New game still visible"), HasMenuText(Root, TEXT("单机对战")));
	}
	else if (Phase == 0)
	{
		Test->TestTrue(TEXT("Explain unavailable save"), HasMenuText(Menu->GetCachedWidget().ToSharedRef(), TEXT("单机存档")));
		Shot(TEXT("-menu"));
	}
	else if (Phase == 1 || Phase == 7)
	{
		Test->TestTrue(TEXT("No stale book"), Books.IsEmpty());
		Menu->OpenCodex();
		Menu->OpenCodex();
	}
	else if (Phase == 9)
	{
		const auto Root = Menu->GetCachedWidget().ToSharedRef();
		Test->TestFalse(TEXT("Clear old notice on return"), HasMenuText(Root, TEXT("单机存档")));
		Test->TestTrue(TEXT("New game action"), ClickRosterButton(Root, TEXT("NewOffline")));
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Panels, URealmMatchSetup::StaticClass(), true);
		Test->TestTrue(TEXT("Menu accepts next action"), Panels.Num() == 1 && Books.IsEmpty());
	}
	else if (Test->TestEqual(TEXT("Exactly one reader"), Books.Num(), 1))
	{
		auto* Book = CastChecked<URealmCodex>(Books[0]);
		switch (Phase)
		{
		case 2:
			Test->TestEqual(TEXT("Correct blueprint"), Book->GetClass()->GetName(), FString(TEXT("WBP_Codex_C")));
			Test->TestEqual(TEXT("Opens at prologue"), Book->SelectedIndex(), 0);
			Shot(TEXT("-story"));
			break;
		case 3:
			Book->Turn(-1);
			break;
		case 4:
			Test->TestEqual(TEXT("Wraps to last homeland"), Book->SelectedIndex(), 12);
			Shot(TEXT("-night"));
			break;
		case 5:
			Book->Turn(1);
			Test->TestEqual(TEXT("Wraps forward"), Book->SelectedIndex(), 0);
			Test->TestTrue(TEXT("Jump to finale"), Book->SelectEntry(7));
			break;
		case 6:
			Test->TestEqual(TEXT("Finale retained"), Book->SelectedIndex(), 7);
			Book->Back();
			break;
		case 8:
			Test->TestEqual(TEXT("Reopen at first page"), Book->SelectedIndex(), 0);
			Book->Back();
			break;
		}
	}
	return true;
}

bool FRealmReadCodexTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	for (int32 I = -1; I < 10; ++I)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.4f));
		ADD_LATENT_AUTOMATION_COMMAND(FReadRealmCodex(this, I));
	}
	return true;
}

#endif
