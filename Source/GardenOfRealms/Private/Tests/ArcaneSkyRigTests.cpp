#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcaneSkyRig, "GardenOfRealms.Art.ArcaneSkyRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmArcaneSkyRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("ARC"));
	for (bool bAltar : {true, false})
	{
		const FVector Center(4700., bAltar ? -6600. : -8000., 0.);
		auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Site->Initialize(0, bAltar ? TEXT("ARC_B08") : TEXT("ARC_B09"));
		Site->SetMaxHealth(bAltar ? 1700 : 1000);
		FRealmBlockout::Dress(Site, Data);
		FRealmBlockout::Dress(Site, Data);
		auto Part = [Site](FName Tag)
		{
			const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
		};
		auto* Base = Part(bAltar ? TEXT("SkyAltarBase") : TEXT("StormSpireBase"));
		if (!TestNotNull(bAltar ? TEXT("Unique flight altar") : TEXT("Unique storm spire"), Base))
		{
			continue;
		}
		const int32 Slot = Base->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Team light on pedestal"), Slot != INDEX_NONE && Base->GetMaterial(Slot)
			&& Base->GetMaterial(Slot) != Base->GetStaticMesh()->GetMaterial(Slot));
		for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Site))
		{
			TestTrue(TEXT("Visuals never obstruct flight or ground paths"), Piece->GetStaticMesh()
				&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
		}
		if (bAltar)
		{
			const FVector Exit = Base->GetSocketLocation(TEXT("AirExit"));
			TestTrue(TEXT("Unmoving flight exit"), Exit.Equals(Center + FVector(0.,750.,1200.), .1));
			const double Levels[] = {153.,269.,396.};
			for (int32 I = 0; I < 3; ++I)
			{
				auto* Deck = Part(FName(*FString::Printf(TEXT("SkyAltarDeck%d"), I)));
				TestTrue(TEXT("Deck centered at authored height"), Deck && Deck->GetComponentLocation().Equals(
					Center + FVector(0.,0.,Levels[I]), .1));
			}
			auto* Left = Part(TEXT("SkyAltarRimL"));
			auto* Right = Part(TEXT("SkyAltarRimR"));
			if (!TestTrue(TEXT("Rims supported by upper platform"), Left && Right
				&& Left->GetAttachParent() == Part(TEXT("SkyAltarDeck2"))
				&& Right->GetAttachParent() == Left->GetAttachParent()))
			{
				continue;
			}
			for (int32 I = 0; I < 4; ++I)
			{
				auto* Flag = Part(FName(*FString::Printf(TEXT("SkyAltarFlag%d"), I)));
				auto* Rim = I < 2 ? Right : Left;
				TestTrue(TEXT("Flag follows its own moving mast"), Flag && Flag->GetAttachParent() == Rim
					&& FMath::IsNearlyEqual((Flag->GetComponentLocation() - Center).Size2D(),412.,.1)
					&& FMath::IsNearlyEqual(Flag->GetComponentLocation().Z,555.,.1));
			}
			Left->AddRelativeLocation({-60.,0.,0.});
			TestTrue(TEXT("Rim motion leaves air lane fixed"), Base->GetSocketLocation(TEXT("AirExit")).Equals(Exit,.1));
		}
		else
		{
			auto* Fork = Part(TEXT("StormSpireFork"));
			if (!TestTrue(TEXT("Raised discharge point"), Fork && Fork->GetSocketLocation(TEXT("Muzzle")).Equals(
				Center + FVector(60.,0.,820.),.1)))
			{
				continue;
			}
			for (const TCHAR* Side : {TEXT("L"),TEXT("R")})
			{
				auto* Arm = Part(FName(*(FString(TEXT("StormSpireArm")) + Side)));
				auto* Tip = Part(FName(*(FString(TEXT("StormSpireTip")) + Side)));
				TestTrue(TEXT("Conductors ride breakaway arms"), Arm && Tip && Arm->GetAttachParent() == Fork
					&& Tip->GetAttachParent() == Arm && FMath::IsNearlyEqual(Tip->GetComponentLocation().Z,726.,.1));
			}
			Fork->SetRelativeRotation(FRotator(0.,90.,0.));
			TestTrue(TEXT("Muzzle traverses with fork"), Fork->GetSocketLocation(TEXT("Muzzle")).Equals(
				Center + FVector(0.,60.,820.),.1));
			const auto Arcs = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("StormSpireArc"));
			TestTrue(TEXT("No idle discharge"), Arcs.Num() >= 3 && !Arcs.ContainsByPredicate([](auto* C)
				{ return CastChecked<UStaticMeshComponent>(C)->IsVisible(); }));
		}
	}
	return true;
}

#endif
