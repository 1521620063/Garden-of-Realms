#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Commands/RealmOrderRouter.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Tests/RealmOfflineWorld.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayRidgeAssets, "GardenOfRealms.Art.BayRidgeAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayRidgeAssets::RunTest(const FString& Parameters)
{
	FBox Bounds(ForceInit);
	UStaticMesh* Reference = nullptr;
	for (const TCHAR* Part : {TEXT("Mesh"), TEXT("Road"), TEXT("Rock"), TEXT("Rails"), TEXT("Beacons")})
	{
		const FName Name(Part);
		const FString Key = FString(TEXT("BAY_Ridge_")) + Part;
		const FString Path = (Name == TEXT("Mesh") ? TEXT("/Game/Environment/Bay/") : TEXT("/Game/Environment/Bay/BayRidge/")) + Key;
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
			Bounds += Mesh->GetBoundingBox();
		}
		if (Name == TEXT("Mesh") || Name == TEXT("Road"))
		{
			for (const TCHAR* Tag : {TEXT("Road"), TEXT("Rock"), TEXT("Rails"), TEXT("Beacons")})
			{
				const auto* Socket = Mesh->FindSocket(Tag);
				TestTrue(Tag, Socket && Socket->RelativeLocation.IsNearlyZero(.1));
			}
		}
		if (Name == TEXT("Beacons"))
		{
			const int32 Index = Mesh->GetMaterialIndex(TEXT("ridgeLamp"));
			const auto* Glass = Index != INDEX_NONE ? Mesh->GetMaterial(Index) : nullptr;
			FLinearColor Tint, Glow;
			TestTrue(TEXT("Steady amber glass emits half its tint"), Glass
				&& Glass->GetVectorParameterValue(FName(TEXT("Tint")), Tint)
				&& Glass->GetVectorParameterValue(FName(TEXT("Glow")), Glow)
				&& Tint.R > Tint.G && Tint.G > Tint.B && Tint.R > .9f
				&& Glow.Equals(FLinearColor(.5f * Tint.R, .5f * Tint.G, .5f * Tint.B), .001f));
		}
		if (Name == TEXT("Road"))
		{
			const auto Road = Mesh->GetBoundingBox();
			TestTrue(TEXT("Width, span and elevation follow the road graph"),
				FMath::IsNearlyEqual(Road.GetSize().X, 1400., 2.) && FMath::IsNearlyEqual(Road.GetSize().Y, 5600., 2.)
				&& FMath::IsNearlyEqual(Road.Max.Z, 400., 5.));
		}
	}
	if (!Reference)
	{
		return false;
	}
	const auto Hull = Reference->GetBoundingBox();
	TestTrue(TEXT("Assembly matches the reference"), Hull.Min.Equals(Bounds.Min, .1) && Hull.Max.Equals(Bounds.Max, .1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayRidgeRoute, "GardenOfRealms.Art.BayRidgeRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayRidgeRoute::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 794))))
	{
		return false;
	}
	auto* World = Battle.World;
	Battle.Nav->ConfigureBay(2);
	AActor* Ridge = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("BayRidge")))
		{
			TestNull(TEXT("One permanent crossing"), Ridge);
			Ridge = *It;
		}
	}
	if (!TestNotNull(TEXT("Bay ridge installed"), Ridge))
	{
		return false;
	}
	TInlineComponentArray<UStaticMeshComponent*> Parts(Ridge);
	TestEqual(TEXT("No reference mesh duplication"), Parts.Num(), 4);
	for (auto* Mesh : Parts)
	{
		TestTrue(TEXT("Rocks and lights do not affect movement"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& !Mesh->CanEverAffectNavigation() && !Mesh->GetGenerateOverlapEvents());
	}
	auto* Graph = Battle.Nav->Bay();
	auto* Orders = World->GetSubsystem<URealmOrderRouter>();
	TArray<ARealmUnit*> Convoy;
	for (double Direction : {-1.,1.})
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(FVector(-19500. + 170. * Direction, -3600. * Direction, 0.), FRotator::ZeroRotator);
		Unit->Initialize(0, Direction < 0. ? TEXT("FED_U02") : TEXT("FED_U06"));
		Unit->SetMaxHealth(500);
		Convoy.Add(Unit);
	}
	for (bool bOpen : {false, true})
	{
		Graph->SetOldRoad(bOpen);
		for (double Y : {-2600., -2100., -1400., 0., 1400., 2100., 2600.})
		{
			const double Height = 400. * FMath::Clamp((2800. - FMath::Abs(Y)) / 1400., 0., 1.);
			for (double X : {-20199., -19670., -19330., -18801.})
			{
				const FVector Goal(X, Y, Height);
				const FRay Ray(Goal + FVector(-840.,0.,1200.), FVector(.7,0.,-1.).GetSafeNormal());
				const auto Hit = Graph->TraceLayer(Ray, 1);
				TestTrue(TEXT("Both lanes and shoulders stay on the ridge even with lower targeting"),
					Hit.bHit && Hit.Route == ERealmBayRoute::Ridge && Hit.Layer == 0 && Hit.Position.Equals(Goal, .1));
			}
			TestFalse(TEXT("Off the edge is water"), Graph->ProjectSurface({-20201.,Y,0.}, 0).IsSet());
		}
		TArray<FVector> Goals;
		for (auto* Unit : Convoy)
		{
			const double Sign = -FMath::Sign(Unit->GetActorLocation().Y);
			FRealmOrder Move;
			Move.Kind = ERealmOrderKind::Move;
			Move.Sequence = Orders->LastConsumed(0) + 1;
			Move.UnitIds = {Unit->GetEntityId()};
			Move.Destination = FVector(-19500. + 170. * Sign, 3600. * Sign, 0.);
			Goals.Add(Move.Destination);
			if (!TestTrue(TEXT("Crossing order accepted"), Orders->Submit(0, Move) == ERealmOrderResult::Accepted))
			{
				return false;
			}
		}
		uint8 Passed = 0;
		uint8 Slopes = 0;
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
					const double Height = 400. * FMath::Clamp((2800. - FMath::Abs(P.Y)) / 1400., 0., 1.);
					if (!TestTrue(TEXT("Lane and simulated ridge elevation"), FMath::Abs(P.X + 19500.) < 600.
						&& Battle.Nav->GetLayer(Unit->GetEntityId()) == 0 && FMath::IsNearlyEqual(P.Z, Height, 1.)))
					{
						AddError(P.ToString());
						return false;
					}
					if (FMath::Abs(FMath::Abs(P.Y) - 2100.) < 100.)
					{
						Slopes |= 1 << (2 * Index + (P.Y > 0.));
					}
					if (FMath::Abs(P.Y) < 100.)
					{
						Passed |= 1 << Index;
					}
				}
				bArrived &= P.Equals(Goals[Index], .5);
			}
		}
		TestTrue(TEXT("Both directions reached the other shore"), bArrived && Passed == 3 && Slopes == 15);
		for (auto* Mesh : Parts)
		{
			TestTrue(TEXT("Permanent pieces retain visibility"), Mesh->IsVisible());
		}
	}
	return true;
}

#endif
