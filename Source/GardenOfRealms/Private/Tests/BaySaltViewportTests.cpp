#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Core/RealmLayout.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "HAL/FileManager.h"
#include "Tests/ArtFrameSample.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBaySaltViewport, "GardenOfRealms.Art.BaySaltViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

namespace RealmBaySaltViewport
{
struct FView
{
	const TCHAR* Name;
	FVector Center;
	bool bOuter;
	double Direction;
};

// Focus on a levee junction where all three finishes fit even the close view.
const FView Views[] = {
	{TEXT("NearWest"), {15850., -9000., 0.}, false, -1.},
	{TEXT("NearEast"), {15850., 7400., 0.}, false, 1.},
	{TEXT("OuterWest"), {31250., -6500., 0.}, true, -1.},
	{TEXT("OuterEast"), {31250., 6500., 0.}, true, 1.}
};
constexpr int32 Widths[] = {45, 100, 180};
constexpr int32 WidthCount = UE_ARRAY_COUNT(Widths);
constexpr int32 PerTide = UE_ARRAY_COUNT(Views) * WidthCount;
const FVector PalePans[] = {
	{16900.,-9800.,0.}, {16900.,8200.,0.}, {30600.,-5900.,0.}, {30600.,5900.,0.}
};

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

bool PoolCenter(FVector P, FIntPoint& Cell, bool& bOuter)
{
	Cell = FIntPoint(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y));
	bOuter = Cell.X == 30600 || Cell.X == 31900;
	const int32 Along = FMath::Abs(Cell.Y) - (bOuter ? 3500 : 5000);
	return (bOuter || Cell.X == 14800 || Cell.X == 16900 || Cell.X == 19000)
		&& Along >= 0 && Along <= (bOuter ? 8400 : 6400) && Along % (bOuter ? 1200 : 1600) == 0
		&& FMath::Abs(P.X - Cell.X) < .1 && FMath::Abs(P.Y - Cell.Y) < .1;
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
			Test.AddError(FString::Printf(TEXT("Salt viewport stalled at %d %s"), Index, *Pending));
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
		if (Index == 2 * PerTide + UE_ARRAY_COUNT(PalePans))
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
		if (!Camera.IsValid() && !Prepare(*Player, *View, *Nav))
		{
			return true;
		}
		if (!Test.TestTrue(TEXT("Salt fields and scout retained"), Salt.IsValid() && Scout.IsValid()))
		{
			return Finish();
		}

		const bool bPale = Index >= 2 * PerTide;
		const int32 Site = bPale ? Index - 2 * PerTide : (Index % PerTide) / WidthCount;
		const FView& Scene = Views[Site];
		const FVector Stop = bPale ? PalePans[Site] : Scene.Center;
		const int32 Width = bPale ? 45 : Widths[Index % WidthCount];
		const bool bOpen = !bPale && Index >= PerTide;
		if (!bSettling)
		{
			Player->SelectScreen({-100.,-100.}, {-100.,-100.}, false, false);
			View->SetViewWidth(Width);
			View->FocusGround(Stop);
			Nav->Bay()->SetOldRoad(bOpen);
			// The real FED_U02 rig turns on short movements, ignoring teleports.
			if ((bPale || Index % WidthCount == 0) && !bApproaching)
			{
				Scout->SetActorLocation(Stop - FVector(0., 180. * Scene.Direction, 0.));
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
		if (bPale && Site == 0 && Timing.bEnabled)
		{
			Timing.Start();
			if (Timing.Times.Num() < 240)
			{
				return false;
			}
			Timing.Stop();
			Timing.Report(&Test, TEXT("BAY_Salt"));
		}
		const FString Label = FString::Printf(TEXT("%s-%s-%dm"), bPale ? TEXT("Pale") : bOpen ? TEXT("Open") : TEXT("Normal"), Scene.Name, Width);
		Test.AddInfo(Label);
		Test.TestEqual(TEXT("Requested old road state"), Nav->Bay()->IsOldRoadOpen(), bOpen);
		Test.TestTrue(TEXT("Requested view width"), FMath::IsNearlyEqual(View->GetViewExtent().Y, Width * 50., .1));
		TSet<FPrimitiveComponentId> Hidden;
		Player->UpdateHiddenComponents(View->GetActorLocation(), Hidden);
		if (bPale)
		{
			CheckPaleSurface(Stop, Scene.bOuter, Hidden);
		}
		else
		{
			CheckPools(*Player, Scene, Hidden);
		}
		const auto Bodies = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutBody"));
		const auto* Body = Bodies.Num() == 1 ? Cast<UStaticMeshComponent>(Bodies[0]) : nullptr;
		Test.TestTrue(Label + TEXT(" visible scout facing away from shore"), Visible(Body, Hidden)
			&& Scout->IsVisibleTo(Player->GetSeatId()) && Scout->GetActorLocation().Equals(Stop, .5)
			&& Body->GetForwardVector().Y * Scene.Direction > .9);
		Test.TestTrue(TEXT("Previous selection cleared"), Player->GetSelectedIds().IsEmpty());
		FVector2D Pixel = FVector2D::ZeroVector;
		if (Test.TestTrue(TEXT("Scout centered"), Player->ProjectWorldLocationToScreen(Scout->GetActorLocation(), Pixel)
			&& (Pixel - ScreenCenter).Size() < 3.))
		{
			if (!bPale)
			{
				Player->SelectScreen(Pixel, Pixel, false, false);
				Test.TestTrue(Label + TEXT(" picks only FED_U02"), Player->GetSelectedIds() == TArray<uint32>{Scout->GetEntityId()});
			}
		}
		Pending = Directory / (Label + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Pending, false, false);
		bSettling = false;
		++Index;
		Next = Now + .1;
		return false;
	}

private:
	void CheckPaleSurface(FVector Stop, bool bOuter, const TSet<FPrimitiveComponentId>& Hidden)
	{
		const auto Parts = Salt->GetComponentsByTag(UInstancedStaticMeshComponent::StaticClass(),
			bOuter ? TEXT("OuterRoad") : TEXT("NearRoad"));
		const auto* Mesh = Parts.Num() == 1 ? Cast<UInstancedStaticMeshComponent>(Parts[0]) : nullptr;
		bool bFound = false;
		if (Visible(Mesh, Hidden))
		{
			for (int32 I = 0; I < Mesh->GetInstanceCount(); ++I)
			{
				FTransform T;
				bFound |= Mesh->GetInstanceTransform(I, T, true) && FVector::Dist2D(T.GetLocation(), Stop) < .1;
			}
		}
		Test.TestTrue(TEXT("Unselected white scout on the lightest finish"), bFound);
	}

	// Identify the original map pieces by grid point, scale and height, without
	// editor-only labels. A duplicate cannot compensate for a missing pool.
	void CheckPools(ARealmPlayerController& Player, const FView& Scene, const TSet<FPrimitiveComponentId>& Hidden)
	{
		TMap<FIntPoint, FName> Sheets;
		TSet<FIntPoint> Bases;
		for (TActorIterator<AStaticMeshActor> It(Player.GetWorld()); It; ++It)
		{
			const FVector P = It->GetActorLocation();
			FIntPoint Cell;
			bool bOuter;
			if (!PoolCenter(P, Cell, bOuter))
			{
				continue;
			}
			auto* Mesh = It->GetStaticMeshComponent();
			const FVector Scale = It->GetActorScale3D();
			if (FMath::IsNearlyEqual(P.Z, bOuter ? 16. : 11., .1)
				&& Scale.Equals(bOuter ? FVector(10., 9., .06) : FVector(18., 13., .06), .001))
			{
				const auto* Material = Mesh->GetMaterial(0);
				if (!Test.TestTrue(TEXT("Old sheet hidden, original collision intact"), Material && !Sheets.Contains(Cell)
					&& !Visible(Mesh, Hidden) && It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics))
				{
					continue;
				}
				if (Index == 0)
				{
					FHitResult Contact;
					Test.TestTrue(TEXT("Original sheet still takes the ground trace"),
						Mesh->LineTraceComponent(Contact, P + FVector(0.,0.,100.), P - FVector(0.,0.,100.), FCollisionQueryParams())
						&& Contact.ImpactPoint.Equals(P + FVector(0.,0.,3.), .1));
				}
				const FString FinishName = Material->GetName().RightChop(3);
				Sheets.Add(Cell, FName(*((bOuter ? FString(TEXT("Outer")) : FString(TEXT("Near"))) + FinishName)));
			}
			else if (FMath::IsNearlyEqual(P.Z, bOuter ? 6.500 : 4.000, .1)
				&& Scale.Equals(bOuter ? FVector(12., 11., 0.13) : FVector(20., 15., 0.08), .001))
			{
				Test.TestTrue(TEXT("Unique visible salt base"), Visible(Mesh, Hidden) && !Bases.Contains(Cell));
				Bases.Add(Cell);
			}
		}
		Test.TestEqual(TEXT("Hidden salt sheets"), Sheets.Num(), 62);
		Test.TestEqual(TEXT("Preserved salt bases"), Bases.Num(), 62);

		for (const bool bOuter : {false, true})
		{
			for (const TCHAR* FinishName : {TEXT("Pond"), TEXT("Aqua"), TEXT("Road")})
			{
				const FString Tag = FString(bOuter ? TEXT("Outer") : TEXT("Near")) + FinishName;
				const auto Parts = Salt->GetComponentsByTag(UInstancedStaticMeshComponent::StaticClass(), FName(*Tag));
				const auto* Mesh = Parts.Num() == 1 ? Cast<UInstancedStaticMeshComponent>(Parts[0]) : nullptr;
				if (!Test.TestTrue(Tag + TEXT(" visible instanced surface"), Visible(Mesh, Hidden)))
				{
					continue;
				}
				bool bInFrame = false;
				for (int32 I = 0; I < Mesh->GetInstanceCount(); ++I)
				{
					FTransform Transform;
					if (!Test.TestTrue(Tag + TEXT(" world transform"), Mesh->GetInstanceTransform(I, Transform, true)))
					{
						continue;
					}
					const FVector P = Transform.GetLocation();
					FIntPoint Cell;
					bool bOuterCell;
					FName Expected;
					Test.TestTrue(Tag + TEXT(" matches original pool ") + P.ToString(), PoolCenter(P, Cell, bOuterCell)
						&& bOuterCell == bOuter && FMath::IsNearlyEqual(P.Z, bOuter ? 13. : 8., .1)
						&& Sheets.RemoveAndCopyValue(Cell, Expected) && Expected == FName(*Tag) && Bases.Remove(Cell) == 1);
					FVector2D Pixel = FVector2D::ZeroVector;
					bInFrame |= P.Y * Scene.Direction > 0. && Player.ProjectWorldLocationToScreen(P, Pixel)
						&& Pixel.X > 0. && Pixel.Y > 0. && Pixel.X < 2. * ScreenCenter.X && Pixel.Y < 2. * ScreenCenter.Y;
				}
				if (Scene.bOuter == bOuter)
				{
					Test.TestTrue(Tag + TEXT(" instance in current bank view"), bInFrame);
				}
			}
		}
		Test.TestTrue(TEXT("Every original surface and base matched exactly once"), Sheets.IsEmpty() && Bases.IsEmpty());
	}

	bool Prepare(ARealmPlayerController& Player, ARealmCameraPawn& View, URealmNavigationSubsystem& Nav)
	{
		auto* World = Player.GetWorld();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("BaySalt")))
			{
				Test.TestFalse(TEXT("Single salt field actor"), Salt.IsValid());
				Salt = *It;
			}
		}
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
		Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/BaySalt")
			/ FString::Printf(TEXT("%dx%d"), Width, Height) / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")));
		Test.AddInfo(Directory);
		const auto* Layout = LoadObject<URealmLayout>(nullptr, TEXT("/Game/Data/Maps/DA_BAY_5.DA_BAY_5"));
		FRealmLayoutData Sites;
		if (!Test.TestTrue(TEXT("Five-seat salt fields and FED scout"), Layout && Layout->Resolve(TEXT("BAY"), 5, Sites)
			&& Nav.Bay()->MapHalfExtent() == Sites.HalfExtent && Salt.IsValid() && Scout.IsValid()
			&& TInlineComponentArray<UInstancedStaticMeshComponent*>(Salt.Get()).Num() == 6)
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
	TWeakObjectPtr<AActor> Salt;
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

bool FRealmBaySaltViewport::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(RealmBaySaltViewport::FSequence(*this));
	return true;
}

#endif
