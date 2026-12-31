#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmTaixuInfantryVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmShadeRig, "GardenOfRealms.Art.ShadeRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmShadeRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	const FVector Start(0., -8000., 0.);
	auto* Shade = Match.World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
	const uint32 Id = Shade->Initialize(0, TEXT("TAI_U12"));
	Shade->SetMaxHealth(247);
	FRealmBlockout::Dress(Shade, Data);
	auto* Enemy = Match.World->SpawnActor<ARealmUnit>(Start + FVector(0., 840., 0.), FRotator::ZeroRotator);
	const uint32 Target = Enemy->Initialize(1, TEXT("FED_U01"));
	Enemy->SetMaxHealth(500);
	auto* Fog = Match.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	TestTrue(TEXT("Initially in sight"), Fog->CanObserve(1, Id));
	FRealmOrder Skill;
	Skill.Kind = ERealmOrderKind::Ability;
	Skill.Sequence = 1;
	Skill.UnitIds = {Id};
	Skill.DefinitionId = TEXT("TAI_A12");
	TestTrue(TEXT("Concealment accepted"), Match.Router->Submit(0, Skill) == ERealmOrderResult::Accepted);
	Fog->RefreshCurrent();
	TestTrue(TEXT("Only owner sees hidden swords"), Fog->CanObserve(0, Id) && !Fog->CanObserve(1, Id));
	TestEqual(TEXT("Ten seconds"), int32(Match.Civ->Abilities.ReconSteps(Id)), 200);
	const auto Hidden = FRealmSeatView::Build(1, *Match.Harvest, *Match.Lines);
	TestFalse(TEXT("No enemy view of concealed unit"), Hidden.Entities.ContainsByPredicate([Id](const auto& Row) { return Row.Id == Id; }));
	FRealmOrder Attack;
	Attack.Kind = ERealmOrderKind::Attack;
	Attack.Sequence = 2;
	Attack.UnitIds = {Id};
	Attack.TargetEntityId = Target;
	TestTrue(TEXT("Target assigned"), Match.Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
	Match.Combat->ResolveStep(Match.State->Step() + 1);
	Fog->RefreshCurrent();
	TestTrue(TEXT("Opening shot reveals unit"), !Match.Civ->Abilities.ReconSteps(Id) && Fog->CanObserve(1, Id)
		&& Enemy->GetHealth() < 500);
	auto Parts = [Shade](FName Tag) { return Shade->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Twin blades and short cape"), Parts(TEXT("TaixuBlade")).Num() == 2
		&& Parts(TEXT("TaixuCape")).Num() == 1 && Parts(TEXT("TaixuPalm")).Num() == 1
		&& Parts(TEXT("TaixuPalmFar")).Num() == 1 && Parts(TEXT("TaixuBody")).Num() == 1))
	{
		return false;
	}
	auto Part = [&](FName Tag, int32 Index = 0)
	{
		return CastChecked<UStaticMeshComponent>(Parts(Tag)[Index]);
	};
	auto* Rig = Shade->FindComponentByClass<URealmTaixuInfantryVisual>();
	if (!TestNotNull(TEXT("Shared infantry rig"), Rig))
	{
		return false;
	}
	for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Shade))
	{
		TestTrue(TEXT("No blocking geometry"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetNumLODs() == 3);
	}
	auto* Body = Part(TEXT("TaixuBody"));
	auto* Cape = Part(TEXT("TaixuCape"));
	auto* Right = Part(TEXT("TaixuBlade"));
	auto* Left = Part(TEXT("TaixuBlade"), 1);
	auto Held = [&]()
	{
		return Right->GetComponentLocation().Equals(Part(TEXT("TaixuPalm"))->GetSocketLocation(TEXT("Hand_R")), .3)
			&& Left->GetComponentLocation().Equals(Part(TEXT("TaixuPalmFar"))->GetSocketLocation(TEXT("Hand_L")), .3);
	};
	Rig->Present(.05f, 0, 0, 247);
	TestTrue(TEXT("Both hands grip blades"), Held());
	auto* Cloth = Cape->GetMaterial(0);
	Rig->SetShadeConcealed(true);
	Rig->Present(.4f, 0, 0, 247);
	TestTrue(TEXT("Detected outline, no sword shadow"), Cape->GetMaterial(0) != Cloth && !Right->CastShadow
		&& !Left->CastShadow && Held());
	Rig->SetShadeConcealed(false);
	TestTrue(TEXT("Normal cloth returns"), Cape->GetMaterial(0) == Cloth && Right->CastShadow);
	Shade->AddActorWorldOffset({0.,70.,0.});
	Rig->Present(.05f, 0, 0, 247);
	TestTrue(TEXT("Crouched run"), Rig->GetForwardVector().Y > .99 && Body->GetRelativeRotation().Pitch < -16.
		&& FMath::Abs(Cape->GetRelativeRotation().Pitch) > 8. && Held());
	for (auto* Sword : {Right, Left})
	{
		const FVector Tip = Body->GetComponentTransform().InverseTransformPosition(Sword->GetSocketLocation(TEXT("SwordTip")));
		TestTrue(TEXT("Blade tip drawn inside shoulder line"), FMath::Abs(Tip.Y) <= 32.);
	}
	Rig->Present(.5f, 0, 0, 247);
	Rig->Present(.01f, Target, 0, 247);
	Rig->Present(.19f, Target, 0, 247);
	TestTrue(TEXT("First blade out, second held"), Right->GetComponentLocation().Y > Start.Y + 220.
		&& Left->GetComponentLocation().Y < Start.Y + 161.);
	Rig->Present(.18f, 0, 0, 247);
	TestTrue(TEXT("Second throw follows"), Left->GetComponentLocation().Y > Start.Y + 220.);
	Rig->Present(.84f, 0, 0, 191);
	TestTrue(TEXT("Rearmed and hurt"), Held() && Body->GetRelativeRotation().Roll > 9.);
	Shade->SetActorHiddenInGame(true);
	Rig->Wreck();
	TestTrue(TEXT("No hidden remnant"), Rig->IsVisible());
	Shade->SetActorHiddenInGame(false);
	Rig->Wreck();
	TestFalse(TEXT("Visible loss"), Rig->IsVisible());
	return true;
}

#endif
