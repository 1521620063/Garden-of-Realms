#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmElderCouncilAssets, "GardenOfRealms.Art.ElderCouncilAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmElderCouncilAssets::RunTest(const FString& Parameters)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_B06_Mesh.EMR_B06_Mesh"));
	if (!TestNotNull(TEXT("Elder council model"), Hull))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Open council inside four cells"), Bounds.Min.X >= -400.1 && Bounds.Min.Y >= -400.1
		&& Bounds.Max.X <= 400.1 && Bounds.Max.Y <= 400.1 && FMath::Abs(Bounds.Min.Z) < .2
		&& Bounds.Max.Z > 320. && FMath::Min(Bounds.GetSize().X, Bounds.GetSize().Y) > 740.);
	TestEqual(TEXT("Council detail levels"), Hull->GetNumLODs(), 3);
	const auto* Socket = Hull->FindSocket(TEXT("Lab"));
	TestTrue(TEXT("Lab at the reading surface"), Socket && Socket->RelativeLocation.Equals(FVector(0.,0.,148.), .1));
	for (const auto* Name : {TEXT("Base"), TEXT("SeatsL"), TEXT("SeatsR"), TEXT("TableL"), TEXT("TableR"),
		TEXT("Posts"), TEXT("Banners"), TEXT("Map"), TEXT("RollL"), TEXT("RollR")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/ElderCouncil/EMR_B06_%s.EMR_B06_%s"), Name, Name);
		const auto* Part = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Part))
		{
			return false;
		}
		TestEqual(Name, Part->GetNumLODs(), 3);
		if (FName(Name) == TEXT("Base"))
		{
			const auto* Lab = Part->FindSocket(TEXT("Lab"));
			TestTrue(TEXT("Assembly keeps Lab"), Lab && Lab->RelativeLocation.Equals(FVector(0.,0.,148.), .1));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmElderCouncilAssembly, "GardenOfRealms.Art.ElderCouncilAssembly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmElderCouncilAssembly::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	auto* Site = Match.Registry->Find(Match.Lab);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	auto Part = [&](FName Tag)
	{
		const auto Pieces = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Base = Part(TEXT("ElderBase"));
	if (!TestNotNull(TEXT("Single elder council"), Base))
	{
		return false;
	}
	for (const auto* Name : {TEXT("Base"), TEXT("SeatsL"), TEXT("SeatsR"), TEXT("TableL"), TEXT("TableR"),
		TEXT("Posts"), TEXT("Banners"), TEXT("Map"), TEXT("RollL"), TEXT("RollR")})
	{
		const FName Tag(*(FString(TEXT("Elder")) + Name));
		auto* Piece = Part(Tag);
		if (!TestTrue(Tag.ToString(), Piece && Piece->GetStaticMesh()
			&& Piece->GetStaticMesh()->GetName() == FString(TEXT("EMR_B06_")) + Name
			&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation()))
		{
			return false;
		}
	}
	TestTrue(TEXT("Document at Lab"), Base->GetSocketLocation(TEXT("Lab")).Equals(
		Part(TEXT("ElderMap"))->GetComponentLocation(), .1));
	TestTrue(TEXT("No private document open on spawn"), !Part(TEXT("ElderMap"))->IsVisible()
		&& Part(TEXT("ElderRollL"))->GetRelativeLocation().Y == -18.
		&& Part(TEXT("ElderRollR"))->GetRelativeLocation().Y == 18.);
	TestTrue(TEXT("Rear seats clear the reading surface"), Part(TEXT("ElderSeatsL"))->GetRelativeLocation().X > 100.
		&& Part(TEXT("ElderSeatsR"))->GetRelativeLocation().X > 100.);
	return true;
}

#endif
