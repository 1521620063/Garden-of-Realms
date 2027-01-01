#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Core/RealmLayout.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Tests/ArtFrameSample.h"
#include "Tests/AutomationCommon.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBaySurfaceViewport, "GardenOfRealms.Art.BaySurfaceViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

namespace RealmBaySurfaceViewport
{
struct FSite
{
	const TCHAR* Name;
	const TCHAR* Material;
	FVector MeshCenter;
	FVector Focus;
	FVector Stop;
	FVector Sample;
};

// Reflect the east bank across the channel. The water shot keeps the scout on dry ground.
const FSite Sites[] = {
	{TEXT("Grass"), TEXT("MI_Grass"), {0.,23500.,-100.}, {8300.,13800.,0.}, {8300.,13800.,0.}, {8300.,13800.,0.}},
	{TEXT("Water"), TEXT("MI_Pond"), {0.,0.,-220.}, {6000.,2800.,0.}, {6000.,3600.,0.}, {6000.,2000.,-140.}},
	{TEXT("Quay"), TEXT("MI_Road"), {-3500.,6000.,7.}, {-2450.,6000.,0.}, {-2900.,6000.,0.}, {-2900.,6000.,14.5}}
};
constexpr int32 Widths[] = {45, 100, 180};
constexpr int32 WidthCount = UE_ARRAY_COUNT(Widths);
constexpr int32 PerBank = UE_ARRAY_COUNT(Sites) * WidthCount;
constexpr int32 PerTide = 2 * PerBank;

template <typename T>
T* Panel(UWorld* World)
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, T::StaticClass(), true);
	return Widgets.Num() == 1 ? Cast<T>(Widgets[0]) : nullptr;
}

class FSequence : public IAutomationLatentCommand
{
public:
	explicit FSequence(FAutomationTestBase& InTest) : Test(InTest) {}

	virtual bool Update() override
	{
		const double Now = GetCurrentRunTime();
		if (Now > Next + 45.)
		{
			Test.AddError(FString::Printf(TEXT("Surface viewport stalled at %d %s"), Index, *Pending));
			return Finish();
		}
		if (Now < Next || FScreenshotRequest::IsScreenshotRequested()
			|| (!Pending.IsEmpty() && IFileManager::Get().FileSize(*Pending) <= 0))
		{
			return false;
		}
		Pending.Reset();
		if (Index == 2 * PerTide)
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
			Index = 0;
			Next = Now + .6;
			return !Test.TestTrue(TEXT("Launch five-seat BAY"), Setup && Setup->SelectBattle(TEXT("BAY"), 5, TEXT("FED"), 0)
				&& Setup->LaunchSelected());
		}
		auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		auto* View = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		if (!View || !Nav || !Nav->Bay() || !Nav->SimulationStep())
		{
			return false;
		}
		if (!Camera.IsValid() && !Prepare(*Player, *View, *Nav->Bay()))
		{
			return true;
		}
		if (!Test.TestTrue(TEXT("Scout retained"), Scout.IsValid()))
		{
			return Finish();
		}

		const bool bOpen = Index >= PerTide;
		const bool bEast = Index % PerTide >= PerBank;
		const auto& Site = Sites[(Index % PerBank) / WidthCount];
		const int32 Width = Widths[Index % WidthCount];
		const FVector Bank(1., bEast ? 1. : -1., 1.);
		const FVector Stop = Site.Stop * Bank;
		if (!bSettling)
		{
			Player->SelectScreen({-100.,-100.}, {-100.,-100.}, false, false);
			Nav->Bay()->SetOldRoad(bOpen);
			View->SetViewWidth(Width);
			View->FocusGround(Site.Focus * Bank);
			Scout->SetActorLocation(Stop);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			bSettling = true;
			Next = Now + .55;
			return false;
		}

		// Hold the west quay view without selection or screenshot work during measurement.
		if (Timing.bEnabled && !bOpen && !bEast && Site.MeshCenter.Z > 0. && Width == 100)
		{
			Timing.Start();
			if (Timing.Times.Num() < 240)
			{
				return false;
			}
			Timing.Stop();
			Timing.Report(&Test, TEXT("BAY_Surface"));
		}

		const FString Label = FString::Printf(TEXT("%s-%s%s-%dm"), bOpen ? TEXT("Open") : TEXT("Normal"),
			bEast ? TEXT("East") : TEXT("West"), Site.Name, Width);
		Test.AddInfo(Label);
		Test.TestTrue(TEXT("Camera framing"), FMath::IsNearlyEqual(View->GetViewExtent().Y, Width * 50., .1)
			&& View->GetActorLocation().Equals(Site.Focus * Bank, .1));
		const auto& Graph = *Nav->Bay();
		Test.TestEqual(TEXT("Old road state"), Graph.IsOldRoadOpen(), bOpen);
		const auto Gate = Graph.TraceLayer(FRay(FVector(-920., 1800., 2000.), FVector::DownVector), 1);
		Test.TestTrue(TEXT("Old road entrance follows tide"), bOpen
			? Gate.bHit && Gate.Route == ERealmBayRoute::OldRoad && Gate.Layer == 1 : !Gate.bHit);

		TSet<FPrimitiveComponentId> Hidden;
		Player->UpdateHiddenComponents(View->GetActorLocation(), Hidden);
		auto Visible = [&Hidden](const UStaticMeshComponent* Mesh)
		{
			return Mesh && Mesh->IsRegistered() && Mesh->GetStaticMesh() && Mesh->IsVisible()
				&& !Mesh->bHiddenInGame && !Mesh->GetOwner()->IsHidden() && !Hidden.Contains(Mesh->GetPrimitiveSceneId());
		};
		const auto* Surface = Surfaces[Index % PerTide / WidthCount].Get();
		const FVector Sample = Site.Sample * Bank;
		FVector2D Pixel;
		Test.TestTrue(Label + TEXT(" surface in frame"), Visible(Surface)
			&& Surface->Bounds.GetBox().ExpandBy(.1).IsInside(Sample) && Project(*Player, Sample, Pixel));
		if (Sample.Z < 0.)
		{
			Test.TestFalse(TEXT("No traversable surface in open water"), Graph.ProjectSurface(Sample, 0).IsSet());
		}
		const auto Bodies = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutBody"));
		const auto* Body = Bodies.Num() == 1 ? Cast<UStaticMeshComponent>(Bodies[0]) : nullptr;
		Test.TestTrue(Label + TEXT(" scout visible"), Visible(Body) && Scout->IsVisibleTo(Player->GetSeatId())
			&& Scout->GetActorLocation().Equals(Stop, .5));
		CheckPicking(*Player, Graph, Stop);
		Pending = Directory / (Label + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Pending, false, false);
		++Index;
		bSettling = false;
		Next = Now + .1;
		return false;
	}

private:
	bool Project(ARealmPlayerController& Player, FVector Point, FVector2D& Pixel) const
	{
		return Player.ProjectWorldLocationToScreen(Point, Pixel)
			&& Pixel.X > 0. && Pixel.Y > 0. && Pixel.X < Size.X && Pixel.Y < Size.Y;
	}

	void CheckPicking(ARealmPlayerController& Player, const FRealmRoadGraph& Graph, FVector Stop)
	{
		Test.TestTrue(TEXT("Previous selection cleared"), Player.GetSelectedIds().IsEmpty());
		FVector2D Pixel;
		if (!Test.TestTrue(TEXT("Scout in frame"), Project(Player, Stop, Pixel)))
		{
			return;
		}
		Player.SelectScreen(Pixel, Pixel, false, false);
		Test.TestTrue(TEXT("Picks only FED_U02"), Player.GetSelectedIds() == TArray<uint32>{Scout->GetEntityId()});
		const float X = static_cast<float>(Pixel.X);
		const float Y = static_cast<float>(Pixel.Y);
		FVector Origin, Direction;
		if (!Test.TestTrue(TEXT("Deproject scout"), Player.DeprojectScreenPositionToWorld(X, Y, Origin, Direction)))
		{
			return;
		}
		const auto Hit = Graph.TraceLayer(FRay(Origin, Direction), 0);
		const FVector2D Mouse(FMath::TruncToInt(X), FMath::TruncToInt(Y));
		FVector2D Result;
		Test.TestTrue(TEXT("Ground pick returns to the same pixel"), Hit.bHit && Hit.Route == ERealmBayRoute::Shore
			&& Hit.Layer == 0 && FMath::Abs(Hit.Position.Z) < .01 && Project(Player, Hit.Position, Result)
			&& (Result - Mouse).Size() < .05);
	}

	bool CheckMaterials(UWorld* World)
	{
		// Include hidden map proxies, exclude the separate actors spawned for landmarks and units.
		TSet<const UMaterialInterface*> Palette;
		int32 Count = 0;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			auto* Mesh = It->GetStaticMeshComponent();
			if (!Mesh->GetStaticMesh())
			{
				continue;
			}
			auto* Material = Mesh->GetMaterial(0);
			if (!Test.TestTrue(It->GetName() + TEXT(" uses a BAY surface instance"), Material
				&& Material->GetPathName().StartsWith(TEXT("/Game/Environment/Bay/Surface/MI_"))))
			{
				return false;
			}
			if (!Palette.Contains(Material))
			{
				const auto* Base = Material->GetMaterial();
				if (!Test.TestTrue(Material->GetName() + TEXT(" uses M_BaySurface"), Base
					&& Base->GetPathName() == TEXT("/Game/Environment/Bay/Surface/M_BaySurface.M_BaySurface")))
				{
					return false;
				}
				UTexture* Pattern = nullptr;
				Material->GetTextureParameterValue(FName(TEXT("Pattern")), Pattern);
				auto* Texture = Cast<UTexture2D>(Pattern);
				if (Texture)
				{
					Texture->BlockOnAnyAsyncBuild();
				}
				if (!Test.TestTrue(Material->GetName() + TEXT(" has a renderable pattern"),
					Texture && Texture->GetResource() && Texture->GetSizeX() == 1024 && Texture->GetSizeY() == 1024))
				{
					return false;
				}
				Palette.Add(Material);
			}
			++Count;
			int32 Slot = 0;
			for (const double Sign : {-1., 1.})
			{
				for (const auto& Site : Sites)
				{
					if (It->GetActorLocation().Equals(Site.MeshCenter * FVector(1.,Sign,1.), .1))
					{
						Test.TestTrue(TEXT("Unique target with expected finish"), !Surfaces[Slot].IsValid()
							&& Material->GetFName() == FName(Site.Material));
						Surfaces[Slot] = Mesh;
					}
					++Slot;
				}
			}
		}
		return Test.TestEqual(TEXT("Map meshes"), Count, 1318) && Test.TestEqual(TEXT("BAY surface finishes"), Palette.Num(), 13);
	}

	bool Prepare(ARealmPlayerController& Player, ARealmCameraPawn& View, const FRealmRoadGraph& Graph)
	{
		auto* World = Player.GetWorld();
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
		const auto* Layout = LoadObject<URealmLayout>(nullptr, TEXT("/Game/Data/Maps/DA_BAY_5.DA_BAY_5"));
		FRealmLayoutData SitesData;
		if (!Test.TestTrue(TEXT("Five-seat BAY with FED scout"), Layout && Layout->Resolve(TEXT("BAY"), 5, SitesData)
			&& Graph.MapHalfExtent() == SitesData.HalfExtent && Scout.IsValid()) || !CheckMaterials(World))
		{
			return false;
		}
		int32 W, H;
		Player.GetViewportSize(W, H);
		Size = FVector2D(W, H);
		Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/BaySurface")
			/ FString::Printf(TEXT("%dx%d"), W, H) / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")));
		Test.AddInfo(Directory);
		if (!Test.TestTrue(TEXT("Screenshot folder"), IFileManager::Get().MakeDirectory(*Directory, true)))
		{
			return false;
		}
		Camera = &View;
		OriginalFocus = View.GetActorLocation();
		OriginalWidth = View.GetViewExtent().Y / 50.;
		Home = Scout->GetActorLocation();
		bWasOpen = Graph.IsOldRoadOpen();
		bCameraTick = View.IsActorTickEnabled();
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
			if (auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
			{
				Player->SelectScreen({-100.,-100.}, {-100.,-100.}, false, false);
			}
			if (auto* Graph = World->GetSubsystem<URealmNavigationSubsystem>()->Bay())
			{
				Graph->SetOldRoad(bWasOpen);
			}
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Camera->SetViewWidth(OriginalWidth);
			Camera->FocusGround(OriginalFocus);
			Camera->SetActorTickEnabled(bCameraTick);
		}
		return true;
	}

	FAutomationTestBase& Test;
	TWeakObjectPtr<ARealmCameraPawn> Camera;
	TWeakObjectPtr<ARealmEntity> Scout;
	TWeakObjectPtr<UStaticMeshComponent> Surfaces[2 * UE_ARRAY_COUNT(Sites)];
	FArtFrameSample Timing;
	FVector Home = FVector::ZeroVector;
	FVector OriginalFocus = FVector::ZeroVector;
	FVector2D Size = FVector2D::ZeroVector;
	FString Directory;
	FString Pending;
	double Next = .4;
	float OriginalWidth = 100.f;
	int32 Index = -1;
	bool bSettling = false;
	bool bWasOpen = false;
	bool bCameraTick = true;
};
}

bool FRealmBaySurfaceViewport::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(RealmBaySurfaceViewport::FSequence(*this));
	return true;
}

#endif
