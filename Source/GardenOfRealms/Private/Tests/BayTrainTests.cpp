#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmBayTrainVisual.h"
#include "Art/RealmRailTankVisual.h"
#include "Art/RealmScoutVisual.h"
#include "Art/RealmWheelContact.h"
#include "Core/RealmBlockout.h"
#include "Units/RealmUnit.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "StaticMeshResources.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayTrainAssets, "GardenOfRealms.Art.BayTrainAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayTrainAssets::RunTest(const FString& Parameters)
{
	TSet<FName> Palette;
	for (const TCHAR* Part : {TEXT("Mesh"), TEXT("Cab"), TEXT("Coach"), TEXT("Tail"), TEXT("Rails")})
	{
		const FName Name(Part);
		const FString Key = FString(TEXT("BAY_Train_")) + Part;
		const FString Path = (Name == TEXT("Mesh") ? TEXT("/Game/Environment/Bay/") : TEXT("/Game/Environment/Bay/BayTrain/")) + Key;
		if (!TestTrue(Key, FPackageName::DoesPackageExist(Path)))
		{
			continue;
		}
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Key));
		if (!TestNotNull(Key, Mesh))
		{
			continue;
		}
		TestEqual(Key + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
		for (const auto& Slot : Mesh->GetStaticMaterials())
		{
			if (TestTrue(Key + TEXT(" original paint"), Slot.MaterialInterface
				&& Slot.MaterialInterface->GetName().StartsWith(TEXT("MI_Realm_train"))))
			{
				Palette.Add(Slot.MaterialInterface->GetFName());
				if (Name == TEXT("Cab") || Name == TEXT("Coach") || Name == TEXT("Tail"))
				{
					const auto* Parent = Slot.MaterialInterface->GetMaterial();
					TestTrue(TEXT("Rolling stock can fade at the levee"), Parent && Parent->GetBlendMode() == BLEND_Masked
						&& Parent->DitherOpacityMask);
				}
			}
		}
		const FBox Bounds = Mesh->GetBoundingBox();
		TestTrue(Key + TEXT(" base pivot"), FMath::IsNearlyZero(Bounds.Min.Z, .1));
		if (Name == TEXT("Mesh"))
		{
			TestTrue(TEXT("Reference footprint"), Bounds.GetSize().Equals({3000.,327.6,373.85}, .1));
		}
		else if (Name == TEXT("Rails"))
		{
			TestTrue(TEXT("Seamless ten metre rails"), Bounds.GetSize().Equals({1000.,308.,22.}, .1));
			// Check the crossing itself. Rail heads alone give the same bounding box.
			if (TestTrue(TEXT("Track render data"), Mesh->GetRenderData() && Mesh->GetNumLODs() > 0))
			{
				const auto& LOD = Mesh->GetRenderData()->LODResources[0];
				const auto& Positions = LOD.VertexBuffers.PositionVertexBuffer;
				const auto Indices = LOD.IndexBuffer.GetArrayView();
				double Area = 0.;
				for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
				{
					const FVector A(Positions.VertexPosition(Indices[I]));
					const FVector B(Positions.VertexPosition(Indices[I + 1]));
					const FVector C(Positions.VertexPosition(Indices[I + 2]));
					if (FMath::IsNearlyEqual(A.Z, 21.8, .01) && FMath::IsNearlyEqual(B.Z, 21.8, .01)
						&& FMath::IsNearlyEqual(C.Z, 21.8, .01))
					{
						Area += .5 * FMath::Abs(FVector::CrossProduct(B - A, C - A).Z);
					}
				}
				// One 217 cm centre lane and two 26.8 cm shoulders, 2 mm below the rail heads.
				TestEqual(TEXT("Paved crossing and shoulders (cm2)"), Area, 270600., 1.);
			}
		}
		else
		{
			TestTrue(TEXT("Car fits the platform"), Bounds.GetSize().Equals({1000.,327.6,Name == TEXT("Cab") ? 350.8 : 351.85}, .1));
		}
		if (Name == TEXT("Cab"))
		{
			const auto* Coach = Mesh->FindSocket(TEXT("Coach"));
			const auto* Tail = Mesh->FindSocket(TEXT("Tail"));
			TestTrue(TEXT("Trailing coach couplings"), Coach && Tail && Coach->RelativeLocation.Equals({-1000.,0.,0.}, .1)
				&& Tail->RelativeLocation.Equals({-2000.,0.,0.}, .1));
		}
	}
	TestEqual(TEXT("Local train palette"), Palette.Num(), 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayTrainRoute, "GardenOfRealms.Art.BayTrainRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayTrainRoute::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 800))))
	{
		return false;
	}
	Battle.Nav->ConfigureBay(2);
	AActor* Train = nullptr;
	for (TActorIterator<AActor> It(Battle.World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("BayTrain")))
		{
			TestNull(TEXT("One departure on repeat setup"), Train);
			Train = *It;
		}
	}
	if (!TestNotNull(TEXT("Departure from the station"), Train))
	{
		return false;
	}
	auto* Departure = CastChecked<ARealmBayTrainVisual>(Train);
	for (int64 Step : {0, 1, 115, 220, 230, 239, 240, 3600, 120})
	{
		Departure->Refresh(Step, 0);
		int32 I = 0;
		for (const TCHAR* Name : {TEXT("Cab"), TEXT("Coach"), TEXT("Tail")})
		{
			const auto Cars = Train->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
			if (!TestEqual(Name, Cars.Num(), 1))
			{
				return false;
			}
			const auto* Car = CastChecked<UStaticMeshComponent>(Cars[0]);
			const bool bShow = Step > 0 && Step < 240;
			TestEqual(TEXT("Only one opening departure"), Car->IsVisible(), bShow);
			if (bShow)
			{
				const FVector Point(-10500., 1000. + 43.75 * Step - 1000. * I, 22.);
				TestTrue(TEXT("Clock or restored snapshot locates each car"), Car->GetComponentLocation().Equals(Point, .1));
				const auto& Values = Car->GetCustomPrimitiveData().Data;
				const float Fade = Values.IsEmpty() ? 0.f : Values[0];
				TestTrue(TEXT("One-second exit fade"), FMath::IsNearlyEqual(Fade, FMath::SmoothStep(220.f, 240.f, float(Step)), .001f));
			}
			++I;
		}
	}
	TInlineComponentArray<UStaticMeshComponent*> Pieces(Train);
	for (const auto* Part : Pieces)
	{
		TestTrue(TEXT("Train has no gameplay collision"), Part->IsRegistered() && !Part->CanEverAffectNavigation()
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->GetGenerateOverlapEvents());
	}
	const auto Rails = Train->GetComponentsByTag(UInstancedStaticMeshComponent::StaticClass(), TEXT("Rails"));
	if (!TestEqual(TEXT("One track batch"), Rails.Num(), 1))
	{
		return false;
	}
	auto* Track = CastChecked<UInstancedStaticMeshComponent>(Rails[0]);
	TestEqual(TEXT("Fourteen bays"), Track->GetInstanceCount(), 14);
	for (int32 I = 0; I < Track->GetInstanceCount(); ++I)
	{
		FTransform Pose;
		TestTrue(TEXT("Track continues through hall and levee"), Track->GetInstanceTransform(I, Pose, true)
			&& Pose.GetLocation().Equals({-10500.,-1500. + 1000. * I,0.}, .1)
			&& Pose.GetUnitAxis(EAxis::X).Y > .999);
	}
	for (double Y : {-1500., 0., 6000., 11500.})
	{
		for (double X : {-10618., -10382.})
		{
			TestTrue(TEXT("Tyre touches the rail head"), FMath::IsNearlyEqual(
				RealmHubHeight(Battle.World, FVector(X,Y,0.), 0., 42.), 64., .1));
		}
	}
	for (const FVector& Point : {FVector(-10500.,-2200.,0.), FVector(-10500.,12200.,0.), FVector(-10000.,6000.,0.)})
	{
		TestTrue(TEXT("No wheel lift off the track"), FMath::IsNearlyEqual(RealmHubHeight(Battle.World, Point, 0., 42.), 42., .1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayTrainContact, "GardenOfRealms.Art.BayTrainContact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayTrainContact::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 801))))
	{
		return false;
	}
	auto Spawn = [&](FName Name)
	{
		auto* Unit = Battle.World->SpawnActor<ARealmUnit>();
		Unit->Initialize(0, Name);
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
	auto Inspect = [&](ARealmUnit* Unit, FName Name, int32 Count, double Height)
	{
		const auto Parts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		TestEqual(TEXT("Running gear present"), Parts.Num(), Count);
		for (auto* Part : Parts)
		{
			const FVector Hub = CastChecked<UStaticMeshComponent>(Part)->GetComponentLocation();
			TestTrue(Name.ToString() + TEXT(" at ") + Hub.ToString(), FMath::IsNearlyEqual(Hub.Z, Height, .5));
		}
	};
	for (double X : {-10500., -9700.})
	{
		const FVector Stop(X, 6000., 0.);
		// A short eastbound movement aligns the wheels and the two track belts with the rails.
		for (const FVector& Position : {Stop - FVector(0.,150.,0.), Stop})
		{
			Scout->SetActorLocation(Position);
			Tank->SetActorLocation(Position);
			Wheels->Present(.05f, false, false, 500);
			Tracks->Present(.05f, 0, 500, FVector::ZeroVector);
		}
		const double Base = X == -10500. ? 22. : 0.;
		Inspect(Scout, TEXT("ScoutWheel"), 4, Base + 42.);
		Inspect(Tank, TEXT("TankTrack"), 2, Base + 50.);
		TestTrue(TEXT("No change to navigation height"), Scout->GetActorLocation().Equals(Stop)
			&& Tank->GetActorLocation().Equals(Stop));
	}
	// Crossing at right angles puts the rail heads between the previous front/rear samples.
	for (double Direction : {-1., 1.})
	{
		const FVector Crossing(-10500.,6000.,0.);
		for (const FVector& Position : {Crossing - FVector(Direction * 150.,0.,0.), Crossing})
		{
			Tank->SetActorLocation(Position);
			Tracks->Present(.05f, 0, 500, FVector::ZeroVector);
		}
		Inspect(Tank, TEXT("TankTrack"), 2, 72.);
	}
	// Inspect the low edge of both moving belts on entry, straddling and exit.
	for (const FVector& Travel : {FVector(1.,0.,0.), FVector(.8,.6,0.)})
	{
		for (double Offset : {-320., -230., -105., 0., 105., 230., 320.})
		{
			const FVector Stop(-10500. + Offset,6000.,0.);
			for (const FVector& Position : {Stop - Travel * 100., Stop})
			{
				Tank->SetActorLocation(Position);
				Tracks->Present(.05f, 0, 500, FVector::ZeroVector);
			}
			double Worst = 0.;
			for (auto* Part : Tank->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TankTrack")))
			{
				const auto& Pose = CastChecked<UStaticMeshComponent>(Part)->GetComponentTransform();
				for (double Edge : {-43., 0., 43.})
				{
					for (int32 X = -200; X <= 200; X += 5)
					{
						const FVector Foot = Pose.TransformPositionNoScale({double(X),Edge,-50.});
						if (FMath::Abs(Foot.X + 10500.) <= 154.)
						{
							Worst = FMath::Max(Worst, 22. - Foot.Z);
						}
					}
				}
			}
			TestTrue(FString::Printf(TEXT("Belt clearance at %.0f cm, depth %.3f"), Offset, Worst), Worst <= .5);
		}
	}
	return true;
}

#endif
