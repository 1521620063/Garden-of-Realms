#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmFactionPlanner.h"
#include "RealmResearchMatch.h"
#if WITH_EDITOR
#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "Misc/ScopeExit.h"
#include "Tests/RealmOfflineWorld.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenRuneArmorTest, "GardenOfRealms.AI.OpenRuneArmor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenRuneArmorTest::RunTest(const FString& Parameters)
{
	using K = ERealmOrderKind;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto& Catalog = Data->GetCatalog();
	FResearchMatch M(Data, TEXT("ARC"));
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Snapshot = [&]()
	{
		Fog->RefreshCurrent();
		return FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	};
	auto Choose = [&](const FRealmSeatView& View) { return FRealmFactionPlanner::ChooseAbility(View, Catalog, true); };
	auto Submit = [&](FRealmOrder Order)
	{
		Order.Sequence = M.Router->LastConsumed(0) + 1;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	const FVector Camp(0., -8500., 0.);
	auto* Golem = M.World->SpawnActor<ARealmUnit>(Camp, FRotator::ZeroRotator);
	const uint32 Id = Golem->Initialize(0, TEXT("ARC_U06"));
	Golem->SetMaxHealth(Catalog.GetUnits().FindChecked(TEXT("ARC_U06")).Health);
	TestFalse(TEXT("Leave the idle recruit free to deploy"), Choose(Snapshot()).IsSet());

	FRealmOrder March;
	March.Kind = K::AttackMove;
	March.UnitIds = {Id};
	March.Destination = Camp + FVector(3500., 0., 0.);
	if (!TestTrue(TEXT("Issue attack move through the router"), Submit(March)))
	{
		return false;
	}
	const auto Ready = Snapshot();
	const int32 Index = Ready.Entities.IndexOfByPredicate([&](const auto& Unit) { return Unit.Id == Id; });
	if (!TestTrue(TEXT("The seat sees its own assault"), Index != INDEX_NONE && !Ready.Entities[Index].bIdle
		&& Ready.Entities[Index].OrderKind == K::AttackMove && Ready.Entities[Index].OrderSequence != 0))
	{
		return false;
	}
	TestFalse(TEXT("Preserve legacy behavior"), FRealmFactionPlanner::ChooseAbility(Ready, Catalog, false).IsSet());
	auto Reject = [&](const TCHAR* Label, auto Change)
	{
		auto View = Ready;
		Change(View.Entities[Index]);
		TestFalse(Label, Choose(View).IsSet());
	};
	Reject(TEXT("Other seat"), [](auto& U) { U.Owner = 1; });
	Reject(TEXT("Remembered contact"), [](auto& U) { U.bRemembered = true; });
	Reject(TEXT("Dead"), [](auto& U) { U.Health = 0; });
	Reject(TEXT("Withdrawing"), [](auto& U) { U.Health = 1; });
	Reject(TEXT("Stunned"), [](auto& U) { U.StunSteps = 1; });
	Reject(TEXT("Cooling down"), [](auto& U) { U.AbilityCooldown = 1; });
	Reject(TEXT("Empty queue"), [](auto& U) { U.bIdle = true; });
	Reject(TEXT("Ordinary move"), [](auto& U) { U.OrderKind = K::Move; });
	Reject(TEXT("Hidden attack target"), [](auto& U) { U.OrderKind = K::Stop; });

	auto Priority = Ready;
	auto Add = [&](uint32 UnitId, FName Type, FVector Point, int32 HP)
	{
		auto& Unit = Priority.Entities.AddDefaulted_GetRef();
		Unit.Id = UnitId;
		Unit.Owner = Priority.Seat;
		Unit.Definition = Type;
		Unit.Health = HP;
		Unit.MaxHealth = Catalog.GetUnits().FindChecked(Type).Health;
		Unit.Location = Point;
		Unit.bIdle = true;
	};
	Add(101, TEXT("ARC_U09"), FVector(900., 0., 0.), 230);
	Add(102, TEXT("ARC_U03"), FVector(900., 400., 0.), 15);
	const auto Heal = Choose(Priority);
	TestTrue(TEXT("Aid takes precedence"), Heal && Heal->DefinitionId == TEXT("ARC_A09") && Heal->TargetEntityId == 102);
	Priority = Ready;
	Add(103, TEXT("ARC_U08"), Camp, 266);
	auto& Target = Priority.Entities.AddDefaulted_GetRef();
	Target.Id = 104;
	Target.Owner = 1;
	Target.Definition = TEXT("FED_B01");
	Target.Health = 6500;
	Target.bBuilding = true;
	Target.Location = Camp + FVector(2500., 0., 0.);
	const auto Fire = Choose(Priority);
	TestTrue(TEXT("Visible core takes precedence"), Fire && Fire->DefinitionId == TEXT("ARC_A08"));

	const auto Armor = Choose(Ready);
	if (!TestTrue(TEXT("Prime runes with no elements and no enemy contact"), !Ready.Elements && Armor
		&& Armor->Kind == K::Ability && Armor->DefinitionId == TEXT("ARC_A06") && Armor->UnitIds.Num() == 1
		&& Armor->UnitIds[0] == Id && Armor->RoadLayer == Ready.Entities[Index].Layer
		&& !Armor->TargetEntityId && Armor->Destination.IsZero() && Submit(*Armor)))
	{
		return false;
	}
	const auto Armed = Snapshot();
	const auto* Unit = Armed.Own(TEXT("ARC_U06"));
	TestTrue(TEXT("Self cast preserves the assault and spends nothing"), Unit && Unit->bRunesArmed
		&& Unit->AbilityCooldown == 500 && Unit->OrderKind == K::AttackMove && Unit->OrderSequence == Ready.Entities[Index].OrderSequence
		&& Unit->Goal == Ready.Entities[Index].Goal && Armed.Elements == Ready.Elements && Armed.Balance == Ready.Balance);

	// Isolate the two rune states from cooldown without advancing the march.
	for (int32 Step = 0; Step < 500; ++Step)
	{
		M.Civ->Elements.AdvanceOneStep();
	}
	const auto Primed = Snapshot();
	const auto* Waiting = Primed.Own(TEXT("ARC_U06"));
	TestTrue(TEXT("No recast after cooldown while primed"), Waiting && !Waiting->AbilityCooldown
		&& Waiting->bRunesArmed && !Choose(Primed));
	TestTrue(TEXT("Schedule the first hit"), M.Combat->ScheduleImpact(1, Id, 25, M.State->Step() + 1));
	M.Combat->ResolveStep(M.State->Step() + 1);
	const auto Active = Snapshot();
	const auto* Shielded = Active.Own(TEXT("ARC_U06"));
	TestTrue(TEXT("No recast while mitigating"), Shielded && !Shielded->AbilityCooldown
		&& !Shielded->bRunesArmed && Shielded->RuneSteps && !Choose(Active));

	// Once the effect expires, a directed attack can also keep its target while rearming.
	for (int32 Step = 0; Step < 100; ++Step)
	{
		M.Combat->ResolveStep(M.State->Step() + 1);
	}
	FRealmOrder Attack;
	Attack.Kind = K::Attack;
	Attack.UnitIds = {Id};
	Attack.TargetEntityId = M.Harvest->GetCore(1);
	Golem->SetActorLocation(M.Registry->Find(Attack.TargetEntityId)->GetActorLocation() - FVector(1200., 0., 0.));
	Fog->RefreshCurrent();
	if (!TestTrue(TEXT("Attack a visible opponent"), Submit(Attack)))
	{
		return false;
	}
	const auto Again = Choose(Snapshot());
	TestTrue(TEXT("Rearm without replacing the attack"), Again && Again->DefinitionId == TEXT("ARC_A06")
		&& Again->UnitIds.Contains(Id) && Submit(*Again));
	const auto& Queue = M.Router->GetQueue(Id);
	TestTrue(TEXT("Same target after rearming"), Queue.Num() == 1 && Queue[0].Kind == K::Attack
		&& Queue[0].TargetEntityId == Attack.TargetEntityId);
	return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenRuneResponse, "GardenOfRealms.AI.OpenRuneResponse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenRuneResponse::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 2, TEXT("FED"), 0, 2177);
	Config.Seats[1].CivilizationId = TEXT("ARC");
	FRealmLayoutData Layout;
	FOfflineWorld Game(*Data);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
	if (!TestTrue(TEXT("Arcane AI on OPEN"), URealmLayout::LoadForMatch(Config, Layout) && Game.Start(Config)
		&& Game.Match.Strategies.Num() == 1))
	{
		return false;
	}
	const FVector Home = Layout.Starts[Config.Seats[1].SpawnIndex];
	auto Spawn = [&](uint8 Seat, FName Type, double Distance)
	{
		const FVector Point = Home - Home.GetSafeNormal2D() * Distance;
		auto* Unit = Game.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		return Id;
	};
	auto* AI = Game.Match.Strategies[0];
	auto Think = [&](int64 Step)
	{
		Game.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		AI->Think(FRealmSeatView::Build(1, Game.Match.Harvest, Game.Match.Production), Step);
	};
	const uint32 Golem = Spawn(1, TEXT("ARC_U06"), 1300.);
	Spawn(1, TEXT("ARC_U08"), 2400.);
	Think(10);
	auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
	const auto& March = Router->GetQueue(Golem);
	if (!TestTrue(TEXT("Deploy before priming"), March.Num() == 1 && March[0].Kind == ERealmOrderKind::AttackMove))
	{
		return false;
	}
	const uint32 Raider = Spawn(0, TEXT("FED_U03"), 3500.);
	Think(30);
	const auto View = FRealmSeatView::Build(1, Game.Match.Harvest, Game.Match.Production);
	const auto* Guard = View.Own(TEXT("ARC_U06"));
	TestTrue(TEXT("Prime on contact"), Guard && Guard->bRunesArmed && AI->RejectedOrders() == 0);
	const auto& Response = Router->GetQueue(Golem);
	return TestTrue(TEXT("The instant cast does not defer a defensive order"), Response.Num() == 1
		&& Response[0].Kind == ERealmOrderKind::Attack && Response[0].TargetEntityId == Raider);
}
#endif

#endif
