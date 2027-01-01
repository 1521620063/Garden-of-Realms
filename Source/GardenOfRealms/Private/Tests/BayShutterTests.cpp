#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmBridgeVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmMatchTravel.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayShutterAssets, "GardenOfRealms.Art.BayShutterAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayShutterAssets::RunTest(const FString& Parameters)
{
	TSet<FName> Palette;
	for (const TCHAR* Part : {TEXT("Mesh"), TEXT("Frame"), TEXT("Stop"), TEXT("Warn"), TEXT("Go")})
	{
		const FName Name(Part);
		const FString Key = FString(TEXT("BAY_Shutter_")) + Part;
		const FString Path = (Name == TEXT("Mesh") ? TEXT("/Game/Environment/Bay/") : TEXT("/Game/Environment/Bay/BayShutter/")) + Key;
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
			if (TestTrue(Key + TEXT(" original palette"), Slot.MaterialInterface
				&& Slot.MaterialInterface->GetName().StartsWith(TEXT("MI_Realm_tideBoard"))))
			{
				Palette.Add(Slot.MaterialInterface->GetFName());
			}
		}
		const FBox Bounds = Mesh->GetBoundingBox();
		if (Name == TEXT("Mesh"))
		{
			TestTrue(TEXT("Inspection assembly"), Bounds.GetSize().Equals({740.,230.,140.4}, .1));
			for (const TCHAR* Tag : {TEXT("Frame"), TEXT("Stop"), TEXT("Warn"), TEXT("Go")})
			{
				const auto* Socket = Mesh->FindSocket(Tag);
				TestTrue(Tag, Socket && FMath::IsNearlyEqual(Socket->RelativeLocation.Z, FName(Tag) == TEXT("Frame") ? 0. : 120., .1));
			}
		}
		else if (Name == TEXT("Frame"))
		{
			TestTrue(TEXT("Grounded frame"), Bounds.Min.Equals({-115.,-115.,0.}, .1)
				&& Bounds.Max.Equals({115.,115.,140.4}, .1));
		}
		else
		{
			TestTrue(Key + TEXT(" blade size"), Bounds.GetSize().Equals({208.,192.,21.75}, .1));
			// Bound every rotation about local Y, including the raised enamel.
			const FVector Half = Bounds.GetCenter().GetAbs() + Bounds.GetExtent();
			const double Radius = FVector2D(Half.X, Half.Z).Size();
			TestTrue(Key + TEXT(" clears base and rim throughout the turn"), Radius < 109.
				&& Bounds.GetCenter().Size2D() < .1);
		}
	}
	TestEqual(TEXT("Tide board palette"), Palette.Num(), 9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayShutterCycle, "GardenOfRealms.Art.BayShutterCycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayShutterCycle::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 799))))
	{
		return false;
	}
	// Keep the two seats idle while only the clock and old road are under test.
	for (auto* AI : Battle.Match.Strategies)
	{
		Battle.Nav->AfterVision.RemoveAll(AI);
	}
	auto* Span = ARealmBridgeVisual::Install(Battle.World);
	if (!TestNotNull(TEXT("Bridge"), Span))
	{
		return false;
	}
	auto Pieces = [Span](FName Tag) { return Span->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	for (const TCHAR* Tag : {TEXT("BayShutterFrame"), TEXT("BayShutterStop"), TEXT("BayShutterWarn"), TEXT("BayShutterGo")})
	{
		const auto Parts = Pieces(Tag);
		if (!TestEqual(Tag, Parts.Num(), 2))
		{
			return false;
		}
		for (auto* Part : Parts)
		{
			const auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
			TestTrue(TEXT("No interference with commands or paths"), !Mesh->CanEverAffectNavigation()
				&& !Mesh->GetGenerateOverlapEvents() && Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		}
	}
	auto Check = [&](int64 Step, FName Face, bool bTurning)
	{
		for (int64 I = Battle.Nav->SimulationStep(); I < Step; ++I)
		{
			Battle.Nav->Step();
		}
		TestEqual(TEXT("Clock advanced"), Battle.Nav->SimulationStep(), Step);
		TestEqual(TEXT("Only an arrow allows entry"), Battle.Nav->Bay()->IsOldRoadOpen(), Face == TEXT("BayShutterGo"));
		for (bool bLower : {true, false})
		{
			Span->Refresh(bLower);
			for (const TCHAR* Tag : {TEXT("BayShutterFrame"), TEXT("BayShutterStop"), TEXT("BayShutterWarn"), TEXT("BayShutterGo")})
			{
				for (auto* Part : Pieces(Tag))
				{
					const auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
					TestEqual(FString::Printf(TEXT("%s visible at %lld"), Tag, Step), Mesh->IsVisible(),
						Face == Tag || FName(Tag) == TEXT("BayShutterFrame"));
					if (Face == Tag)
					{
						const double Pitch = Mesh->GetRelativeRotation().Pitch;
						TestTrue(FString::Printf(TEXT("Hinge at %lld, pitch %.2f"), Step, Pitch),
							bTurning ? Pitch > .1 && Pitch <= 90.1 : FMath::IsNearlyZero(Pitch, .1));
					}
				}
			}
		}
	};
	Check(2999, TEXT("BayShutterStop"), false);
	Check(3000, TEXT("BayShutterWarn"), true);
	Check(3002, TEXT("BayShutterWarn"), true);
	Check(3005, TEXT("BayShutterWarn"), false);
	Check(3599, TEXT("BayShutterWarn"), false);
	Check(3600, TEXT("BayShutterGo"), true);
	Check(3605, TEXT("BayShutterGo"), false);
	Check(4499, TEXT("BayShutterGo"), false);
	Check(4500, TEXT("BayShutterStop"), true);
	Check(4505, TEXT("BayShutterStop"), false);
	Check(6601, TEXT("BayShutterWarn"), false);
	// An unscheduled practice override must take precedence over the warning.
	Battle.Nav->Bay()->SetOldRoad(true);
	Check(6601, TEXT("BayShutterGo"), false);
	Battle.Nav->Bay()->SetOldRoad(false);
	Check(6601, TEXT("BayShutterWarn"), false);
	return true;
}

#endif
