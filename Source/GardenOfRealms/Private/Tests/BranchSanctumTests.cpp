#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/RealmCatalogAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBranchSanctumAssets, "GardenOfRealms.Art.BranchSanctumAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBranchSanctumAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B10")) : nullptr;
	if (!TestNotNull(TEXT("Branch sanctum definition"),Spec))
	{
		return false;
	}
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_B10_") + Part;
		const FString Path = TEXT("/Game/Civilizations/Taixu/") +
			(Part == TEXT("Mesh") ? FString() : TEXT("BranchSanctum/")) + Key + TEXT(".") + Key;
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr,*Path);
		if (TestNotNull(Key,Mesh))
		{
			TestEqual(Key + TEXT(" detail levels"),Mesh->GetNumLODs(),3);
		}
		return Mesh;
	};
	const auto* Hull = Load(TEXT("Mesh"));
	const auto* Base = Load(TEXT("Base"));
	if (!Hull || !Base)
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Square plinth and tall banner inside the three-cell site"),FMath::Abs(Bounds.Min.Z) < .1
		&& Bounds.Max.Z > 725. && Bounds.Max.Z < 920.
		&& FMath::Max(-Bounds.Min.X,Bounds.Max.X) <= Spec->Grid.X * 100.
		&& FMath::Max(-Bounds.Min.Y,Bounds.Max.Y) <= Spec->Grid.Y * 100.
		&& Bounds.GetSize().X > 570. && Bounds.GetSize().Y > 570.);
	TestTrue(TEXT("Stationary seat color"),Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
	auto Anchor = [&](FName Name,const UStaticMesh* Part,FVector Pivot,FVector Position)
	{
		const auto* Whole = Hull->FindSocket(Name);
		const auto* Local = Part ? Part->FindSocket(Name) : nullptr;
		TestTrue(Name.ToString() + TEXT(" aligns on the whole mesh and its independent part"),
			Whole && Local && Whole->RelativeLocation.Equals(Position,.1)
			&& (Local->RelativeLocation + Pivot).Equals(Position,.1));
	};
	Anchor(TEXT("Sensor"),Load(TEXT("Mast")),{0.,-191.,54.},{0.,-191.,787.});
	Anchor(TEXT("Retreat"),Load(TEXT("Chamber")),{151.,52.,54.},{151.,52.,72.});
	Anchor(TEXT("Formation"),Base,FVector::ZeroVector,{-94.,55.,86.});
	const auto* Flag = Load(TEXT("Banner"));
	const auto* Cord = Load(TEXT("Cord"));
	const auto* Seal = Load(TEXT("Seal"));
	TestTrue(TEXT("Separate cloth, suspension and formation seal"),Flag && Cord && Seal
		&& Flag->GetBoundingBox().GetSize().Z > 210. && Cord->GetBoundingBox().GetSize().Z > 225.
		&& Seal->GetMaterialIndex(TEXT("mint")) != INDEX_NONE);
	for (int32 I = 0; I < 4; ++I)
	{
		const auto* Post = Load(FString::Printf(TEXT("Post%d"),I));
		TestTrue(TEXT("Boundary posts lift from the plinth"),Post && Post->GetBoundingBox().GetSize().Z > 95.);
	}
	for (const TCHAR* Side : {TEXT("L"),TEXT("R")})
	{
		const auto* Door = Load(FString(TEXT("Door")) + Side);
		const auto* Disc = Load(FString(TEXT("Disc")) + Side);
		TestTrue(TEXT("Independent sliding screens and split disc"),Door && Disc
			&& Door->GetBoundingBox().GetSize().Z > 130. && Disc->GetBoundingBox().GetSize().X > 205.);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBranchSanctumRig, "GardenOfRealms.Art.BranchSanctumRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBranchSanctumRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	// Keep the 3x3 footprint centred on the two-metre construction grid.
	const FVector Center(4200.,-7200.,0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("TAI_B10"));
	Site->SetMaxHealth(1450);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag) -> UStaticMeshComponent*
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(*Tag.ToString(), Parts.Num(), 1))
		{
			return nullptr;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Parts[0]);
		TestTrue(TEXT("Visual only"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
		return Part;
	};
	const auto* Base = Find(TEXT("BranchBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color stays on the plinth"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	const auto* Mast = Find(TEXT("BranchMast"));
	const auto* Room = Find(TEXT("BranchChamber"));
	const auto* Cord = Find(TEXT("BranchCord"));
	const auto* Banner = Find(TEXT("BranchBanner"));
	const auto* Seal = Find(TEXT("BranchSeal"));
	TestTrue(TEXT("All three anchors and banner suspension align"),Mast && Room && Cord && Banner && Seal
		&& Mast->GetSocketLocation(TEXT("Sensor")).Equals(Center + FVector(0.,-191.,787.),.1)
		&& Room->GetSocketLocation(TEXT("Retreat")).Equals(Center + FVector(151.,52.,72.),.1)
		&& Seal->GetComponentLocation().Equals(Base->GetSocketLocation(TEXT("Formation")),.1)
		&& Banner->GetComponentLocation().Equals(Cord->GetComponentLocation() - FVector(0.,0.,23.),.1)
		&& !Seal->IsVisible());
	for (int32 I = 0; I < 4; ++I)
	{
		const auto* Post = Find(*FString::Printf(TEXT("BranchPost%d"),I));
		TestTrue(TEXT("Corner markers"),Post && Post->GetRelativeLocation().Equals(
			{I % 2 ? 243. : -243.,I > 1 ? -243. : 243.,54.},.1));
	}
	for (const TCHAR* Side : {TEXT("L"),TEXT("R")})
	{
		const auto* Door = Find(*FString::Printf(TEXT("BranchDoor%s"),Side));
		const auto* Disc = Find(*FString::Printf(TEXT("BranchDisc%s"),Side));
		TestTrue(TEXT("Open screens and joined formation disc"),Door && Disc
			&& FMath::Abs(Door->GetRelativeLocation().Y - 52.) > 105.
			&& Disc->GetRelativeLocation().Equals({-94.,55.,54.},.1));
	}
	auto* Fog = Match.World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Target = Match.World->SpawnActor<ARealmUnit>(Center + FVector(1200.,0.,0.), FRotator::ZeroRotator);
	const uint32 Id = Target->Initialize(1, TEXT("ARC_U12"));
	Fog->SetConcealed(Id,true);
	Fog->RefreshCurrent();
	TestTrue(TEXT("Detect at the inclusive 12 m boundary"), Fog->CanObserve(0,Id));
	Target->SetActorLocation(Center + FVector(1201.,0.,0.));
	Fog->RefreshCurrent();
	TestTrue(TEXT("Beyond detection, still inside sight"), !Fog->CanObserve(0,Id) && Fog->Visible(0,Target->GetActorLocation(),0));
	TestTrue(TEXT("Sight ends at 24 m"), Fog->Visible(0,Center + FVector(2400.,0.,0.),0)
		&& !Fog->Visible(0,Center + FVector(2401.,0.,0.),0));
	// Keep both trial footprints visible independently of the outpost.
	auto* Observer = Match.World->SpawnActor<ARealmUnit>(Center + FVector(2900.,900.,0.), FRotator::ZeroRotator);
	Observer->Initialize(0, TEXT("TAI_U02"));
	Fog->RefreshCurrent();
	const auto& Build = Match.World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	const FIntPoint Origin = FRealmPlacement::Snap(Center);
	TestTrue(TEXT("Supply building entirely within the 24 m circle"),
		Build.Check(0,TEXT("TAI_B04"),Origin + FIntPoint(10,0)) == ERealmPlacementResult::Allowed);
	TestTrue(TEXT("Reject a footprint crossing the 24 m circle"),
		Build.Check(0,TEXT("TAI_B04"),Origin + FIntPoint(11,0)) == ERealmPlacementResult::OutOfRange);
	return true;
}

#endif
