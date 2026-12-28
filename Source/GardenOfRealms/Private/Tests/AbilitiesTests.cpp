#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCoreDamageCap, "GardenOfRealms.Abilities.CoreDamageCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCoreDamageCap::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR")})
	{
		for (bool bStudy : {false, true})
		{
			FResearchMatch M(Data, Code);
			const bool bHeal = M.Code == TEXT("EMR");
			const bool bOrbit = M.Code == TEXT("FED");
			const bool bStars = M.Code == TEXT("ARC");
			if (bStudy)
			{
				auto Study = [&](FName Id, int32 Steps)
				{
					TestTrue(*Id.ToString(), M.Queue(Id) != 0);
					M.Work(Steps);
				};
				Study(M.Type(TEXT("_T10")), 400);
				Study(TEXT("Age2"), 1200);
				Study(M.Type(TEXT("_T11")), 700);
				Study(TEXT("Age3"), 1800);
				Study(M.Type(TEXT("_T12")), 1100);
			}
			auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
			auto Advance = [&](int32 Count)
			{
				for (int32 I = 0; I < Count; ++I)
				{
					M.Civ->AdvanceOneStep();
					M.Combat->ResolveStep(M.State->Step() + 1);
				}
			};
			auto Build = [&]()
			{
				auto* Tower = CastChecked<ARealmBuilding>(M.Registry->Find(M.Building(TEXT("_B12"), FVector(-3400,0,0))));
				Tower->SetMaxHealth(2500);
				M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Tower);
				Advance(1);
				Fog->Advance();
				return Tower->GetEntityId();
			};
			uint32 Site = Build();
			auto* Core = CastChecked<ARealmBuilding>(M.Registry->Find(M.Harvest->GetCore(bHeal ? 0 : 1)));
			const FVector Center = Core->GetActorLocation();
			auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
			{
				auto* Actor = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
				Actor->Initialize(Seat, Type);
				Actor->SetMaxHealth(3000);
				return Actor;
			};
			uint32 Sequence = 0;
			auto Launch = [&](FVector Point, uint8 Layer = 0)
			{
				FRealmOrder Order;
				Order.Kind = ERealmOrderKind::Ability;
				Order.Sequence = ++Sequence;
				Order.DefinitionId = M.Type(TEXT("_A17"));
				Order.Destination = Point;
				Order.UnitIds = {Site};
				Order.RoadLayer = Layer;
				return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
			};
			const int32 Charge = bOrbit && bStudy ? 3300 : 3600;
			if (bOrbit && !bStudy)
			{
				TestTrue(TEXT("Destroy relay"), M.Combat->ScheduleImpact(1, Site, 2500, 1800));
				Advance(1800);
				TestNull(TEXT("Original relay gone"), M.Registry->Find(Site));
				Site = Build();
			}
			Advance(Charge - 1);
			TestFalse(TEXT("Charging"), Launch(FVector::ZeroVector));
			Advance(1);
			TestFalse(TEXT("Invalid layer"), Launch(Center, 1));
			if (!bHeal)
			{
				TestFalse(TEXT("Blind launch"), Launch(Center));
			}
			auto* Scout = Spawn(0, TEXT("FED_U01"), Center + FVector(0,500,0));
			const int32 Radius = bHeal ? 1500 : bStars ? 1200 : 1000;
			auto* Edge = Spawn(bHeal ? 0 : 1, TEXT("FED_U01"), Center + FVector(Radius,0,0));
			auto* Outside = Spawn(bHeal ? 0 : 1, TEXT("FED_U01"), Center + FVector(Radius + 1,0,0));
			auto* Escaping = Spawn(1, TEXT("FED_U01"), Center - FVector(500,0,0));
			auto* Air = Spawn(1, TEXT("FED_U10"), Center + FVector(0,600,1200));
			if (bHeal)
			{
				Edge->ApplyDamagePoints(1200);
				Outside->ApplyDamagePoints(1200);
				Core->ApplyDamagePoints(200);
			}
			Fog->Advance();
			TestTrue(*FString::Printf(TEXT("%s charged"), Code), Launch(Center));
			TestFalse(TEXT("No replay"), Launch(Center));
			const auto Own = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
			const auto* Relay = Own.Own(M.Type(TEXT("_B12")));
			const auto Other = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
			TestTrue(TEXT("Owner sees area"), Own.Areas.Num() == 1);
			TestTrue(TEXT("Public warning excludes support"), bHeal ? Other.Areas.IsEmpty()
				: Other.Areas.Num() == 1 && Other.Areas[0].Steps == 160 && Other.Areas[0].Center.Equals(Center));
			TestFalse(TEXT("No caster disclosure"), Other.Entities.ContainsByPredicate([Site](const auto& E) { return E.Id == Site; }));
			TestTrue(TEXT("Full recharge"), Relay && Relay->AbilityCooldown == Charge);
			if (bHeal)
			{
				const int32 Duration = bStudy ? 300 : 240;
				TestTrue(TEXT("Strike during restoration"), M.Combat->ScheduleImpact(1, Edge->GetEntityId(), 100, M.State->Step() + Duration));
				Advance(19);
				TestEqual(TEXT("No premature healing"), Edge->GetHealth(), 1800);
				Advance(Duration - 19);
				TestEqual(TEXT("Heal pulses and last protected step"), Edge->GetHealth(), 1800 + Duration * 3 - 80);
				TestEqual(TEXT("Outside restoration"), Outside->GetHealth(), 1800);
				TestEqual(TEXT("No building healing"), Core->GetHealth(), 6300);
				TestTrue(TEXT("After restoration"), M.Combat->ScheduleImpact(1, Edge->GetEntityId(), 100, M.State->Step() + 1));
				Advance(20);
				TestEqual(TEXT("Protection expires"), Edge->GetHealth(), 1800 + Duration * 3 - 180);
				continue;
			}
			Escaping->SetActorLocation(Center - FVector(2500,0,0));
			Scout->SetActorLocation(FVector::ZeroVector);
			Fog->Advance();
			Advance(159);
			TestEqual(TEXT("Eight second warning"), Core->GetHealth(), 6500);
			Advance(1);
			const int32 PerBatch = bOrbit ? 1800 : bStars ? 320 : 380;
			const int32 Batches = bOrbit ? 1 : bStars ? (bStudy ? 6 : 5) : 4;
			TestEqual(TEXT("First impact"), Edge->GetHealth(), 3000 - PerBatch);
			Advance(Batches * 20);
			TestTrue(TEXT("Warning removed"), FRealmSeatView::Build(1, *M.Harvest, *M.Lines).Areas.IsEmpty());
			const int32 Total = PerBatch * Batches;
			TestEqual(TEXT("Cap per cast"), Core->GetHealth(), 6500 - FMath::Min(1625, Total));
			TestEqual(TEXT("All batches hit ordinary targets"), Edge->GetHealth(), 3000 - Total);
			TestEqual(TEXT("Beyond radius"), Outside->GetHealth(), 3000);
			TestEqual(TEXT("No tracking"), Escaping->GetHealth(), 3000);
			TestEqual(TEXT("Lightning also hits air"), Air->GetHealth(), bOrbit || bStars ? 3000 : 1480);
			if (bStars && bStudy)
			{
				Advance(Charge - 160 - Batches * 20);
				Scout->SetActorLocation(Center + FVector(0,500,0));
				Fog->Advance();
				TestTrue(TEXT("Second cast"), Launch(Center));
				Advance(260);
				TestEqual(TEXT("Next cast has an independent budget"), Core->GetHealth(), 3250);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDetectionTest, "GardenOfRealms.Abilities.ScoutDetection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmDetectionTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Code;
		int32 Radius;
		int32 Seconds;
		int32 Cooldown;
	};
	const FCase Cases[] = {{TEXT("FED"),1400,6,24}, {TEXT("ARC"),1200,8,26}, {TEXT("TAI"),1300,7,24},
		{TEXT("EMR"),1300,8,28}, {TEXT("NGT"),1200,9,28}};
	for (const auto& Spec : Cases)
	{
		FResearchMatch M(Data, Spec.Code);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto Own = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Scout = Own.Own(M.Type(TEXT("_U02")));
		if (!TestNotNull(TEXT("Starting scout"), Scout))
		{
			return false;
		}
		const FVector Center(0,-7500,0);
		auto* Actor = M.Registry->Find(Scout->Id);
		Actor->SetActorLocation(Center);
		auto Conceal = [&](double Distance)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Center + FVector(Distance,0,0), FRotator::ZeroRotator);
			Unit->Initialize(1, TEXT("FED_U01"));
			Unit->SetMaxHealth(340);
			Fog->SetConcealed(Unit->GetEntityId(), true);
			return Unit->GetEntityId();
		};
		const uint32 Edge = Conceal(Spec.Radius);
		const uint32 Beyond = Conceal(Spec.Radius + 1);
		const uint32 Base = Conceal(-800.);
		Fog->Advance();
		TestTrue(TEXT("Passive detection"), Fog->CanObserve(0, Base));
		TestFalse(TEXT("Outside passive range"), Fog->CanObserve(0, Edge));
		uint32 Seq = 0;
		auto Scan = [&](uint8 Layer = 0, uint32 Target = 0)
		{
			FRealmOrder Order;
			Order.Sequence = ++Seq;
			Order.UnitIds = {Scout->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = M.Type(TEXT("_A02"));
			Order.TargetEntityId = Target;
			Order.RoadLayer = Layer;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		auto Step = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Civ->AdvanceOneStep();
				M.Combat->ResolveStep(M.State->Step() + 1);
			}
			Fog->Advance();
		};
		TestFalse(TEXT("Invalid scan layer"), Scan(1));
		TestFalse(TEXT("No target accepted"), Scan(0, Edge));
		TestTrue(*FString::Printf(TEXT("%s scan"), Spec.Code), Scan());
		TestFalse(TEXT("No overlapping scan"), Scan());
		const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Pulse = View.Own(M.Type(TEXT("_U02")));
		TestTrue(TEXT("Private range and cooldown"), Pulse && Pulse->ScanRadius == Spec.Radius
			&& Pulse->ReconSteps == Spec.Seconds * 20 && Pulse->AbilityCooldown == Spec.Cooldown * 20);
		const auto Enemy = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
		const auto* Seen = Enemy.Entities.FindByPredicate([Scout](const auto& Row) { return Row.Id == Scout->Id; });
		TestTrue(TEXT("Observer cannot inspect scan"), Seen && !Seen->ScanRadius && !Seen->ReconSteps && !Seen->AbilityCooldown);
		TestTrue(TEXT("At radius"), Fog->CanObserve(0, Edge));
		TestFalse(TEXT("One centimetre outside"), Fog->CanObserve(0, Beyond));
		Actor->SetActorLocation(Center + FVector(100,0,0));
		Step(1);
		TestTrue(TEXT("Detection follows scout"), Fog->CanObserve(0, Beyond));
		Actor->SetActorLocation(Center);
		Step(Spec.Seconds * 20 - 2);
		TestTrue(TEXT("Last active step"), Fog->CanObserve(0, Edge));
		Step(1);
		TestFalse(TEXT("Detection expires"), Fog->CanObserve(0, Edge));
		TestFalse(TEXT("No remembered unit"), Fog->Contacts(0).Contains(Edge));
		Step((Spec.Cooldown - Spec.Seconds) * 20 - 1);
		TestFalse(TEXT("Cooldown penultimate step"), Scan());
		Step(1);
		TestTrue(TEXT("Ready on exact step"), Scan());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCloakTest, "GardenOfRealms.Abilities.ActiveCloak",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCloakTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED"), TEXT("TAI"), TEXT("NGT")})
	{
		FResearchMatch M(Data, Code);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		const int32 Duration = M.Code == TEXT("FED") ? 160 : M.Code == TEXT("TAI") ? 200 : 180;
		const int32 Cooldown = M.Code == TEXT("TAI") ? 760 : 700;
		const FVector Camp(0,-7500,0);
		auto* Agent = M.World->SpawnActor<ARealmUnit>(Camp, FRotator::ZeroRotator);
		const uint32 Id = Agent->Initialize(0, M.Type(TEXT("_U12")));
		Agent->SetMaxHealth(800);
		auto* Watch = M.World->SpawnActor<ARealmUnit>(Camp + FVector(1000,0,0), FRotator::ZeroRotator);
		Watch->Initialize(1, TEXT("FED_U01"));
		Watch->SetMaxHealth(3000);
		Fog->Advance();
		TestTrue(TEXT("Initially observed"), Fog->CanObserve(1, Id));
		uint32 Seq = 0;
		auto Hide = [&]()
		{
			FRealmOrder Skill;
			Skill.Sequence = ++Seq;
			Skill.UnitIds = {Id};
			Skill.Kind = ERealmOrderKind::Ability;
			Skill.DefinitionId = M.Type(TEXT("_A12"));
			return M.Router->Submit(0, Skill) == ERealmOrderResult::Accepted;
		};
		auto Step = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Civ->AdvanceOneStep();
				M.Combat->ResolveStep(M.State->Step() + 1);
			}
			Fog->Advance();
		};
		FRealmOrder Move;
		Move.Sequence = ++Seq;
		Move.UnitIds = {Id};
		Move.Destination = Camp + FVector(0,2500,0);
		TestTrue(TEXT("Hold fire while marching"), M.Router->Submit(0, Move) == ERealmOrderResult::Accepted);
		TestTrue(*FString::Printf(TEXT("%s cloak"), Code), Hide());
		TestFalse(TEXT("Immediate concealment"), Fog->CanObserve(1, Id));
		auto* Detector = M.World->SpawnActor<ARealmUnit>(Camp + FVector(800,0,0), FRotator::ZeroRotator);
		Detector->Initialize(1, TEXT("FED_U02"));
		Detector->SetMaxHealth(125);
		Fog->Advance();
		TestTrue(TEXT("Countered by detection"), Fog->CanObserve(1, Id));
		Detector->SetActorLocation(Camp + FVector(801,0,0));
		Fog->Advance();
		TestFalse(TEXT("Hidden on leaving detection"), Fog->CanObserve(1, Id));
		// Leave the cart as the sole target when the agent resumes firing.
		Detector->SetActorLocation(Camp + FVector(3500,0,0));
		Fog->Advance();
		Step(Duration - 1);
		TestTrue(TEXT("Owner retains selection"), Fog->CanObserve(0, Id));
		TestFalse(TEXT("Cloaked before expiry"), Fog->CanObserve(1, Id));
		Step(1);
		TestTrue(TEXT("Visible on expiry"), Fog->CanObserve(1, Id));
		Step(Cooldown - Duration - 1);
		TestFalse(TEXT("No early recloak"), Hide());
		Step(1);
		TestTrue(TEXT("Recloak"), Hide());
		Fog->Advance();
		TestFalse(TEXT("Hidden again"), Fog->CanObserve(1, Id));
		M.Router->Retire(Id);
		const int32 HP = Watch->GetHealth();
		Step(1);
		TestTrue(TEXT("Agent opens fire"), Watch->GetHealth() < HP);
		TestTrue(TEXT("Revealed after attack"), Fog->CanObserve(1, Id));
		TestFalse(TEXT("Firing does not refund cooldown"), Hide());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMobileDefenses, "GardenOfRealms.Abilities.MobileDefenses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmMobileDefenses::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Code;
		const TCHAR* Number;
		int32 Duration;
		int32 Cooldown;
		double Rate;
		int32 Shield;
	};
	const FCase Cases[] = {
		{TEXT("FED"), TEXT("07"), 100, 400, 1.35, 0},
		{TEXT("FED"), TEXT("10"), 120, 440, 1.3, 0},
		{TEXT("NGT"), TEXT("10"), 100, 440, 1.35, 0},
		{TEXT("FED"), TEXT("14"), 160, 800, 1., 350},
		{TEXT("TAI"), TEXT("06"), 120, 480, 1., 180},
		{TEXT("EMR"), TEXT("10"), 80, 360, 1., 100},
		{TEXT("TAI"), TEXT("10"), 80, 480, 1., 0}
	};
	for (const auto& Spec : Cases)
	{
		FResearchMatch M(Data, Spec.Code);
		const FName Type(*(M.Code + TEXT("_U") + Spec.Number));
		const FName Ability(*(M.Code + TEXT("_A") + Spec.Number));
		const auto* UnitSpec = Data->GetCatalog().FindUnit(Type);
		const bool bAir = UnitSpec->Movement == TEXT("空");
		const FVector Start(0,-8000,bAir ? 1200 : 0);
		auto* Actor = M.World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
		const uint32 Id = Actor->Initialize(0, Type);
		Actor->SetMaxHealth(UnitSpec->Health);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		M.Nav->CombatPhase.AddUObject(M.Combat, &URealmCombatComponent::ResolveStep);
		auto Step = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Nav->Step();
			}
		};
		uint32 Seq = 0;
		auto Activate = [&](uint32 Target = 0, uint8 Layer = 0)
		{
			FRealmOrder Order;
			Order.Sequence = ++Seq;
			Order.UnitIds = {Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = Ability;
			Order.TargetEntityId = Target;
			Order.RoadLayer = Layer;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		FRealmOrder Route;
		Route.Sequence = ++Seq;
		Route.UnitIds = {Id};
		Route.Destination = FVector(13500,-8000,0);
		TestTrue(TEXT("Queue march"), M.Router->Submit(0, Route) == ERealmOrderResult::Accepted);
		TestFalse(TEXT("No target allowed"), Activate(Id));
		TestFalse(TEXT("Cannot spoof layer"), Activate(0, 1));
		TestTrue(*Ability.ToString(), Activate());
		TestFalse(TEXT("No stacking"), Activate());
		const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Row = View.Own(Type);
		TestTrue(TEXT("Full cooldown and shield"), Row && Row->AbilityCooldown == Spec.Cooldown
			&& Row->Shield == Spec.Shield && Row->MobileSteps == Spec.Duration);
		TestEqual(TEXT("Active rate"), M.Civ->MovementRate(*Actor), Spec.Rate);
		const int32 HP = Actor->GetHealth();
		if (Spec.Shield)
		{
			TestTrue(TEXT("Schedule absorbed hit"), M.Combat->ScheduleImpact(1, Id, 40, 1));
		}
		if (Ability == TEXT("TAI_A10"))
		{
			TestTrue(TEXT("Last reduced hit"), M.Combat->ScheduleImpact(1, Id, 100, Spec.Duration));
		}
		Step(1);
		TestTrue(TEXT("Actual travel during skill"), FMath::IsNearlyEqual(FVector::Dist2D(Start, Actor->GetActorLocation()),
			UnitSpec->SpeedCmPerSec * Spec.Rate / 20., .05));
		Step(Spec.Duration - 2);
		TestEqual(TEXT("Rate before expiration"), M.Civ->MovementRate(*Actor), Spec.Rate);
		TestEqual(TEXT("Remaining shield"), Actor->GetShield(), FMath::Max(0, Spec.Shield - 40));
		TestEqual(TEXT("No damage through shield"), Actor->GetHealth(), HP);
		Step(1);
		TestEqual(TEXT("Speed restored"), M.Civ->MovementRate(*Actor), 1.);
		TestEqual(TEXT("Expired shield"), Actor->GetShieldCapacity(), 0);
		const int32 After = Ability == TEXT("TAI_A10") ? HP - 70 : HP;
		TestEqual(TEXT("Last step still protected"), Actor->GetHealth(), After);
		TestTrue(TEXT("Unprotected hit"), M.Combat->ScheduleImpact(1, Id, 100, Spec.Duration + 1));
		Step(1);
		TestEqual(TEXT("Normal damage after end"), Actor->GetHealth(), After - 100);
		Step(Spec.Cooldown - Spec.Duration - 2);
		TestFalse(TEXT("One step early"), Activate());
		Step(1);
		TestTrue(TEXT("Ready again"), Activate());
		if (Spec.Shield)
		{
			const int32 Before = Actor->GetHealth();
			TestTrue(TEXT("Shield overflow hit"), M.Combat->ScheduleImpact(1, Id, Spec.Shield + 15, M.State->Step() + 1));
			Step(1);
			TestEqual(TEXT("Overflow hits health"), Actor->GetHealth(), Before - 15);
			TestEqual(TEXT("Shield removed immediately"), Actor->GetShieldCapacity(), 0);
			TestFalse(TEXT("Shield break does not refund"), Activate());
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAttackTempo, "GardenOfRealms.Abilities.AttackTempo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmAttackTempo::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (bool bFederation : {true, false})
	{
		FResearchMatch M(Data, bFederation ? TEXT("FED") : TEXT("TAI"));
		const FVector Start(0,-8000,0);
		auto* Actor = M.World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
		const uint32 Id = Actor->Initialize(0, M.Type(bFederation ? TEXT("_U03") : TEXT("_U14")));
		Actor->SetMaxHealth(3000);
		auto* Target = M.World->SpawnActor<ARealmUnit>(Start + FVector(700,0,0), FRotator::ZeroRotator);
		Target->Initialize(1, bFederation ? TEXT("ARC_U01") : TEXT("FED_U01"));
		Target->SetMaxHealth(10000);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		FRealmOrder Order;
		Order.UnitIds = {Id};
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = M.Type(bFederation ? TEXT("_A03") : TEXT("_A14"));
		uint32 Seq = 0;
		auto CastSkill = [&]()
		{
			Order.Sequence = ++Seq;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		Order.TargetEntityId = Target->GetEntityId();
		TestFalse(TEXT("No target allowed"), CastSkill());
		Order.TargetEntityId = 0;
		TestTrue(*Order.DefinitionId.ToString(), CastSkill());
		TestFalse(TEXT("No stacking"), CastSkill());
		TestEqual(TEXT("Speed while active"), M.Civ->MovementRate(*Actor), bFederation ? 1. : 1.15);
		const int32 Duration = bFederation ? 120 : 160;
		const int32 Cooldown = bFederation ? 500 : 840;
		const int32 Fast = bFederation ? 16 : 39;
		const int32 Normal = bFederation ? 20 : 52;
		int32 NextShot = 1;
		for (int32 Step = 1; Step <= Cooldown; ++Step)
		{
			M.Combat->ResolveStep(Step);
			const bool bFired = M.Combat->RecentShots().ContainsByPredicate([&](const auto& Shot)
			{
				return Shot.Source == Id && Shot.Step == Step && Shot.Target == Target->GetEntityId();
			});
			if (!TestEqual(*FString::Printf(TEXT("Fire at step %d"), Step), bFired, Step == NextShot))
			{
				break;
			}
			if (bFired)
			{
				NextShot += Step <= Duration ? Fast : Normal;
			}
			if (Step == Duration)
			{
				TestEqual(TEXT("Speed restored"), M.Civ->MovementRate(*Actor), 1.);
				TestEqual(TEXT("Skill expired"), int32(Actor->MobileSteps()), 0);
			}
			if (Step == Cooldown - 1)
			{
				TestFalse(TEXT("One step early"), CastSkill());
			}
		}
		TestTrue(TEXT("Ready on cooldown boundary"), CastSkill());
	}
	return true;
}

#endif
