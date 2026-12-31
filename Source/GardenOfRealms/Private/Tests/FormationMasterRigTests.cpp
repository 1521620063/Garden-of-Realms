#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmTaixuInfantryVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFormationMasterRig, "GardenOfRealms.Art.FormationMasterRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmFormationMasterRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"), TEXT("NGT"));
	const FVector Center(0.,-8000.,0.);
	auto Spawn = [&](uint8 Seat, FName Kind, double Y)
	{
		auto* Unit = Match.World->SpawnActor<ARealmUnit>(Center + FVector(0.,Y,0.), FRotator::ZeroRotator);
		Unit->Initialize(Seat, Kind);
		Unit->SetMaxHealth(500);
		return Unit;
	};
	auto* Master = Spawn(0, TEXT("TAI_U13"), 0.);
	FRealmBlockout::Dress(Master, Data);
	const auto Id = Master->GetEntityId();
	auto* Enemy = Spawn(1, TEXT("FED_U01"), 735.);
	auto* Outside = Spawn(1, TEXT("FED_U01"), 830.);
	auto* Fog = Match.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Ability;
	auto Issue = [&](uint32 Source, FName Ability)
	{
		++Order.Sequence;
		Order.UnitIds = {Source};
		Order.DefinitionId = Ability;
		return Match.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	TestFalse(TEXT("No storm without formation"), Issue(Id, TEXT("TAI_A13")));
	TestFalse(TEXT("No false cast"), Match.Combat->VisibleCastHeading(Id, 0) != 0);
	const auto Anchor = Match.Building(TEXT("_B04"), Center - FVector(0.,600.,0.));
	for (const TCHAR* Kind : {TEXT("TAI_U03"), TEXT("TAI_U04"), TEXT("TAI_U05")})
	{
		Spawn(0, Kind, -435.)->Stun(20);
	}
	Fog->Advance();
	TestTrue(TEXT("Sword formation"), Issue(Anchor, TEXT("TAI_A16")));
	TestTrue(TEXT("Storm"), Issue(Id, TEXT("TAI_A13")));
	TestTrue(TEXT("Only witnesses see the cast"), Match.Combat->VisibleCastHeading(Id, 0)
		&& Match.Combat->VisibleCastHeading(Id, 1) && !Match.Combat->VisibleCastHeading(Id, 2));
	Master->Stun(20);
	Spawn(2, TEXT("NGT_U01"), 626.);
	Fog->Advance();
	TestTrue(TEXT("Late arrival cannot replay"), Fog->CanObserve(2, Id) && !Match.Combat->VisibleCastHeading(Id, 2));
	for (int32 I = 0; I < 6; ++I)
	{
		Match.Civ->AdvanceOneStep();
		Match.Combat->ResolveStep(Match.State->Step() + 1);
	}
	TestEqual(TEXT("Single storm impact"), Enemy->GetHealth(), 290);
	TestEqual(TEXT("Outside eight metres"), Outside->GetHealth(), 500);
	TestTrue(TEXT("Cue expires independently of formation"), !Match.Combat->VisibleCastHeading(Id, 0)
		&& Match.Civ->Cultivation.InSwordFormation(Id));
	auto Parts = [Master](FName Tag) { return Master->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	auto* Rig = Master->FindComponentByClass<URealmTaixuInfantryVisual>();
	if (!TestTrue(TEXT("Eight sectors and two flowing sleeves"), Rig && Parts(TEXT("TaixuPetal")).Num() == 8
		&& Parts(TEXT("TaixuJewel")).Num() == 1 && Parts(TEXT("TaixuCuff")).Num() == 1
		&& Parts(TEXT("TaixuCuffFar")).Num() == 1))
	{
		return false;
	}
	auto Part = [&](FName Tag) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[0]); };
	auto* Jewel = Part(TEXT("TaixuJewel"));
	auto* Body = Part(TEXT("TaixuBody"));
	const int32 Slot = Body->GetStaticMesh()->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Team trim"), Slot >= 0 && Body->GetMaterial(Slot) != Body->GetStaticMesh()->GetMaterial(Slot));
	for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Master))
	{
		TestTrue(TEXT("Nonblocking rig"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetNumLODs() == 3);
	}
	Rig->Present(.1f, 0, 0, 420);
	const auto First = Jewel->GetRelativeRotation().Yaw;
	Rig->Present(.3f, 0, 0, 420);
	TestTrue(TEXT("Rotates over both hands"), FMath::Abs(Jewel->GetRelativeRotation().Yaw - First) > 6.);
	Master->AddActorWorldOffset({0.,52.,0.});
	Rig->Present(.07f, 0, 0, 420);
	TestTrue(TEXT("Level in motion with streaming cuffs"), Rig->GetForwardVector().Y > .99
		&& Jewel->GetUpVector().Z > .998 && FMath::Abs(Part(TEXT("TaixuCuff"))->GetRelativeRotation().Pitch) > 16.);
	Rig->Present(.75f, 0, 0, 420);
	Rig->Present(.01f, Enemy->GetEntityId(), 0, 420);
	Rig->Present(.26f, 0, 0, 420);
	TestTrue(TEXT("Disk points toward target"), Jewel->GetUpVector().Y > .92);
	Rig->Present(1.f, 0, 0, 420);
	Rig->Present(.01f, 0, 1, 420);
	Rig->Present(.37f, 0, 1, 420);
	const FVector Right = Part(TEXT("TaixuPalm"))->GetSocketLocation(TEXT("Hand_R"));
	const FVector Left = Part(TEXT("TaixuPalmFar"))->GetSocketLocation(TEXT("Hand_L"));
	TestTrue(TEXT("Storm raises disk and joins hands without changing facing"), Rig->GetForwardVector().Y > .99
		&& Jewel->GetComponentLocation().Z > 285. && FVector::Dist(Right, Left) < 21.);
	Rig->Present(1.3f, 0, 0, 357);
	TestTrue(TEXT("Recoil with plate lowered"), Jewel->GetComponentLocation().Z < 170. && Body->GetRelativeRotation().Roll > 12.);
	Master->SetActorHiddenInGame(true);
	Rig->Wreck();
	TestTrue(TEXT("Hidden deaths leave no fragments"), Rig->IsVisible());
	Master->SetActorHiddenInGame(false);
	Rig->Wreck();
	TestFalse(TEXT("Visible loss replaces rig"), Rig->IsVisible());
	return true;
}

#endif
