#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Core/RealmLayout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Tests/ArtFrameSample.h"
#include "Tests/AutomationCommon.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayForestViewport, "GardenOfRealms.Art.BayForestViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

namespace RealmBayForestViewport
{
struct FView
{
	FString Name;
	FVector Center;
	FVector Facing;
};

constexpr int32 Widths[] = {45, 100, 180};
constexpr int32 WidthCount = UE_ARRAY_COUNT(Widths);

template <typename T>
T* Panel(UWorld* World)
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, T::StaticClass(), true);
	return Widgets.Num() == 1 ? Cast<T>(Widgets[0]) : nullptr;
}

bool Visible(const UStaticMeshComponent* Mesh, const TSet<FPrimitiveComponentId>& Hidden)
{
	return Mesh && Mesh->GetStaticMesh() && Mesh->IsRegistered() && Mesh->IsVisible()
		&& !Mesh->bHiddenInGame && !Mesh->GetOwner()->IsHidden() && !Hidden.Contains(Mesh->GetPrimitiveSceneId());
}

class FSequence : public IAutomationLatentCommand
{
public:
	explicit FSequence(FAutomationTestBase& InTest) : Test(InTest) {}

	virtual bool Update() override
	{
		const double Now = GetCurrentRunTime();
		if (Now > Next + 30.)
		{
			Test.AddError(FString::Printf(TEXT("Forest viewport stalled at %d %s"), Index, *Pending));
			return Finish();
		}
		if (Now < Next || FScreenshotRequest::IsScreenshotRequested())
		{
			return false;
		}
		if (!Pending.IsEmpty())
		{
			if (IFileManager::Get().FileSize(*Pending) <= 0)
			{
				return false;
			}
			Pending.Reset();
		}
		if (PerTide > 0 && Index == 2 * PerTide)
		{
			return Finish();
		}
		auto* World = AutomationCommon::GetAnyGameWorld();
		if (!World)
		{
			return false;
		}
		if (Index < 0)
		{
			auto* Menu = Panel<URealmBootMenu>(World);
			if (!Menu)
			{
				return false;
			}
			Menu->OpenSetup();
			auto* Setup = Panel<URealmMatchSetup>(World);
			// BAY_3 includes both a conventional woodland and the salt-pool trail.
			FParse::Value(FCommandLine::Get(), TEXT("RealmForestSeats="), Seats);
			Index = 0;
			Next = Now + .6;
			return !Test.TestTrue(TEXT("Launch BAY forest layout"), Setup && Seats >= 2 && Seats <= 5
				&& Setup->SelectBattle(TEXT("BAY"), Seats, TEXT("FED"), 0)
				&& Setup->LaunchSelected());
		}
		auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		auto* View = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		if (!View || !Nav || !Nav->Bay() || !Nav->SimulationStep())
		{
			return false;
		}
		if (!Camera.IsValid() && !Prepare(*Player, *View, *Nav))
		{
			return true;
		}
		if (!Test.TestTrue(TEXT("Forest and FED scout retained"), Forest.IsValid() && Scout.IsValid()))
		{
			return Finish();
		}

		const FView& Scene = Views[(Index % PerTide) / WidthCount];
		const int32 Width = Widths[Index % WidthCount];
		const bool bOpen = Index >= PerTide;
		const FVector Stop = Scene.Center;
		const FVector Facing = Scene.Facing;
		if (!bSettling)
		{
			Player->SelectScreen({-100.,-100.}, {-100.,-100.}, false, false);
			View->SetViewWidth(Width);
			View->FocusGround(Stop);
			Nav->Bay()->SetOldRoad(bOpen);
			// The real FED_U02 rig turns on short movements, ignoring teleports.
			if (Index % WidthCount == 0 && !bApproaching)
			{
				Scout->SetActorLocation(Stop - Facing * 180.);
				bApproaching = true;
				Next = Now + .15;
				return false;
			}
			Scout->SetActorLocation(Stop);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			bApproaching = false;
			bSettling = true;
			Next = Now + .55;
			return false;
		}

		// Sample the settled game viewport with no capture, selection or geometry checks in flight.
		if (Index == 2 * WidthCount + 1 && Timing.bEnabled)
		{
			Timing.Start();
			if (Timing.Times.Num() < 240)
			{
				return false;
			}
			Timing.Stop();
			Timing.Report(&Test, TEXT("BAY_Forest"));
		}
		const FString Label = FString::Printf(TEXT("%s-%s-%dm"), bOpen ? TEXT("Open") : TEXT("Normal"), *Scene.Name, Width);
		Test.AddInfo(Label);
		Test.TestEqual(TEXT("Requested old road state"), Nav->Bay()->IsOldRoadOpen(), bOpen);
		Test.TestTrue(TEXT("Requested view width"), FMath::IsNearlyEqual(View->GetViewExtent().Y, Width * 50., .1));
		TSet<FPrimitiveComponentId> Hidden;
		Player->UpdateHiddenComponents(View->GetActorLocation(), Hidden);
		CheckInstances(*Player, Scene, Hidden);
		if (Index % PerTide == 0)
		{
			CheckOriginals(World);
		}
		const auto Bodies = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutBody"));
		const auto* Body = Bodies.Num() == 1 ? Cast<UStaticMeshComponent>(Bodies[0]) : nullptr;
		Test.TestTrue(Label + TEXT(" visible scout facing along the lane"), Visible(Body, Hidden)
			&& Scout->IsVisibleTo(Player->GetSeatId()) && Scout->GetActorLocation().Equals(Stop, .5)
			&& FVector::DotProduct(Body->GetForwardVector(), Facing) > .9);
		if (Scene.Name.Contains(TEXT("Trail")))
		{
			const auto Wheels = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutWheel"));
			const double Height = Scene.Name.StartsWith(TEXT("Salt")) ? (Seats == 3 ? 29. : 42.) : 5.;
			Test.TestEqual(TEXT("Four scout wheels"), Wheels.Num(), 4);
			for (const auto* Wheel : Wheels)
			{
				const double Z = CastChecked<UStaticMeshComponent>(Wheel)->GetComponentLocation().Z;
				Test.TestTrue(TEXT("Tyre on the woodland surface"), FMath::IsNearlyEqual(Z, Height + 42., .5));
			}
		}
		Test.TestTrue(TEXT("Previous selection cleared"), Player->GetSelectedIds().IsEmpty());
		FVector2D Pixel = FVector2D::ZeroVector;
		if (Test.TestTrue(TEXT("Scout centered"), Player->ProjectWorldLocationToScreen(Stop, Pixel)
			&& (Pixel - ScreenCenter).Size() < 3.))
		{
			CheckRay(*Player, *Nav->Bay(), Pixel);
			Player->SelectScreen(Pixel, Pixel, false, false);
			Test.TestTrue(Label + TEXT(" picks only FED_U02"), Player->GetSelectedIds() == TArray<uint32>{Scout->GetEntityId()});
		}
		Pending = Directory / (Label + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Pending, false, false);
		bSettling = false;
		++Index;
		Next = Now + .1;
		return false;
	}

private:
	void CheckRay(ARealmPlayerController& Player, const FRealmRoadGraph& Graph, FVector2D Pixel)
	{
		// DeprojectScreenPositionToWorld accepts floats, then UE truncates
		// the screen coordinates before applying the inverse view matrix.
		const float X = static_cast<float>(Pixel.X);
		const float Y = static_cast<float>(Pixel.Y);
		const FVector2D Sample(FMath::TruncToInt(X), FMath::TruncToInt(Y));
		FVector Origin, Direction;
		if (!Test.TestTrue(TEXT("Deproject viewport sample"), Player.DeprojectScreenPositionToWorld(X, Y, Origin, Direction)))
		{
			return;
		}
		const auto Hit = Graph.TraceLayer(FRay(Origin, Direction), 0);
		if (!Test.TestTrue(TEXT("Ground under scout"), Hit.bHit))
		{
			return;
		}
		FVector2D Reprojected = FVector2D::ZeroVector;
		const bool bProjected = Player.ProjectWorldLocationToScreen(Hit.Position, Reprojected);
		const double Error = (Reprojected - Sample).Size();
		Test.TestTrue(TEXT("Road route, layer and ground elevation"), Hit.Route == ERealmBayRoute::Shore && Hit.Layer == 0
			&& FMath::Abs(Hit.Position.Z) < .01);
		Test.TestTrue(TEXT("Road hit reprojects to truncated pixel"), bProjected && Error < .05);
		Test.AddInfo(FString::Printf(TEXT("Forest ray layer %d z %.4f reprojection %.5f px"), Hit.Layer, Hit.Position.Z, Error));
	}

	void CheckOriginals(UWorld* World)
	{
		// Query and physics on the old canopy are deliberate. The station
		// approach trunks and crowns had no collision even before replacement.
		int32 Queryable = 0;
		int32 Decorative = 0;
		bool bIslandChecked = false;
		TSet<FIntPoint> Roots;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			const auto* Mesh = It->GetStaticMeshComponent();
			if (!Mesh || !Mesh->GetStaticMesh() || !Mesh->GetMaterial(0))
			{
				continue;
			}
			const FVector P = It->GetActorLocation();
			const FName Shape = Mesh->GetStaticMesh()->GetFName();
			const FName Mat = Mesh->GetMaterial(0)->GetFName();
			if (Seats == 5 && Shape == TEXT("Cylinder") && Mat == TEXT("MI_Moss") && P.Equals({34000.,7800.,30.}, .1))
			{
				const auto* Glade = Batch(TEXT("Glade"));
				const auto* Trail = Batch(TEXT("Trail"));
				FTransform A, B;
				const double Top = Mesh->Bounds.GetBox().Max.Z;
				bIslandChecked = Glade && Trail && Glade->GetInstanceTransform(0, A, true) && Trail->GetInstanceTransform(0, B, true)
					&& FVector::Dist2D(A.GetLocation(), P) < Mesh->Bounds.BoxExtent.X
					&& A.GetLocation().Z > Top && B.GetLocation().Z > Top;
			}
			const bool bCone = Shape == TEXT("Cone");
			const bool bApproach = FMath::Abs(P.X + 10500.) <= 2600. && FMath::Abs(P.Y) >= 2800. && FMath::Abs(P.Y) <= 6200.
				&& ((Shape == TEXT("Cylinder") && Mat == TEXT("MI_Clay") && FMath::IsNearlyEqual(It->GetActorScale3D().X, .75, .01))
					|| (bCone && (Mat == TEXT("MI_Moss") || Mat == TEXT("MI_Pine")) && FMath::IsNearlyEqual(It->GetActorScale3D().X, 3.8, .001)));
			const bool bCanopy = !bApproach && bCone && FMath::Abs(P.Y) > 2800.
				&& (Mat == TEXT("MI_Pine") || Mat == TEXT("MI_Fern")
					|| (Mat == TEXT("MI_Jade") && P.X < 10000.));
			if (!bApproach && !bCanopy)
			{
				continue;
			}
			const auto Original = bCanopy ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision;
			if (Test.TestTrue(TEXT("Old tree hidden, original collision retained"),
				It->IsHidden() && !Mesh->IsVisible() && Mesh->GetCollisionEnabled() == Original
				&& (!bCanopy || It->GetActorEnableCollision())))
			{
				Queryable += bCanopy;
				Decorative += bApproach;
			}
			Roots.Add(FIntPoint(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y)));
		}
		Test.TestEqual(TEXT("Retired canopy pieces with query and physics"), Queryable, 340);
		Test.TestEqual(TEXT("Retired non-colliding approach pieces"), Decorative, 32);
		Test.TestEqual(TEXT("Static tree sites"), Roots.Num(), 186);
		Test.TestTrue(TEXT("Five-seat woodland clears the existing island"), Seats != 5 || bIslandChecked);
	}

	UInstancedStaticMeshComponent* Batch(FName Tag) const
	{
		const auto Parts = Forest->GetComponentsByTag(UInstancedStaticMeshComponent::StaticClass(), Tag);
		return Parts.Num() == 1 ? Cast<UInstancedStaticMeshComponent>(Parts[0]) : nullptr;
	}

	bool IsSaltTrail(int32 Site) const
	{
		return Site == 0 && (Seats == 3 || Seats == 5);
	}

	void CheckInstances(ARealmPlayerController& Player, const FView& Scene, const TSet<FPrimitiveComponentId>& Hidden)
	{
		int32 Trees = 0;
		int32 OnScreen = 0;
		for (const FName Tag : {FName(TEXT("Fir")), FName(TEXT("Pine")), FName(TEXT("Sign")),
			FName(TEXT("Trail")), FName(TEXT("Glade"))})
		{
			const auto* Mesh = Batch(Tag);
			if (!Test.TestTrue(Tag.ToString() + TEXT(" visible decoration"), Visible(Mesh, Hidden)
				&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Mesh->CanEverAffectNavigation()
				&& !Mesh->GetGenerateOverlapEvents()))
			{
				continue;
			}
			const bool bTrees = Tag == TEXT("Fir") || Tag == TEXT("Pine");
			const bool bSigns = Tag == TEXT("Sign");
			const int32 Count = Mesh->GetInstanceCount();
			if (bTrees)
			{
				Trees += Count;
				Test.TestTrue(TEXT("Both tree types populated"), Count > 0);
			}
			else
			{
				Test.TestEqual(Tag.ToString() + TEXT(" instance count"), Count, bSigns ? 2 : Seats);
			}
			TSet<int32> Matches;
			for (int32 I = 0; I < Count; ++I)
			{
				FTransform Instance;
				if (!Test.TestTrue(TEXT("Read world transform"), Mesh->GetInstanceTransform(I, Instance, true)))
				{
					continue;
				}
				const FVector P = Instance.GetLocation();
				if (!bTrees && !bSigns)
				{
					const int32 Site = Sites.Woodlands.IndexOfByPredicate([&](const FRealmLayoutWoodland& Woods)
					{
						return FVector::Dist2D(P, Woods.Center) < 1.;
					});
					Test.TestTrue(Tag.ToString() + TEXT(" matches a unique layout woodland at real scale"),
						Site != INDEX_NONE && !Matches.Contains(Site) && Instance.GetScale3D().Equals(FVector::OneVector)
						&& Instance.GetUnitAxis(EAxis::X).Equals(Sites.Woodlands[Site].Direction, .001));
					if (IsSaltTrail(Site))
					{
						Test.TestTrue(Tag.ToString() + TEXT(" above salt pans"), P.Z > (Seats == 3 ? 22.6 : 35.));
					}
					Matches.Add(Site);
				}
				else if (bSigns)
				{
					Test.TestTrue(TEXT("Sign points toward the station and clears the entrance"),
						Instance.GetUnitAxis(EAxis::X).Y * P.Y < -2800. && FMath::Abs(P.X + 10500.) >= 510.);
					Matches.Add(P.Y < 0. ? -1 : 1);
				}
				FVector2D Pixel = FVector2D::ZeroVector;
				const bool bInFrame = Player.ProjectWorldLocationToScreen(P, Pixel)
					&& Pixel.X > 0. && Pixel.Y > 0. && Pixel.X < 2. * ScreenCenter.X && Pixel.Y < 2. * ScreenCenter.Y;
				if (bInFrame && bTrees)
				{
					++OnScreen;
				}
				if (bSigns && Scene.Name.EndsWith(TEXT("Gate")) && Scene.Center.Y * P.Y > 0.)
				{
					Test.TestTrue(TEXT("Entrance sign on screen"), bInFrame);
				}
			}
			if (bSigns)
			{
				Test.TestTrue(TEXT("One sign per bank"), Matches.Contains(-1) && Matches.Contains(1));
			}
		}
		Test.TestEqual(TEXT("Static trees and both woodland verges"), Trees, 186 + 18 * Seats);
		Test.TestTrue(Scene.Name + TEXT(" includes tree instances"), OnScreen > 0);
	}

	bool Prepare(ARealmPlayerController& Player, ARealmCameraPawn& View, URealmNavigationSubsystem& Nav)
	{
		auto* World = Player.GetWorld();
		const FString Path = FString::Printf(TEXT("/Game/Data/Maps/DA_BAY_%d.DA_BAY_%d"), Seats, Seats);
		const auto* Layout = LoadObject<URealmLayout>(nullptr, *Path);
		if (!Test.TestTrue(TEXT("Resolve the active BAY layout"), Layout && Layout->Resolve(TEXT("BAY"), Seats, Sites)
			&& Nav.Bay()->MapHalfExtent() == Sites.HalfExtent && Sites.Woodlands.Num() == Seats))
		{
			return false;
		}
		// Inspect what the match installed before touching the camera or scout.
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("BayForest")))
			{
				Test.TestFalse(TEXT("Single forest actor"), Forest.IsValid());
				Forest = *It;
			}
		}
		Views.Add({TEXT("WestGate"), {-10500., -4400., 0.}, {0.,1.,0.}});
		Views.Add({TEXT("EastGate"), {-10500., 4400., 0.}, {0.,-1.,0.}});
		Views.Add({TEXT("Grove"), {-6400., -11800., 0.}, {0.,1.,0.}});
		for (int32 I = 0; I < Sites.Woodlands.Num(); ++I)
		{
			const auto& Woods = Sites.Woodlands[I];
			Views.Add({FString::Printf(TEXT("%s%d"), IsSaltTrail(I) ? TEXT("SaltTrail") : TEXT("Trail"), I + 1),
				Woods.Center, Woods.Direction});
		}
		PerTide = Views.Num() * WidthCount;
		const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		for (uint32 Id : Registry->OwnedIds(Player.GetSeatId()))
		{
			auto* Unit = Registry->Find(Id);
			if (Unit && Unit->GetDefinitionId() == TEXT("FED_U02"))
			{
				Scout = Unit;
				break;
			}
		}
		int32 Width, Height;
		Player.GetViewportSize(Width, Height);
		ScreenCenter = FVector2D(Width * .5, Height * .5);
		Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/BayForest") / FString::Printf(TEXT("BAY_%d"), Seats)
			/ FString::Printf(TEXT("%dx%d"), Width, Height) / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")));
		Test.AddInfo(Directory);
		if (!Test.TestTrue(TEXT("Forest actor, five instanced batches and FED scout"), Forest.IsValid() && Scout.IsValid()
			&& TInlineComponentArray<UInstancedStaticMeshComponent*>(Forest.Get()).Num() == 5)
			|| !Test.TestTrue(TEXT("Screenshot folder"), IFileManager::Get().MakeDirectory(*Directory, true)))
		{
			return false;
		}
		Camera = &View;
		OriginalFocus = View.GetActorLocation();
		OriginalWidth = View.GetViewExtent().Y / 50.;
		Home = Scout->GetActorLocation();
		bWasOpen = Nav.Bay()->IsOldRoadOpen();
		View.SetActorTickEnabled(false);
		return true;
	}

	bool Finish()
	{
		Timing.Stop();
		if (Scout.IsValid())
		{
			Scout->SetActorLocation(Home);
		}
		if (Camera.IsValid())
		{
			auto* World = Camera->GetWorld();
			if (auto* Graph = World->GetSubsystem<URealmNavigationSubsystem>()->Bay())
			{
				Graph->SetOldRoad(bWasOpen);
			}
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Camera->SetViewWidth(OriginalWidth);
			Camera->FocusGround(OriginalFocus);
			Camera->SetActorTickEnabled(true);
		}
		return true;
	}

	FAutomationTestBase& Test;
	TWeakObjectPtr<ARealmCameraPawn> Camera;
	TWeakObjectPtr<ARealmEntity> Scout;
	TWeakObjectPtr<AActor> Forest;
	FRealmLayoutData Sites;
	TArray<FView> Views;
	int32 PerTide = 0;
	int32 Seats = 3;
	FVector Home = FVector::ZeroVector;
	FVector OriginalFocus = FVector::ZeroVector;
	FVector2D ScreenCenter = FVector2D::ZeroVector;
	FString Directory;
	FString Pending;
	FArtFrameSample Timing;
	double Next = .4;
	float OriginalWidth = 100.f;
	int32 Index = -1;
	bool bSettling = false;
	bool bApproaching = false;
	bool bWasOpen = false;
};
}

bool FRealmBayForestViewport::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(RealmBayForestViewport::FSequence(*this));
	return true;
}

#endif
