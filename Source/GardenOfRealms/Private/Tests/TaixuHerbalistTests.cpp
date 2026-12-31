#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmTaixuInfantryVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHerbalistTest, "GardenOfRealms.Art.TaixuHerbalistRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmHerbalistTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("TAI"), TEXT("NGT"));
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	const FVector Start(0., -8000., 0.);
	auto Spawn = [&](uint8 Seat, FName Type, double Y)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(Start + FVector(0.,Y,0.), FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Data->GetCatalog().FindUnit(Type)->Health);
		return Unit;
	};
	auto* Herb = Spawn(0, TEXT("TAI_U09"), 0.);
	auto* Patient = Spawn(0, TEXT("TAI_U06"), 800.);
	auto* Witness = Spawn(1, TEXT("FED_U01"), 350.);
	auto* Late = Spawn(2, TEXT("NGT_U01"), -1050.);
	const uint32 Id = Herb->GetEntityId();
	const uint32 Recipient = Patient->GetEntityId();
	FRealmBlockout::Dress(Herb, Data);
	Fog->Advance();
	auto View = [&](uint8 Seat)
	{
		const auto Frame = FRealmSeatView::Build(Seat, *M.Harvest, *M.Lines);
		const auto* Caster = Frame.Entities.FindByPredicate([Id](const auto& Row) { return Row.Id == Id; });
		if (!Caster)
		{
			AddError(TEXT("Caster should be visible"));
			return uint32(0);
		}
		TestTrue(TEXT("Private cooldown and no attack marker"), (Seat == 0 || !Caster->AbilityCooldown)
			&& Caster->ShotTargets.IsEmpty());
		return Caster->PillTarget;
	};
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Ability;
	Order.UnitIds = {Id};
	Order.TargetEntityId = Recipient;
	Order.DefinitionId = TEXT("TAI_A09");
	Order.Sequence = 1;
	TestTrue(TEXT("Full health rejected"), M.Router->Submit(0, Order) == ERealmOrderResult::InvalidTarget);
	TestEqual(TEXT("No cue for rejection"), View(0), 0u);
	Patient->ApplyDamagePoints(200);
	const int32 Hurt = Patient->GetHealth();
	TestTrue(TEXT("Only caster initially visible to third seat"), Fog->CanObserve(2, Id) && !Fog->CanObserve(2, Recipient));
	++Order.Sequence;
	TestTrue(TEXT("Medicine accepted"), M.Router->Submit(0, Order) == ERealmOrderResult::Accepted);
	TestEqual(TEXT("Instant healing"), Patient->GetHealth(), Hurt + 160);
	TestEqual(TEXT("Owner sees recipient"), View(0), Recipient);
	TestEqual(TEXT("Witness sees recipient"), View(1), Recipient);
	TestEqual(TEXT("No hidden target"), View(2), 0u);
	Late->SetActorLocation(Start + FVector(200.,0.,0.));
	Witness->SetActorLocation(Start + FVector(0.,-1050.,0.));
	Fog->Advance();
	TestTrue(TEXT("Patients enter and leave sight"), Fog->CanObserve(2, Recipient) && !Fog->CanObserve(1, Recipient));
	TestEqual(TEXT("No late reveal"), View(2), 0u);
	TestEqual(TEXT("No tracking"), View(1), 0u);
	for (int32 I = 0; I < 6; ++I)
	{
		M.Civ->AdvanceOneStep();
	}
	TestEqual(TEXT("Brief cue expires"), View(0), 0u);
	auto* Rig = Herb->FindComponentByClass<URealmTaixuInfantryVisual>();
	if (!TestNotNull(TEXT("Moving herbalist"), Rig))
	{
		return false;
	}
	auto Part = [Herb](FName Tag)
	{
		auto Parts = Herb->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Bottle = Part(TEXT("TaixuGourd"));
	auto* Cork = Part(TEXT("TaixuStopper"));
	auto* Pill = Part(TEXT("TaixuPill"));
	auto* Bag = Part(TEXT("TaixuBag"));
	if (!TestTrue(TEXT("Four medicine parts"), Bottle && Cork && Pill && Bag))
	{
		return false;
	}
	Rig->Present(.05f, 0, 0, 293);
	const auto Listen = Bottle->GetRelativeRotation();
	Rig->Present(.18f, 0, 0, 293);
	TestTrue(TEXT("Shakes a sealed gourd"), !Listen.Equals(Bottle->GetRelativeRotation(), 1.)
		&& Cork->GetComponentLocation().Equals(Bottle->GetSocketLocation(TEXT("Flask")), .1) && !Pill->IsVisible());
	Herb->AddActorWorldOffset({0., 54., 0.});
	Rig->Present(.04f, 0, 0, 293);
	TestTrue(TEXT("Running with bag"), FMath::Abs(Bag->GetRelativeRotation().Pitch) > 3.);
	Rig->Present(.01f, Recipient, 0, 293);
	Rig->Present(.16f, Recipient, 0, 293);
	TestTrue(TEXT("Uncork once"), FVector::Dist(Cork->GetComponentLocation(), Bottle->GetSocketLocation(TEXT("Flask"))) > 15.);
	Rig->Present(.21f, 0, 0, 293);
	TestTrue(TEXT("Dispense one pill"), Bottle->GetUpVector().Z < 0. && Pill->IsVisible());
	Rig->Present(.3f, 0, 0, 293);
	TestTrue(TEXT("Fly to patient"), Pill->IsVisible() && Pill->GetComponentLocation().Y > Start.Y + 265.);
	Rig->Present(.65f, 0, 0, 238);
	TestTrue(TEXT("Reseal and recoil"), !Pill->IsVisible() && Part(TEXT("TaixuBody"))->GetRelativeRotation().Roll > 10.
		&& Cork->GetComponentLocation().Equals(Bottle->GetSocketLocation(TEXT("Flask")), .1));
	Herb->SetActorHiddenInGame(true);
	Rig->Wreck();
	TestTrue(TEXT("Hidden death suppressed"), Rig->IsVisible());
	Herb->SetActorHiddenInGame(false);
	Rig->Wreck();
	TestFalse(TEXT("Visible death releases gourd"), Rig->IsVisible());
	return true;
}

#endif
