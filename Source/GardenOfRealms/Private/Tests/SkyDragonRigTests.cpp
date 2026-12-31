#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmSkyDragonVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSkyDragonRig, "GardenOfRealms.Art.SkyDragonRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSkyDragonRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"), TEXT("NGT"));
	const FVector Start(0.,-8000.,1200.);
	auto* Dragon = Match.World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
	const uint32 Id = Dragon->Initialize(0, TEXT("TAI_U15"));
	Dragon->SetMaxHealth(3335);
	FRealmBlockout::Dress(Dragon, Data);
	auto* Fog = Match.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Observer = [&](uint8 Seat)
	{
		auto* Unit = Match.World->SpawnActor<ARealmUnit>(Start + FVector(0.,600.,-1200.), FRotator::ZeroRotator);
		Unit->Initialize(Seat, Seat == 1 ? TEXT("FED_U01") : TEXT("NGT_U01"));
		Unit->SetMaxHealth(500);
		Fog->Advance();
		return Unit;
	};
	auto* Victim = Observer(1);
	FRealmOrder Skill;
	Skill.Kind = ERealmOrderKind::Ability;
	Skill.UnitIds = {Id};
	Skill.DefinitionId = TEXT("TAI_A15");
	Skill.Sequence = 1;
	Skill.Destination = FVector(0.,-8000.,0.);
	TestTrue(TEXT("Reject empty direction"), Match.Router->Submit(0, Skill) != ERealmOrderResult::Accepted);
	TestEqual(TEXT("No rejected breath"), Match.Combat->VisibleCastHeading(Id, 0), uint16(0));
	Skill.Sequence = 2;
	Skill.Destination = Victim->GetActorLocation();
	TestTrue(TEXT("Fire due north"), Match.Router->Submit(0, Skill) == ERealmOrderResult::Accepted);
	TestEqual(TEXT("Owner gets breath heading"), Match.Combat->VisibleCastHeading(Id, 0), uint16(9001));
	TestEqual(TEXT("Witness gets breath heading"), Match.Combat->VisibleCastHeading(Id, 1), uint16(9001));
	// Isolate the scheduled impact from the automatic shot on the same step.
	Dragon->Stun(12);
	Observer(2);
	TestTrue(TEXT("Third seat arrives after launch"), Fog->CanObserve(2, Id));
	TestEqual(TEXT("Late observers cannot replay breath"), Match.Combat->VisibleCastHeading(Id, 2), uint16(0));
	for (int32 Step = 0; Step < 6; ++Step)
	{
		Match.Civ->AdvanceOneStep();
		Match.Combat->ResolveStep(Match.State->Step() + 1);
	}
	TestEqual(TEXT("Breath expires"), Match.Combat->VisibleCastHeading(Id, 0), uint16(0));
	TestEqual(TEXT("Single cloud impact"), Victim->GetHealth(), 260);
	TestEqual(TEXT("Cloud expires in 94 steps"), int32(Victim->CloudSteps()), 94);
	TestTrue(TEXT("Cloud slow"), FMath::IsNearlyEqual(Match.Civ->MovementRate(*Victim), .8));
	auto Parts = [Dragon](FName Tag) { return Dragon->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Nine vertebrae and articulated head"), Parts(TEXT("DragonSpine")).Num() == 9
		&& Parts(TEXT("DragonHead")).Num() == 1 && Parts(TEXT("DragonJaw")).Num() == 1
		&& Parts(TEXT("DragonHorn")).Num() == 2 && Parts(TEXT("DragonWhisker")).Num() == 2
		&& Parts(TEXT("DragonCloud")).Num() == 7))
	{
		return false;
	}
	auto* Rig = Dragon->FindComponentByClass<URealmSkyDragonVisual>();
	if (!TestNotNull(TEXT("Dragon rig"), Rig))
	{
		return false;
	}
	auto Part = [&](FName Tag, int32 I = 0) { return CastChecked<UStaticMeshComponent>(Parts(Tag)[I]); };
	auto* Head = Part(TEXT("DragonHead"));
	auto* Jaw = Part(TEXT("DragonJaw"));
	auto* Tail = Part(TEXT("DragonSpine"), 8);
	auto* Beard = Part(TEXT("DragonWhisker"));
	auto CountMist = [&]()
	{
		int32 Count = 0;
		for (auto* PartComponent : Parts(TEXT("DragonCloud")))
		{
			Count += CastChecked<UStaticMeshComponent>(PartComponent)->IsVisible();
		}
		return Count;
	};
	for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Dragon))
	{
		TestTrue(TEXT("Nonblocking three-LOD parts"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetNumLODs() == 3);
	}
	const int32 Slot = Head->GetStaticMesh()->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Team inlay"), Slot >= 0 && Head->GetMaterial(Slot) != Head->GetStaticMesh()->GetMaterial(Slot));
	Rig->Present(.05f,3335,0,0);
	const auto Rest = Beard->GetRelativeRotation();
	Dragon->AddActorWorldOffset({0.,42.,0.});
	Rig->Present(.15f,3335,0,0);
	TestTrue(TEXT("Head leads, tail lags"), Head->GetForwardVector().Y > .7
		&& FMath::Abs(Tail->GetForwardVector().Y) < .28 && !Rest.Equals(Beard->GetRelativeRotation(), .1));
	for (int32 Frame = 0; Frame < 100; ++Frame)
	{
		Rig->Present(.02f,3335,0,0);
	}
	TestTrue(TEXT("Tail follows"), Tail->GetForwardVector().Y > .95);
	for (int32 I = 0; I < 8; ++I)
	{
		const auto* Link = Part(TEXT("DragonSpine"), I);
		const FName Joint(*FString::Printf(TEXT("Next%d"), I));
		TestTrue(TEXT("Unbroken spine"), Link->GetSocketLocation(Joint).Equals(
			Part(TEXT("DragonSpine"), I + 1)->GetComponentLocation(), .25));
	}
	Rig->Present(.01f,3335,0,9001);
	Rig->Present(.16f,3335,0,9001);
	TestTrue(TEXT("Wind up"), Head->GetRelativeRotation().Pitch > 10. && CountMist() == 0);
	Rig->Present(.31f,3335,0,0);
	TestTrue(TEXT("Open jaw and seven-ray fan"), Jaw->GetRelativeRotation().Pitch < -24. && CountMist() == 7
		&& Head->GetRelativeRotation().Pitch < -31.);
	Rig->Present(.405f,3335,0,0);
	const FVector Left = Part(TEXT("DragonCloud"),0)->GetComponentLocation() - Dragon->GetActorLocation();
	const FVector Right = Part(TEXT("DragonCloud"),6)->GetComponentLocation() - Dragon->GetActorLocation();
	TestTrue(TEXT("Cloud front reaches both 45 degree boundaries"), Left.X > 1080. && Right.X < -1080.
		&& FMath::Abs(Left.X - Left.Y) < 65. && FMath::Abs(Right.X + Right.Y) < 65.);
	Rig->Present(.335f,3335,0,0);
	TestTrue(TEXT("Fan clears"), CountMist() == 0 && FMath::Abs(Jaw->GetRelativeRotation().Pitch) < .1);
	Rig->Present(.01f,3335,Victim->GetEntityId(),0);
	Rig->Present(.22f,3335,0,0);
	TestTrue(TEXT("One cloud dives to ground"), CountMist() == 1 && Head->GetRelativeRotation().Pitch < -28.);
	Rig->Present(.8f,3135,0,0);
	TestTrue(TEXT("Recoil"), Head->GetRelativeRotation().Roll > 18. && CountMist() == 0);
	Dragon->SetActorHiddenInGame(true);
	Rig->Wreck();
	TestTrue(TEXT("Hidden deaths leave no shell"), Rig->IsVisible());
	Dragon->SetActorHiddenInGame(false);
	Rig->Wreck();
	TestFalse(TEXT("Visible wreck takes over"), Rig->IsVisible());
	return true;
}

#endif
