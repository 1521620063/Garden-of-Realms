#if WITH_DEV_AUTOMATION_TESTS

#include "AI/RealmAIStrategyComponent.h"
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
#include "UI/RealmUserSettings.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayTrainViewport, "GardenOfRealms.Art.BayTrainViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

namespace RealmBayTrainViewport
{
constexpr double TrackX = -10500.;
constexpr double LeveeY = 6000.;
constexpr int32 Widths[] = {45, 100, 180};
constexpr int32 PerPhase = UE_ARRAY_COUNT(Widths);

enum class EStage : uint8
{
	Departure, Platform, Levee, Occupied, Restored, Reduced, Cleared
};

struct FShot
{
	EStage Stage;
	const TCHAR* Name;
};

constexpr FShot Shots[] = {
	{EStage::Departure, TEXT("01-Departure")},
	{EStage::Platform, TEXT("02-Platform")},
	{EStage::Levee, TEXT("03-Levee")},
	{EStage::Occupied, TEXT("04-Occupied")},
	{EStage::Restored, TEXT("05-Restored")},
	{EStage::Reduced, TEXT("06-Reduced")},
	{EStage::Cleared, TEXT("07-Cleared")}
};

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
			Test.AddError(FString::Printf(TEXT("Train viewport stalled at %d %s"), Index, *Pending));
			return Finish();
		}
		if (Now < Next || FScreenshotRequest::IsScreenshotRequested()
			|| (!Pending.IsEmpty() && IFileManager::Get().FileSize(*Pending) <= 0))
		{
			return false;
		}
		Pending.Reset();
		constexpr int32 Pictures = PerPhase * UE_ARRAY_COUNT(Shots);
		if (Index == Pictures)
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
			Next = Now;
			return !Test.TestTrue(TEXT("Launch BAY duel"), Setup && Setup->SelectBattle(TEXT("BAY"), 2, TEXT("FED"), 0)
				&& Setup->LaunchSelected());
		}
		auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		auto* View = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		if (!View || !Nav || !Nav->Bay() || !Nav->SimulationStep())
		{
			return false;
		}
		if (!Camera.IsValid())
		{
			if (!Prepare(*Player, *View, *Nav))
			{
				return true;
			}
			// Respect the launcher's existing settings and allow one actor update at the captured step.
			Settings->Options.bReduceMotion = false;
			Next = Now;
			return false;
		}
		if (!Test.TestTrue(TEXT("Train, scout and options retained"), Train.IsValid() && Scout.IsValid()
			&& Settings.IsValid() && Cars[0].IsValid() && Cars[1].IsValid() && Cars[2].IsValid()))
		{
			return Finish();
		}

		if (bFilm)
		{
			return Film(*Player, *View, *Nav, Now);
		}
		const auto& Shot = Shots[Index / PerPhase];
		const int32 Width = Widths[Index % PerPhase];
		const bool bOccupied = Shot.Stage == EStage::Occupied;
		const bool bReduced = Shot.Stage == EStage::Reduced;
		const bool bCleared = Shot.Stage == EStage::Cleared;
		const int64 Step = Nav->SimulationStep();
		const double CabY = Cars[0]->GetComponentLocation().Y;
		if (!bSettling)
		{
			Settings->Options.bReduceMotion = bReduced;
			// Let a normal actor tick show each travelled step. Locate the two landmarks
			// from the actual cab position, independently of the acceleration curve.
			const bool bApproaching = (Shot.Stage == EStage::Platform && CabY < 2500.)
				|| (Shot.Stage == EStage::Levee && CabY < LeveeY);
			if (bApproaching || (bCleared && Step < 240))
			{
				if (bApproaching && !Test.TestTrue(TEXT("Reached the levee before step 200"), Step < 199))
				{
					return Finish();
				}
				if (!Scout->GetActorLocation().Equals(Home, .1))
				{
					Scout->SetActorLocation(Home);
					World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
				}
				Nav->Step();
				if (!Test.TestEqual(TEXT("Match clock advances one step"), Nav->SimulationStep(), Step + 1))
				{
					return Finish();
				}
				Next = Now;
				return false;
			}
			if (Index % PerPhase == 0)
			{
				HeldStep = Step;
				if (Shot.Stage == EStage::Departure)
				{
					Test.TestTrue(TEXT("Catch the train leaving the station"), CabY >= 1000. && CabY < 2500.);
				}
				if (Shot.Stage == EStage::Levee)
				{
					Test.TestTrue(TEXT("Cab crosses the levee"), CabY >= LeveeY && CabY < LeveeY + 500. && Step < 200);
					LeveeStep = Step;
					LeveeCabY = CabY;
				}
				if (bOccupied || Shot.Stage == EStage::Restored || bReduced)
				{
					Test.TestEqual(TEXT("Keep the crossing at the same simulation step"), Step, LeveeStep);
				}
				if (bCleared)
				{
					Test.TestEqual(TEXT("Departure has ended"), Step, int64(240));
				}
			}
			// At the levee, keep the framing fixed through cutaway, restoration and exit.
			FocusY = Shot.Stage == EStage::Departure || Shot.Stage == EStage::Platform ? CabY - 1000. : LeveeCabY - 1000.;
			Target = FVector(TrackX, FocusY, 0.);
			if (!bOccupied)
			{
				// Stand beside the shore track, or ahead of the cab on the narrow hall route.
				Target += FocusY >= 4000. ? FVector(780., 0., 0.) : FVector(350., 1980., 0.);
			}
			Player->SelectScreen({-100.,-100.}, {-100.,-100.}, false, false);
			View->SetViewWidth(Width);
			View->FocusGround({TrackX, FocusY, 0.});
			Scout->SetActorLocation(Target);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			bSettling = true;
			Next = bReduced ? Now : Now + .35;
			return false;
		}

		if (Shot.Stage == EStage::Levee && Width == 100 && Timing.bEnabled)
		{
			Timing.Start();
			if (Timing.Times.Num() < 240)
			{
				return false;
			}
			Timing.Stop();
			Timing.Report(&Test, TEXT("BAY_Train"));
		}

		const FString Label = FString::Printf(TEXT("%s-%dm"), Shot.Name, Width);
		Test.AddInfo(FString::Printf(TEXT("%s step=%lld cabY=%.2f"), *Label, Step, CabY));
		const auto* State = World->GetGameState<ARealmGameState>();
		Test.TestTrue(TEXT("Match paused at intended frame"), State && State->Step() == HeldStep && Step == HeldStep);
		Test.TestTrue(TEXT("Camera width"), FMath::IsNearlyEqual(View->GetViewExtent().Y, Width * 50., .1));
		Hidden.Reset();
		Player->UpdateHiddenComponents(View->GetActorLocation(), Hidden);
		CheckTrain(*Player, !bOccupied && !bReduced && !bCleared);
		CheckPicking(*Player, *Nav->Bay(), bOccupied);
		Pending = Directory / (Label + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Pending, false, false);
		++Index;
		bSettling = false;
		Next = Now + .1;
		return false;
	}

private:
	bool Film(ARealmPlayerController& Player, ARealmCameraPawn& View, URealmNavigationSubsystem& Nav, double Now)
	{
		// Capture a rendered view for each fixed step. The normal actor tick owns the pose.
		const int64 Step = Nav.SimulationStep();
		if (Step > 240)
		{
			return Finish();
		}
		if (bCaptured)
		{
			Nav.Step();
			if (!Test.TestEqual(TEXT("Film clock"), Nav.SimulationStep(), Step + 1))
			{
				return Finish();
			}
			bCaptured = false;
			return false;
		}
		if (!bSettling)
		{
			View.SetViewWidth(100);
			View.FocusGround({TrackX, 2250. + Step * 28., 0.});
			// Keep a friendly scout off the track for local vision as the train travels.
			Scout->SetActorLocation({TrackX + 1480., Step * 43.75, 0.});
			Player.GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			bSettling = true;
			Next = Now + (Step < 4 ? .25 : .025);
			return false;
		}
		bCaptured = true;
		bSettling = false;
		Pending = Directory / FString::Printf(TEXT("Film-%03lld.png"), Step);
		FScreenshotRequest::RequestScreenshot(Pending, false, false);
		Next = Now;
		return false;
	}

	bool Prepare(ARealmPlayerController& Player, ARealmCameraPawn& View, URealmNavigationSubsystem& Nav)
	{
		auto* World = Player.GetWorld();
		Settings = World->GetGameInstance()->GetSubsystem<URealmUserSettings>();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("BayTrain")))
			{
				Test.TestFalse(TEXT("Single train"), Train.IsValid());
				Train = *It;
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
		if (!Test.TestTrue(TEXT("Live BAY duel with a train and a FED scout"),
			Train.IsValid() && Scout.IsValid() && Settings.IsValid() && World->GetAuthGameMode()))
		{
			return false;
		}
		const FName Tags[] = {TEXT("Cab"), TEXT("Coach"), TEXT("Tail")};
		for (int32 I = 0; I < 3; ++I)
		{
			const auto Parts = Train->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tags[I]);
			if (!Test.TestEqual(Tags[I].ToString(), Parts.Num(), 1))
			{
				return false;
			}
			Cars[I] = CastChecked<UStaticMeshComponent>(Parts[0]);
		}
		for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Train.Get()))
		{
			if (Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetFName() == TEXT("BAY_Train_Rails"))
			{
				Rails.Add(Mesh);
			}
		}
		int32 W, H;
		Player.GetViewportSize(W, H);
		Size = FVector2D(W, H);
		Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/BayTrain")
			/ FString::Printf(TEXT("%dx%d"), W, H) / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")));
		Test.AddInfo(Directory);
		if (!Test.TestTrue(TEXT("Track installed"), !Rails.IsEmpty())
			|| !Test.TestTrue(TEXT("Screenshot folder"), IFileManager::Get().MakeDirectory(*Directory, true)))
		{
			return false;
		}
		Camera = &View;
		OriginalFocus = View.GetActorLocation();
		OriginalWidth = View.GetViewExtent().Y / 50.;
		Home = Scout->GetActorLocation();
		bOriginalMotion = Settings->Options.bReduceMotion;
		bOriginalCameraTick = View.IsActorTickEnabled();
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

	void CheckTrain(ARealmPlayerController& Player, bool bShow)
	{
		auto Decorative = [](const UStaticMeshComponent* Mesh)
		{
			return Mesh && Mesh->IsRegistered() && Mesh->GetStaticMesh() && !Mesh->CanEverAffectNavigation()
				&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Mesh->GetGenerateOverlapEvents();
		};
		for (const auto& Rail : Rails)
		{
			Test.TestTrue(TEXT("Rails stay visible and nonblocking"), Visible(Rail.Get()) && Decorative(Rail.Get()));
		}
		for (int32 I = 0; I < 3; ++I)
		{
			const auto* Car = Cars[I].Get();
			Test.TestTrue(TEXT("Car visible only on unoccupied track with motion enabled"),
				Decorative(Car) && Visible(Car) == bShow);
			if (bShow)
			{
				const FVector Position = Car->GetComponentLocation();
				const FVector Expected(TrackX, FocusY + (1 - I) * 1000., 22.);
				Test.TestTrue(TEXT("Eastbound cars on both rails at fixed spacing"), Position.Equals(Expected, .1)
					&& Car->GetForwardVector().Y > .999 && Car->GetUpVector().Z > .999);
				FVector2D Pixel;
				Test.TestTrue(TEXT("Whole car in shot"), Project(Player, Position - FVector(0., 500., 0.), Pixel)
					&& Project(Player, Position + FVector(0., 500., 352.), Pixel));
			}
		}
	}

	void CheckPicking(ARealmPlayerController& Player, const FRealmRoadGraph& Graph, bool bOccupied)
	{
		const auto Bodies = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutBody"));
		const auto* Body = Bodies.Num() == 1 ? Cast<UStaticMeshComponent>(Bodies[0]) : nullptr;
		Test.TestTrue(TEXT("Previous selection cleared"), Player.GetSelectedIds().IsEmpty());
		Test.TestTrue(TEXT("Scout visible and unchanged by the train"), Visible(Body) && Scout->IsVisibleTo(Player.GetSeatId())
			&& Scout->GetActorLocation().Equals(Target, .5));
		FVector2D Pixel;
		if (Test.TestTrue(TEXT("Scout in view"), Project(Player, Target, Pixel)))
		{
			Player.SelectScreen(Pixel, Pixel, false, false);
			Test.TestTrue(TEXT("Only FED_U02 selected"), Player.GetSelectedIds() == TArray<uint32>{Scout->GetEntityId()});
		}
		if (bOccupied)
		{
			Test.TestTrue(TEXT("Scout occupies coach footprint"),
				FVector::DistSquared2D(Scout->GetActorLocation(), Cars[1]->GetComponentLocation()) < .25);
		}
		if (!Test.TestTrue(TEXT("Track centre in view"), Project(Player, {TrackX, FocusY, 0.}, Pixel)))
		{
			return;
		}
		const float X = static_cast<float>(Pixel.X);
		const float Y = static_cast<float>(Pixel.Y);
		FVector Origin, Direction;
		if (!Test.TestTrue(TEXT("Deproject centre rail"), Player.DeprojectScreenPositionToWorld(X, Y, Origin, Direction)))
		{
			return;
		}
		const auto Hit = Graph.TraceLayer(FRay(Origin, Direction), 0);
		const auto Route = FocusY < FRealmRoadGraph::Bank ? ERealmBayRoute::Hall : ERealmBayRoute::Shore;
		const FVector2D Sample(FMath::TruncToInt(X), FMath::TruncToInt(Y));
		FVector2D Result;
		Test.TestTrue(TEXT("Train preserves hall and shore picking"), Hit.bHit && Hit.Route == Route && Hit.Layer == 0
			&& FMath::Abs(Hit.Position.Z) < .01 && Project(Player, Hit.Position, Result) && (Result - Sample).Size() < .05);
	}

	bool Finish()
	{
		Timing.Stop();
		if (Settings.IsValid())
		{
			Settings->Options.bReduceMotion = bOriginalMotion;
		}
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
			auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
			Nav->AfterVision = OriginalAfterVision;
			Nav->SetTickableTickType(Nav->GetTickableTickType());
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Camera->SetViewWidth(OriginalWidth);
			Camera->FocusGround(OriginalFocus);
			Camera->SetActorTickEnabled(bOriginalCameraTick);
		}
		return true;
	}

	FAutomationTestBase& Test;
	TWeakObjectPtr<ARealmCameraPawn> Camera;
	TWeakObjectPtr<ARealmEntity> Scout;
	TWeakObjectPtr<AActor> Train;
	TWeakObjectPtr<UStaticMeshComponent> Cars[3];
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Rails;
	TWeakObjectPtr<URealmUserSettings> Settings;
	URealmNavigationSubsystem::FCombatPhase OriginalAfterVision;
	TSet<FPrimitiveComponentId> Hidden;
	FArtFrameSample Timing;
	FVector Home = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;
	FVector OriginalFocus = FVector::ZeroVector;
	FVector2D Size = FVector2D::ZeroVector;
	FString Directory;
	FString Pending;
	double Next = .4;
	double FocusY = 0.;
	double LeveeCabY = 0.;
	int64 LeveeStep = 0;
	int64 HeldStep = 0;
	float OriginalWidth = 100.f;
	int32 Index = -1;
	const bool bFilm = FParse::Param(FCommandLine::Get(), TEXT("RealmTrainFilm"));
	bool bCaptured = false;
	bool bSettling = false;
	bool bOriginalMotion = false;
	bool bOriginalCameraTick = true;
};
}

bool FRealmBayTrainViewport::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(RealmBayTrainViewport::FSequence(*this));
	return true;
}

#endif
