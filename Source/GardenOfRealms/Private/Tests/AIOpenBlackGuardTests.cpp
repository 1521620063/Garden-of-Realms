#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AI/RealmFactionPlanner.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Tests/RealmOfflineWorld.h"

namespace RealmBlackGuardTest
{
	ARealmUnit* Spawn(UWorld* World, const FRealmCatalog& Catalog, uint8 Seat, FName Type, FVector Point)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Catalog.GetUnits().FindChecked(Type).Health);
		return Unit;
	}

	FRealmMatchConfig Duel()
	{
		auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 2, TEXT("FED"), 0, 2177);
		Config.Seats[1].CivilizationId = TEXT("NGT");
		return Config;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenBlackGuardContact, "GardenOfRealms.AI.OpenBlackGuard.Contact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenBlackGuardContact::RunTest(const FString& Parameters)
{
	using K = ERealmOrderKind;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto& Catalog = Data->GetCatalog();
	FResearchMatch M(Data, TEXT("NGT"));
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Snapshot = [&]()
	{
		Fog->RefreshCurrent();
		return FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	};
	auto Choose = [&](const FRealmSeatView& View) { return FRealmFactionPlanner::ChooseAbility(View, Catalog, true); };
	const FVector Camp(0., -8500., 0.);
	auto* Knight = RealmBlackGuardTest::Spawn(M.World, Catalog, 0, TEXT("NGT_U06"), Camp);
	const uint32 Id = Knight->GetEntityId();
	const double Reach = Catalog.GetUnits().FindChecked(TEXT("FED_U03")).RangeCm;
	auto* Soldier = RealmBlackGuardTest::Spawn(M.World, Catalog, 1, TEXT("FED_U03"), Camp + FVector(6500., 0., 0.));
	Fog->RefreshCurrent();
	FRealmOrder March;
	March.Kind = K::AttackMove;
	March.UnitIds = {Id};
	March.Destination = Camp + FVector(3500., 0., 0.);
	March.Sequence = M.Router->LastConsumed(0) + 1;
	if (!TestTrue(TEXT("March through the real router"), M.Router->Submit(0, March) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	const auto Unseen = Snapshot();
	TestTrue(TEXT("Do not spend the shield on a blind crossing"), !Fog->CanObserve(0, Soldier->GetEntityId()) && !Choose(Unseen));
	Soldier->SetActorLocation(Camp + FVector(Reach + 1., 0., 0.));
	const auto Outside = Snapshot();
	TestTrue(TEXT("Visible rifleman one centimetre beyond its own reach"), Fog->CanObserve(0, Soldier->GetEntityId()) && !Choose(Outside));
	Soldier->SetActorLocation(Camp + FVector(Reach, 0., 0.));
	const auto Ready = Snapshot();
	const int32 Own = Ready.Entities.IndexOfByPredicate([&](const auto& Item) { return Item.Id == Id; });
	const int32 Enemy = Ready.Entities.IndexOfByPredicate([&](const auto& Item) { return Item.Id == Soldier->GetEntityId(); });
	if (!TestTrue(TEXT("Own order and current contact"), Own != INDEX_NONE && Enemy != INDEX_NONE
		&& Ready.Entities[Own].OrderKind == K::AttackMove && !Ready.Entities[Enemy].bRemembered))
	{
		return false;
	}
	TestFalse(TEXT("Preserve BAY behavior"), FRealmFactionPlanner::ChooseAbility(Ready, Catalog, false).IsSet());
	auto Reject = [&](const TCHAR* Label, int32 Index, auto Change)
	{
		auto View = Ready;
		Change(View.Entities[Index]);
		TestFalse(Label, Choose(View).IsSet());
	};
	Reject(TEXT("Foreign knight"), Own, [](auto& U) { U.Owner = 1; });
	Reject(TEXT("Stale knight"), Own, [](auto& U) { U.bRemembered = true; });
	Reject(TEXT("Dead knight"), Own, [](auto& U) { U.Health = 0; });
	Reject(TEXT("Withdrawing knight"), Own, [](auto& U) { U.Health = 1; });
	auto Threshold = Ready;
	Threshold.Entities[Own].MaxHealth = 100;
	Threshold.Entities[Own].Health = 30;
	TestTrue(TEXT("Exactly thirty percent still permits guarding"), Choose(Threshold).IsSet());
	Threshold.Entities[Own].Health = 29;
	TestFalse(TEXT("Below thirty percent leaves the knight free to withdraw"), Choose(Threshold).IsSet());
	Reject(TEXT("Stunned knight"), Own, [](auto& U) { U.StunSteps = 1; });
	Reject(TEXT("Cooldown only"), Own, [](auto& U) { U.AbilityCooldown = 1; });
	Reject(TEXT("Active guard timer"), Own, [](auto& U) { U.GuardSteps = 1; });
	Reject(TEXT("Existing shield"), Own, [](auto& U) { U.Shield = U.ShieldCapacity = 25; });
	Reject(TEXT("Friendly soldier"), Enemy, [](auto& U) { U.Owner = 0; });
	Reject(TEXT("Neutral contact"), Enemy, [](auto& U) { U.Owner = MAX_uint8; });
	Reject(TEXT("Fog memory"), Enemy, [](auto& U) { U.bRemembered = true; });
	Reject(TEXT("Other road layer"), Enemy, [](auto& U) { U.Layer = 1; });
	Reject(TEXT("Dead soldier"), Enemy, [](auto& U) { U.Health = 0; });
	Reject(TEXT("Building"), Enemy, [](auto& U) { U.bBuilding = true; U.Definition = TEXT("FED_B05"); });
	Reject(TEXT("Soul lamp"), Enemy, [](auto& U) { U.Definition = TEXT("SoulLamp"); U.Targets = NAME_None; });
	Reject(TEXT("Unknown weapon profile"), Enemy, [](auto& U) { U.Definition = TEXT("UnknownUnit"); });
	auto Against = [&](FName Type, double Range)
	{
		auto View = Ready;
		auto& Contact = View.Entities[Enemy];
		const auto& Spec = Catalog.GetUnits().FindChecked(Type);
		Contact.Definition = Type;
		Contact.bAir = Spec.Movement == TEXT("空");
		Contact.Targets = Spec.Targets;
		Contact.Location = Camp + FVector(Range, 0., 0.);
		return Choose(View).IsSet();
	};
	TestFalse(TEXT("Unarmed collector"), Against(TEXT("FED_U01"), 100.));
	TestFalse(TEXT("Anti-air ground unit"), Against(TEXT("FED_U05"), 400.));
	TestFalse(TEXT("Interceptor cannot fire at the knight"), Against(TEXT("FED_U10"), 400.));
	TestTrue(TEXT("A bomber can hit ground"), Against(TEXT("FED_U11"), 1000.));
	TestTrue(TEXT("A dual weapon can hit ground"), Against(TEXT("FED_U15"), 1000.));
	TestTrue(TEXT("A spotted cannon reaches beyond the knight's own range"), Against(TEXT("FED_U08"), 3100.));

	// The research fixture supplies a real B04. Exercise the three earlier recovery choices.
	auto Priority = Ready;
	const auto* Tower = Ready.Own(TEXT("NGT_B04"));
	if (!TestNotNull(TEXT("Soul tower"), Tower))
	{
		return false;
	}
	auto Add = [&](uint32 UnitId, FName Type, FVector Point)
	{
		auto& Item = Priority.Entities.AddDefaulted_GetRef();
		Item.Id = UnitId;
		Item.Owner = Priority.Seat;
		Item.Definition = Type;
		Item.Location = Point;
		Item.Health = Item.MaxHealth = 100;
		Item.bIdle = true;
	};
	const FVector PriestAt(2000., 2000., 0.);
	Add(901, TEXT("NGT_U09"), PriestAt);
	Add(902, TEXT("SoulLamp"), PriestAt + FVector(500., 0., 0.));
	Priority.Entities.Last().LampSteps = 500;
	const auto Collect = Choose(Priority);
	TestTrue(TEXT("Collect before guarding"), Collect && Collect->DefinitionId == TEXT("NGT_A09") && Collect->TargetEntityId == 902);
	Priority.Entities.Last().Location = PriestAt + FVector(1100., 0., 0.);
	const auto Walk = Choose(Priority);
	TestTrue(TEXT("Continue a safe lamp approach first"), Walk && Walk->Kind == K::Move && Walk->UnitIds.Contains(901));
	auto& Soul = Priority.Souls.AddDefaulted_GetRef();
	Soul.DeathId = 903;
	Soul.Definition = TEXT("NGT_U03");
	Priority.FreePopulation = 1;
	const auto Reform = Choose(Priority);
	TestTrue(TEXT("Reforming a stored soul keeps priority"), Reform && Reform->DefinitionId == TEXT("NGT_A16")
		&& Reform->UnitIds.Contains(Tower->Id) && Reform->TargetEntityId == Soul.DeathId);

	auto Skill = Choose(Ready);
	if (!TestTrue(TEXT("Self-cast at the rifle's range boundary"), Skill && Skill->Kind == K::Ability
		&& Skill->DefinitionId == TEXT("NGT_A06") && Skill->UnitIds.Num() == 1 && Skill->UnitIds[0] == Id
		&& !Skill->TargetEntityId && Skill->Destination.IsZero() && Skill->RoadLayer == Ready.Entities[Own].Layer))
	{
		return false;
	}
	Skill->Sequence = M.Router->LastConsumed(0) + 1;
	if (!TestTrue(TEXT("Guard accepted"), M.Router->Submit(0, *Skill) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	const auto Active = Snapshot();
	const auto* Guard = Active.Own(TEXT("NGT_U06"));
	TestTrue(TEXT("Keep the full march while spending no funds"), Guard && Guard->Shield == 160 && Guard->GuardSteps == 140
		&& Guard->AbilityCooldown == 500 && Guard->OrderKind == K::AttackMove && Guard->OrderSequence == March.Sequence
		&& Guard->Goal == March.Destination && Active.Balance == Ready.Balance && !Choose(Active));
	const auto Other = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Seen = Other.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	return TestTrue(TEXT("The enemy sees the shield but neither private clock"), Seen && Seen->Shield == 160
		&& !Seen->AbilityCooldown && !Seen->GuardSteps);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenBlackGuardTakeover, "GardenOfRealms.AI.OpenBlackGuard.Takeover",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenBlackGuardTakeover::RunTest(const FString& Parameters)
{
	using K = ERealmOrderKind;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto Config = RealmBlackGuardTest::Duel();
	Config.Seats[1].ControllerKind = ERealmControllerKind::Human;
	FRealmLayoutData Layout;
	FOfflineWorld Game(*Data);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Game.World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(Game.World); };
	if (!TestTrue(TEXT("Two human seats on OPEN"), URealmLayout::LoadForMatch(Config, Layout) && Game.Start(Config)))
	{
		return false;
	}
	const auto& Seat = Config.Seats[1];
	const FVector Home = Layout.Starts[Seat.SpawnIndex];
	const FVector Point = Home - Home.GetSafeNormal2D() * 2300.;
	auto KnightAt = [&](double X)
	{
		return RealmBlackGuardTest::Spawn(Game.World, Data->GetCatalog(), 1, TEXT("NGT_U06"), Point + FVector(X, 0., 0.));
	};
	auto* Hurt = KnightAt(-350.);
	Hurt->ApplyDamagePoints(Hurt->GetHealth() - 1);
	auto* Guard = KnightAt(350.);
	const auto* Raider = RealmBlackGuardTest::Spawn(Game.World, Data->GetCatalog(), 0, TEXT("FED_U06"), Point + FVector(0., 900., 0.));
	Game.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	auto* Router = Game.World->GetSubsystem<URealmOrderRouter>();
	FRealmOrder March;
	March.Kind = K::AttackMove;
	March.UnitIds = {Hurt->GetEntityId(), Guard->GetEntityId()};
	March.Destination = Layout.RichMines[Seat.SpawnIndex];
	March.Sequence = 407;
	if (!TestTrue(TEXT("Human march survives the handoff"), Router->Submit(1, March) == ERealmOrderResult::Accepted
		&& Game.State->TakeOver(Config, 1) && Router->LastConsumed(1) == March.Sequence))
	{
		return false;
	}
	for (const uint32 UnitId : March.UnitIds)
	{
		const auto& Inherited = Router->GetQueue(UnitId);
		if (!TestTrue(TEXT("The handoff retains both human orders"), Inherited.Num() == 1
			&& Inherited[0].Sequence == March.Sequence && Inherited[0].Kind == K::AttackMove))
		{
			return false;
		}
	}
	auto* AI = NewObject<URealmAIStrategyComponent>(Game.State);
	AI->Configure(Seat, Layout.NearMines[Seat.SpawnIndex], &Game.Match.Harvest, &Game.Match.Production, Config.Seed);
	auto Observe = [&]() { return FRealmSeatView::Build(1, Game.Match.Harvest, Game.Match.Production); };
	AI->Think(Observe(), 10);
	const auto& Defense = Router->GetQueue(Guard->GetEntityId());
	const auto& Retreat = Router->GetQueue(Hurt->GetEntityId());
	if (!TestTrue(TEXT("The healthy knight shields and responds on the same decision"), Guard->GetShield() == 160
		&& Defense.Num() == 1 && Defense[0].Sequence > March.Sequence && Defense[0].Kind == K::Attack
		&& Defense[0].TargetEntityId == Raider->GetEntityId() && !AI->RejectedOrders())
		|| !TestTrue(TEXT("The earlier wounded knight retreats instead"), !Hurt->GuardCooldown() && Retreat.Num() == 1
			&& Retreat[0].Kind == K::Move && FVector::Dist2D(Retreat[0].Destination, Home) < 1250.))
	{
		return false;
	}
	const uint32 AttackSequence = Defense[0].Sequence;
	const uint32 RetreatSequence = Retreat[0].Sequence;
	AI->Think(Observe(), 30);
	const auto& AttackAgain = Router->GetQueue(Guard->GetEntityId());
	const auto& ReturnAgain = Router->GetQueue(Hurt->GetEntityId());
	return TestTrue(TEXT("No repeated cast or replacement of the confirmed orders"), !AI->RejectedOrders()
		&& AttackAgain.Num() == 1 && AttackAgain[0].Sequence == AttackSequence
		&& ReturnAgain.Num() == 1 && ReturnAgain[0].Sequence == RetreatSequence);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenBlackGuardRestore, "GardenOfRealms.AI.OpenBlackGuard.Restore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenBlackGuardRestore::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto Config = RealmBlackGuardTest::Duel();
	FRealmLayoutData Layout;
	FOfflineWorld Live(*Data);
	FOfflineWorld Copy(*Data);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Live.World);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Copy.World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(Copy.World);
		GEngine->DestroyWorldContext(Live.World);
	};
	if (!TestTrue(TEXT("Start against the Night AI"), URealmLayout::LoadForMatch(Config, Layout) && Live.Start(Config)))
	{
		return false;
	}
	const FVector Home = Layout.Starts[Config.Seats[1].SpawnIndex];
	const FVector Point = Home - Home.GetSafeNormal2D() * 2300.;
	auto* Knight = RealmBlackGuardTest::Spawn(Live.World, Data->GetCatalog(), 1, TEXT("NGT_U06"), Point);
	const uint32 Id = Knight->GetEntityId();
	const auto* Raider = RealmBlackGuardTest::Spawn(Live.World, Data->GetCatalog(), 0, TEXT("FED_U03"), Point + FVector(900., 0., 0.));
	const uint32 Target = Raider->GetEntityId();
	for (int32 Step = 1; Step <= 10; ++Step)
	{
		Live.Nav->Step();
	}
	if (!TestTrue(TEXT("Shield at the first normal decision"), Knight->GuardSteps() == 140 && Knight->GuardCooldown() == 500
		&& Live.Match.Combat.ScheduleImpact(0, Id, 25, 11)))
	{
		return false;
	}
	for (int32 Step = 11; Step <= 19; ++Step)
	{
		Live.Nav->Step();
	}
	FRealmOfflineSnapshot Saved;
	if (!TestTrue(TEXT("Save the partially spent shield before the next decision"), Knight->GetShield() == 135
		&& Live.Match.Capture(Config, Saved) && Saved.Step == 19 && Copy.Match.RestoreFresh(Saved)))
	{
		return false;
	}
	for (auto* Game : {&Live, &Copy})
	{
		auto* Router = Game->World->GetSubsystem<URealmOrderRouter>();
		const auto& Before = Router->GetQueue(Id);
		if (!TestTrue(TEXT("The first defense still targets the raider"), Before.Num() == 1
			&& Before[0].Kind == ERealmOrderKind::Attack && Before[0].TargetEntityId == Target))
		{
			return false;
		}
		const uint32 Sequence = Before[0].Sequence;
		Game->Nav->Step();
		const auto View = FRealmSeatView::Build(1, Game->Match.Harvest, Game->Match.Production);
		const auto* Guard = View.Own(TEXT("NGT_U06"));
		TestTrue(TEXT("No recast or retarget after resuming"), Guard && Guard->Shield == 135 && Guard->GuardSteps == 130
			&& Guard->AbilityCooldown == 490 && Guard->OrderSequence == Sequence && Guard->Target == Target
			&& Game->Match.Strategies.Num() == 1 && !Game->Match.Strategies[0]->RejectedOrders());
	}
	FRealmOfflineSnapshot Original, Restored;
	return TestTrue(TEXT("Restore matches uninterrupted simulation"), Live.Match.Capture(Config, Original)
		&& Copy.Match.Capture(Config, Restored) && Original.Simulation == Restored.Simulation);
}

#endif
