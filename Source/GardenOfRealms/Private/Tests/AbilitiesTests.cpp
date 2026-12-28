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

#endif
