#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmFactionPlanner.h"
#include "RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcSiegeFireTest, "GardenOfRealms.AI.ArcSiegeFire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcSiegeFireTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto& Catalog = Data->GetCatalog();
	FResearchMatch M(Data, TEXT("ARC"));
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Core = CastChecked<ARealmBuilding>(M.Registry->Find(M.Harvest->GetCore(1)));
	const FVector Point = Core->GetActorLocation();
	auto* Mage = M.World->SpawnActor<ARealmUnit>(Point - FVector(3200,0,0), FRotator::ZeroRotator);
	const uint32 CasterId = Mage->Initialize(0, TEXT("ARC_U08"));
	Mage->SetMaxHealth(Catalog.GetUnits().FindChecked(TEXT("ARC_U08")).Health);
	auto Snapshot = [&]()
	{
		Fog->RefreshCurrent();
		return FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	};
	auto Choose = [&](const FRealmSeatView& View)
	{
		return FRealmFactionPlanner::ChooseAbility(View, Catalog);
	};
	const auto Hidden = Snapshot();
	TestFalse(TEXT("Siege sight alone cannot see the core at 32 metres"), Fog->CanObserve(0, Core->GetEntityId()));
	TestFalse(TEXT("No fire into unexplored terrain"), Choose(Hidden).IsSet());
	const auto* Scout = Hidden.Own(TEXT("ARC_U02"));
	if (!TestNotNull(TEXT("Starting spotter"), Scout))
	{
		return false;
	}
	auto* Spotter = M.Registry->Find(Scout->Id);
	Spotter->SetActorLocation(Point - FVector(1700,0,0));
	const auto Visible = Snapshot();
	const int32 Source = Visible.Entities.IndexOfByPredicate([&](const auto& E) { return E.Id == CasterId; });
	const int32 Target = Visible.Entities.IndexOfByPredicate([&](const auto& E) { return E.Id == Core->GetEntityId(); });
	if (!TestTrue(TEXT("Spotter reveals the core on the caster's layer"),
		Source != INDEX_NONE && Target != INDEX_NONE && !Visible.Entities[Target].bRemembered
		&& Visible.Entities[Source].Layer == Visible.Entities[Target].Layer && Fog->Visible(0, Point, 0)))
	{
		return false;
	}
	TestEqual(TEXT("No stored elements"), Visible.Elements, 0);
	auto Reject = [&](const TCHAR* Label, auto Edit)
	{
		auto View = Visible;
		Edit(View.Entities[Source], View.Entities[Target]);
		TestFalse(Label, Choose(View).IsSet());
	};
	Reject(TEXT("No fire on a remembered building"), [](auto&, auto& Site) { Site.bRemembered = true; });
	Reject(TEXT("No friendly fire"), [](auto& Unit, auto& Site) { Site.Owner = Unit.Owner; });
	Reject(TEXT("No neutral target"), [](auto&, auto& Site) { Site.Owner = MAX_uint8; });
	Reject(TEXT("No cross-layer cast"), [](auto& Unit, auto&) { Unit.Layer = 1; });
	Reject(TEXT("One centimetre beyond range"), [](auto& Unit, auto&) { Unit.Location.X -= 1.; });
	Reject(TEXT("No enemy caster"), [](auto& Unit, auto&) { Unit.Owner = 1; });
	Reject(TEXT("Withdraw a wounded caster"), [](auto& Unit, auto&) { Unit.Health = 1; });
	Reject(TEXT("Stunned caster"), [](auto& Unit, auto&) { Unit.StunSteps = 1; });
	Reject(TEXT("Caster still cooling down"), [](auto& Unit, auto&) { Unit.AbilityCooldown = 1; });

	auto WithSurface = [&](FName Effect, int32 Radius, double Offset, uint8 Layer = 0)
	{
		auto View = Visible;
		auto& Zone = View.Surfaces.AddDefaulted_GetRef();
		Zone.Effect = Effect;
		Zone.Center = Point + FVector(Offset,0,0);
		Zone.Layer = Layer;
		Zone.Radius = Radius;
		const auto Plan = Choose(View);
		return Plan && Plan->DefinitionId == TEXT("ARC_A08") && Plan->Destination == Point;
	};
	TestFalse(TEXT("Do not duplicate an active burn covering the core"), WithSurface(TEXT("ARC_A08"), 500, 500.));
	TestFalse(TEXT("Touching rain and fire cancel at 8 + 5 metres"), WithSurface(TEXT("ARC_A03"), 800, 1300.));
	TestFalse(TEXT("Respect extended rain radius"), WithSurface(TEXT("ARC_A03"), 1000, 1500.));
	TestTrue(TEXT("Clear of rain by one centimetre"), WithSurface(TEXT("ARC_A03"), 800, 1301.));
	TestTrue(TEXT("Rain on another layer does not interfere"), WithSurface(TEXT("ARC_A03"), 800, 0., 1));

	// Rain must also respect the fire already on the ground, including the wider researched radius.
	auto RainAt = [&](double Distance, bool bExtended)
	{
		FRealmSeatView View;
		View.Core = 1;
		View.Seat = 0;
		View.Civilization = TEXT("ARC");
		View.Elements = 9;
		if (bExtended)
		{
			View.Technologies.Add(TEXT("ARC_T04"));
		}
		for (const TCHAR* Type : {TEXT("ARC_U03"), TEXT("ARC_U04"), TEXT("FED_U03")})
		{
			auto& Item = View.Entities.AddDefaulted_GetRef();
			Item.Id = View.Entities.Num() + 1;
			Item.Definition = Type;
			Item.Owner = Item.Id == 4 ? 1 : 0;
			Item.Location = Item.Owner ? FVector(1000,0,0) : FVector::ZeroVector;
			Item.Health = Item.MaxHealth = 100;
		}
		auto& Fire = View.Surfaces.AddDefaulted_GetRef();
		Fire.Effect = TEXT("ARC_A08");
		Fire.Radius = 500;
		Fire.Center = FVector(1000. + Distance,0,0);
		const auto Choice = Choose(View);
		return Choice && Choice->DefinitionId == TEXT("ARC_A03");
	};
	TestFalse(TEXT("Rain cannot cancel an active burn at the touching boundary"), RainAt(1300., false));
	TestTrue(TEXT("Normal rain fits beyond thirteen metres"), RainAt(1301., false));
	TestFalse(TEXT("Research extends the cancellation boundary"), RainAt(1500., true));
	TestTrue(TEXT("Extended rain fits beyond fifteen metres"), RainAt(1501., true));

	auto Order = Choose(Visible);
	if (!TestTrue(TEXT("Cast zero-cost fire at the visible core exactly 32 metres away"),
		Order && Order->Kind == ERealmOrderKind::Ability && Order->DefinitionId == TEXT("ARC_A08")
		&& Order->UnitIds.Num() == 1 && Order->UnitIds[0] == CasterId && !Order->TargetEntityId
		&& Order->RoadLayer == 0 && Order->Destination == Point))
	{
		return false;
	}
	Order->Sequence = M.Router->LastConsumed(0) + 1;
	if (!TestTrue(TEXT("Router accepts the AI ground order"), M.Router->Submit(0, *Order) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	TestEqual(TEXT("Fire spent no elements"), M.Civ->Elements.Energy(0), 0);
	TestEqual(TEXT("26 seconds of cooldown"), M.Civ->Elements.Cooldown(CasterId), 520);
	const auto Burning = Snapshot();
	TestTrue(TEXT("Visible five-metre fire zone"), Burning.Surfaces.ContainsByPredicate([&](const auto& Zone)
	{
		return Zone.Effect == TEXT("ARC_A08") && Zone.Layer == 0 && Zone.Radius == 500 && Zone.Center == Point;
	}));
	TestFalse(TEXT("No immediate recast"), Choose(Burning).IsSet());

	// Advance only the field and combat clocks. Pending move orders suppress ordinary weapon fire.
	FRealmOrder Move;
	Move.Kind = ERealmOrderKind::Move;
	Move.UnitIds = {CasterId, Scout->Id};
	Move.Sequence = M.Router->LastConsumed(0) + 1;
	Move.Destination = Point - FVector(6000,0,0);
	if (!TestTrue(TEXT("Hold basic fire"), M.Router->Submit(0, Move) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	const int32 Initial = Core->GetHealth();
	for (int32 Step = 1; Step <= 140; ++Step)
	{
		M.Civ->AdvanceOneStep();
		M.Lines->AdvanceOneStep();
		M.Combat->ResolveStep(M.State->Step() + 1);
		if (Step == 19 || Step % 20 == 0)
		{
			TestEqual(FString::Printf(TEXT("Fire damage at step %d"), Step), Initial - Core->GetHealth(),
				25 * FMath::Min(Step / 20, 6));
		}
	}
	TestTrue(TEXT("Fire expired"), M.Civ->Elements.Zones().IsEmpty());
	TestEqual(TEXT("Cooldown continues after the final tick"), M.Civ->Elements.Cooldown(CasterId), 380);
	return true;
}

#endif
