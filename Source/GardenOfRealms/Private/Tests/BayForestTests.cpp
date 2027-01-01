#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmBayStationVisual.h"
#include "Art/RealmRailTankVisual.h"
#include "Art/RealmScoutVisual.h"
#include "Core/RealmMatchTravel.h"
#include "Units/RealmUnit.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayForestAssets, "GardenOfRealms.Art.BayForestAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayForestAssets::RunTest(const FString& Parameters)
{
	UStaticMesh* Assembly = nullptr;
	for (const TCHAR* Part : {TEXT("Mesh"), TEXT("Fir"), TEXT("Pine"), TEXT("Trail"), TEXT("Glade"), TEXT("Sign")})
	{
		const FString Key = FString(TEXT("BAY_Forest_")) + Part;
		const bool bAssembly = Key == TEXT("BAY_Forest_Mesh");
		const FString Path = (bAssembly ? TEXT("/Game/Environment/Bay/") : TEXT("/Game/Environment/Bay/BayForest/")) + Key;
		if (!TestTrue(Key, FPackageName::DoesPackageExist(Path)))
		{
			continue;
		}
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Key));
		if (!TestNotNull(Key, Mesh))
		{
			continue;
		}
		TestEqual(Key + TEXT(" LOD count"), Mesh->GetNumLODs(), 3);
		TestFalse(Key + TEXT(" palette"), Mesh->GetStaticMaterials().IsEmpty());
		for (const auto& Slot : Mesh->GetStaticMaterials())
		{
			TestTrue(Key + TEXT(" forest material"), Slot.MaterialInterface && Slot.MaterialInterface->GetName().StartsWith(TEXT("MI_Realm_grove")));
		}
		if (bAssembly)
		{
			Assembly = Mesh;
			continue;
		}
		TestTrue(Key + TEXT(" socket"), Assembly && Assembly->FindSocket(FName(Part)));
		const FBox Box = Mesh->GetBoundingBox();
		const FVector Size = Box.GetSize();
		TestTrue(Key + TEXT(" ground pivot"), FMath::Abs(Box.Min.Z) < .1 && Box.GetCenter().Size2D() < 1.);
		if (Key.EndsWith(TEXT("Trail")) || Key.EndsWith(TEXT("Glade")))
		{
			const bool bPath = Key.EndsWith(TEXT("Trail"));
			TestTrue(Key + TEXT(" follows the actual woodland footprint"), FMath::IsNearlyEqual(Size.X, bPath ? 4000. : 1500., 1.)
				&& FMath::IsNearlyEqual(Size.Y, bPath ? 800. : 1500., 1.) && Size.Z <= 3.);
		}
		else if (Key.EndsWith(TEXT("Sign")))
		{
			TestTrue(TEXT("Sign fits the verge"), Size.X < 300. && Size.Y < 200. && Size.Z < 300.);
		}
		else
		{
			TestTrue(TEXT("Tree fits the entrance setback"), Size.X <= 380. && Size.Y <= 380. && FMath::IsNearlyEqual(Size.Z, 600., .5));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayForestLayout, "GardenOfRealms.Art.BayForestLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayForestLayout::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (int32 Count = 2; Count <= 5; ++Count)
	{
		const FString Path = FString::Printf(TEXT("/Game/Data/Maps/DA_BAY_%d.DA_BAY_%d"), Count, Count);
		const auto* Asset = LoadObject<URealmLayout>(nullptr, *Path);
		FRealmLayoutData Sites;
		if (!TestTrue(*Path, Asset && Asset->Resolve(TEXT("BAY"), Count, Sites)))
		{
			return false;
		}
		FOfflineWorld Battle(*Data);
		auto* World = Battle.World;
		auto Tree = [World](FVector Point, FName Name, FVector Scale)
		{
			auto* Actor = World->SpawnActor<AStaticMeshActor>(Point, FRotator::ZeroRotator);
			auto* Mesh = Actor->GetStaticMeshComponent();
			Mesh->SetMobility(EComponentMobility::Movable);
			Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")));
			const FString Material = TEXT("/Game/Environment/Bay/Surface/") + Name.ToString() + TEXT(".") + Name.ToString();
			Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, *Material));
			Mesh->SetWorldScale3D(Scale);
			Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			return Mesh;
		};
		auto* Base = Tree({-7916.65,-16598.3,228.52}, TEXT("MI_Pine"), {3.257,3.257,4.57});
		auto* Crown = Tree({-7916.65,-16598.3,362.47}, TEXT("MI_Fern"), {2.784,2.784,3.257});
		auto* HallProxy = Tree({-10221.,-360.,115.}, TEXT("MI_Fern"), {.6,.6,.6});
		TestTrue(TEXT("Original seedling belongs to the station kit"),
			ARealmBayStationVisual::Install(World) && HallProxy->GetOwner()->IsHidden());
		// Install the same profile after the hall has already retired its own proxies.
		auto* Seedling = Tree({-10221.,-360.,115.}, TEXT("MI_Fern"), {.6,.6,.6});
		auto* Other = Tree({-8000.,-17000.,228.52}, TEXT("MI_Pine"), {3.,3.,4.57});
		auto* LoneTop = Tree({-7930.,-16898.3,362.47}, TEXT("MI_Fern"), {2.784,2.784,3.257});
		Battle.Nav->Configure(Data, false);
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			Battle.Nav->ConfigureBay(Count);
			for (const auto& Site : Sites.Woodlands)
			{
				FRealmBlockout::Woodland(World, Site.Center, Site.Direction);
			}
		}
		AActor* Field = nullptr;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("BayForest")))
			{
				TestNull(TEXT("Single forest"), Field);
				Field = *It;
			}
		}
		if (!TestNotNull(TEXT("Forest installed"), Field))
		{
			return false;
		}
		for (auto* Original : {Base, Crown})
		{
			TestTrue(TEXT("Proxy hidden with collision intact"), !Original->IsVisible() && Original->GetOwner()->IsHidden()
				&& Original->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics && Original->GetOwner()->GetActorEnableCollision());
		}
		for (auto* Untouched : {Seedling, Other, LoneTop})
		{
			TestTrue(Untouched->GetName() + TEXT(" unrelated cone unchanged"), Untouched->IsVisible() && !Untouched->GetOwner()->IsHidden());
		}
		int32 Trees = 0;
		TInlineComponentArray<UInstancedStaticMeshComponent*> Batches(Field);
		TestEqual(TEXT("Five batches"), Batches.Num(), 5);
		for (const auto* Batch : Batches)
		{
			TestTrue(TEXT("Presentation only"), Batch->IsRegistered() && !Batch->CanEverAffectNavigation()
				&& !Batch->GetGenerateOverlapEvents() && Batch->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			if (Batch->ComponentHasTag(TEXT("Fir")) || Batch->ComponentHasTag(TEXT("Pine")))
			{
				Trees += Batch->GetInstanceCount();
				continue;
			}
			if (Batch->ComponentHasTag(TEXT("Sign")))
			{
				TestEqual(TEXT("Two bank signs"), Batch->GetInstanceCount(), 2);
				for (int32 I = 0; I < 2; ++I)
				{
					FTransform T;
					TestTrue(TEXT("Each arrow points through the entrance without narrowing it"), Batch->GetInstanceTransform(I,T,true)
						&& T.GetUnitAxis(EAxis::X).Y * T.GetLocation().Y < -2800. && FMath::Abs(T.GetLocation().X + 10500.) >= 510.);
				}
				continue;
			}
			if (!TestEqual(TEXT("One strip and circle per seat"), Batch->GetInstanceCount(), Count))
			{
				return false;
			}
			for (int32 I = 0; I < Count; ++I)
			{
				FTransform T;
				const auto& Site = Sites.Woodlands[I];
				TestTrue(TEXT("Site centre, direction and real scale"), Batch->GetInstanceTransform(I,T,true)
					&& FVector::Dist2D(T.GetLocation(), Site.Center) < .1 && T.GetUnitAxis(EAxis::X).Equals(Site.Direction, .001)
					&& T.GetScale3D().Equals(FVector::OneVector));
				if (I == 0 && (Count == 3 || Count == 5))
				{
					TestTrue(TEXT("Clear the salt gates and moss island"), T.GetLocation().Z > (Count == 3 ? 22.6 : 35.));
				}
			}
		}
		TestEqual(TEXT("One paired map tree plus both verges"), Trees, 1 + Count * 18);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayForestContact, "GardenOfRealms.Art.BayForestContact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayForestContact::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 796))))
	{
		return false;
	}
	auto Spawn = [&](FName Type)
	{
		auto* Unit = Battle.World->SpawnActor<ARealmUnit>();
		Unit->Initialize(0, Type);
		Unit->SetMaxHealth(500);
		FRealmBlockout::Dress(Unit, Data);
		return Unit;
	};
	auto* Scout = Spawn(TEXT("FED_U02"));
	auto* Tank = Spawn(TEXT("FED_U06"));
	auto* Wheels = Scout->FindComponentByClass<URealmScoutVisual>();
	auto* Tracks = Tank->FindComponentByClass<URealmRailTankVisual>();
	if (!TestTrue(TEXT("Both road rigs"), Wheels && Tracks))
	{
		return false;
	}
	auto Check = [&](ARealmUnit* Unit, FName Name, int32 Count, double Height)
	{
		const auto Parts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		TestEqual(TEXT("Running gear present"), Parts.Num(), Count);
		for (auto* Part : Parts)
		{
			const FVector Hub = CastChecked<UStaticMeshComponent>(Part)->GetComponentLocation();
			TestTrue(Name.ToString() + TEXT(" follows trail at ") + Hub.ToString(), FMath::IsNearlyEqual(Hub.Z, Height, .5));
		}
	};
	for (int32 Seats = 2; Seats <= 5; ++Seats)
	{
		const FString Path = FString::Printf(TEXT("/Game/Data/Maps/DA_BAY_%d.DA_BAY_%d"), Seats, Seats);
		const auto* Layout = LoadObject<URealmLayout>(nullptr, *Path);
		FRealmLayoutData Sites;
		if (!TestTrue(*Path, Layout && Layout->Resolve(TEXT("BAY"), Seats, Sites)))
		{
			return false;
		}
		const auto& Site = Sites.Woodlands[0];
		FRealmBlockout::Woodland(Battle.World, Site.Center, Site.Direction);
		const double Base = Seats == 3 ? 24. : Seats == 5 ? 37. : 0.;
		const FVector Side(-Site.Direction.Y, Site.Direction.X, 0.);
		for (const FVector Offset : {FVector::ZeroVector, Site.Direction * 1200., Side * 1500.})
		{
			const FVector Ground = Site.Center + Offset;
			const double Height = Offset.Size2D() < 1300. ? Base + 5. : 0.;
			Scout->SetActorLocation(Ground);
			Tank->SetActorLocation(Ground);
			Wheels->Present(.05f, false, false, 500);
			Tracks->Present(.05f, 0, 500, FVector::ZeroVector);
			Check(Scout, TEXT("ScoutWheel"), 4, Height + 42.);
			Check(Tank, TEXT("TankTrack"), 2, Height + 50.);
			TestTrue(TEXT("Simulation remains on the flat shore"), Scout->GetActorLocation().Equals(Ground)
				&& Tank->GetActorLocation().Equals(Ground));
		}
	}
	return true;
}

#endif
