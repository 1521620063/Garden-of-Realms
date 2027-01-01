#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmAncientGroveVisual.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAncientGroveAssets, "GardenOfRealms.Art.AncientGroveAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAncientGroveAssets::RunTest(const FString& Parameters)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_B11_Mesh.EMR_B11_Mesh"));
	if (!TestNotNull(TEXT("Ancient grove model"), Hull))
	{
		return false;
	}
	const auto Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Grove within five by five cells"), Bounds.Min.X >= -500.1 && Bounds.Min.Y >= -500.1
		&& Bounds.Max.X <= 500.1 && Bounds.Max.Y <= 500.1 && FMath::Abs(Bounds.Min.Z) < .2
		&& Bounds.Max.Z > 630. && Bounds.GetSize().X > 830. && FMath::Min(Bounds.GetSize().X, Bounds.GetSize().Y) > 780.);
	TestEqual(TEXT("Grove detail levels"), Hull->GetNumLODs(), 3);
	const auto* Socket = Hull->FindSocket(TEXT("Exit"));
	TestTrue(TEXT("Exit at deployment"), Socket && Socket->RelativeLocation.Equals(FVector(0.,750.,0.), .1));
	for (const auto* Name : {TEXT("Base"), TEXT("RootL"), TEXT("RootR"), TEXT("TrunkL"), TEXT("TrunkR"),
		TEXT("CrownL"), TEXT("CrownR"), TEXT("CrackL"), TEXT("CrackR"), TEXT("Bridge"), TEXT("Motes")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/AncientGrove/EMR_B11_%s.EMR_B11_%s"), Name, Name);
		const auto* Part = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Part))
		{
			return false;
		}
		TestEqual(Name, Part->GetNumLODs(), 3);
		if (FName(Name) == TEXT("Base"))
		{
			const auto* Exit = Part->FindSocket(TEXT("Exit"));
			TestTrue(TEXT("Assembly keeps Exit"), Exit && Exit->RelativeLocation.Equals(FVector(0.,750.,0.), .1));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAncientGroveAssembly, "GardenOfRealms.Art.AncientGroveAssembly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAncientGroveAssembly::RunTest(const FString& Parameters)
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
	Site->Initialize(0, TEXT("EMR_B11"));
	Site->SetMaxHealth(2300);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	auto Part = [&](FName Tag)
	{
		const auto Pieces = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Base = Part(TEXT("GroveBase"));
	if (!TestNotNull(TEXT("Single ancient grove"), Base))
	{
		return false;
	}
	for (const auto* Name : {TEXT("Base"), TEXT("RootL"), TEXT("RootR"), TEXT("TrunkL"), TEXT("TrunkR"),
		TEXT("CrownL"), TEXT("CrownR"), TEXT("CrackL"), TEXT("CrackR"), TEXT("Bridge"), TEXT("Motes")})
	{
		const FName Tag(*(FString(TEXT("Grove")) + Name));
		auto* Piece = Part(Tag);
		if (!TestTrue(Tag.ToString(), Piece && Piece->GetStaticMesh()
			&& Piece->GetStaticMesh()->GetName() == FString(TEXT("EMR_B11_")) + Name
			&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation()))
		{
			return false;
		}
	}
	const auto* Spec = Data->GetCatalog().FindBuilding(TEXT("EMR_B11"));
	TestTrue(TEXT("Socket matches actual ground deployment"), Spec && Base->GetSocketLocation(TEXT("Exit")).Equals(
		FRealmPlacement::ExitPoint(*Spec, Center, false), .1));
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat material"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	for (const auto* Key : {TEXT("RootL"), TEXT("RootR"), TEXT("TrunkL"), TEXT("TrunkR"),
		TEXT("CrownL"), TEXT("CrownR"), TEXT("CrackL"), TEXT("CrackR"), TEXT("Bridge"), TEXT("Motes")})
	{
		const auto* Piece = Part(*FString::Printf(TEXT("Grove%s"), Key));
		TestTrue(FString::Printf(TEXT("Authored %s pivot"), Key), Base->DoesSocketExist(Key)
			&& Piece->GetComponentLocation().Equals(Base->GetSocketLocation(Key), .1));
	}
	const auto* Bridge = Part(TEXT("GroveBridge"));
	TestTrue(TEXT("Idle bridge rests clear of the lane"), Bridge->DoesSocketExist(TEXT("Landing"))
		&& FMath::IsNearlyEqual(Bridge->GetRelativeRotation().Roll, -64., .1)
		&& Bridge->GetSocketLocation(TEXT("Landing")).Z > Center.Z + 100.);
	TestFalse(TEXT("Bark is intact on both trunks"), Part(TEXT("GroveCrackL"))->IsVisible()
		|| Part(TEXT("GroveCrackR"))->IsVisible());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAncientGroveRestore, "GardenOfRealms.Art.AncientGroveRestore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmAncientGroveRestore::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	auto* Player = Match.World->SpawnActor<ARealmPlayerController>();
	Match.World->AddController(Player);
	Player->AssignSeat(0);
	Match.Queue(TEXT("Age2"));
	Match.Work(1300);
	Match.Queue(TEXT("Age3"));
	Match.Work(1900);
	auto Grove = [&](double X)
	{
		auto* Site = Match.World->SpawnActor<ARealmBuilding>(FVector(X, -4800., 0.), FRotator::ZeroRotator);
		Site->Initialize(0, TEXT("EMR_B11"));
		Site->SetMaxHealth(2300);
		return Site;
	};
	auto* Idle = Grove(-1200.);
	Idle->ApplyDamagePoints(800);
	auto* Paused = Grove(1200.);
	const uint32 Facility = Paused->GetEntityId();
	if (!TestTrue(TEXT("Queue hunter at age three"), Match.Lines->Queue(0, Facility, TEXT("EMR_U12")) != 0))
	{
		return false;
	}
	Match.Work(430);
	if (!TestTrue(TEXT("Pause with 30 steps left"), Match.Lines->SetPaused(0, Facility, true)
		&& Match.Lines->GetJobs(Facility).Num() == 1 && Match.Lines->GetJobs(Facility)[0].Steps == 430))
	{
		return false;
	}

	// Match startup dresses the restored entities before the first simulation step.
	FRealmBlockout::Populate(Match.World, Data, Match.Lines);
	auto Part = [](AActor* Site, FName Tag)
	{
		const auto Pieces = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	const auto* Crown = Part(Idle, TEXT("GroveCrownR"));
	const auto* Crack = Part(Idle, TEXT("GroveCrackL"));
	const auto* Motes = Part(Idle, TEXT("GroveMotes"));
	const auto* Bridge = Part(Paused, TEXT("GroveBridge"));
	const auto* Right = Part(Paused, TEXT("GroveCrownR"));
	TestTrue(TEXT("Existing idle grove starts fully grown with damage"), Crown && Crack && Motes
		&& Crown->GetRelativeScale3D().Equals(FVector::OneVector) && Motes->IsVisible() && Crack->IsVisible());
	TestTrue(TEXT("Restored bridge and crown reflect the paused job immediately"), Bridge && Right
		&& FMath::IsNearlyEqual(Bridge->GetRelativeRotation().Roll, -49.15625, .1)
		&& FMath::IsNearlyEqual(Right->GetRelativeLocation().X, 274., .1));
	auto* Visual = Idle->FindComponentByClass<URealmAncientGroveVisual>();
	if (TestNotNull(TEXT("Restored grove rig"), Visual))
	{
		Visual->TickComponent(.05f, LEVELTICK_All, nullptr);
		TestTrue(TEXT("First tick does not replay construction"), Crown && Motes
			&& Crown->GetRelativeScale3D().Equals(FVector::OneVector) && Motes->IsVisible());
	}
	return true;
}

#endif
