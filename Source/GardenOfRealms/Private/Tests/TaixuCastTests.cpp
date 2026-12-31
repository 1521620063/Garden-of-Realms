#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuCastTest, "GardenOfRealms.Art.TaixuCast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuCastTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("TAI"), TEXT("NGT"));
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Data->GetCatalog().FindUnit(Type)->Health);
		return Unit;
	};
	uint32 Sequence = 0;
	for (int32 I = 3; I <= 5; ++I)
	{
		const FVector Origin((I - 4) * 4500., -8000., 0.);
		const FName Code(*FString::Printf(TEXT("TAI_U0%d"), I));
		auto* Source = Spawn(0, Code, Origin);
		auto* Target = Spawn(1, I == 5 ? TEXT("FED_U10") : TEXT("FED_U06"),
			Origin + FVector(0.,600.,I == 5 ? 1200. : 0.));
		const uint32 Id = Source->GetEntityId();
		Fog->Advance();
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Id};
		Order.Sequence = ++Sequence;
		Order.DefinitionId = FName(*FString::Printf(TEXT("TAI_A0%d"), I));
		Order.Destination = I == 3 ? Origin : FVector::ZeroVector;
		TestTrue(TEXT("Invalid direction or missing target rejected"), M.Router->Submit(0, Order) != ERealmOrderResult::Accepted);
		TestEqual(TEXT("Rejected order produces no cue"), M.Combat->VisibleCastHeading(Id, 0), uint16(0));
		Order.Sequence = ++Sequence;
		if (I == 3)
		{
			Order.Destination = Target->GetActorLocation();
		}
		else
		{
			Order.TargetEntityId = Target->GetEntityId();
		}
		TestTrue(Code.ToString() + TEXT(" cast accepted"), M.Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		TestEqual(Code.ToString() + TEXT(" owner angle"), M.Combat->VisibleCastHeading(Id, 0), uint16(9001));
		TestEqual(Code.ToString() + TEXT(" witness angle"), M.Combat->VisibleCastHeading(Id, 1), uint16(9001));
		Spawn(2, TEXT("NGT_U02"), Origin + FVector(100.,0.,0.));
		Fog->Advance();
		TestTrue(TEXT("Late observer sees caster"), Fog->CanObserve(2, Id));
		TestEqual(TEXT("Late observer cannot replay cast"), M.Combat->VisibleCastHeading(Id, 2), uint16(0));
		const auto View = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
		const auto* Row = View.Entities.FindByPredicate([Id](const auto& E) { return E.Id == Id; });
		TestTrue(TEXT("Visible caster keeps cooldown private"), Row && Row->AbilityCooldown == 0);
		if (I == 5)
		{
			TestTrue(TEXT("Thunder leaves slowed target airborne"), Target->AirSlowPercent() == 40
				&& Target->GetActorLocation().Z == 1200.);
		}
		for (int32 Step = 0; Step < 6; ++Step)
		{
			M.Civ->AdvanceOneStep();
			M.Combat->ResolveStep(M.State->Step() + 1);
		}
		TestEqual(TEXT("Cue expires"), M.Combat->VisibleCastHeading(Id, 0), uint16(0));
	}
	return true;
}

#endif
