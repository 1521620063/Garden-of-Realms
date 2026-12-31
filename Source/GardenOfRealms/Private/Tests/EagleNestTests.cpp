#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEagleNestAssets, "GardenOfRealms.Art.EagleNestAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmEagleNestAssets::RunTest(const FString& Parameters)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_B08_Mesh.EMR_B08_Mesh"));
	if (!TestNotNull(TEXT("Eagle nest model"), Hull))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Nest within five by five cells"), Bounds.Min.X >= -500.1 && Bounds.Min.Y >= -500.1
		&& Bounds.Max.X <= 500.1 && Bounds.Max.Y <= 500.1 && FMath::Abs(Bounds.Min.Z) < .2
		&& Bounds.Max.Z > 660. && Bounds.GetSize().X > 880. && FMath::Min(Bounds.GetSize().X, Bounds.GetSize().Y) > 880.);
	TestEqual(TEXT("Nest detail levels"), Hull->GetNumLODs(), 3);
	const auto* Socket = Hull->FindSocket(TEXT("AirExit"));
	TestTrue(TEXT("Exit at deployment"), Socket && Socket->RelativeLocation.Equals(FVector(0.,750.,1200.), .1));
	for (const auto* Name : {TEXT("Base"), TEXT("Trunk"), TEXT("ForkL"), TEXT("ForkR"),
		TEXT("Bowl"), TEXT("PlumeL"), TEXT("PlumeR"), TEXT("PerchL"), TEXT("PerchR")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/EagleNest/EMR_B08_%s.EMR_B08_%s"), Name, Name);
		const auto* Part = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Part))
		{
			return false;
		}
		TestEqual(Name, Part->GetNumLODs(), 3);
		if (FName(Name) == TEXT("Base"))
		{
			const auto* Exit = Part->FindSocket(TEXT("AirExit"));
			TestTrue(TEXT("Assembly keeps Exit"), Exit && Exit->RelativeLocation.Equals(FVector(0.,750.,1200.), .1));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEagleNestAssembly, "GardenOfRealms.Art.EagleNestAssembly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmEagleNestAssembly::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	const FVector Center(4300.,-7100.,0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("EMR_B08"));
	Site->SetMaxHealth(1700);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	auto Part = [&](FName Tag)
	{
		const auto Pieces = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Base = Part(TEXT("NestBase"));
	if (!TestNotNull(TEXT("Single eagle nest"), Base))
	{
		return false;
	}
	for (const auto* Name : {TEXT("Base"), TEXT("Trunk"), TEXT("ForkL"), TEXT("ForkR"),
		TEXT("Bowl"), TEXT("PlumeL"), TEXT("PlumeR"), TEXT("PerchL"), TEXT("PerchR")})
	{
		const FName Tag(*(FString(TEXT("Nest")) + Name));
		auto* Piece = Part(Tag);
		if (!TestTrue(Tag.ToString(), Piece && Piece->GetStaticMesh()
			&& Piece->GetStaticMesh()->GetName() == FString(TEXT("EMR_B08_")) + Name
			&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation()))
		{
			return false;
		}
	}
	const auto* Spec = Data->GetCatalog().FindBuilding(TEXT("EMR_B08"));
	TestTrue(TEXT("Socket matches actual air deployment"), Spec && Base->GetSocketLocation(TEXT("AirExit")).Equals(
		FRealmPlacement::ExitPoint(*Spec, Center, true), .1));
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat material"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	TestTrue(TEXT("Nest sits atop the forks"), Part(TEXT("NestBowl"))->GetRelativeLocation().Equals({0.,-52.,545.},.1));
	for (const TCHAR* Name : {TEXT("NestPerchL"),TEXT("NestPerchR")})
	{
		const auto* Perch = Part(Name);
		TestTrue(TEXT("Closed perch spans the launch gap"), Perch->GetRelativeRotation().IsNearlyZero()
			&& Perch->GetAttachParent() == Part(TEXT("NestBowl"))
			&& (Perch->GetComponentLocation() - Center).Equals({FString(Name).EndsWith(TEXT("L")) ? -172. : 172.,204.,630.},.1)
			&& FMath::Abs(Perch->Bounds.Origin.X - Center.X) < 100.);
	}
	return true;
}

#endif
