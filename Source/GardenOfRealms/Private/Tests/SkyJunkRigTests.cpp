#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmSkyJunkVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSkyJunkRig, "GardenOfRealms.Art.SkyJunkRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSkyJunkRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"), TEXT("NGT"));
	const FVector Start(0.,-8000.,1200.);
	auto* Junk = Match.World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
	const uint32 Id = Junk->Initialize(0, TEXT("TAI_U11"));
	Junk->SetMaxHealth(471);
	FRealmBlockout::Dress(Junk, Data);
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
	Skill.DefinitionId = TEXT("TAI_A11");
	Skill.Sequence = 1;
	Skill.Destination = FVector(0.,-8000.,0.);
	TestTrue(TEXT("Reject empty direction"), Match.Router->Submit(0, Skill) != ERealmOrderResult::Accepted);
	TestEqual(TEXT("No rejected volley"), Match.Combat->VisibleCastHeading(Id, 0), uint16(0));
	Skill.Sequence = 2;
	Skill.Destination = Victim->GetActorLocation();
	TestTrue(TEXT("Fire due north"), Match.Router->Submit(0, Skill) == ERealmOrderResult::Accepted);
	TestEqual(TEXT("Owner gets bow heading"), Match.Combat->VisibleCastHeading(Id, 0), uint16(9001));
	TestEqual(TEXT("Witness gets bow heading"), Match.Combat->VisibleCastHeading(Id, 1), uint16(9001));
	// Isolate the scheduled impact from the automatic broadside on the same step.
	Junk->Stun(12);
	Observer(2);
	TestTrue(TEXT("Third seat arrives after launch"), Fog->CanObserve(2, Id));
	TestEqual(TEXT("Late observers cannot replay volley"), Match.Combat->VisibleCastHeading(Id, 2), uint16(0));
	for (int32 Step = 0; Step < 6; ++Step)
	{
		Match.Civ->AdvanceOneStep();
		Match.Combat->ResolveStep(Match.State->Step() + 1);
	}
	TestEqual(TEXT("Volley expires"), Match.Combat->VisibleCastHeading(Id, 0), uint16(0));
	TestEqual(TEXT("Single ground impact"), Victim->GetHealth(), 360);
	auto Parts = [Junk](FName Tag) { return Junk->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Junk assembly"), Parts(TEXT("JunkHull")).Num() == 1 && Parts(TEXT("JunkSail")).Num() == 1
		&& Parts(TEXT("JunkTop")).Num() == 1 && Parts(TEXT("JunkPennant")).Num() == 1
		&& Parts(TEXT("JunkRudder")).Num() == 1 && Parts(TEXT("JunkLid")).Num() == 3
		&& Parts(TEXT("JunkBow")).Num() == 3 && Parts(TEXT("JunkSide")).Num() == 2))
	{
		return false;
	}
	auto* Rig = Junk->FindComponentByClass<URealmSkyJunkVisual>();
	if (!TestNotNull(TEXT("Sky junk rig"), Rig))
	{
		return false;
	}
	auto Part = [&](FName Tag, int32 Index = 0)
	{
		return CastChecked<UStaticMeshComponent>(Parts(Tag)[Index]);
	};
	auto* Hull = Part(TEXT("JunkHull"));
	auto* Rudder = Part(TEXT("JunkRudder"));
	auto* Sail = Part(TEXT("JunkSail"));
	for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Junk))
	{
		TestTrue(TEXT("Nonblocking rig"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetNumLODs() == 3);
	}
	for (auto* Piece : {Hull, Part(TEXT("JunkTop"))})
	{
		const int32 Slot = Piece->GetStaticMesh()->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Canvas and hull carry the same team"), Slot != INDEX_NONE && Piece->GetMaterial(Slot)
			&& Piece->GetMaterial(Slot) != Piece->GetStaticMesh()->GetMaterial(Slot));
	}
	Rig->Present(.15f, 471, 0, 0);
	const double Breeze = Sail->GetRelativeRotation().Yaw;
	Rig->Present(.22f, 471, 0, 0);
	TestTrue(TEXT("Wind fills the sail"), FMath::Abs(Sail->GetRelativeRotation().Yaw - Breeze) > .2);
	Junk->AddActorWorldOffset({0.,47.,0.});
	Rig->Present(.05f, 471, 0, 0);
	TestTrue(TEXT("Prow leads, rudder lags"), Rig->GetForwardVector().Y > .99
		&& FMath::Abs(Rudder->GetRelativeRotation().Yaw) > 15.);
	Rig->Present(.95f, 471, 0, 0);
	TestTrue(TEXT("Rudder recenters"), FMath::Abs(Rudder->GetRelativeRotation().Yaw) < 4.);
	Rig->Present(.01f, 471, 0, 1);
	Rig->Present(.15f, 471, 0, 1);
	// UE can express 106 degrees of pitch as 74 with a half-turn on yaw and roll.
	auto Angle = [&](int32 I)
	{
		return FMath::RadiansToDegrees(Part(TEXT("JunkLid"), I)->GetRelativeTransform().GetRotation().GetAngle());
	};
	AddInfo(FString::Printf(TEXT("First hinge %.1f, third %.1f"), Angle(0), Angle(2)));
	TestTrue(TEXT("First shutter opens before third"), Angle(0) > 100. && Angle(2) < 1.);
	Rig->Present(.22f, 471, 0, 0);
	TestTrue(TEXT("All three ports clear, middle gun kicks"), Angle(0) > 100. && Angle(1) > 100. && Angle(2) > 100.
		&& Part(TEXT("JunkBow"), 1)->GetRelativeLocation().X < 205.);
	Rig->Present(1.f, 471, 0, 0);
	TestTrue(TEXT("Battery closes"), Angle(0) + Angle(1) + Angle(2) < .1);
	Rig->Present(.01f, 471, Victim->GetEntityId(), 0);
	Rig->Present(.19f, 471, Victim->GetEntityId(), 0);
	auto* Starboard = Part(TEXT("JunkSide"));
	const FVector Bore = Starboard->GetSocketLocation(TEXT("GunSide")) - Starboard->GetComponentLocation();
	TestTrue(TEXT("Active broadside aims down"), Bore.Z < -60.
		&& FVector::DotProduct(Bore.GetSafeNormal(), (Victim->GetActorLocation()-Starboard->GetComponentLocation()).GetSafeNormal()) > .97);
	Rig->Present(.62f, 391, 0, 0);
	TestTrue(TEXT("Hull recoils"), FMath::Abs(Hull->GetRelativeRotation().Roll) > 8.);
	Junk->SetActorHiddenInGame(true);
	Rig->Wreck();
	TestTrue(TEXT("No hidden shipwreck"), Rig->IsVisible());
	Junk->SetActorHiddenInGame(false);
	Rig->Wreck();
	TestFalse(TEXT("Visible loss releases ship"), Rig->IsVisible());
	return true;
}

#endif
