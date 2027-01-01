#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWorldBloomAssets, "GardenOfRealms.Art.WorldBloomAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmWorldBloomAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("EMR_B12")) : nullptr;
	auto Load = [&](const FString& Name)
	{
		const FString Key = TEXT("EMR_B12_") + Name;
		const FString Path = TEXT("/Game/Civilizations/Emerald/") + (Name == TEXT("Mesh") ? FString() : TEXT("WorldBloom/"))
			+ Key + TEXT(".") + Key;
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (TestNotNull(Key, Mesh))
		{
			TestEqual(Key + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
		}
		return Mesh;
	};
	const auto* Hull = Load(TEXT("Mesh"));
	const auto* Base = Load(TEXT("Base"));
	if (!TestNotNull(TEXT("World tree altar"), Spec) || !Hull || !Base)
	{
		return false;
	}
	const FBox Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Single bloom grounded in the five by five site"), FMath::Abs(Bounds.Min.Z) < .2
		&& Bounds.Max.Z > 820. && Bounds.GetSize().X > 860. && Bounds.GetSize().Y > 860.
		&& FMath::Max(-Bounds.Min.X, Bounds.Max.X) <= Spec->Grid.X * 100. + .1
		&& FMath::Max(-Bounds.Min.Y, Bounds.Max.Y) <= Spec->Grid.Y * 100. + .1);
	TestTrue(TEXT("Base carries seat colour and neutral wreck material"), Base->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE
		&& Base->GetMaterialIndex(TEXT("slate")) != INDEX_NONE);
	for (const auto* Key : {TEXT("Stump"), TEXT("Bowl"), TEXT("Heart"), TEXT("Seeds"), TEXT("Petal0"), TEXT("Petal1"),
		TEXT("Petal2"), TEXT("Petal3"), TEXT("Petal4"), TEXT("Petal5"), TEXT("Petal6"), TEXT("Petal7")})
	{
		const auto* Mesh = Load(Key);
		const auto* Pivot = Base->FindSocket(Key);
		const auto* Ref = Hull->FindSocket(Key);
		if (!TestTrue(FString::Printf(TEXT("Shared %s pivot"), Key), Mesh && Pivot && Ref
			&& Ref->RelativeLocation.Equals(Pivot->RelativeLocation, .2)))
		{
			return false;
		}
		if (FName(Key) == TEXT("Heart"))
		{
			const auto* Emitter = Mesh->FindSocket(TEXT("Emitter"));
			const auto* Fixed = Base->FindSocket(TEXT("Emitter"));
			const auto* Source = Hull->FindSocket(TEXT("Emitter"));
			const auto* Seeds = Base->FindSocket(TEXT("Seeds"));
			TestTrue(TEXT("Seed origin follows the heart emitter"), Emitter && Fixed && Source && Seeds
				&& Fixed->RelativeLocation.Equals(Pivot->RelativeLocation + Emitter->RelativeLocation, .2)
				&& Fixed->RelativeLocation.Equals(Source->RelativeLocation, .2)
				&& Fixed->RelativeLocation.Equals(Seeds->RelativeLocation, .2)
				&& Fixed->RelativeLocation.Z > 700.);
		}
		if (FString(Key).StartsWith(TEXT("Petal")))
		{
			const double Angle = FCString::Atoi(Key + 5) * 45.;
			const FVector Radius = FRotator(0., Angle, 0.).RotateVector(FVector(110., 0., 0.));
			TestTrue(TEXT("Petal hinge points radially out from a single bud"),
				Pivot->RelativeLocation.Equals(Radius + FVector(0., 0., 492.), .2) && Mesh->GetBoundingBox().GetSize().Z > 300.);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWorldBloomAssembly, "GardenOfRealms.Art.WorldBloomAssembly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmWorldBloomAssembly::RunTest(const FString& Parameters)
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
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(FVector(3750., -7160., 0.), FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("EMR_B12"));
	Site->SetMaxHealth(2500);
	Site->ApplyDamagePoints(1400);
	Match.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
	FRealmBlockout::Populate(Match.World, Data, Match.Lines);
	FRealmBlockout::Dress(Site, Data);
	auto Part = [](ARealmBuilding* Actor, const FString& Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), FName(*(TEXT("Bloom") + Name)));
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	for (const auto* Name : {TEXT("Base"), TEXT("Stump"), TEXT("Bowl"), TEXT("Heart"), TEXT("Seeds"),
		TEXT("Petal0"), TEXT("Petal1"), TEXT("Petal2"), TEXT("Petal3"), TEXT("Petal4"), TEXT("Petal5"), TEXT("Petal6"), TEXT("Petal7")})
	{
		const auto* Piece = Part(Site, Name);
		if (!TestTrue(FString::Printf(TEXT("One decorative %s component"), Name), Piece && Piece->GetStaticMesh()
			&& Piece->GetStaticMesh()->GetName() == FString(TEXT("EMR_B12_")) + Name
			&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation()))
		{
			return false;
		}
	}
	const auto* Base = Part(Site, TEXT("Base"));
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat stripe assigned"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	const auto* Bowl = Part(Site, TEXT("Bowl"));
	const auto* Heart = Part(Site, TEXT("Heart"));
	const auto* Seeds = Part(Site, TEXT("Seeds"));
	TestTrue(TEXT("Existing damaged altar skips construction and keeps its tilt"),
		Bowl->IsVisible() && Heart->IsVisible() && FMath::IsNearlyEqual(Bowl->GetRelativeRotation().Roll, 12., .2)
		&& Part(Site, TEXT("Stump"))->GetRelativeScale3D().Equals(FVector::OneVector));
	TestTrue(TEXT("Restoring an altar never replays a launch"), !Seeds->IsVisible()
		&& Seeds->GetComponentLocation().Equals(Heart->GetSocketLocation(TEXT("Emitter")), .2));
	auto* NewSite = Match.World->SpawnActor<ARealmBuilding>(FVector(-3100., -5200., 0.), FRotator::ZeroRotator);
	NewSite->Initialize(0, TEXT("EMR_B12"));
	NewSite->SetMaxHealth(2500);
	Match.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(NewSite);
	const auto* Stump = Part(NewSite, TEXT("Stump"));
	const auto* Bud = Part(NewSite, TEXT("Heart"));
	TestTrue(TEXT("Freshly built stump starts below the bud without flashing a complete flower"),
		Stump && Bud && Stump->GetRelativeScale3D().Z < .15 && !Bud->IsVisible());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWorldBloomRestore, "GardenOfRealms.Art.WorldBloomRestore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmWorldBloomRestore::RunTest(const FString& Parameters)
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
	const uint32 Id = Match.Building(TEXT("_B12"), FVector(-3400., 0., 0.));
	auto* Site = CastChecked<ARealmBuilding>(Match.Registry->Find(Id));
	Site->SetMaxHealth(2500);
	Match.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
	auto Advance = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Match.Civ->AdvanceOneStep();
			Match.Combat->ResolveStep(Match.State->Step() + 1);
		}
	};
	Advance(3601);
	Match.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Ability;
	Order.Sequence = 1;
	Order.DefinitionId = TEXT("EMR_A17");
	Order.Destination = FVector::ZeroVector;
	Order.UnitIds = {Id};
	if (!TestTrue(TEXT("Launch before restoring presentation"), Match.Router->Submit(0, Order) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	Advance(10);
	Match.Nav->AfterVision.Broadcast(Match.State->Step());
	TestTrue(TEXT("Restore during the seed flight window"), Player->ObservedAreas() == 1
		&& Match.Civ->AbilityCooldown(*Site) == 3590);
	FRealmBlockout::Populate(Match.World, Data, Match.Lines);
	const auto Seeds = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("BloomSeeds"));
	const auto Petals = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("BloomPetal0"));
	TestTrue(TEXT("No replay while restored healing continues"), Seeds.Num() == 1 && Petals.Num() == 1
		&& !CastChecked<UStaticMeshComponent>(Seeds[0])->IsVisible()
		&& FMath::Abs(CastChecked<UStaticMeshComponent>(Petals[0])->GetRelativeRotation().Pitch) < 12.);
	return true;
}

#endif
