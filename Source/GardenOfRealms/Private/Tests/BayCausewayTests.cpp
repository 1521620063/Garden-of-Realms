#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Commands/RealmOrderRouter.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Tests/RealmOfflineWorld.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayCausewayAssets, "GardenOfRealms.Art.BayCausewayAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayCausewayAssets::RunTest(const FString& Parameters)
{
	FBox Bounds(ForceInit);
	UStaticMesh* Reference = nullptr;
	for (const TCHAR* Part : {TEXT("Mesh"), TEXT("Paving"), TEXT("Edges"), TEXT("NorthMarkers"), TEXT("SouthMarkers")})
	{
		const FName Name(Part);
		const FString Key = FString(TEXT("BAY_Causeway_")) + Part;
		const FString Path = (Name == TEXT("Mesh") ? TEXT("/Game/Environment/Bay/") : TEXT("/Game/Environment/Bay/BayCauseway/")) + Key;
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
		TestFalse(Key + TEXT(" palette"), Mesh->GetStaticMaterials().IsEmpty());
		for (const auto& Slot : Mesh->GetStaticMaterials())
		{
			TestNotNull(Key + TEXT(" material"), Slot.MaterialInterface.Get());
		}
		if (Name == TEXT("Mesh"))
		{
			Reference = Mesh;
		}
		else
		{
			const double X = Name == TEXT("NorthMarkers") ? 750. : Name == TEXT("SouthMarkers") ? -750. : 0.;
			Bounds += Mesh->GetBoundingBox().ShiftBy({X,0.,0.});
		}
		if (Name == TEXT("Mesh") || Name == TEXT("Paving"))
		{
			auto Check = [Mesh, this](FName Tag, FVector Expected)
			{
				const auto* Socket = Mesh->FindSocket(Tag);
				TestTrue(Tag.ToString(), Socket && Socket->RelativeLocation.Equals(Expected, .1));
			};
			Check(TEXT("Paving"), FVector::ZeroVector);
			Check(TEXT("Edges"), FVector::ZeroVector);
			for (double Side : {-1., 1.})
			{
				const FString Prefix = Side > 0. ? TEXT("North") : TEXT("South");
				Check(*(Prefix + TEXT("Markers")), {750. * Side,0.,0.});
				int32 Index = 0;
				for (double Y : {-2700., -1600., -400., 400., 1600., 2700.})
				{
					Check(*FString::Printf(TEXT("%sGauge%d"), *Prefix, ++Index), {750. * Side,Y,0.});
				}
			}
		}
	}
	if (!Reference)
	{
		return false;
	}
	const auto Hull = Reference->GetBoundingBox();
	TestTrue(TEXT("Permanent crossing dimensions"), Hull.GetSize().Equals({1600.,5600.,254.3}, .5));
	TestTrue(TEXT("Assembly matches the reference"), Hull.Min.Equals(Bounds.Min, .1) && Hull.Max.Equals(Bounds.Max, .1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayCausewayRoute, "GardenOfRealms.Art.BayCausewayRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayCausewayRoute::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 792))))
	{
		return false;
	}
	auto* World = Battle.World;
	Battle.Nav->ConfigureBay(2);
	AActor* Causeway = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("BayCauseway")))
		{
			TestNull(TEXT("One permanent crossing"), Causeway);
			Causeway = *It;
		}
	}
	if (!TestNotNull(TEXT("Bay causeway installed"), Causeway))
	{
		return false;
	}
	TInlineComponentArray<UStaticMeshComponent*> Parts(Causeway);
	TestEqual(TEXT("No reference mesh duplication"), Parts.Num(), 4);
	for (auto* Mesh : Parts)
	{
		TestTrue(TEXT("Paving and gauges do not affect movement"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& !Mesh->CanEverAffectNavigation() && !Mesh->GetGenerateOverlapEvents());
	}
	auto* Graph = Battle.Nav->Bay();
	auto* Orders = World->GetSubsystem<URealmOrderRouter>();
	TArray<ARealmUnit*> Convoy;
	for (double Direction : {-1.,1.})
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(FVector(12500. + 170. * Direction, -3600. * Direction, 0.), FRotator::ZeroRotator);
		Unit->Initialize(0, Direction < 0. ? TEXT("FED_U02") : TEXT("FED_U06"));
		Unit->SetMaxHealth(500);
		Convoy.Add(Unit);
	}
	for (bool bOpen : {false, true})
	{
		Graph->SetOldRoad(bOpen);
		TArray<FVector> Goals;
		for (auto* Unit : Convoy)
		{
			const double Sign = -FMath::Sign(Unit->GetActorLocation().Y);
			FRealmOrder Move;
			Move.Kind = ERealmOrderKind::Move;
			Move.Sequence = Orders->LastConsumed(0) + 1;
			Move.UnitIds = {Unit->GetEntityId()};
			Move.Destination = FVector(12500. + 170. * Sign, 3600. * Sign, 0.);
			Goals.Add(Move.Destination);
			if (!TestTrue(TEXT("Crossing order accepted"), Orders->Submit(0, Move) == ERealmOrderResult::Accepted))
			{
				return false;
			}
		}
		uint8 Passed = 0;
		bool bArrived = false;
		for (int32 Step = 0; Step < 600 && !bArrived; ++Step)
		{
			Battle.Nav->Step();
			bArrived = true;
			for (int32 Index = 0; Index < Convoy.Num(); ++Index)
			{
				auto* Unit = Convoy[Index];
				const FVector P = Unit->GetActorLocation();
				if (FMath::Abs(P.Y) < 2800.)
				{
					TestTrue(TEXT("Inside flat paving"), FMath::Abs(P.X - 12500.) < 690.
						&& Battle.Nav->GetLayer(Unit->GetEntityId()) == 0);
					if (FMath::Abs(P.Y) < 100.)
					{
						Passed |= 1 << Index;
					}
				}
				bArrived &= P.Equals(Goals[Index], .5);
			}
		}
		TestTrue(TEXT("Both directions reached the other shore"), bArrived && Passed == 3);
		for (auto* Mesh : Parts)
		{
			TestTrue(TEXT("Permanent pieces retain visibility"), Mesh->IsVisible());
		}
	}
	return true;
}

#endif
