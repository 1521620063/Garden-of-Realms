#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmSelection.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameState.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "UI/RealmBuildPreview.h"
#include "UI/RealmProductionBar.h"
#include "UI/RealmAbilityBar.h"
#include "Units/RealmUnit.h"
#include "Widgets/Input/SButton.h"

#if !UE_BUILD_SHIPPING
namespace
{
bool ClickRosterButton(const TSharedRef<SWidget>& Widget, FName Tag)
{
	if (!Widget->GetVisibility().IsVisible() || !Widget->IsEnabled())
	{
		return false;
	}
	if (Widget->GetType() == TEXT("SButton") && Widget->GetTag() == Tag)
	{
		StaticCastSharedRef<SButton>(Widget)->SimulateClick();
		return true;
	}
	auto* Children = Widget->GetChildren();
	for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
	{
		if (ClickRosterButton(Children->GetChildAt(Index), Tag))
		{
			return true;
		}
	}
	return false;
}

void ClickRosterChoice(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	for (auto* Panel : {URealmBuildPreview::StaticClass(), URealmProductionBar::StaticClass(), URealmAbilityBar::StaticClass()})
	{
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, Panel, true);
		for (const auto* Widget : Widgets)
		{
			const auto Root = Widget->GetCachedWidget();
			if (Root && ClickRosterButton(Root.ToSharedRef(), FName(*Args[0])))
			{
				UE_LOG(LogTemp, Display, TEXT("Roster clicked %s"), *Args[0]);
				return;
			}
		}
	}
	UE_LOG(LogTemp, Error, TEXT("Roster button unavailable %s"), *Args[0]);
}

FAutoConsoleCommandWithWorldAndArgs RosterChoice(TEXT("Realm.TestRosterChoice"), TEXT("Click a visible roster button in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ClickRosterChoice));
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRosterAllDefinitions, "GardenOfRealms.Roster.AllDefinitions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmRosterAllDefinitions::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Asset = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Asset))
	{
		return false;
	}
	const auto& Catalog = Asset->GetCatalog();
	int32 Trainable = 0;
	int32 Placeable = 0;
	int32 FixedCores = 0;
	int32 Fired = 0;
	for (const FString Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")})
	{
		auto Id = [&Code](TCHAR Kind, int32 Number)
		{
			return FName(*FString::Printf(TEXT("%s_%c%02d"), *Code, Kind, Number));
		};
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		auto* State = World->SpawnActor<ARealmGameState>();
		auto* Harvest = NewObject<URealmHarvestComponent>(State);
		auto* Lines = NewObject<URealmProductionComponent>(State);
		auto* Combat = NewObject<URealmCombatComponent>(State);
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		auto* Sites = World->GetSubsystem<URealmConstructionSubsystem>();
		Router->Start(2, 26000.);
		Nav->Configure(Asset, false);
		FRealmSeat Seat;
		Seat.CivilizationId = FName(*Code);
		Seat.ControllerKind = ERealmControllerKind::Human;
		Harvest->OpenSeat(Seat, FVector::ZeroVector);
		Seat.SeatId = 1;
		Seat.CivilizationId = Code == TEXT("FED") ? TEXT("ARC") : TEXT("FED");
		Harvest->OpenSeat(Seat, FVector(18000,0,0));
		Harvest->GetEconomy(0)->Refund(100000);
		Sites->Start(Asset, Harvest, 26000.);
		Fog->Configure(Asset, 2);
		Lines->Configure(Asset, Harvest);
		FRealmBlockout::Populate(World, Asset, Lines);
		Combat->Configure(Asset, Harvest, Lines, State);
		FRealmSelection Selection(Registry);
		auto Find = [&](FName Type)
		{
			for (uint32 Key : Registry->OwnedIds(0))
			{
				if (Registry->Find(Key)->GetDefinitionId() == Type)
				{
					return Key;
				}
			}
			return uint32(0);
		};
		auto& Rules = Sites->Rules;
		Fog->Refresh(1, {});
		const uint32 Home = Harvest->GetCore(0);
		if (Find(Id('B', 1)) == Home && Registry->Find(Home)->ActorHasTag(Catalog.FindBuilding(Id('B', 1))->MeshKey)
			&& Rules.Begin(0, Id('B', 1), {0,0}) == ERealmPlacementResult::FixedCore)
		{
			++FixedCores;
		}
		auto Produce = [Lines](int32 Steps)
		{
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				Lines->AdvanceOneStep();
			}
		};
		TArray<uint32> Buildings;
		TArray<uint32> Units;
		uint32 NextSequence = 1;
		for (int32 Index = 2; Index <= 12; ++Index)
		{
			const auto Type = Id('B', Index);
			const auto& Spec = *Catalog.FindBuilding(Type);
			if (Index == 7 || Index == 11)
			{
				const bool bSecond = Index == 7;
				TestTrue(TEXT("Age upgrade"), Lines->Queue(0, Find(Id('B', 6)), bSecond ? TEXT("Age2") : TEXT("Age3")) != 0);
				Produce(bSecond ? 1200 : 1800);
			}
			if (Index == 12)
			{
				TestEqual(TEXT("No ultimate before B12"), Lines->Queue(0, Find(Id('B', 11)), Id('U',15)), uint32(0));
			}
			TOptional<FIntPoint> Cell;
			if (Index == 10)
			{
				Cell = FIntPoint(30,0);
				Rules.MarkExpansion(*Cell, true);
				Registry->Find(Find(Id('U', 2)))->SetActorLocation(FVector(6900,0,0));
				Fog->Refresh(2, {});
			}
			for (int32 X = -15; !Cell && X <= 15; ++X)
			{
				for (int32 Y = -15; Y <= 15; ++Y)
				{
					if (Rules.Check(0, Type, {X,Y}) == ERealmPlacementResult::Allowed)
					{
						Cell = FIntPoint(X,Y);
						break;
					}
				}
			}
			if (!TestTrue(*Type.ToString(), Cell.IsSet() && Rules.Begin(0, Type, *Cell) == ERealmPlacementResult::Allowed))
			{
				continue;
			}
			for (int32 Step = 0; Step < Spec.Seconds * 20; ++Step)
			{
				Rules.AdvanceOneStep();
			}
			const FVector Site = FRealmPlacement::FootprintCenter(*Cell, Spec.Grid);
			for (uint32 Key : Registry->OwnedIds(0))
			{
				const auto* Built = Cast<ARealmBuilding>(Registry->Find(Key));
				if (Built && Built->GetDefinitionId() == Type && Built->GetActorLocation().Equals(Site))
				{
					Selection.Replace(0, {Key});
					TestTrue(TEXT("Site health and selection"), Built->GetHealth() == Spec.Health && Selection.GetLiveIds().Contains(Key));
					TestTrue(*Type.ToString(), Built->ActorHasTag(Spec.MeshKey));
					Buildings.Add(Key);
					++Placeable;
					break;
				}
			}
		}
		TestEqual(TEXT("Age III"), Lines->Capacity(0), 80);
		auto* Target = World->SpawnActor<ARealmUnit>(FVector(11000,0,0), FRotator::ZeroRotator);
		Target->Initialize(1, Code == TEXT("FED") ? TEXT("ARC_U03") : TEXT("FED_U03"));
		auto* Aircraft = World->SpawnActor<ARealmUnit>(FVector(11000,100,1200), FRotator::ZeroRotator);
		Aircraft->Initialize(1, Code == TEXT("FED") ? TEXT("ARC_U10") : TEXT("FED_U10"));
		Aircraft->SetMaxHealth(999999);
		Target->SetMaxHealth(999999);
		uint32 Latest = 0;
		Lines->OnProduced.AddLambda([&Latest](ARealmUnit* Unit) { Latest = Unit->GetEntityId(); });
		for (int32 Index = 1; Index <= 15; ++Index)
		{
			const auto Type = Id('U', Index);
			const auto& Spec = *Catalog.FindUnit(Type);
			const uint32 Producer = Find(Spec.ProducerId);
			Latest = 0;
			if (!TestTrue(*Type.ToString(), Lines->Queue(0, Producer, Type) != 0))
			{
				continue;
			}
			if (Index == 15)
			{
				TestEqual(TEXT("No duplicate in queue"), Lines->Queue(0, Producer, Type), uint32(0));
			}
			Produce(Spec.Seconds * 20);
			auto* Recruit = Cast<ARealmUnit>(Registry->Find(Latest));
			if (!TestNotNull(*Type.ToString(), Recruit))
			{
				continue;
			}
			Selection.Replace(0, {Latest});
			TestTrue(TEXT("Recruit ready"), Recruit->GetHealth() == Spec.Health && Selection.GetLiveIds().Contains(Latest));
			TestTrue(TEXT("Stable model key"), Spec.MeshKey == FName(*(Type.ToString() + TEXT("_Mesh"))) && Recruit->ActorHasTag(Spec.MeshKey));
			if (Index == 1)
			{
				const int64 Before = Harvest->GetEconomy(0)->GetIncome();
				FRealmOrder Gather;
				Gather.Kind = ERealmOrderKind::Interact;
				Gather.Sequence = NextSequence++;
				Gather.UnitIds = {Latest};
				Gather.TargetEntityId = Harvest->AddDeposit(Recruit->GetActorLocation() + FVector(300,550,0), 100, 0);
				Fog->Advance();
				TestTrue(TEXT("New worker harvests"), Router->Submit(0, Gather) == ERealmOrderResult::Accepted);
				for (int32 Step = 0; Step < 400; ++Step)
				{
					Nav->Step();
					Harvest->AdvanceOneStep();
				}
				TestEqual(TEXT("Core income plus one full delivery"), Harvest->GetEconomy(0)->GetIncome() - Before, int64(140));
				TestTrue(TEXT("One load delivered"), !Harvest->Stock(Gather.TargetEntityId) && !Harvest->Cargo(Latest));
			}
			const auto Path = Nav->Plan(Latest, FVector(10000,0,0), 0);
			TestTrue(TEXT("Valid route by movement type"), !Path.Points.IsEmpty() && Path.bAir == (Spec.Movement == TEXT("空")));
			const FVector Origin = Recruit->GetActorLocation();
			FRealmOrder Move;
			Move.Sequence = NextSequence++;
			Move.Kind = ERealmOrderKind::Move;
			Move.UnitIds = {Latest};
			Move.Destination = FVector(10500,0,0);
			TestTrue(TEXT("Move accepted"), Router->Submit(0, Move) == ERealmOrderResult::Accepted);
			for (int32 Step = 0; Step < 2000 && !Router->GetQueue(Latest).IsEmpty(); ++Step)
			{
				Nav->Step();
			}
			TestTrue(*FString::Printf(TEXT("%s reaches destination"), *Type.ToString()),
				Router->GetQueue(Latest).IsEmpty() && !Origin.Equals(Recruit->GetActorLocation())
				&& FVector::Dist2D(Recruit->GetActorLocation(), Move.Destination) < 1.
				&& (Recruit->GetActorLocation().Z > 1100.) == Path.bAir);
			Fog->Refresh(Index + 2, {});
			FRealmOrder Attack;
			Attack.Kind = ERealmOrderKind::Attack;
			Attack.UnitIds = {Latest};
			Attack.TargetEntityId = Spec.Targets == TEXT("空") ? Aircraft->GetEntityId() : Target->GetEntityId();
			Attack.Sequence = NextSequence++;
			if (Spec.Weapon == TEXT("无"))
			{
				TestTrue(*FString::Printf(TEXT("%s rejects zero-interval attack"), *Type.ToString()),
					Router->Submit(0, Attack) != ERealmOrderResult::Accepted && Router->GetQueue(Latest).IsEmpty());
			}
			else
			{
				TestTrue(TEXT("Attack on legal target"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
				Combat->ResolveStep(State->Step() + 1);
				const bool bShot = Combat->RecentShots().ContainsByPredicate([&](const auto& Shot)
				{
					return Shot.Step == State->Step() && Shot.Source == Latest && Shot.Target == Attack.TargetEntityId;
				});
				Fired += TestTrue(*FString::Printf(TEXT("%s fires at correct category"), *Type.ToString()), bShot);
				if (Index == 15)
				{
					Attack.Sequence = NextSequence++;
					Attack.TargetEntityId = Aircraft->GetEntityId();
					TestTrue(TEXT("Ultimate accepts air target"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
					for (int32 Tick = 0; Tick < FMath::RoundToInt(Spec.IntervalS * 20.f); ++Tick)
					{
						Combat->ResolveStep(State->Step() + 1);
					}
					TestTrue(TEXT("Ultimate fires at aircraft after reload"), Combat->RecentShots().ContainsByPredicate([&](const auto& Shot)
					{
						return Shot.Step == State->Step() && Shot.Source == Latest && Shot.Target == Attack.TargetEntityId;
					}));
				}
				Router->Retire(Latest);
			}
			if (Index == 15)
			{
				TestEqual(TEXT("No duplicate while alive"), Lines->Queue(0, Producer, Type), uint32(0));
			}
			Recruit->SetActorLocation(FVector(12000,500. * Index,Path.bAir ? 1200. : 0.));
			Units.Add(Latest);
			++Trainable;
		}
		if (Units.Num() == 15)
		{
			FRealmOrder Guard;
			Guard.Sequence = NextSequence++;
			Guard.Kind = ERealmOrderKind::Guard;
			Guard.UnitIds = {Units[0], Units[8], Units[9]};
			Router->Submit(0, Guard);
			FRealmOrder Attack;
			Attack.Sequence = NextSequence++;
			Attack.Kind = ERealmOrderKind::Attack;
			Attack.UnitIds = {Units[0], Units[2], Units[8], Units[9]};
			Attack.TargetEntityId = Target->GetEntityId();
			TestTrue(TEXT("Armed member accepts attack"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted
				&& !Router->GetQueue(Units[2]).IsEmpty());
			for (int32 I : {0, 8, 9})
			{
				const auto& Queue = Router->GetQueue(Units[I]);
				TestTrue(TEXT("Ineligible member keeps previous task"), Queue.Num() == 1 && Queue[0].Kind == ERealmOrderKind::Guard);
			}
			Attack.Sequence = NextSequence++;
			Attack.TargetEntityId = Aircraft->GetEntityId();
			TestTrue(TEXT("Interceptor accepts air target"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted
				&& !Router->GetQueue(Units[9]).IsEmpty() && Router->GetQueue(Units[9])[0].TargetEntityId == Aircraft->GetEntityId());
			TestTrue(TEXT("Infantry retains ground target"), !Router->GetQueue(Units[2]).IsEmpty()
				&& Router->GetQueue(Units[2])[0].TargetEntityId == Target->GetEntityId());
		}
		const uint32 GroundTower = Find(Id('B', 5));
		const uint32 AirTower = Find(Id('B', 9));
		const uint32 Outpost = Find(Id('B', 10));
		if (GroundTower && AirTower && Outpost)
		{
			Target->SetActorLocation(Registry->Find(GroundTower)->GetActorLocation() + FVector(700,0,0));
			Aircraft->SetActorLocation(Registry->Find(AirTower)->GetActorLocation() + FVector(700,0,1200));
			Fog->Advance();
			Combat->ResolveStep(State->Step() + 1);
			for (uint32 Tower : {GroundTower, AirTower})
			{
				const uint32 Expected = Tower == GroundTower ? Target->GetEntityId() : Aircraft->GetEntityId();
				TestTrue(TEXT("Defense tower engages its category"), Combat->RecentShots().ContainsByPredicate([&](const auto& Shot)
				{
					return Shot.Step == State->Step() && Shot.Source == Tower && Shot.Target == Expected;
				}));
			}
			const FVector Center = Registry->Find(Outpost)->GetActorLocation();
			Fog->SetConcealed(Target->GetEntityId(), true);
			Target->SetActorLocation(Center + FVector(0,1201,0));
			Fog->Advance();
			TestFalse(TEXT("Outside detector"), Fog->CanObserve(0, Target->GetEntityId()));
			Target->SetActorLocation(Center + FVector(0,1200,0));
			Fog->Advance();
			TestTrue(TEXT("Outpost reveals at twelve meters"), Fog->CanObserve(0, Target->GetEntityId()));
			TestTrue(TEXT("Forward construction outside home radius"),
				Rules.Check(0, Id('B', 5), FRealmPlacement::Snap(Center + FVector(1400,0,0))) == ERealmPlacementResult::Allowed);
		}
		const int64 LossStep = State->Step() + 1;
		for (uint32 Key : Buildings)
		{
			Combat->ScheduleImpact(1, Key, 99999, LossStep);
		}
		for (uint32 Key : Units)
		{
			Combat->ScheduleImpact(1, Key, 99999, LossStep);
		}
		Combat->ResolveStep(LossStep);
		TestFalse(TEXT("All produced units retired"), Units.ContainsByPredicate([&](uint32 Key) { return Registry->Find(Key) != nullptr; }));
		TestFalse(TEXT("All constructed sites retired"), Buildings.ContainsByPredicate([&](uint32 Key) { return Registry->Find(Key) != nullptr; }));
		Combat->ScheduleImpact(1, Home, 99999, LossStep + 1);
		Combat->ResolveStep(LossStep + 1);
		TestTrue(TEXT("Core death"), State->IsFinished() && !Registry->Find(Home));
		World->DestroyWorld(false);
	}
	TestEqual(TEXT("All armed units fired"), Fired, 65);
	TestTrue(TEXT("Roster"), Trainable == 75 && Placeable == 55 && FixedCores == 5);
	AddInfo(FString::Printf(TEXT("Trained %d, constructed %d, fixed %d"), Trainable, Placeable, FixedCores));
	return true;
}

#endif
