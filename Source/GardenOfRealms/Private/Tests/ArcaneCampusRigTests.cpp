#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCampusRig, "GardenOfRealms.Art.ArcaneCampusRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmCampusRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("ARC"));
	for (bool bTower : {true, false})
	{
		const uint32 Id = Match.Building(bTower ? TEXT("_B02") : TEXT("_B03"), {4000., bTower ? 2500. : 4200., 0.});
		auto* Site = Cast<ARealmBuilding>(Match.Registry->Find(Id));
		if (!TestNotNull(TEXT("Live building"), Site))
		{
			continue;
		}
		FRealmBlockout::Dress(Site, Data);
		FRealmBlockout::Dress(Site, Data);
		auto Piece = [Site](FName Tag)
		{
			const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
		};
		const auto* Base = Piece(bTower ? TEXT("PurifierBase") : TEXT("AcademyBase"));
		if (!TestNotNull(bTower ? TEXT("One purifier rig") : TEXT("One academy rig"), Base))
		{
			continue;
		}
		const auto* Spec = Data->GetCatalog().FindBuilding(Site->GetDefinitionId());
		TestTrue(TEXT("Production lane"), Spec && Base->GetSocketLocation(TEXT("Exit")).Equals(
			FRealmPlacement::ExitPoint(*Spec, Site->GetActorLocation()), .1));
		const auto* Seat = Base->GetMaterial(Base->GetMaterialIndex(TEXT("lamp")));
		TestNotNull(TEXT("Seat material"), Seat);
		for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Site))
		{
			TestTrue(TEXT("Visual only"), !Part->CanEverAffectNavigation()
				&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			TestTrue(TEXT("Three detail levels"), Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3);
			const int32 Lamp = Part->GetMaterialIndex(TEXT("lamp"));
			if (Lamp != INDEX_NONE)
			{
				TestTrue(TEXT("Same seat across inlays"), Part->GetMaterial(Lamp) == Seat);
			}
		}
		if (bTower)
		{
			const auto Cracks = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PurifierCrack"));
			TestTrue(TEXT("Six intact crystal faces"), Cracks.Num() == 6 && Cracks.ContainsByPredicate([](const auto* Part)
			{
				return CastChecked<UStaticMeshComponent>(Part)->GetAttachParent()->ComponentHasTag(TEXT("PurifierSpindle"));
			}) && !Cracks.ContainsByPredicate([](const auto* Part) { return CastChecked<UStaticMeshComponent>(Part)->IsVisible(); }));
			TestTrue(TEXT("Dock before exit"), Base->GetSocketLocation(TEXT("Dock")).Equals(
				Site->GetActorLocation() + FVector(0.,550.,0.), .1));
			TestTrue(TEXT("Independent receiving parts"), Piece(TEXT("PurifierSpindle")) && Piece(TEXT("PurifierBasin"))
				&& Piece(TEXT("PurifierCollar")) && Piece(TEXT("PurifierTray"))
				&& Piece(TEXT("PurifierClaspL")) && Piece(TEXT("PurifierClaspR")));
		}
		else
		{
			for (int32 I = 0; I < 3; ++I)
			{
				TestTrue(TEXT("Independent seating and gateways"), Piece(FName(*FString::Printf(TEXT("AcademyTier%d"), I)))
					&& Piece(FName(*FString::Printf(TEXT("AcademyDoor%d"), I))) && Piece(FName(*FString::Printf(TEXT("AcademyArch%d"), I))));
			}
		}
	}
	return true;
}

#endif
