#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmMatchTravel.h"
#include "Tests/RealmOfflineWorld.h"
#include "Tests/HaulerContact.h"
#include "Network/RealmSeatView.h"
#include "Art/RealmHaulerVisual.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHaulerArtTest, "GardenOfRealms.Art.Hauler",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmHaulerArtTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto& Harvest = Battle.Match.Harvest;
	const uint32 Id = Harvest.GetWorkers(0)[0];
	auto* Truck = Battle.World->GetSubsystem<URealmEntityRegistry>()->Find(Id);
	FRealmBlockout::Dress(Truck, Data);
	TInlineComponentArray<UStaticMeshComponent*> Parts(Truck);
	int32 Wheels = 0;
	UStaticMeshComponent* Rear = nullptr;
	UStaticMeshComponent* Cargo = nullptr;
	for (auto* Part : Parts)
	{
		TestTrue(TEXT("Cosmetic components do not block picking"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		if (Part->ComponentHasTag(TEXT("HaulerWheel")))
		{
			++Wheels;
			if (Part->GetRelativeLocation().X < -100.)
			{
				Rear = Part;
			}
		}
		if (Part->ComponentHasTag(TEXT("HaulerCargo")))
		{
			Cargo = Part;
		}
	}
	TestEqual(TEXT("Six independent wheels"), Wheels, 6);
	if (!TestTrue(TEXT("Empty truck starts without visible crystals"), Rear && Cargo && !Cargo->IsVisible()))
	{
		return false;
	}
	auto* Hopper = Cargo->GetAttachParent();
	const uint32 Mine = Harvest.AddDeposit(Truck->GetActorLocation() + FVector(300,550,0), 100, 0);
	Battle.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	FRealmOrder Gather;
	Gather.Kind = ERealmOrderKind::Interact;
	Gather.Sequence = 1;
	Gather.UnitIds = {Id};
	Gather.TargetEntityId = Mine;
	if (!TestTrue(TEXT("Order an actual delivery"),
		Battle.World->GetSubsystem<URealmOrderRouter>()->Submit(0, Gather) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	int32 LoadedAt = 0;
	int32 Tipping = 0;
	double Travel = 0.;
	double Rotation = 0.;
	for (int32 Step = 1; Step <= 400; ++Step)
	{
		const auto Start = Truck->GetActorLocation();
		const auto StartAngle = Rear->GetRelativeRotation().Quaternion();
		Battle.Nav->Step();
		Travel += FVector::Distance(Start, Truck->GetActorLocation());
		Rotation += StartAngle.AngularDistance(Rear->GetRelativeRotation().Quaternion());
		const auto Amount = Harvest.Cargo(Id);
		if (!TestEqual(TEXT("No early cargo removal"), Cargo->IsVisible(), Amount > 0))
		{
			return false;
		}
		if (Amount && !LoadedAt)
		{
			LoadedAt = Step;
			const auto View = FRealmSeatView::Build(0, Harvest, Battle.Match.Production);
			TestTrue(TEXT("Full load in seat view"), View.Entities.ContainsByPredicate([Id](const auto& Item)
			{
				return Item.Id == Id && Item.bFullAtLoading && Item.CarriedCrystals == 100;
			}));
		}
		if (Amount && FMath::Abs(Hopper->GetRelativeRotation().Roll) > 30.)
		{
			++Tipping;
		}
		if (LoadedAt && !Amount)
		{
			AddInfo(FString::Printf(TEXT("Hauler load %d credit %d tilt %d distance %.2f wheel %.2f"),
				LoadedAt, Step, Tipping, Travel, Rotation * 54.));
			return TestTrue(TEXT("Wheels track the trip until one delivery"), Tipping > 0 && Travel > 900.
				&& FMath::IsNearlyEqual(Travel, Rotation * 54., .1)
				&& Harvest.GetEconomy(0)->GetCollected() == 100);
		}
	}
	AddError(TEXT("Truck never completed its trip"));
	return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHaulerRampTest, "GardenOfRealms.Art.HaulerRamp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmHaulerRampTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto* Truck = Battle.World->GetSubsystem<URealmEntityRegistry>()->Find(Battle.Match.Harvest.GetWorkers(0)[0]);
	Truck->SetActorLocation(FVector(170,-3200,0));
	FRealmBlockout::Dress(Truck, Data);
	auto* Rig = Truck->FindComponentByClass<URealmHaulerVisual>();
	TInlineComponentArray<UStaticMeshComponent*> Parts(Truck);
	TArray<UStaticMeshComponent*> Wheels;
	UStaticMeshComponent* Body = nullptr;
	UStaticMeshComponent* Cargo = nullptr;
	for (auto* Part : Parts)
	{
		if (Part->ComponentHasTag(TEXT("HaulerWheel")))
		{
			Wheels.Add(Part);
		}
		if (Part->ComponentHasTag(TEXT("HaulerChassis")))
		{
			Body = Part;
		}
		if (Part->ComponentHasTag(TEXT("HaulerCargo")))
		{
			Cargo = Part;
		}
	}
	if (!TestTrue(TEXT("Rig and all six wheels"), Rig && Body && Cargo && Wheels.Num() == 6))
	{
		return false;
	}
	// Measure the closest deck point independently of the suspension solver.
	double MaxGap = 0.;
	double MaxSlip = 0.;
	int32 Samples = 0;
	for (int32 Direction : {1, -1})
	{
		for (int32 I = 1; I <= 320; ++I)
		{
			const double Y = Direction * (-3200. + I * 20.);
			const double Z = FRealmRoadGraph::SurfaceZ(Y);
			const FVector Start = Wheels[0]->GetComponentLocation();
			const auto StartAngle = Wheels[0]->GetRelativeRotation().Quaternion();
			Truck->SetActorLocation(FVector(170,Y,Z));
			Rig->UpdateHaul(0, false, 0, 0);
			for (const auto* Wheel : Wheels)
			{
				MaxGap = FMath::Max(MaxGap, HaulerContactError(Wheel->GetComponentLocation()));
				++Samples;
			}
			if (I > 2)
			{
				const double Arc = 54. * StartAngle.AngularDistance(Wheels[0]->GetRelativeRotation().Quaternion());
				MaxSlip = FMath::Max(MaxSlip, FMath::Abs(Arc - FVector::Distance(Start, Wheels[0]->GetComponentLocation())));
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Ramp samples %d gap %.4f cm slip %.4f cm"), Samples, MaxGap, MaxSlip));
	TestTrue(TEXT("Contact across ramp seams"), MaxGap < .1);
	TestTrue(TEXT("Rolling on ramp seams"), MaxSlip < .1);
	for (double Y : {-2900., -2050., -1430., 0., 1560., 2450., 2850.})
	{
		Truck->SetActorLocation(FVector(-19500., Y, .5 * FRealmRoadGraph::SurfaceZ(Y)));
		Rig->UpdateHaul(0, false, 0, 0);
		for (const auto* Wheel : Wheels)
		{
			TestTrue(TEXT("Lower ridge profile"), HaulerContactError(Wheel->GetComponentLocation(), .5) < .1);
		}
	}
	// The ground-level route under the bridge must never inherit deck height.
	Truck->SetActorLocation(FVector(170,0,0));
	Rig->UpdateHaul(100, true, 0, 0);
	Truck->SetActorLocation(FVector(170,25,0));
	Rig->UpdateHaul(100, true, 0, 0);
	const auto Before = Body->GetRelativeRotation().Pitch;
	const auto WheelRotation = Wheels.Last()->GetRelativeRotation();
	Rig->UpdateHaul(100, true, 0, 0);
	const auto Dip = Body->GetRelativeRotation().Pitch;
	for (int32 I = 0; I < 20; ++I)
	{
		Rig->UpdateHaul(100, true, 0, 0);
	}
	TestTrue(TEXT("Loaded stop keeps cargo and lets suspension settle"), Cargo->IsVisible() && Before > Dip
		&& FMath::IsNearlyEqual(Body->GetRelativeRotation().Pitch, 1.3, .02)
		&& WheelRotation.Equals(Wheels.Last()->GetRelativeRotation(), .01));
	for (auto* Wheel : Wheels)
	{
		TestTrue(TEXT("Old road stays at grade"), FMath::IsNearlyEqual(Wheel->GetComponentLocation().Z, 54., .1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSampleTest, "GardenOfRealms.Art.FiveSamples",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSampleTest::RunTest(const FString& Parameters)
{
	struct FSample
	{
		const TCHAR* Folder;
		const TCHAR* Key;
		const TCHAR* Anchors;
		double MinLength;
		double MaxLength;
		bool bRigged;
	};
	const FSample Samples[] = {
		{TEXT("Civilizations/Federation"), TEXT("FED_U01_Mesh"), TEXT("Cargo"), 280., 520., false},
		{TEXT("Civilizations/Federation"), TEXT("FED_B07_Mesh"), TEXT("Exit AirExit Crane Relay"), 730., 1040., false},
		{TEXT("Civilizations/Emerald"), TEXT("EMR_U09_Mesh"), TEXT("Workshop Winch_L Winch_R"), 540., 990., true},
		{TEXT("Civilizations/Emerald"), TEXT("EMR_B01_Mesh"), TEXT("Exit Beacon"), 980., 1280., false},
		{TEXT("Environment/Bay"), TEXT("BAY_BridgeSpan"), TEXT("Deck Underpass"), 820., 1100., false}
	};
	int32 ValidSamples = 0;
	int32 MissingSockets = 0;
	for (const auto& Sample : Samples)
	{
		const FString Path = FString::Printf(TEXT("/Game/%s/%s.%s"), Sample.Folder, Sample.Key, Sample.Key);
		auto* Object = LoadObject<UObject>(nullptr, *Path, nullptr, LOAD_NoWarn);
		const auto* Mesh = Cast<UStaticMesh>(Object);
		const auto* Rig = Cast<USkeletalMesh>(Object);
		if (!TestTrue(*Path, Sample.bRigged ? Rig != nullptr : Mesh != nullptr))
		{
			continue;
		}
		const FBox Bounds = Rig ? Rig->GetBounds().GetBox() : Mesh->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const bool bScale = Size.X >= Sample.MinLength && Size.X <= Sample.MaxLength && Size.Z > 100.;
		const bool bGround = FMath::Abs(Bounds.Min.Z) < 5. && Bounds.IsInsideXY(FVector::ZeroVector);
		const bool bCollision = Rig ? Rig->GetSkeleton() && Rig->GetPhysicsAsset()
			&& Rig->GetPhysicsAsset()->SkeletalBodySetups.Num() > 0 :
			Mesh->GetBodySetup() && Mesh->GetBodySetup()->AggGeom.GetElementCount() > 0;
		AddInfo(FString::Printf(TEXT("%s bounds %s, base %.2f cm"), Sample.Key, *Size.ToString(), Bounds.Min.Z));
		TestTrue(TEXT("Scale, ground pivot and collision"), bScale && bGround && bCollision);
		const int32 Levels = Rig ? Rig->GetLODNum() : Mesh->GetNumLODs();
		TestEqual(TEXT("Three levels of detail"), Levels, 3);
		if (Rig)
		{
			TestEqual(TEXT("Complete quadruped rig"), Rig->GetRefSkeleton().GetNum(), 21);
			for (const auto& Leg : {TEXT("Fore_LFoot"), TEXT("Fore_RFoot"), TEXT("Hind_LFoot"), TEXT("Hind_RFoot")})
			{
				TestTrue(Leg, Rig->GetRefSkeleton().FindBoneIndex(FName(Leg)) != INDEX_NONE);
			}
		}
		else if (Mesh->GetName() == TEXT("BAY_BridgeSpan") && Mesh->GetBodySetup())
		{
			const auto& Hulls = Mesh->GetBodySetup()->AggGeom.ConvexElems;
			TestEqual(TEXT("Two piers and two surfaces"), Hulls.Num(), 4);
			int32 Roads = 0;
			for (const auto& Hull : Hulls)
			{
				const FBox Box = Hull.CalcAABB(FTransform::Identity, FVector::OneVector);
				if (Box.IsInsideXY(FVector::ZeroVector))
				{
					++Roads;
					TestTrue(TEXT("Open clearance under bridge"), Box.Max.Z < 16. || Box.Min.Z > 720.);
				}
			}
			TestEqual(TEXT("Two independent road hits"), Roads, 2);
		}
		else if (Mesh->GetName() == TEXT("FED_U01_Mesh"))
		{
			const auto* Cargo = Mesh->FindSocket(TEXT("Cargo"));
			TestTrue(TEXT("Cargo aft, +X forward"), Cargo && Cargo->RelativeLocation.Equals(FVector(-78,0,144), .5));
		}
		const int32 Slots = Rig ? Rig->GetMaterials().Num() : Mesh->GetStaticMaterials().Num();
		for (int32 I = 0; I < Slots; ++I)
		{
			const auto* Material = Rig ? Rig->GetMaterials()[I].MaterialInterface.Get() : Mesh->GetMaterial(I);
			TestTrue(TEXT("Sample palette"), Material && Material->GetName().StartsWith(TEXT("MI_Realm_")));
		}
		AddInfo(FString::Printf(TEXT("%s LODs %d slots %d"), Sample.Key, Levels, Slots));
		TArray<FString> Anchors;
		FString(Sample.Anchors).ParseIntoArrayWS(Anchors);
		for (const FString& Anchor : Anchors)
		{
			const FName Id(*Anchor);
			const bool bFound = Rig ? Rig->GetRefSkeleton().FindBoneIndex(Id) != INDEX_NONE : Mesh->FindSocket(Id) != nullptr;
			MissingSockets += !TestTrue(*FString::Printf(TEXT("%s / %s"), Sample.Key, *Anchor), bFound);
		}
		ValidSamples += bScale && bGround && bCollision;
	}
	TestTrue(TEXT("Samples"), ValidSamples == 5 && MissingSockets == 0);
	return true;
}

#endif
