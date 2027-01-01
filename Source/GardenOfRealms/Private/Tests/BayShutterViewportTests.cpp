#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmAIStrategyComponent.h"
#include "Art/RealmBridgeVisual.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Core/RealmGameState.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmTideSubsystem.h"
#include "Tests/ArtFrameSample.h"
#include "Tests/AutomationCommon.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
#include "UI/RealmUserSettings.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayShutterViewport, "GardenOfRealms.Art.BayShutterViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

namespace RealmBayShutterViewport
{
struct FPhase
{
	int64 Step;
	const TCHAR* Label;
	const TCHAR* Blade;
	bool bTurning = false;
};

constexpr FPhase Phases[] = {
	{2999, TEXT("Normal"), TEXT("BayShutterStop")},
	{3002, TEXT("WarningTurn"), TEXT("BayShutterWarn"), true},
	{3005, TEXT("Warning"), TEXT("BayShutterWarn")},
	{3602, TEXT("OpenTurn"), TEXT("BayShutterGo"), true},
	{3605, TEXT("Open"), TEXT("BayShutterGo")},
	{4502, TEXT("ClosedTurn"), TEXT("BayShutterStop"), true},
	{4505, TEXT("Closed"), TEXT("BayShutterStop")}
};
constexpr int32 Widths[] = {45, 100, 180};
constexpr int32 PerBank = UE_ARRAY_COUNT(Widths);
constexpr int32 PerPhase = 2 * PerBank;
constexpr int32 Pictures = UE_ARRAY_COUNT(Phases) * PerPhase;
constexpr FPhase Reduced{6600, TEXT("Reduced"), TEXT("BayShutterWarn")};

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
			Test.AddError(FString::Printf(TEXT("Shutter viewport stalled at %d %s"), Index, *Pending));
			return Finish();
		}
		if (Now < Next || FScreenshotRequest::IsScreenshotRequested()
			|| (!Pending.IsEmpty() && IFileManager::Get().FileSize(*Pending) <= 0))
		{
			return false;
		}
		Pending.Reset();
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
			return !Test.TestTrue(TEXT("Start BAY duel"), Setup && Setup->SelectBattle(TEXT("BAY"), 2, TEXT("FED"), 0)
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
		if (!Test.TestTrue(TEXT("Bridge, scout and options retained"), Span.IsValid() && Scout.IsValid() && Settings.IsValid()))
		{
			return Finish();
		}

		const bool bReduced = Index == Pictures;
		const FPhase& Phase = bReduced ? Reduced : Phases[Index / PerPhase];
		if (Nav->SimulationStep() < Phase.Step)
		{
			// Only advance the simulation here. The camera, vehicle rig and shutters still render normally.
			Settings->Options.bReduceMotion = bReduced;
			const int64 Start = Nav->SimulationStep();
			// Render the boundary and the preceding step even while fast-forwarding.
			const int64 Boundary = Phase.bTurning ? Phase.Step - 2 : Phase.Step;
			int64 Target = FMath::Min(Start + 120, Phase.Step);
			if (Phase.bTurning || bReduced)
			{
				if (Start < Boundary - 1)
				{
					Target = FMath::Min(Target, Boundary - 1);
				}
				else if (Start == Boundary - 1)
				{
					Target = Boundary;
				}
			}
			for (int64 Step = Start; Step < Target; ++Step)
			{
				Nav->Step();
			}
			if (!Test.TestEqual(TEXT("Manual steps advance the match"), Nav->SimulationStep(), Target))
			{
				return Finish();
			}
			Next = Now;
			if (Target < Phase.Step)
			{
				return false;
			}
		}
		if (bReduced)
		{
			// Observe the second warning in the same frame, before any animation tick.
			Span->Refresh(false);
			CheckBridge(*Player, *Nav, Phase);
			Test.AddInfo(TEXT("Reduced motion checked at step 6600 without a settling frame"));
			return Finish();
		}

		const double Side = Index % PerPhase < PerBank ? -1. : 1.;
		const int32 Width = Widths[Index % PerBank];
		const FVector Stop(-920., Side * 3420., 0.);
		if (!bSettling)
		{
			Player->SelectScreen({-100.,-100.}, {-100.,-100.}, false, false);
			View->SetViewWidth(Width);
			View->FocusGround({-1180., Side * 2900., 0.});
			// The rig turns only on short movements. Face the ramp on both banks.
			if (Index % PerBank == 0 && !bApproaching)
			{
				Scout->SetActorLocation(Stop + FVector(0., Side * 180., 0.));
				bApproaching = true;
				Next = Now + .12;
				return false;
			}
			Scout->SetActorLocation(Stop);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			bApproaching = false;
			bSettling = true;
			Next = Now + .5;
			return false;
		}
		if (Phase.Step == 3605 && Side < 0. && Width == 100 && Timing.bEnabled)
		{
			Timing.Start();
			if (Timing.Times.Num() < 240)
			{
				return false;
			}
			Timing.Stop();
			Timing.Report(&Test, TEXT("BAY_Shutter"));
		}

		const FString Label = FString::Printf(TEXT("%04lld-%s-%s-%dm"), Phase.Step, Phase.Label,
			Side < 0. ? TEXT("West") : TEXT("East"), Width);
		Test.AddInfo(Label);
		Test.TestTrue(TEXT("Camera width"), FMath::IsNearlyEqual(View->GetViewExtent().Y, Width * 50., .1));
		CheckBridge(*Player, *Nav, Phase, Side);
		CheckPicking(*Player, *Nav->Bay(), Stop, Side);
		Pending = Directory / (Label + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Pending, false, false);
		++Index;
		bSettling = false;
		Next = Now + .1;
		return false;
	}

private:
	bool Prepare(ARealmPlayerController& Player, ARealmCameraPawn& View, URealmNavigationSubsystem& Nav)
	{
		auto* World = Player.GetWorld();
		Settings = World->GetGameInstance()->GetSubsystem<URealmUserSettings>();
		for (TActorIterator<ARealmBridgeVisual> It(World); It; ++It)
		{
			Test.TestFalse(TEXT("Single two-bank bridge"), Span.IsValid());
			Span = *It;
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
		int32 W, H;
		Player.GetViewportSize(W, H);
		Size = FVector2D(W, H);
		Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/BayShutter")
			/ FString::Printf(TEXT("%dx%d"), W, H) / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")));
		Test.AddInfo(Directory);
		if (!Test.TestTrue(TEXT("Live BAY duel before first warning"), Span.IsValid() && Scout.IsValid()
			&& Settings.IsValid() && World->GetAuthGameMode() && Nav.SimulationStep() < Phases[0].Step)
			|| !Test.TestTrue(TEXT("Screenshot folder"), IFileManager::Get().MakeDirectory(*Directory, true)))
		{
			return false;
		}
		Camera = &View;
		OriginalFocus = View.GetActorLocation();
		OriginalWidth = View.GetViewExtent().Y / 50.;
		Home = Scout->GetActorLocation();
		bOriginalMotion = Settings->Options.bReduceMotion;
		View.SetActorTickEnabled(false);
		Nav.SetTickableTickType(ETickableTickType::Never);
		OriginalAfterVision = Nav.AfterVision;
		for (auto* AI : TInlineComponentArray<URealmAIStrategyComponent*>(World->GetAuthGameMode()))
		{
			Nav.AfterVision.RemoveAll(AI);
		}
		return true;
	}

	bool Visible(const UStaticMeshComponent* Mesh) const
	{
		return Mesh && Mesh->IsRegistered() && Mesh->GetStaticMesh() && Mesh->IsVisible()
			&& !Mesh->bHiddenInGame && !Mesh->GetOwner()->IsHidden() && !Hidden.Contains(Mesh->GetPrimitiveSceneId());
	}

	bool Project(ARealmPlayerController& Player, FVector Point, FVector2D& Pixel) const
	{
		return Player.ProjectWorldLocationToScreen(Point, Pixel)
			&& Pixel.X > 0. && Pixel.Y > 0. && Pixel.X < Size.X && Pixel.Y < Size.Y;
	}

	void CheckBridge(ARealmPlayerController& Player, URealmNavigationSubsystem& Nav, const FPhase& Phase, double Bank = 0.)
	{
		const auto* World = Player.GetWorld();
		const auto* State = World->GetGameState<ARealmGameState>();
		const auto Tide = World->GetSubsystem<URealmTideSubsystem>()->Evaluate(Nav.SimulationStep());
		const FName Blade(Phase.Blade);
		const bool bOpen = Blade == TEXT("BayShutterGo");
		Test.TestTrue(TEXT("Match clock, tide and road agree"), State && State->Step() == Phase.Step
			&& Nav.SimulationStep() == Phase.Step && Tide.bWarning == (Blade == TEXT("BayShutterWarn"))
			&& Tide.bOpen == bOpen && Nav.Bay()->IsOldRoadOpen() == bOpen);
		Hidden.Reset();
		Player.UpdateHiddenComponents(Camera->GetActorLocation(), Hidden);
		for (const TCHAR* Name : {TEXT("BayShutterFrame"), TEXT("BayShutterStop"), TEXT("BayShutterWarn"), TEXT("BayShutterGo"), TEXT("BaySignal")})
		{
			const FName Tag(Name);
			const auto Parts = Span->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			if (!Test.TestEqual(Tag.ToString() + TEXT(" count"), Parts.Num(), 2))
			{
				continue;
			}
			const bool bLamp = Tag == TEXT("BaySignal");
			const bool bFrame = Tag == TEXT("BayShutterFrame");
			const bool bShow = bLamp || bFrame || Tag == Blade;
			int32 Sides = 0;
			for (auto* Part : Parts)
			{
				const auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
				const FVector P = Mesh->GetComponentLocation();
				const double Side = P.Y < 0. ? -1. : 1.;
				Sides |= Side < 0. ? 1 : 2;
				Test.TestTrue(Tag.ToString() + TEXT(" presentation and visibility"), Mesh->IsRegistered() && Mesh->GetStaticMesh()
					&& !Mesh->CanEverAffectNavigation() && Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
					&& Mesh->IsVisible() == bShow && Visible(Mesh) == bShow);
				if (bLamp)
				{
					const int32 Slot = Mesh->GetMaterialIndex(TEXT("amber"));
					const auto* Material = Slot != INDEX_NONE ? Mesh->GetMaterial(Slot) : nullptr;
					Test.TestTrue(TEXT("Original lamp position and road colour"), P.Equals({-1330., Side * 2720., 0.}, .1)
						&& Material && Material->GetFName() == (bOpen ? TEXT("MI_Aqua") : TEXT("MI_Clay")));
				}
				else
				{
					const auto* Parent = Mesh->GetAttachParent();
					Test.TestTrue(Tag.ToString() + TEXT(" bank and hinge"), P.Equals({-1630., Side * 2925., bFrame ? 0. : 120.}, .1)
						&& (bFrame || (Parent && Parent->ComponentHasTag(TEXT("BayShutterFrame"))
						&& Mesh->GetRelativeLocation().Equals({0., 0., 120.}, .1))));
					if (bShow && !bFrame && Phase.bTurning)
					{
						const double Pitch = Mesh->GetRelativeRotation().Pitch;
						Test.TestTrue(TEXT("Both shutters turning toward the bridge"), Pitch > 10. && Pitch < 80.
							&& Mesh->GetForwardVector().Y * Side < 0.);
					}
					else if (bShow)
					{
						Test.TestTrue(TEXT("Settled toward the bridge"), Mesh->GetForwardVector().Y * Side < -.999
							&& Mesh->GetUpVector().Z > .999 && (bFrame || Mesh->GetRelativeRotation().IsNearlyZero(.1)));
					}
				}
				if (Side == Bank && bShow)
				{
					FVector2D Pixel;
					Test.TestTrue(Tag.ToString() + TEXT(" on screen"), Project(Player, P, Pixel));
				}
			}
			Test.TestEqual(Tag.ToString() + TEXT(" on both banks"), Sides, 3);
		}
	}

	void CheckPicking(ARealmPlayerController& Player, const FRealmRoadGraph& Graph, FVector Stop, double Side)
	{
		const auto Bodies = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutBody"));
		const auto* Body = Bodies.Num() == 1 ? Cast<UStaticMeshComponent>(Bodies[0]) : nullptr;
		Test.TestTrue(TEXT("Scout faces the entrance"), Visible(Body) && Body->GetForwardVector().Y * Side < -.9
			&& Scout->IsVisibleTo(Player.GetSeatId()) && Scout->GetActorLocation().Equals(Stop, .5));
		Test.TestTrue(TEXT("Previous selection cleared"), Player.GetSelectedIds().IsEmpty());
		for (const FVector& Point : {Stop, FVector(-1630., Side * 2925., 0.), FVector(-920., Side * 2280., 0.)})
		{
			FVector2D Pixel;
			if (!Test.TestTrue(TEXT("Scout, shutter and ramp in view"), Project(Player, Point, Pixel)))
			{
				continue;
			}
			if (Point == Stop)
			{
				Player.SelectScreen(Pixel, Pixel, false, false);
				Test.TestTrue(TEXT("Only FED_U02 selected"), Player.GetSelectedIds() == TArray<uint32>{Scout->GetEntityId()});
			}
			const float X = static_cast<float>(Pixel.X);
			const float Y = static_cast<float>(Pixel.Y);
			FVector Origin, Direction;
			if (!Test.TestTrue(TEXT("Deproject screen sample"), Player.DeprojectScreenPositionToWorld(X, Y, Origin, Direction)))
			{
				continue;
			}
			const bool bRamp = FMath::Abs(Point.Y) < FRealmRoadGraph::Bank;
			const auto Hit = Graph.TraceLayer(FRay(Origin, Direction), bRamp ? 1 : 0);
			if (bRamp && !Graph.IsOldRoadOpen())
			{
				Test.TestFalse(TEXT("Closed lower entrance has no road hit"), Hit.bHit);
				continue;
			}
			FVector2D Result;
			const FVector2D Sample(FMath::TruncToInt(X), FMath::TruncToInt(Y));
			Test.TestTrue(TEXT("Road layer and truncated pixel round trip"), Hit.bHit && Hit.Layer == (bRamp ? 1 : 0)
				&& Hit.Route == (bRamp ? ERealmBayRoute::OldRoad : ERealmBayRoute::Shore)
				&& FMath::Abs(Hit.Position.Z) < .01 && Project(Player, Hit.Position, Result) && (Result - Sample).Size() < .05);
		}
	}

	bool Finish()
	{
		Timing.Stop();
		if (Camera.IsValid())
		{
			auto* World = Camera->GetWorld();
			auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
			Nav->AfterVision = OriginalAfterVision;
			Nav->SetTickableTickType(Nav->GetTickableTickType());
			if (Settings.IsValid())
			{
				Settings->Options.bReduceMotion = bOriginalMotion;
			}
			if (Scout.IsValid())
			{
				Scout->SetActorLocation(Home);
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
	TWeakObjectPtr<ARealmBridgeVisual> Span;
	TWeakObjectPtr<URealmUserSettings> Settings;
	URealmNavigationSubsystem::FCombatPhase OriginalAfterVision;
	TSet<FPrimitiveComponentId> Hidden;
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
	bool bApproaching = false;
	bool bOriginalMotion = false;
};
}

bool FRealmBayShutterViewport::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(RealmBayShutterViewport::FSequence(*this));
	return true;
}

#endif
