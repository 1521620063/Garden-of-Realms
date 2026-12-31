#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmVineTowerModel, "GardenOfRealms.Art.VineTowerAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmVineTowerModel::RunTest(const FString& Parameters)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_B05_Mesh.EMR_B05_Mesh"));
	if (!TestNotNull(TEXT("Vine tower model"), Hull))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Low horizontal bow within two cells"), Bounds.Min.GetMin() >= -200.1
		&& Bounds.Max.GetMax() <= 200.1 && FMath::Abs(Bounds.Min.Z) < .2
		&& Bounds.Max.Z > 140. && Bounds.GetSize().Y > 370. && Bounds.GetSize().X > 340.);
	TestEqual(TEXT("Tower detail levels"), Hull->GetNumLODs(), 3);
	const auto* Socket = Hull->FindSocket(TEXT("Muzzle"));
	TestTrue(TEXT("Level shot from bolt tip"), Socket && Socket->RelativeLocation.Equals({185.,0.,159.}, .1));
	for (const auto* Name : {TEXT("Base"), TEXT("Platform"), TEXT("Vines"), TEXT("Stock"),
		TEXT("Limbs"), TEXT("String"), TEXT("Spool"), TEXT("Bolt")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/VineTower/EMR_B05_%s.EMR_B05_%s"), Name, Name);
		const auto* Part = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Part))
		{
			return false;
		}
		TestEqual(Name, Part->GetNumLODs(), 3);
		if (FName(Name) == TEXT("Stock"))
		{
			const auto* Tip = Part->FindSocket(TEXT("Muzzle"));
			TestTrue(TEXT("Muzzle follows rotating stock"), Tip && Tip->RelativeLocation.Equals({185.,0.,39.}, .1));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmVineTowerAssembly, "GardenOfRealms.Art.VineTowerAssembly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmVineTowerAssembly::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	auto* Site = Match.Registry->Find(Match.Building(TEXT("_B05"), FVector(2400,1400,0)));
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	auto Part = [&](FName Tag)
	{
		const auto Pieces = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Stock = Part(TEXT("VineStock"));
	if (!TestNotNull(TEXT("One rotating crossbow"), Stock))
	{
		return false;
	}
	for (const auto* Name : {TEXT("Base"), TEXT("Platform"), TEXT("Vines"), TEXT("Stock"),
		TEXT("Limbs"), TEXT("String"), TEXT("Spool"), TEXT("Bolt")})
	{
		const FName Tag(*(FString(TEXT("Vine")) + Name));
		auto* Piece = Part(Tag);
		TestTrue(Tag.ToString(), Piece && Piece->GetStaticMesh()
			&& Piece->GetStaticMesh()->GetName() == FString(TEXT("EMR_B05_")) + Name
			&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
	}
	Stock->SetRelativeRotation(FRotator(0.,90.,0.));
	TestTrue(TEXT("Sideways aim around bearing"), Stock->GetSocketLocation(TEXT("Muzzle")).Equals(
		Site->GetActorLocation() + FVector(0.,185.,159.), .1));
	for (const auto* Tag : {TEXT("VineLimbs"), TEXT("VineString"), TEXT("VineSpool"), TEXT("VineBolt")})
	{
		auto* Child = Part(Tag);
		TestTrue(Tag, Child && Child->GetAttachParent() == Stock);
	}
	return true;
}

#endif
