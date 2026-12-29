#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Network/RealmSeatView.h"
#include "Units/RealmUnit.h"

namespace
{
TAutoConsoleVariable<int32> SurfaceSample(TEXT("Realm.TestSurfaceSample"), -1, TEXT("PIE local ice and fire sample"));

void MixedTerrainPIE(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmMixedTerrainPIE")))
	{
		return;
	}
	const FString& Action = Args[0];
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Bay = Nav->Bay();
	const bool bUnderpass = FParse::Param(FCommandLine::Get(), TEXT("RealmUnderpassPIE"));
	const bool bDry = bUnderpass || FParse::Param(FCommandLine::Get(), TEXT("RealmDryFrostPIE"));
	const bool bBridge = FParse::Param(FCommandLine::Get(), TEXT("RealmBridgeTerrainPIE"));
	const FVector Deck(240,1050,800);
	const FVector Ramp(0,2450,200);
	SurfaceSample.AsVariable()->Set(-1, ECVF_SetByCode);
	if ((bUnderpass || FParse::Param(FCommandLine::Get(), TEXT("RealmTidePIE"))) && Action == TEXT("Gate"))
	{
		SurfaceSample.AsVariable()->Set(Bay && Bay->IsOldRoadOpen() ? 1 : 0, ECVF_SetByCode);
		return;
	}
	if (Action == TEXT("Read"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		if (!Player || !Player->IsLocalController())
		{
			return;
		}
		const auto& View = Player->BattleView();
		int32 Mask = 0;
		for (const auto& Zone : View.Surfaces)
		{
			if (bUnderpass)
			{
				const bool bLower = Zone.Effect == TEXT("ARC_A03");
				const FVector Expected(0,0,bLower ? 0 : 800);
				if (Zone.Layer != uint8(bLower) || !Zone.Center.Equals(Expected, 1.) || !Bay
					|| !Bay->ProjectExistingEffect(Zone.Center, Zone.Layer))
				{
					continue;
				}
			}
			else if (Zone.Layer || (bBridge && !Zone.Center.Equals(Zone.Effect == TEXT("ARC_A04") ? Deck : Ramp, 1.)))
			{
				continue;
			}
			if (Zone.Effect == TEXT("ARC_A04") && Zone.bFrozen == !bDry && Zone.Radius == 800)
			{
				Mask |= 1;
			}
			if (bDry ? (Zone.Effect == TEXT("ARC_A03") && Zone.Radius == 800)
				: (Zone.Effect == TEXT("ARC_A08") && Zone.Radius == 500))
			{
				Mask |= 2;
			}
		}
		// Include the receiving seat and total count to catch stale or duplicate entries.
		SurfaceSample.AsVariable()->Set(100 * Player->GetSeatId() + 10 * View.Surfaces.Num() + Mask, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Civ = Router->Civilization.Get();
	auto* State = World->GetGameState<ARealmGameState>();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Build = World->GetSubsystem<URealmConstructionSubsystem>();
	constexpr uint8 Arc = 2;
	auto Find = [Registry](uint8 Seat, FName Type) -> ARealmEntity*
	{
		for (uint32 Id : Registry->OwnedIds(Seat))
		{
			auto* Entity = Registry->Find(Id);
			if (Entity && Entity->GetDefinitionId() == Type)
			{
				return Entity;
			}
		}
		return nullptr;
	};
	const uint8 Federation = FParse::Param(FCommandLine::Get(), TEXT("RealmFiveUltimatesPIE")) ? 1 : 0;
	const auto* Home = Find(Federation, TEXT("FED_B01"));
	const auto* Core = Find(Arc, TEXT("ARC_B01"));
	if (!Home || !Core || !State || !Civ || !Civ->Combat.IsValid())
	{
		return;
	}
	const FVector Point = Home->GetActorLocation();
	const FVector Ice = bUnderpass ? FVector::ZeroVector : bBridge ? Deck : Point + FVector(-700,0,0);
	const FVector Fire = bUnderpass ? FVector(0,0,800) : bBridge ? Ramp : Point + FVector(700,0,0);
	auto Spawn = [&](uint8 Seat, FName Type, FVector Location)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Location, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Build->Rules.GetData()->GetCatalog().GetUnits().FindChecked(Type).Health);
		return Unit;
	};
	if (bUnderpass && Action == TEXT("Close"))
	{
		Bay->SetOldRoad(false);
		return;
	}
	if (Action == TEXT("Setup"))
	{
		if (bUnderpass)
		{
			Bay->SetOldRoad(true);
		}
		for (int32 I = -1; I <= 1; ++I)
		{
			auto* Tower = World->SpawnActor<ARealmBuilding>(Core->GetActorLocation() + FVector(1000 * I,-1800,0), FRotator::ZeroRotator);
			Tower->Initialize(Arc, TEXT("ARC_B04"));
			Tower->SetMaxHealth(950);
			Build->Rules.OnBuilt.Broadcast(Tower);
		}
		SurfaceSample.AsVariable()->Set(1, ECVF_SetByCode);
		UE_LOG(LogTemp, Display, TEXT("GARDEN terrain setup step=%lld core=%u"), State->Step(), Core->GetEntityId());
	}
	else if (Action == TEXT("Cast") && Civ->Elements.Energy(Arc) >= 9)
	{
		ARealmUnit* Apprentice = nullptr;
		if (bUnderpass)
		{
			auto Enter = [&](uint8 Owner, FName Type, double Y)
			{
				auto* Unit = Spawn(Owner, Type, FVector(-920,-3200,0));
				FRealmOrder Move;
				Move.Kind = ERealmOrderKind::Move;
				Move.Sequence = Router->LastConsumed(Owner) + 1;
				Move.UnitIds = {Unit->GetEntityId()};
				Move.RoadLayer = 1;
				Move.Destination = FVector(0,Y,0);
				return Router->Submit(Owner, Move) == ERealmOrderResult::Accepted ? Unit : nullptr;
			};
			Apprentice = Enter(Arc, TEXT("ARC_U03"), 450.);
			auto* Guest = Enter(1, TEXT("EMR_U01"), -450.);
			for (int32 I = 0; I < 250; ++I)
			{
				Nav->Step();
			}
			if (!Guest || !Apprentice || Nav->GetLayer(Guest->GetEntityId()) != 1 || Nav->GetLayer(Apprentice->GetEntityId()) != 1)
			{
				SurfaceSample.AsVariable()->Set(-3, ECVF_SetByCode);
				return;
			}
			Spawn(Federation, TEXT("FED_U01"), FVector(-180,650,800));
		}
		else if (bBridge)
		{
			Spawn(Federation, TEXT("FED_U01"), FVector(-380,1750,600));
		}
		const int32 Before = Civ->Elements.Energy(Arc);
		auto CastAt = [&](FName Type, FName Skill, FVector Ground, double Offset)
		{
			FVector Source = Ground + FVector(Offset,-850,0);
			if (bBridge)
			{
				Source.Z = FRealmRoadGraph::SurfaceZ(Source.Y);
			}
			auto* Unit = Apprentice && Skill == TEXT("ARC_A03") ? Apprentice : Spawn(Arc, Type, Source);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->Refresh(State->Step(), Nav->RoadLayers());
			FRealmOrder Order;
			Order.RoadLayer = Nav->GetLayer(Unit->GetEntityId());
			Order.Sequence = Router->LastConsumed(Arc) + 1;
			Order.Kind = ERealmOrderKind::Ability;
			Order.UnitIds = {Unit->GetEntityId()};
			Order.DefinitionId = Skill;
			Order.Destination = FVector(Ground.X, Ground.Y, 0.);
			const auto Result = Router->Submit(Arc, Order);
			UE_LOG(LogTemp, Display, TEXT("GARDEN terrain cast step=%lld source=%u ability=%s point=%s result=%d"),
				State->Step(), Unit->GetEntityId(), *Skill.ToString(), *Ground.ToString(), int32(Result));
			return Result == ERealmOrderResult::Accepted;
		};
		const bool bAccepted = CastAt(TEXT("ARC_U03"), TEXT("ARC_A03"), Ice, -180.)
			&& CastAt(TEXT("ARC_U04"), TEXT("ARC_A04"), bDry ? Fire : Ice, 180.)
			&& (bDry || CastAt(TEXT("ARC_U08"), TEXT("ARC_A08"), Fire, 0.));
		const int32 Cost = Before - Civ->Elements.Energy(Arc);
		SurfaceSample.AsVariable()->Set(bAccepted ? Cost : -2, ECVF_SetByCode);
	}
	else if (Action == TEXT("Reveal"))
	{
		Spawn(Federation == 0 ? 1 : 0, TEXT("EMR_U02"), bBridge ? FVector(-300,2100,400) : Point + FVector(0,950,0));
	}
	else if (Action == TEXT("Eliminate"))
	{
		const int64 Due = State->Step() + 1;
		const bool bQueued = Civ->Combat->ScheduleImpact(4, Core->GetEntityId(), 6500, Due);
		UE_LOG(LogTemp, Display, TEXT("GARDEN terrain strike due=%lld target=%u queued=%d"), Due, Core->GetEntityId(), bQueued);
		SurfaceSample.AsVariable()->Set(bQueued ? 1 : 0, ECVF_SetByCode);
	}
}

FAutoConsoleCommandWithWorldAndArgs MixedTerrainProbe(TEXT("Realm.TestMixedTerrain"), TEXT("Compare elemental surfaces across two PIE peers"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MixedTerrainPIE));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWetChainTest, "GardenOfRealms.Arcane.WetChain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmWetChainTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* State = World->SpawnActor<ARealmGameState>();
	auto* Harvest = NewObject<URealmHarvestComponent>(State);
	auto* Lines = NewObject<URealmProductionComponent>(State);
	auto* Civ = NewObject<URealmCivilizationComponent>(State);
	auto* Combat = NewObject<URealmCombatComponent>(State);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	Nav->Configure(Data, false);
	Nav->ConfigureBay(2);
	Nav->Bay()->SetOldRoad(true);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Router->Start(2, 26000.);
	FRealmSeat Seat;
	Seat.ControllerKind = ERealmControllerKind::Human;
	Seat.CivilizationId = TEXT("ARC");
	Harvest->OpenSeat(Seat, FVector(0,-12000,0));
	Seat.SeatId = 1;
	Seat.CivilizationId = TEXT("FED");
	Harvest->OpenSeat(Seat, FVector(0,12000,0));
	auto Unit = [&](FName Id, FVector Point, uint8 Owner = 0)
	{
		auto* Actor = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Actor->Initialize(Owner, Id);
		return Actor;
	};

	// Establish real old-road occupancy and a friendly spotter below the deck.
	auto* Below = Unit(TEXT("FED_U01"), {0,-3200,0}, 1);
	auto* Scout = Unit(TEXT("ARC_U01"), {0,-3200,0});
	FRealmOrder Walk;
	Walk.Kind = ERealmOrderKind::Move;
	Walk.Sequence = 1;
	Walk.RoadLayer = 1;
	Walk.UnitIds = {Below->GetEntityId()};
	Router->Submit(1, Walk);
	Walk.UnitIds = {Scout->GetEntityId()};
	Walk.Destination = FVector(0,-300,0);
	Router->Submit(0, Walk);
	for (int32 I = 0; I < 250; ++I)
	{
		Nav->Step();
	}
	TestTrue(TEXT("Overlapping road"), Nav->GetLayer(Below->GetEntityId()) == 1
		&& Below->GetActorLocation().Equals(FVector::ZeroVector, .1));
	auto Building = [&](FName Id, double X)
	{
		return World->SpawnActor<ARealmBuilding>(FVector(X,-10000,0), FRotator::ZeroRotator)->Initialize(0, Id);
	};
	const uint32 Tower = Building(TEXT("ARC_B04"), 1800.);
	const uint32 Lab = Building(TEXT("ARC_B06"), -1800.);
	auto* Rain = Unit(TEXT("ARC_U03"), {0,-800,800});
	auto* Frost = Unit(TEXT("ARC_U04"), {0,-900,800});
	auto* Bolt = Unit(TEXT("ARC_U05"), {0,-1000,800});
	auto* Second = Unit(TEXT("ARC_U05"), {0,-1100,800});
	auto* Fire = Unit(TEXT("ARC_U08"), {0,-1200,800});
	auto* Mage = Unit(TEXT("ARC_U12"), {0,-4000,0});
	TArray<ARealmUnit*> Targets;
	for (int32 I = 0; I < 5; ++I)
	{
		Targets.Add(Unit(TEXT("FED_U01"), FVector(0,I * 150.,800), 1));
	}
	auto* Hidden = Unit(TEXT("FED_U01"), {20,0,800}, 1);
	auto* Air = Unit(TEXT("FED_U10"), {0,1450,1200}, 1);
	auto* Construction = World->GetSubsystem<URealmConstructionSubsystem>();
	Construction->Start(Data, Harvest, 26000.);
	Lines->Configure(Data, Harvest);
	Civ->Configure(Harvest, Lines);
	Combat->Configure(Data, Harvest, Lines, State);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Configure(Data, 2);
	Fog->SetConcealed(Hidden->GetEntityId(), true);
	Fog->Refresh(0, Nav->RoadLayers());
	TestTrue(TEXT("Lower deck is visible"), Fog->CanObserve(0, Below->GetEntityId()));
	// Keep ordinary attacks out of the damage counts by holding queued move orders.
	uint32 Sequence = 1;
	for (auto* Actor : {Rain, Frost, Bolt, Second, Fire})
	{
		Walk.UnitIds = {Actor->GetEntityId()};
		Walk.Sequence = ++Sequence;
		Router->Submit(0, Walk);
	}
	auto Step = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Civ->AdvanceOneStep();
			Lines->AdvanceOneStep();
			Combat->ResolveStep(State->Step() + 1);
		}
	};
	auto CastSpell = [&](ARealmUnit* Source, FName Id, ARealmUnit* Target = nullptr, FVector Point = FVector::ZeroVector, uint8 Layer = 0)
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.Sequence = ++Sequence;
		Order.UnitIds = {Source->GetEntityId()};
		Order.TargetEntityId = Target ? Target->GetEntityId() : 0;
		Order.Destination = Point;
		Order.RoadLayer = Layer;
		Order.DefinitionId = Id;
		return Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	auto& Field = Civ->Elements;
	Step(59);
	TestEqual(TEXT("No early income"), Field.Energy(0), 0);
	Step(1);
	TestEqual(TEXT("Tower pulse"), Field.Energy(0), 1);
	TestFalse(TEXT("Insufficient energy"), CastSpell(Rain, TEXT("ARC_A03")));
	Harvest->GetEconomy(0)->Refund(250);
	TestTrue(TEXT("Research barrier"), Lines->Queue(0, Lab, TEXT("ARC_T07")) != 0);
	Step(1541);
	Rain->ApplyDamagePoints(10);
	Frost->ApplyDamagePoints(10);
	Bolt->ApplyDamagePoints(10);
	Second->ApplyDamagePoints(10);
	Step(199);
	const auto Own = FRealmSeatView::Build(0, *Harvest, *Lines);
	const auto Other = FRealmSeatView::Build(1, *Harvest, *Lines);
	TestTrue(TEXT("Owner-only energy"), Own.Elements == 30 && Own.ElementCapacity == 30
		&& Other.Elements == 0 && Other.ElementCapacity == 0);
	TestEqual(TEXT("Full tower"), Field.Energy(0), 30);
	AddInfo(TEXT("AbilityEffect: ARC_A16"));
	TestFalse(TEXT("Wrong caster"), CastSpell(Frost, TEXT("ARC_A03")));
	TestFalse(TEXT("Wrong layer"), CastSpell(Rain, TEXT("ARC_A03"), nullptr, FVector::ZeroVector, 1));
	TestFalse(TEXT("Fogged ground"), CastSpell(Rain, TEXT("ARC_A03"), nullptr, FVector(10000,9000,0)));
	TestFalse(TEXT("Hidden target"), CastSpell(Bolt, TEXT("ARC_A05"), Hidden));
	TestFalse(TEXT("Under the deck"), CastSpell(Bolt, TEXT("ARC_A05"), Below));
	TestTrue(TEXT("Rain"), CastSpell(Rain, TEXT("ARC_A03")));
	auto* Player = World->SpawnActor<ARealmPlayerController>();
	Player->AssignSeat(0);
	Nav->AfterVision.Broadcast(State->Step());
	TestEqual(TEXT("Standalone rain surface"), Player->BattleView().Surfaces.Num(), 1);
	const auto RainView = FRealmSeatView::Build(0, *Harvest, *Lines);
	const auto EnemyView = FRealmSeatView::Build(1, *Harvest, *Lines);
	const auto* Caster = RainView.Own(TEXT("ARC_U03"));
	TestTrue(TEXT("Surface and private cooldown"), RainView.Surfaces.Num() == 1 && RainView.Surfaces[0].Radius == 800
		&& Caster && Caster->AbilityCooldown == 300);
	AddInfo(TEXT("AbilityEffect: ARC_A03"));
	TestTrue(TEXT("Visible weather, private caster"), EnemyView.Surfaces.Num() == 1 && EnemyView.Elements == 0
		&& !EnemyView.Entities.ContainsByPredicate([](const auto& Item) { return Item.AbilityCooldown > 0; }));
	TestFalse(TEXT("Cooldown"), CastSpell(Rain, TEXT("ARC_A03")));
	TestTrue(TEXT("First strike"), CastSpell(Bolt, TEXT("ARC_A05"), Targets[0]));
	TestTrue(TEXT("Same step dry strike"), CastSpell(Second, TEXT("ARC_A05"), Targets[0]));
	TestEqual(TEXT("Pay once per accepted cast"), Field.Energy(0), 14);
	Step(1);
	TestEqual(TEXT("Two primary hits"), Targets[0]->GetHealth(), 210);
	TestEqual(TEXT("Lightning delays barrier recharge without a weapon shot"), Bolt->GetShield(), 15);
	TestEqual(TEXT("Rain counts as combat"), Rain->GetShield(), 15);
	TestEqual(TEXT("Rejected cast does not interrupt recovery"), Frost->GetShield(), 25);
	const int32 ExtraHits = Targets.FilterByPredicate([](auto* Victim) { return Victim->GetHealth() == 307; }).Num();
	const int32 CrossLayerHits = 340 - Below->GetHealth();
	TestTrue(TEXT("Chain"), ExtraHits == 3 && CrossLayerHits == 0);
	AddInfo(TEXT("AbilityEffect: ARC_A05"));
	TestTrue(TEXT("No hidden branch or fourth hit"), Hidden->GetHealth() == 340 && Targets[4]->GetHealth() == 340);
	TestTrue(TEXT("Dry frost"), CastSpell(Frost, TEXT("ARC_A04")));
	TestEqual(TEXT("Dry speed"), Civ->MovementRate(*Targets[0]), .85);
	TestEqual(TEXT("Frost cost"), Field.Energy(0), 9);
	Step(198);
	TestEqual(TEXT("Cast still prevents recharge at step 199"), Bolt->GetShield(), 15);
	Step(1);
	TestEqual(TEXT("Barrier returns 200 steps after the cast"), Bolt->GetShield(), 25);
	Step(161);
	Air->SetActorLocation(FVector(0,450,1200));
	TestTrue(TEXT("Rain renewed"), CastSpell(Rain, TEXT("ARC_A03")));
	TestTrue(TEXT("Convert rain"), CastSpell(Frost, TEXT("ARC_A04")));
	Step(119);
	TestEqual(TEXT("Wet speed"), Civ->MovementRate(*Targets[0]), .65);
	AddInfo(TEXT("AbilityEffect: ARC_A04"));
	TestTrue(TEXT("Only ground enemies on this layer"), Civ->MovementRate(*Below) == 1.
		&& Civ->MovementRate(*Rain) == 1. && Civ->MovementRate(*Air) == 1.);
	Step(1);
	TestEqual(TEXT("Ice ends at step 120"), Civ->MovementRate(*Targets[0]), 1.);

	Air->SetActorLocation(FVector(0,1450,1200));
	TestTrue(TEXT("Extinguishable fire"), CastSpell(Fire, TEXT("ARC_A08")));
	Step(20);
	TestEqual(TEXT("First burn"), Targets[0]->GetHealth(), 185);
	TestEqual(TEXT("No burn below"), Below->GetHealth(), 340);
	Step(380);
	TestEqual(TEXT("Six burns"), Targets[0]->GetHealth(), 60);
	AddInfo(TEXT("AbilityEffect: ARC_A08"));
	TestTrue(TEXT("Rain before fire"), CastSpell(Rain, TEXT("ARC_A03")));
	Step(120);
	TestTrue(TEXT("Fire cancels rain"), CastSpell(Fire, TEXT("ARC_A08")));
	Step(20);
	TestEqual(TEXT("No burn after cancellation"), Targets[0]->GetHealth(), 60);
	TestTrue(TEXT("Fire leaves no wet surface"), Field.Zones().IsEmpty());
	TestTrue(TEXT("Study T10"), Lines->Queue(0, Lab, TEXT("ARC_T10")) != 0);
	Step(400);
	TestTrue(TEXT("Age II"), Lines->Queue(0, Lab, TEXT("Age2")) != 0);
	Step(1200);
	TestTrue(TEXT("Study T11"), Lines->Queue(0, Lab, TEXT("ARC_T11")) != 0);
	Step(700);
	TestTrue(TEXT("Resonance learned"), Lines->HasTechnology(0, TEXT("ARC_T11")));
	Harvest->GetEconomy(0)->Deliver(500, 100);
	TestTrue(TEXT("Study T04"), Lines->Queue(0, Lab, TEXT("ARC_T04")) != 0);
	Step(400);
	TestTrue(TEXT("Wet again"), CastSpell(Rain, TEXT("ARC_A03")));
	TestTrue(TEXT("T04 extends rain"), Field.Zones().Num() == 1 && Field.Zones()[0].Radius == 1000.);
	TestTrue(TEXT("Fourth branch"), CastSpell(Bolt, TEXT("ARC_A05"), Targets[4]));
	Step(1);
	TestEqual(TEXT("Fourth distinct hit"), Targets[0]->GetHealth(), 27);
	TestTrue(TEXT("Strike rate and bounds"), Targets[4]->GetHealth() == 275 && Below->GetHealth() == 340);
	TestFalse(TEXT("Blink too far"), CastSpell(Mage, TEXT("ARC_A12"), nullptr, FVector(0,-2799,0)));
	TestFalse(TEXT("Different layer"), CastSpell(Mage, TEXT("ARC_A12"), nullptr, FVector(500,-2950,0), 1));
	Construction->Rules.BlockSurface(FRealmPlacement::Snap(FVector(500,-3800,0)));
	TestFalse(TEXT("Blocked landing"), CastSpell(Mage, TEXT("ARC_A12"), nullptr, FVector(500,-3800,0)));
	auto* Blocker = Unit(TEXT("ARC_U01"), FVector(-500,-3800,0));
	TestFalse(TEXT("Occupied landing"), CastSpell(Mage, TEXT("ARC_A12"), nullptr, Blocker->GetActorLocation()));
	Mage->SetActorLocation(FVector(-920,-3000,0));
	Nav->Bay()->SetOldRoad(false);
	TestFalse(TEXT("Closed gate"), CastSpell(Mage, TEXT("ARC_A12"), nullptr, FVector(-920,-2200,0)));
	TestFalse(TEXT("No water landing"), CastSpell(Mage, TEXT("ARC_A12"), nullptr, FVector(-1450,-2400,0)));
	Mage->SetActorLocation(FVector(0,-4000,0));
	Walk.UnitIds = {Mage->GetEntityId()};
	Walk.Sequence = ++Sequence;
	Router->Submit(0, Walk);
	TestTrue(TEXT("Blink 12 m"), CastSpell(Mage, TEXT("ARC_A12"), nullptr, FVector(0,-2800,0)));
	TestTrue(TEXT("Exact landing"), Mage->GetActorLocation().Equals(FVector(0,-2800,0)));
	AddInfo(TEXT("AbilityEffect: ARC_A12"));
	TestTrue(TEXT("Blink cancels previous path"), Router->GetQueue(Mage->GetEntityId()).IsEmpty());
	const int32 Initial = Field.Energy(0);
	Step(50);
	TestEqual(TEXT("T10 pulse"), Field.Energy(0), Initial + 1);
	Step(480);
	TestTrue(TEXT("Fire before rain"), CastSpell(Fire, TEXT("ARC_A08")));
	TestTrue(TEXT("Rain cancels fire"), CastSpell(Rain, TEXT("ARC_A03")));
	TestTrue(TEXT("Both zones cleared"), Field.Zones().IsEmpty());
	Step(300);
	TestTrue(TEXT("Last rain"), CastSpell(Rain, TEXT("ARC_A03")));
	Step(199);
	TestEqual(TEXT("Wet at step 199"), Field.Zones().Num(), 1);
	Step(1);
	TestTrue(TEXT("Rain ends at step 200"), Field.Zones().IsEmpty());
	Step(100);
	TestTrue(TEXT("Rain outside enemy vision"), CastSpell(Rain, TEXT("ARC_A03"), nullptr, FVector(0,-1750,0)));
	TestTrue(TEXT("Hidden weather"), FRealmSeatView::Build(1, *Harvest, *Lines).Surfaces.IsEmpty());
	TestEqual(TEXT("Own weather"), FRealmSeatView::Build(0, *Harvest, *Lines).Surfaces.Num(), 1);
	auto* NewTower = World->SpawnActor<ARealmBuilding>(FVector(3000,-10000,0), FRotator::ZeroRotator);
	NewTower->Initialize(0, TEXT("ARC_B04"));
	NewTower->SetMaxHealth(1000);
	Construction->Rules.OnBuilt.Broadcast(NewTower);
	TestEqual(TEXT("Second tower"), Field.Capacity(0), 60);
	Step(1500);
	TestEqual(TEXT("Both towers full"), Field.Energy(0), 60);
	TestTrue(TEXT("Lethal tower damage"), Combat->ScheduleImpact(1, Tower, 5000, State->Step() + 1));
	Step(1);
	TestTrue(TEXT("Clamp to remaining tower"), Field.Energy(0) == 30 && Field.Capacity(0) == 30);
	Combat->ScheduleImpact(1, NewTower->GetEntityId(), 5000, State->Step() + 1);
	Step(1);
	TestTrue(TEXT("Immediate clamp on loss"), Field.Energy(0) == 0 && Field.Capacity(0) == 0);
	World->DestroyWorld(false);
	return true;
}

#endif
