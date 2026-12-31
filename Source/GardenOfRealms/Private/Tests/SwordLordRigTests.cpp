#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmTaixuInfantryVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordLordRig, "GardenOfRealms.Art.SwordLordRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSwordLordRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"), TEXT("NGT"));
	const FVector Center(0.,-8000.,0.);
	auto* Lord = Match.World->SpawnActor<ARealmUnit>(Center, FRotator::ZeroRotator);
	const uint32 Id = Lord->Initialize(0, TEXT("TAI_U14"));
	Lord->SetMaxHealth(1472);
	FRealmBlockout::Dress(Lord, Data);
	auto* Enemy = Match.World->SpawnActor<ARealmUnit>(Center + FVector(0.,960.,0.), FRotator::ZeroRotator);
	const uint32 Victim = Enemy->Initialize(1, TEXT("FED_U01"));
	Enemy->SetMaxHealth(8000);
	auto* Fog = Match.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	TestTrue(TEXT("Witness in scout range"), Fog->CanObserve(1, Id));
	FRealmOrder Order;
	Order.Sequence = 1;
	Order.UnitIds = {Id};
	Order.DefinitionId = TEXT("TAI_A14");
	Order.Kind = ERealmOrderKind::Ability;
	TestTrue(TEXT("Ascend"), Match.Router->Submit(0,Order) == ERealmOrderResult::Accepted);
	TestEqual(TEXT("Eight seconds"), int32(Lord->MobileSteps()), 160);
	TestEqual(TEXT("Forty two seconds cooldown"), Lord->MobileCooldown(), 840);
	TestTrue(TEXT("Increased speed"), FMath::IsNearlyEqual(Match.Civ->MovementRate(*Lord), 1.15, .0001));
	const auto Witness = FRealmSeatView::Build(1, *Match.Harvest, *Match.Lines);
	const auto* Seen = Witness.Entities.FindByPredicate([Id](const auto& Row) { return Row.Id == Id; });
	TestTrue(TEXT("Visible state with private cooldown"), Seen && Seen->MobileSteps == 160 && !Seen->AbilityCooldown);
	const auto Hidden = FRealmSeatView::Build(2, *Match.Harvest, *Match.Lines);
	TestFalse(TEXT("No hidden sword"), Hidden.Entities.ContainsByPredicate([Id](const auto& Row) { return Row.Id == Id; }));
	auto Parts = [Lord](FName Tag) { return Lord->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	auto* Rig = Lord->FindComponentByClass<URealmTaixuInfantryVisual>();
	if (!TestTrue(TEXT("Greatsword, mantle and twin wings"), Rig && Parts(TEXT("TaixuGreatBlade")).Num() == 1
		&& Parts(TEXT("TaixuWing")).Num() == 2 && Parts(TEXT("TaixuMantle")).Num() == 1))
	{
		return false;
	}
	auto Part = [&](FName Tag, int32 Index = 0) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[Index]); };
	auto* Sword = Part(TEXT("TaixuGreatBlade"));
	auto* Robe = Part(TEXT("TaixuMantle"));
	auto* Body = Part(TEXT("TaixuBody"));
	const int32 Slot = Body->GetStaticMesh()->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Team trim"), Slot >= 0 && Body->GetMaterial(Slot) != Body->GetStaticMesh()->GetMaterial(Slot));
	for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Lord))
	{
		TestTrue(TEXT("Nonblocking"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetNumLODs() == 3);
	}
	auto Span = [&]()
	{
		return FVector::Dist(Part(TEXT("TaixuWing"))->GetSocketLocation(TEXT("WingTip")),
			Part(TEXT("TaixuWing"),1)->GetSocketLocation(TEXT("WingTip")));
	};
	Rig->Present(.35f,0,0,1472);
	TestTrue(TEXT("Wings spread"), Span() > 430.);
	TestTrue(TEXT("Sword hovers behind the shoulders"), Sword->GetRelativeLocation().X < -100.
		&& Sword->GetSocketLocation(TEXT("SwordTip")).Z > 20.);
	Lord->AddActorWorldOffset({0.,65.,0.});
	Rig->Present(.17f,0,0,1472);
	Rig->Present(.03f,0,0,1472);
	TestTrue(TEXT("Mantle trails after stopping"), Rig->GetForwardVector().Y > .99
		&& FMath::Abs(Robe->GetRelativeRotation().Pitch) > 8.);
	Rig->Present(.95f,0,0,1472);
	Rig->Present(.01f,Victim,0,1472);
	Rig->Present(.32f,0,0,1472);
	TestTrue(TEXT("Sword reaches witnessed point"), FVector::Dist(Sword->GetSocketLocation(TEXT("SwordTip")),
		Enemy->GetActorLocation() + FVector(0.,0.,110.)) < 70.);
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Hand = Part(I ? TEXT("TaixuPalmFar") : TEXT("TaixuPalm"));
		TestTrue(TEXT("Both hands extend"), Hand->GetSocketLocation(I ? TEXT("Hand_L") : TEXT("Hand_R")).Y
			> Lord->GetActorLocation().Y + 75.);
	}
	for (int32 Step = 1; Step <= 160; ++Step)
	{
		Match.Civ->AdvanceOneStep();
		Match.Combat->ResolveStep(Match.State->Step() + 1);
		if (Step == 159)
		{
			Rig->Present(.9f,0,0,1472);
			TestTrue(TEXT("Still open on last live step"), Lord->MobileSteps() == 1 && Span() > 430.);
		}
	}
	Rig->Present(.55f,0,0,1272);
	TestTrue(TEXT("Wing return and recoil"), !Lord->MobileSteps() && Lord->MobileCooldown() == 680 && Span() < 110.
		&& Body->GetRelativeRotation().Roll > 10. && Sword->GetRelativeLocation().X < -100.);
	TestEqual(TEXT("Speed restored"), Match.Civ->MovementRate(*Lord), 1.);
	Lord->SetActorHiddenInGame(true);
	Rig->Wreck();
	TestTrue(TEXT("No hidden remnant"), Rig->IsVisible());
	Lord->SetActorHiddenInGame(false);
	Rig->Wreck();
	TestFalse(TEXT("Visible loss"), Rig->IsVisible());
	return true;
}

#endif
