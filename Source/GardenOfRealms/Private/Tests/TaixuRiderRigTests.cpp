#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmSwordRiderVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Navigation/RealmRoadGraph.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuRiderRig, "GardenOfRealms.Art.TaixuRiderRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuRiderRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	for (bool bAir : {false, true})
	{
		const FName Type = bAir ? TEXT("TAI_U10") : TEXT("TAI_U07");
		const FVector Origin(0.,-8000.,bAir ? 1200. : 0.);
		auto* Unit = Match.World->SpawnActor<ARealmUnit>(Origin, FRotator::ZeroRotator);
		Unit->Initialize(0, Type);
		Unit->SetMaxHealth(Data->GetCatalog().FindUnit(Type)->Health);
		FRealmBlockout::Dress(Unit, Data);
		auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
		if (!TestTrue(Type.ToString() + TEXT(" rider, sleeves and weapons"),
			Parts(TEXT("RiderBoard")).Num() == 1 && Parts(TEXT("RiderBody")).Num() == 1
			&& Parts(TEXT("RiderSleeve")).Num() == 2 && Parts(TEXT("RiderHead")).Num() == 1
			&& Parts(TEXT("RiderDagger")).Num() == (bAir ? 2 : 1)
			&& Parts(TEXT("RiderRibbon")).Num() == (bAir ? 0 : 1)
			&& Parts(TEXT("RiderWing")).Num() == (bAir ? 2 : 0)
			&& Parts(TEXT("RiderCloud")).Num() == (bAir ? 2 : 0)))
		{
			continue;
		}
		auto Part = [&](FName Tag, int32 I = 0)
		{
			return CastChecked<UStaticMeshComponent>(Parts(Tag)[I]);
		};
		auto* Body = Part(TEXT("RiderBody"));
		auto* Board = Part(TEXT("RiderBoard"));
		const int32 Team = Body->GetStaticMesh()->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Shoulders show seat color"), Team != INDEX_NONE && Body->GetMaterial(Team)
			&& Body->GetMaterial(Team) != Body->GetStaticMesh()->GetMaterial(Team));
		TestTrue(TEXT("Sword root and rider share a pivot"), Board->DoesSocketExist(TEXT("SwordRoot"))
			&& Body->GetAttachParent() == Board && Board->GetSocketLocation(TEXT("SwordRoot")).Equals(Origin + FVector(0.,0.,12.),.1));
		for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Unit))
		{
			TestTrue(TEXT("Three LODs, no picking collision"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
				&& Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetNumLODs() == 3);
		}
		auto* Rig = Unit->FindComponentByClass<URealmSwordRiderVisual>();
		if (!TestNotNull(TEXT("Animated rider"),Rig))
		{
			continue;
		}
		Rig->Present(.05f,false,0,0,350);
		Unit->AddActorWorldOffset({0.,65.,0.});
		Rig->Present(.05f,false,0,0,350);
		TestTrue(TEXT("Follows movement"),Rig->GetForwardVector().Y > .99);
		if (bAir)
		{
			TestTrue(TEXT("Banks into the turn"),Board->GetRelativeRotation().Roll > 15.);
			Rig->Present(.6f,false,0,0,350);
			Rig->Present(.08f,false,68,0,350);
			TestTrue(TEXT("Evasive roll without changing altitude"), FMath::Abs(Board->GetRelativeRotation().Roll) > 23.
				&& Unit->GetActorLocation().Z == 1200. && Part(TEXT("RiderCloud"))->GetRelativeScale3D().X > 1.15);
			Rig->Present(.35f,false,0,0,350);
			TestTrue(TEXT("Clears stance"), FMath::Abs(Board->GetRelativeRotation().Roll) < 1.);
		}
		else
		{
			auto* Mark = Part(TEXT("RiderCharge"));
			TestFalse(TEXT("Starts unarmed"),Mark->IsVisible());
			Unit->AddActorWorldOffset({0.,800.,0.});
			Rig->Present(.05f,true,0,0,350);
			TestTrue(TEXT("Armed tip and lowered rider after dash"),Mark->IsVisible() && Body->GetRelativeScale3D().Z < .91
				&& FMath::IsNearlyEqual(Body->GetRelativeLocation().Z - 84. * Body->GetRelativeScale3D().Z,10.,.1));
			Rig->Present(.6f,true,0,0,350);
			TestTrue(TEXT("Stands up while preserving first hit"),Mark->IsVisible() && Body->GetRelativeScale3D().Z > .98);
			const FVector Slope(0.,-2100.,FRealmRoadGraph::SurfaceZ(-2100.));
			Unit->SetActorLocation(Slope);
			Rig->Present(.05f,true,0,0,350);
			Unit->AddActorWorldOffset({0.,35.,20.});
			Rig->Present(.05f,true,0,0,350);
			TestTrue(TEXT("Runs uphill"),Board->GetRelativeRotation().Pitch > 28.);
			Unit->SetActorLocation({0.,-2100.,0.});
			Rig->Present(.1f,false,0,0,350);
			TestTrue(TEXT("Old road stays level and hit marker clears"),FMath::Abs(Board->GetRelativeRotation().Pitch) < .5
				&& !Mark->IsVisible());
			Unit->SetActorLocation(Origin);
			Rig->Present(.3f,false,0,0,350);
		}
		auto* Victim = Match.World->SpawnActor<ARealmUnit>(Origin + FVector(930.,0.,0.),FRotator::ZeroRotator);
		const uint32 Target = Victim->Initialize(1,bAir ? TEXT("FED_U09") : TEXT("FED_U01"));
		const auto Before = Part(TEXT("RiderDagger"))->GetComponentLocation();
		Rig->Present(.01f,false,0,Target,350);
		Rig->Present(.17f,false,0,Target,350);
		TestTrue(TEXT("Dagger departs toward visible opponent"),Part(TEXT("RiderDagger"))->GetComponentLocation().X > Before.X + 220.);
		if (bAir)
		{
			TestTrue(TEXT("Two visible divergent arcs"),FVector::Dist(Part(TEXT("RiderDagger"))->GetComponentLocation(),
				Part(TEXT("RiderDagger"),1)->GetComponentLocation()) > 160.);
		}
		Rig->Present(.8f,false,0,0,280);
		TestTrue(TEXT("Hit reaction and dagger return"),FMath::Abs(Body->GetRelativeRotation().Roll) > 12.
			&& Part(TEXT("RiderDagger"))->IsVisible() && Part(TEXT("RiderDagger"))->GetRelativeLocation().X < 160.);
		Unit->SetActorHiddenInGame(true);
		Rig->Wreck();
		TestTrue(TEXT("Hidden loss never starts remnant"),Rig->IsVisible());
		Unit->SetActorHiddenInGame(false);
		Rig->Wreck();
		TestFalse(TEXT("Visible loss releases rider"),Rig->IsVisible());
	}
	return true;
}

#endif
