#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Tests/AutomationEditorCommon.h"
#include "AI/RealmAIStrategyComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Art/RealmColossusVisual.h"
#include "Art/RealmArcaneTowerVisual.h"
#include "Art/RealmSwordWardVisual.h"
#include "Art/RealmVineTowerVisual.h"
#include "Art/RealmWindTreeVisual.h"
#include "Art/RealmWorldBloomVisual.h"
#include "Art/RealmThunderArrayVisual.h"
#include "Art/RealmBridgeVisual.h"
#include "Art/RealmQuantumVisual.h"
#include "Tests/BridgeMarch.h"
#include "Tests/SpiritCircleScenario.h"
#include "Tests/SpiritForgeScenario.h"
#include "Tests/TaixuProductionScenario.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Civilizations/RealmSoulLedger.h"
#include "Core/RealmBlockout.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmGameState.h"
#include "Core/RealmCatalogAsset.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "UI/RealmBootMenu.h"
#include "UI/RealmMatchSetup.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/CoreDelegates.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmRoadGraph.h"
#include "Tests/AutomationCommon.h"
#include "Tests/HaulerContact.h"
#include "Units/RealmUnit.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHaulerView, "GardenOfRealms.Art.HaulerViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

// UE subscribes the next map's startup command to EndPIE as soon as it is
// constructed. Finish the current session before the next test can subscribe.
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FEndRealmArtSession, FAutomationTestBase*, Test);

bool FEndRealmArtSession::Update()
{
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::PIE)
		{
			continue;
		}
		if (GetCurrentRunTime() > 15.)
		{
			Test->AddError(TEXT("Timed out waiting for the art test PIE world to close"));
			return true;
		}
		return false;
	}
	return true;
}

static void FinishRealmArtSession(FAutomationTestBase* Test)
{
	if (GIsEditor)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FEndRealmArtSession(Test));
	}
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FStartBattleView, FAutomationTestBase*, Test, FName, Faction, int32, Seats);

bool FStartBattleView::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	TArray<UUserWidget*> Menus;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Menus, URealmBootMenu::StaticClass(), true);
	if (!Test->TestEqual(TEXT("Boot menu"), Menus.Num(), 1))
	{
		return true;
	}
	CastChecked<URealmBootMenu>(Menus[0])->OpenSetup();
	Menus.Reset();
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Menus, URealmMatchSetup::StaticClass(), true);
	auto* Setup = Menus.Num() == 1 ? Cast<URealmMatchSetup>(Menus[0]) : nullptr;
	Test->TestTrue(TEXT("Launch BAY"), Setup && Setup->SelectBattle(TEXT("BAY"), Seats, Faction, 0)
		&& Setup->LaunchSelected());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRecognitionView, "GardenOfRealms.Art.RecognitionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FRecognitionRun
{
	FName SingleUnit;
	double Start = FPlatformTime::Seconds();
	int32 Index = 0;
	int32 Frames = 0;
	TWeakObjectPtr<AHUD> HUD;
	TWeakObjectPtr<ARealmCameraPawn> Camera;
	bool bShowHUD = false;
	TWeakObjectPtr<ARealmEntity> Subject;
	TWeakObjectPtr<AStaticMeshActor> Floor;
	FString Prefix;
	FString Name;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCaptureRecognition, FAutomationTestBase*, Test, TSharedPtr<FRecognitionRun>, Run);

bool FCaptureRecognition::Update()
{
	if (FPlatformTime::Seconds() - Run->Start > 160.)
	{
		Test->AddError(TEXT("Timed out while collecting the recognition set"));
		return true;
	}
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	if (!Camera || !Player->GetHUD() || !Player->GetProduction() || FScreenshotRequest::IsScreenshotRequested())
	{
		return false;
	}
	int32 Width, Height;
	Player->GetViewportSize(Width, Height);
	const FVector2D ScreenCenter(Width * .5, Height * .5);
	// Clear the BAY road and its raised lane markings, keeping the same camera scale.
	const FVector Center(-100., -11400., 45.);
	constexpr int32 Count = 26;
	constexpr int32 Variants = 5;
	if (!Run->Floor.IsValid())
	{
		if (!Run->Prefix.IsEmpty() && !Test->TestTrue(TEXT("Native recognition viewport"), Width == 1280 && Height == 722))
		{
			return true;
		}
		Run->Camera = Camera;
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(180);
		Camera->FocusGround(Center);
		auto* Floor = World->SpawnActor<AStaticMeshActor>();
		Run->Floor = Floor;
		auto* Plane = Floor->GetStaticMeshComponent();
		Plane->SetMobility(EComponentMobility::Movable);
		Plane->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plane->SetCanEverAffectNavigation(false);
		Plane->SetWorldScale3D({32.,32.,.1});
		Floor->SetActorLocation(Center - FVector(0.,0.,5.));
		return false;
	}
	if (!UGameplayStatics::IsGamePaused(World))
	{
		// Let the camera manager update the projection before freezing the scene.
		FVector2D Projected = FVector2D::ZeroVector;
		if (!Player->ProjectWorldLocationToScreen(Center, Projected) || !Projected.Equals(ScreenCenter, 3.))
		{
			return false;
		}
		if (!Test->TestTrue(TEXT("Pause recognition stage"), UGameplayStatics::SetGamePaused(World, true)))
		{
			return true;
		}
		// Keep fog strips and selection indicators out of this paused test camera.
		Run->HUD = Player->GetHUD();
		Run->bShowHUD = Player->GetHUD()->bShowHUD;
		Player->GetHUD()->bShowHUD = false;
	}
	const int32 Slot = Run->Index % Count;
	const int32 Round = Run->Index / Count;
	if (Round >= Variants || (!Run->SingleUnit.IsNone() && Run->Index > 0))
	{
		return true;
	}
	const TCHAR* Factions[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};
	const TCHAR* Roles[] = {TEXT("U01"), TEXT("U02"), TEXT("U06"), TEXT("U08"), TEXT("B01")};
	const TCHAR* Surfaces[] = {TEXT("Road"), TEXT("Grass"), TEXT("Tile"), TEXT("Rock"), TEXT("Moss")};
	const int32 Faction = Slot / 5;
	const int32 Role = Slot % 5;
	const uint8 Seat = (Faction + Role + Round) % 5;
	const int32 Ground = (Faction + 2 * Role + 3 * Round) % 5;
	if (!Run->Subject.IsValid())
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		const FString Name = !Run->SingleUnit.IsNone() ? Run->SingleUnit.ToString() :
			Slot == 25 ? TEXT("EMR_B03") : FString::Printf(TEXT("%s_%s"), Factions[Faction], Roles[Role]);
		const FName Id(*Name);
		const FString MaterialPath = FString::Printf(TEXT("/Game/Practice/MI_%s.MI_%s"), Surfaces[Ground], Surfaces[Ground]);
		auto* Material = LoadObject<UMaterialInterface>(nullptr, *MaterialPath);
		if (!Test->TestTrue(TEXT("Catalog and surface loaded"), Data && Material))
		{
			return true;
		}
		Run->Floor->GetStaticMeshComponent()->SetMaterial(0, Material);
		ARealmEntity* Actor = nullptr;
		if (Name.Contains(TEXT("_B")))
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
			Building->Initialize(Seat, Id);
			Building->SetMaxHealth(6500);
			Actor = Building;
		}
		else
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Center, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Id);
			Unit->SetMaxHealth(100);
			Actor = Unit;
		}
		FRealmBlockout::Dress(Actor, Data);
		Actor->SetActorHiddenInGame(false);
		Run->Subject = Actor;
		Run->Name = FString::Printf(TEXT("%s-v%d-s%d-g%d"), *Name, Round, Seat, Ground);
		Run->Frames = 0;
		int32 Visible = 0;
		// Only the blind recognition set hides seat colors.
		for (auto* Mesh : TInlineComponentArray<UMeshComponent*>(Actor))
		{
			for (int32 I = 0; I < Mesh->GetNumMaterials(); ++I)
			{
				const auto* Mat = Mesh->GetMaterial(I);
				if (Run->SingleUnit.IsNone() && Mat && Mat->GetPathName().StartsWith(TEXT("/Game/Practice/MI_")))
				{
					Mesh->SetMaterial(I, nullptr);
				}
			}
			if (Mesh->IsVisible())
			{
				++Visible;
				if (const auto* Static = Cast<UStaticMeshComponent>(Mesh))
				{
					if (!Test->TestTrue(*Name, Static->GetStaticMesh()
						&& Static->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Game/Civilizations/"))))
					{
						return true;
					}
				}
			}
		}
		if (!Test->TestTrue(TEXT("Production rig loaded"), Visible > 0 && Actor->GetEntityId() != 0))
		{
			return true;
		}
		return false;
	}
	if (++Run->Frames < 8)
	{
		return false;
	}
	if (Run->Frames == 8)
	{
		FVector2D Pixel = FVector2D::ZeroVector;
		if (!Test->TestTrue(*Run->Name, !Run->Subject->IsHidden() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, 9000., .01)
			&& Player->ProjectWorldLocationToScreen(Center, Pixel) && Pixel.Equals(ScreenCenter, 3.)))
		{
			Test->AddError(FString::Printf(TEXT("Camera center %s"), *Pixel.ToString()));
			return true;
		}
		Test->AddInfo(FString::Printf(TEXT("Recognition %s"), *Run->Name));
		if (!Run->Prefix.IsEmpty())
		{
			FScreenshotRequest::RequestScreenshot(Run->Prefix + Run->Name + TEXT(".png"), false, false);
		}
		return false;
	}
	Run->Subject->Destroy();
	Run->Subject.Reset();
	++Run->Index;
	return false;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FClearRecognition, TSharedPtr<FRecognitionRun>, Run);

bool FClearRecognition::Update()
{
	if (Run->Subject.IsValid())
	{
		Run->Subject->Destroy();
	}
	if (Run->Floor.IsValid())
	{
		Run->Floor->Destroy();
	}
	if (Run->HUD.IsValid())
	{
		Run->HUD->bShowHUD = Run->bShowHUD;
		UGameplayStatics::SetGamePaused(Run->HUD->GetWorld(), false);
	}
	if (Run->Camera.IsValid())
	{
		Run->Camera->SetActorTickEnabled(true);
	}
	return true;
}

static bool StartRecognitionView(FAutomationTestBase* Test, FName SingleUnit)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	auto Run = MakeShared<FRecognitionRun>();
	Run->SingleUnit = SingleUnit;
	FParse::Value(FCommandLine::Get(), TEXT("RealmRecognitionFrames="), Run->Prefix);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(Test, FName(TEXT("FED")), 5));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureRecognition(Test, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FClearRecognition(Run));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(Test);
	return true;
}

bool FRealmRecognitionView::RunTest(const FString& Parameters)
{
	return StartRecognitionView(this, NAME_None);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRiflemanView, "GardenOfRealms.Art.RiflemanViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

bool FRealmRiflemanView::RunTest(const FString& Parameters)
{
	return StartRecognitionView(this, TEXT("FED_U03"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFalconView, "GardenOfRealms.Art.FalconViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

bool FRealmFalconView::RunTest(const FString& Parameters)
{
	return StartRecognitionView(this, TEXT("FED_U10"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBomberView, "GardenOfRealms.Art.BomberViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

bool FRealmBomberView::RunTest(const FString& Parameters)
{
	return StartRecognitionView(this, TEXT("FED_U11"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDroneView, "GardenOfRealms.Art.DroneViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

bool FRealmDroneView::RunTest(const FString& Parameters)
{
	return StartRecognitionView(this, TEXT("FED_U09"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEscortView, "GardenOfRealms.Art.EscortViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

bool FRealmEscortView::RunTest(const FString& Parameters)
{
	return StartRecognitionView(this, TEXT("FED_U07"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSiegeGunView, "GardenOfRealms.Art.SiegeGunViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

// Keep measuring across changes of subject, including the second hauler.
struct FArtFrameSample
{
	bool bEnabled = FParse::Param(FCommandLine::Get(), TEXT("RealmArtTiming"));
	double Previous = 0.;
	uint64 LastFrame = 0;
	int32 Skipped = 0;
	TArray<double> Times;

	FDelegateHandle Handle;

	~FArtFrameSample()
	{
		if (Handle.IsValid())
		{
			FCoreDelegates::OnBeginFrame.Remove(Handle);
		}
	}

	void Start()
	{
		if (bEnabled && !Handle.IsValid())
		{
			Handle = FCoreDelegates::OnBeginFrame.AddRaw(this, &FArtFrameSample::Measure);
		}
	}

	void Measure()
	{
		const double Now = FPlatformTime::Seconds();
		if (Previous > 0.)
		{
			if (LastFrame + 1 == GFrameCounter)
			{
				Times.Add((Now - Previous) * 1000.);
			}
			else
			{
				++Skipped;
			}
		}
		Previous = Now;
		LastFrame = GFrameCounter;
	}

	void Report(FAutomationTestBase* Test, const TCHAR* Asset)
	{
		if (!bEnabled || !Test->TestTrue(TEXT("Contiguous PIE frame samples"), Times.Num() >= 20 && !Skipped))
		{
			return;
		}
		Times.Sort();
		double Total = 0.;
		double Slow = 0.;
		const int32 Count = Times.Num();
		const int32 Tail = FMath::DivideAndRoundUp(Count, 100);
		for (int32 I = 0; I < Count; ++I)
		{
			Total += Times[I];
			if (I >= Count - Tail)
			{
				Slow += Times[I];
			}
		}
		Test->AddInfo(FString::Printf(TEXT("Art timing %s frames=%d seconds=%.3f mean_ms=%.3f p95_ms=%.3f slow1_ms=%.3f avg_fps=%.2f low1_fps=%.2f"),
			Asset, Count, Total / 1000., Total / Count, Times[FMath::CeilToInt(Count * .95) - 1],
			Slow / Tail, 1000. * Count / Total, 1000. * Tail / Slow));
	}
};

struct FSiegeGunRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Since = 0;
	int64 Last = -1;
	uint32 Id = 0;
	int32 Phase = 0;
	uint32 Target = 0;
	bool bSwing = false;
	bool bPulse = false;
	bool bShock = false;
	bool bSlumped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSiegeGun, FAutomationTestBase*, Test, TSharedPtr<FSiegeGunRun>, Run);

bool FObserveSiegeGun::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Nav = World ? World->GetSubsystem<URealmNavigationSubsystem>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(TEXT("Timed out waiting for siege test"));
		return true;
	}
	if (!Camera || !Combat || !Nav || !Nav->Bay() || !Nav->SimulationStep() || Run->Last == Nav->SimulationStep())
	{
		return false;
	}
	const int64 Step = Nav->SimulationStep();
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100,-11400,0);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Siege gun catalog"), Data))
		{
			return true;
		}
		FParse::Value(FCommandLine::Get(), TEXT("RealmSiegeFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center);
		auto* Unit = World->SpawnActor<ARealmUnit>(Center, FRotator::ZeroRotator);
		Run->Id = Unit->Initialize(0, TEXT("FED_U08"));
		Unit->SetMaxHealth(295);
		FRealmBlockout::Dress(Unit, Data);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Advance = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Siege gun phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 8))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase < 7 && !Test->TestNotNull(TEXT("Gun survives"), Unit))
	{
		return true;
	}
	auto Part = [](AActor* Owner, FName Name)
	{
		auto Parts = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Parts.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Parts[0]);
	};
	auto* Orders = World->GetSubsystem<URealmOrderRouter>();
	auto Toggle = [&]()
	{
		FRealmOrder Command;
		Command.UnitIds = {Run->Id};
		Command.Sequence = Orders->LastConsumed(0) + 1;
		Command.Kind = ERealmOrderKind::Ability;
		Command.DefinitionId = TEXT("FED_A08");
		return Orders->Submit(0, Command) == ERealmOrderResult::Accepted;
	};
	if (!Run->Phase && Age >= 25)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Spotter = World->SpawnActor<ARealmUnit>(Center + FVector(2800,0,0), FRotator::ZeroRotator);
		Spotter->Initialize(0, TEXT("FED_U01"));
		Spotter->SetMaxHealth(340);
		FRealmBlockout::Dress(Spotter, Data);
		auto* Target = World->SpawnActor<ARealmBuilding>(Center + FVector(3600,0,0), FRotator::ZeroRotator);
		Run->Target = Target->Initialize(1, TEXT("ARC_B03"));
		Target->SetMaxHealth(3000);
		FRealmBlockout::Dress(Target, Data);
		Test->TestTrue(TEXT("Deploy"), Toggle());
		Advance();
	}
	else if (Run->Phase == 1)
	{
		const auto* Foot = Part(Unit, TEXT("SiegeFoot"));
		const auto* Barrel = Part(Unit, TEXT("SiegeBarrel"));
		const auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Target));
		if (!Test->TestTrue(TEXT("Assembly intact"), Foot && Barrel && Site))
		{
			return true;
		}
		const auto FootPosition = Foot->GetComponentLocation() - Center;
		if (Age >= 25 && Age <= 38)
		{
			Run->bSwing |= FMath::Abs(FootPosition.Y) > 260. && FootPosition.Z > 50.;
		}
		if (Age >= 10 && Age < 60)
		{
			Test->TestTrue(TEXT("Visible structure outside mobile reach"), Unit->DeploySteps() && !Unit->Braced()
				&& World->GetSubsystem<URealmFogOfWarSubsystem>()->CanObserve(0, Run->Target) && Site->GetHealth() == 3000);
		}
		Run->bPulse |= Unit->Braced() && Barrel->GetRelativeLocation().Size() > 25.;
		if (Age >= 80)
		{
			Test->AddInfo(FString::Printf(TEXT("Siege target %d pad Z %.2f pitch %.1f"), Site->GetHealth(), FootPosition.Z,
				Barrel->GetRelativeRotation().Pitch));
			Test->TestTrue(TEXT("Swing, lock, fire at 36 m and recover"), Run->bSwing && Run->bPulse
				&& Site->GetHealth() < 3000 && FMath::Abs(FootPosition.Z - 9.) < .1 && Barrel->GetRelativeRotation().Pitch > 31.);
			Advance();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 17)
	{
		const int32 Widths[] = {45, 100, 180};
		FVector2D Pixel = FVector2D::ZeroVector;
		if (!Test->TestTrue(TEXT("Project unselected gun"), !Player->GetSelectedIds().Contains(Run->Id)
			&& Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel)))
		{
			return true;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		Test->TestTrue(TEXT("Select at current width"), Player->GetSelectedIds().Contains(Run->Id));
		if (Run->Phase < 4)
		{
			Player->SelectScreen({190.,180.}, {190.,180.}, false, false);
		}
		else
		{
			Test->TestTrue(TEXT("Release"), Toggle());
		}
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Camera->FocusGround(Center);
		Advance();
	}
	else if (Run->Phase == 5 && Age >= 16)
	{
		auto* Leg = Part(Unit, TEXT("SiegeFoot"));
		auto* Gun = Part(Unit, TEXT("SiegeBarrel"));
		Test->TestTrue(TEXT("Return to mobile pose"), !Unit->SiegeLocked() && Leg && Gun
			&& Leg->GetComponentLocation().Z > 72. && Gun->GetRelativeRotation().IsNearlyZero());
		Test->TestTrue(TEXT("Damage"), Combat->ScheduleImpact(1, Run->Id, 82, Step + 1));
		Advance();
	}
	else if (Run->Phase == 6)
	{
		auto* Turret = Part(Unit, TEXT("SiegeTurret"));
		Run->bShock |= Turret && FMath::Abs(Turret->GetRelativeRotation().Roll) > .5;
		if (Age >= 18)
		{
			Test->TestTrue(TEXT("Hit reaction and recovery"), Run->bShock && Unit->GetHealth() == 213
				&& Turret && Turret->GetRelativeRotation().IsNearlyZero());
			Test->TestTrue(TEXT("Finish gun"), Combat->ScheduleImpact(1, Run->Id, 213, Step + 1));
			Advance();
		}
	}
	else if (Run->Phase == 7 && Age > 0)
	{
		Test->TestTrue(TEXT("Retired and deselected"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("SiegeRemnant")))
			{
				++Count;
				auto* Barrel = Part(*It, TEXT("SiegeBarrel"));
				Run->bSlumped |= Barrel && Barrel->GetRelativeRotation().Pitch < -9.
					&& Barrel->GetRelativeRotation().Yaw > 30. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 45)
		{
			Test->TestTrue(TEXT("Gun falls sideways"), Run->bSlumped);
			Test->TestEqual(TEXT("Wreck expires"), Count, 0);
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_U08"));
			Advance();
			return true;
		}
	}
	return false;
}

bool FRealmSiegeGunView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSiegeGun(this, MakeShared<FSiegeGunRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRailTankView, "GardenOfRealms.Art.RailTankViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FRailTankRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Since = 0;
	int64 Last = -1;
	uint32 Id = 0;
	int32 Phase = 0;
	uint32 Target = 0;
	int64 ChargedAt = 0;
	bool bInterrupted = false;
	bool bPulse = false;
	bool bShock = false;
	bool bSlumped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveRailTank, FAutomationTestBase*, Test, TSharedPtr<FRailTankRun>, Run);

bool FObserveRailTank::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Nav = World ? World->GetSubsystem<URealmNavigationSubsystem>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(TEXT("Timed out waiting for tank test"));
		return true;
	}
	if (!Camera || !Combat || !Nav || !Nav->Bay() || !Nav->SimulationStep() || Run->Last == Nav->SimulationStep())
	{
		return false;
	}
	const int64 Step = Nav->SimulationStep();
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100,-11400,0);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Tank catalog"), Data))
		{
			return true;
		}
		FParse::Value(FCommandLine::Get(), TEXT("RealmTankFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center);
		auto* Unit = World->SpawnActor<ARealmUnit>(Center - FVector(710,0,0), FRotator::ZeroRotator);
		Run->Id = Unit->Initialize(0, TEXT("FED_U06"));
		Unit->SetMaxHealth(620);
		FRealmBlockout::Dress(Unit, Data);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Advance = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Rail tank phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 8))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase < 6 && !Test->TestNotNull(TEXT("Tank survives"), Unit))
	{
		return true;
	}
	auto Part = [](AActor* Owner, FName Name)
	{
		auto Parts = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Parts.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Parts[0]);
	};
	if (!Run->Phase && Age >= 25)
	{
		FVector2D Pixel = FVector2D::ZeroVector;
		if (!Test->TestTrue(TEXT("Tank projects"), Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel)))
		{
			return true;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		Test->TestTrue(TEXT("Move while charging"), Unit->ChargeSteps() > 0 && Player->GetSelectedIds().Contains(Run->Id)
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false, 0) == ERealmOrderResult::Accepted);
		Player->SelectScreen({190.,180.}, {190.,180.}, false, false);
		Advance();
	}
	else if (Run->Phase == 1)
	{
		auto* Cell = Part(Unit, TEXT("TankCell"));
		Run->bInterrupted |= Cell && !Cell->IsVisible() && !Unit->ChargeSteps();
		if (Age > 30 && Unit->ChargeSteps() == 60)
		{
			if (!Run->ChargedAt)
			{
				Run->ChargedAt = Step;
			}
			// Simulation may have advanced since the last post-physics presentation tick.
			const bool bLit = Cell && Cell->IsVisible() && Cell->GetRelativeLocation().X > 285.;
			if (!bLit && Step - Run->ChargedAt < 3)
			{
				return false;
			}
			Test->AddInfo(FString::Printf(TEXT("Tank charge full %lld observed %lld"), Run->ChargedAt, Step));
			Test->TestTrue(TEXT("Movement interrupted charging"), Run->bInterrupted && FVector::Dist2D(Unit->GetActorLocation(), Center) < 90.);
			Test->TestTrue(TEXT("Full core at muzzle"), bLit && Step - Run->ChargedAt <= 3);
			Advance();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 17)
	{
		const int32 Widths[] = {45, 100, 180};
		FVector2D Pixel = FVector2D::ZeroVector;
		if (!Test->TestTrue(TEXT("Project unselected tank"), !Player->GetSelectedIds().Contains(Run->Id)
			&& Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel)))
		{
			return true;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		Test->TestTrue(TEXT("Select at current width"), Player->GetSelectedIds().Contains(Run->Id));
		if (Run->Phase < 4)
		{
			Player->SelectScreen({190.,180.}, {190.,180.}, false, false);
		}
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Camera->FocusGround(Center);
		if (Run->Phase == 4)
		{
			TArray<FString> Errors;
			auto* Target = World->SpawnActor<ARealmUnit>(Center + FVector(850.,900.,0.), FRotator::ZeroRotator);
			Run->Target = Target->Initialize(1, TEXT("ARC_U01"));
			Target->SetMaxHealth(340);
			FRealmBlockout::Dress(Target, URealmCatalogAsset::LoadValidated(Errors));
			Test->TestTrue(TEXT("Schedule return damage"), Combat->ScheduleImpact(1, Run->Id, 82, Step + 15));
		}
		Advance();
	}
	else if (Run->Phase == 5)
	{
		auto* Cell = Part(Unit, TEXT("TankCell"));
		auto* Gun = Part(Unit, TEXT("TankBreech"));
		auto* Side = Part(Unit, TEXT("TankSkirt"));
		Run->bPulse |= Cell && Gun && Cell->IsVisible() && Cell->GetRelativeScale3D().X > 10.
			&& Gun->GetRelativeLocation().X < -10. && Gun->GetForwardVector().Y > .55;
		Run->bShock |= Side && FMath::Abs(Side->GetRelativeRotation().Roll) > 2.;
		if (Age >= 32)
		{
			const auto* Target = Cast<ARealmUnit>(Registry->Find(Run->Target));
			Test->AddInfo(FString::Printf(TEXT("Tank cooldown %d target %d tank %d"), Unit->CombatSkillCooldown(),
				Target ? Target->GetHealth() : -1, Unit->GetHealth()));
			Test->TestTrue(TEXT("Charged attack spent and dark"), Run->bPulse && Cell && !Cell->IsVisible()
				&& Unit->CombatSkillCooldown() > 100 && Target && Target->GetHealth() == 237);
			Test->TestTrue(TEXT("Skirt shook and settled"), Run->bShock && Side && Side->GetRelativeRotation().IsNearlyZero()
				&& Unit->GetHealth() == 538);
			Test->TestTrue(TEXT("Finish tank"), Combat->ScheduleImpact(1, Run->Id, 538, Step + 1));
			Advance();
		}
	}
	else if (Run->Phase == 6 && Age > 0)
	{
		Test->TestTrue(TEXT("Retired and deselected"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("TankRemnant")))
			{
				++Count;
				auto* Gun = Part(*It, TEXT("TankBreech"));
				auto* Track = Part(*It, TEXT("TankTrack"));
				Run->bSlumped |= Gun && Track && Gun->GetRelativeRotation().Pitch < -12.
					&& FMath::Abs(Track->GetRelativeLocation().Y) > 175. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 45)
		{
			Test->TestTrue(TEXT("Track separated and barrel dropped"), Run->bSlumped);
			Test->TestEqual(TEXT("Wreck expires"), Count, 0);
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_U06"));
			Advance();
			return true;
		}
	}
	return false;
}

bool FRealmRailTankView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveRailTank(this, MakeShared<FRailTankRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmScoutExitView, "GardenOfRealms.Art.ScoutExitViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FScoutExitRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Since = 0;
	int64 Last = -1;
	uint32 Id = 0;
	int32 Phase = 0;
	bool bWobble = false;
	bool bSlumped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveScoutExit, FAutomationTestBase*, Test, TSharedPtr<FScoutExitRun>, Run);

bool FObserveScoutExit::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Nav = World ? World->GetSubsystem<URealmNavigationSubsystem>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(TEXT("Timed out waiting for scout loss"));
		return true;
	}
	if (!Camera || !Combat || !Nav || !Nav->Bay() || !Nav->SimulationStep() || Run->Last == Nav->SimulationStep())
	{
		return false;
	}
	const int64 Step = Nav->SimulationStep();
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100,-11400,0);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Scout catalog"), Data))
		{
			return true;
		}
		FParse::Value(FCommandLine::Get(), TEXT("RealmExitFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center);
		auto* Unit = World->SpawnActor<ARealmUnit>(Center, FRotator(0.,50.,0.));
		Run->Id = Unit->Initialize(0, TEXT("FED_U02"));
		Unit->SetMaxHealth(125);
		FRealmBlockout::Dress(Unit, Data);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Advance = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Scout exit phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 8))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (!Run->Phase && Age >= 25)
	{
		FVector2D Pixel = FVector2D::ZeroVector;
		if (!Test->TestTrue(TEXT("Scout projects"), Unit && Player->ProjectWorldLocationToScreen(Center, Pixel)))
		{
			return true;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		Test->TestTrue(TEXT("Selected before impact"), Player->GetSelectedIds().Contains(Run->Id));
		Test->TestTrue(TEXT("First hit"), Combat->ScheduleImpact(1, Run->Id, 35, Step + 1));
		Advance();
	}
	else if (Run->Phase == 1 && Age > 0)
	{
		if (!Test->TestTrue(TEXT("First hit leaves 90"), Unit && Unit->GetHealth() == 90))
		{
			return true;
		}
		auto Parts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutAntenna"));
		Run->bWobble |= Parts.Num() == 1 && FMath::Abs(CastChecked<USceneComponent>(Parts[0])->GetRelativeRotation().Pitch) > 3.;
		if (Age >= 25)
		{
			Test->TestTrue(TEXT("Antenna flexed"), Run->bWobble);
			Test->TestTrue(TEXT("Finish scout"), Combat->ScheduleImpact(1, Run->Id, 90, Step + 1));
			Advance();
		}
	}
	else if (Run->Phase == 2 && Age > 0)
	{
		Test->TestTrue(TEXT("Loss clears selection immediately"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("ScoutRemnant")))
			{
				continue;
			}
			++Count;
			const auto Bodies = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutBody"));
			if (Bodies.Num() == 1)
			{
				const auto* Body = CastChecked<USceneComponent>(Bodies[0]);
				Run->bSlumped |= Body->GetRelativeRotation().Roll >= 9. && Body->GetRelativeLocation().Z < -9.;
			}
		}
		if (Age >= 5 && Age < 24)
		{
			Test->TestEqual(TEXT("One wreck"), Count, 1);
			FVector2D Pixel;
			if (Player->ProjectWorldLocationToScreen(Center, Pixel))
			{
				Player->SelectScreen(Pixel, Pixel, false, false);
				Test->TestTrue(TEXT("No selection on wreck"), Player->GetSelectedIds().IsEmpty());
			}
		}
		if (Age >= 45)
		{
			Test->TestTrue(TEXT("Car settled sideways"), Run->bSlumped);
			Test->TestEqual(TEXT("Wreck cleared"), Count, 0);
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_U02"));
			Advance();
			return true;
		}
	}
	return false;
}

bool FRealmScoutExitView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveScoutExit(this, MakeShared<FScoutExitRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBridgeView, "GardenOfRealms.Art.BridgeViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FBridgeRun
{
	FBridgeMarch March;
	uint32 Scanner = 0;
	bool bOpenSeen = false;
	bool bClosedSeen = false;
	bool bClimbed = false;
	bool bRecordScout = false;
	double Start = FPlatformTime::Seconds();
	int64 Since = 0;
	int64 Last = -1;
	int32 Phase = 0;
	FString Prefix;
	TWeakObjectPtr<ARealmBridgeVisual> Span;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveBridge, FAutomationTestBase*, Test, TSharedPtr<FBridgeRun>, Run);

bool FObserveBridge::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Nav = World ? World->GetSubsystem<URealmNavigationSubsystem>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 95.)
	{
		Test->AddError(FString::Printf(TEXT("Bridge timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Nav || !Nav->Bay() || !Nav->SimulationStep())
	{
		return false;
	}
	const int64 Step = Nav->SimulationStep();
	if (Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Span = Run->Span.Get();
	if (!Span)
	{
		for (TActorIterator<ARealmBridgeVisual> It(World); It; ++It)
		{
			Span = *It;
			Run->Span = Span;
		}
		if (!Test->TestNotNull(TEXT("BAY bridge installed"), Span))
		{
			return true;
		}
		FParse::Value(FCommandLine::Get(), TEXT("RealmBridgeFrames="), Run->Prefix);
		Run->bRecordScout = FParse::Param(FCommandLine::Get(), TEXT("RealmScoutFrames"));
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(100);
		Camera->FocusGround(FVector(150,0,0));
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	if (Run->Phase == 12)
	{
		if (Age < 3 || FScreenshotRequest::IsScreenshotRequested())
		{
			return false;
		}
		Span->InspectLower.Reset();
		Camera->SetActorTickEnabled(true);
		return true;
	}
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Bridge phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	const bool bLower = Run->Phase == 3 || Run->Phase == 5 || Run->Phase >= 9;
	Span->InspectLower = bLower;
	Span->Refresh(bLower);
	if (Run->Phase == 0)
	{
		if (Age < 16)
		{
			return false;
		}
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestTrue(TEXT("Twenty real move orders"), Data && Run->March.Begin(World, Data)))
		{
			return true;
		}
		Run->Scanner = Run->March.Upper[0];
		Next();
		return false;
	}
	auto* Scout = Registry->Find(Run->Scanner);
	if (!Test->TestNotNull(TEXT("Scout survives"), Scout))
	{
		return true;
	}
	const auto Bodies = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutBody"));
	const auto Shutters = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutShutter"));
	if (!Test->TestTrue(TEXT("Playable scout parts"), Bodies.Num() == 1 && Shutters.Num() == 2))
	{
		return true;
	}
	const auto* Body = CastChecked<USceneComponent>(Bodies[0]);
	const auto* Door = CastChecked<USceneComponent>(Shutters[0]);
	if (Run->Phase == 1 && Body->GetRelativeRotation().Pitch > 20.)
	{
		Run->bClimbed = true;
	}
	if (Run->Phase >= 2)
	{
		const double Slide = FMath::Abs(Door->GetRelativeLocation().Y);
		Run->bOpenSeen |= Slide > 20.;
		Run->bClosedSeen |= Run->bOpenSeen && Slide < .1;
	}
	if (Run->Phase == 1 && Run->March.Arrived(World) < 20)
	{
		if (Age > 450)
		{
			Test->AddError(FString::Printf(TEXT("Only %d arrivals"), Run->March.Arrived(World)));
			return true;
		}
		if (!Run->Prefix.IsEmpty())
		{
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%sclip-1-%06lld.png"), *Run->Prefix, Step), false, false);
		}
		return false;
	}
	if (Run->Phase == 1)
	{
		Test->TestTrue(TEXT("Scout follows bridge grade"), Run->bClimbed);
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		FRealmOrder Scan;
		Scan.Kind = ERealmOrderKind::Ability;
		Scan.DefinitionId = TEXT("FED_A02");
		Scan.Sequence = Router->LastConsumed(0) + 1;
		Scan.UnitIds = {Run->Scanner};
		Test->TestTrue(TEXT("Scan accepted on bridge"), Router->Submit(0, Scan) == ERealmOrderResult::Accepted);
		Next();
		return false;
	}
	const bool bStill = Run->Phase >= 6;
	const int32 Widths[] = {180, 100, 45};
	const int32 Width = bStill ? Widths[(Run->Phase - 6) % 3] : 45;
	Camera->SetViewWidth(Width);
	if (Age < 5)
	{
		return false;
	}
	const auto& Active = bLower ? Run->March.Lower : Run->March.Upper;
	if (Age >= (bStill ? 13 : 30))
	{
		Test->TestTrue(TEXT("Chosen view"), ARealmBridgeVisual::WantsLower(World) == bLower);
		if (Run->Phase == 2)
		{
			Test->TestTrue(TEXT("Active scan opens shutters"), Run->bOpenSeen);
		}
		if (Run->Phase == 11)
		{
			Test->TestTrue(TEXT("Expired scan closes shutters"), Run->bClosedSeen);
		}
		Test->TestTrue(TEXT("Requested width"), FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1));
		TSet<FPrimitiveComponentId> Hidden;
		Player->UpdateHiddenComponents(Camera->GetActorLocation(), Hidden);
		FVector2D Min(1.e6,1.e6), Max(-1.e6,-1.e6);
		for (const auto& Pair : Run->March.Goals)
		{
			auto* Unit = Cast<ARealmUnit>(Registry->Find(Pair.Key));
			FVector2D Pixel = FVector2D::ZeroVector;
			if (!Test->TestTrue(TEXT("Projected scout"), Unit && Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel)))
			{
				return true;
			}
			for (auto* Part : TInlineComponentArray<UPrimitiveComponent*>(Unit))
			{
				Test->TestTrue(TEXT("Only active road rendered"), Hidden.Contains(Part->GetPrimitiveSceneId()) != Active.Contains(Pair.Key));
			}
			Min = Min.ComponentMin(Pixel);
			Max = Max.ComponentMax(Pixel);
			const bool bUpper = Run->March.Upper.Contains(Pair.Key);
			const int32 Expected = bUpper && Run->Phase >= 4 ? 90 : 125;
			Test->TestEqual(TEXT("Per-layer hit points"), Unit->GetHealth(), Expected);
			if (Active.Contains(Pair.Key))
			{
				Player->SelectScreen(Pixel, Pixel, false, false);
				Test->TestTrue(TEXT("Pick active scout"), Player->GetSelectedIds().Contains(Pair.Key));
			}
		}
		Player->SelectScreen(Min - FVector2D(3,3), Max + FVector2D(3,3), false, false);
		auto Selected = Player->GetSelectedIds();
		Test->TestTrue(TEXT("Box selects only this road"), Selected.Num() == 10 &&
			!Selected.ContainsByPredicate([&](uint32 Id) { return !Active.Contains(Id); }));
		Player->SelectScreen({-100,-100}, {-100,-100}, false, false);
		FVector2D Pixel = FVector2D::ZeroVector;
		FVector Origin, Direction;
		if (!Player->ProjectWorldLocationToScreen(FVector(280,0,0), Pixel)
			|| !Player->DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Origin, Direction))
		{
			Test->AddError(TEXT("Bridge ray unavailable"));
			return true;
		}
		const auto Hit = Nav->Bay()->TraceLayer(FRay(Origin, Direction), ARealmBridgeVisual::WantsLower(World) ? 1 : 0);
		Test->TestTrue(TEXT("Same pixel different surface"), Hit.bHit && Hit.Layer == uint8(bLower)
			&& FMath::IsNearlyEqual(Hit.Position.Z, bLower ? 0. : 800., .1));
		Test->AddInfo(FString::Printf(TEXT("Bridge ray %d pixel %.2f %.2f %s"), Run->Phase, Pixel.X, Pixel.Y, *Hit.Position.ToString()));
		if (!Run->Prefix.IsEmpty() && (bStill || (Run->bRecordScout && Run->Phase == 2)))
		{
			const FString Label = !bStill ? TEXT("scan-") : bLower ? TEXT("lower-") : TEXT("deck-");
			FScreenshotRequest::RequestScreenshot(Run->Prefix + Label
				+ FString::FromInt(Width) + TEXT(".png"), false, false);
		}
		if (Run->Phase == 3)
		{
			auto* Source = World->SpawnActor<ARealmBuilding>(FVector(0,0,800), FRotator::ZeroRotator);
			Source->Initialize(1, TEXT("ARC_B03"));
			Source->SetMaxHealth(1000);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->Refresh(Step, Nav->RoadLayers());
			Test->TestTrue(TEXT("Real area hit"), Combat->GroundBurst(*Source, {TEXT("Test"), 1200, 35, 0, false}));
			Source->Destroy();
		}
		Next();
		return false;
	}
	if (!bStill && !Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%sclip-%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	return false;
}

bool FRealmBridgeView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveBridge(this, MakeShared<FBridgeRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSanctumView, "GardenOfRealms.Art.SanctumViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSanctumRun
{
	FArtFrameSample Timing;
	bool bMountain = false;
	bool bCourt = false;
	bool bLeftFell = false;
	bool bRightFell = false;
	double Start = FPlatformTime::Seconds();
	double Since = 0.;
	uint32 Core = 0;
	uint32 Scout = 0;
	bool bOpened = false;
	bool bSlid = false;
	bool bStaggered = false;
	double MaxSwing = 0.;
	double MaxSweep = 0.;
	double FirstYaw = 0.;
	double FirstScribe = 0.;
	int32 Phase = 0;
	int32 Last = -1;
	FString Prefix;
	TWeakObjectPtr<AActor> Remnant;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSanctum, FAutomationTestBase*, Test, TSharedPtr<FSanctumRun>, Run);

bool FObserveSanctum::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Sanctum timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || !Player->GetProduction() || (!Run->Core && !Harvest->GetCore(0)))
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* State = World->GetGameState<ARealmGameState>();
	const double Now = World->GetTimeSeconds();
	const int32 Frame = FMath::FloorToInt(Now * 20.);
	if (Run->Last == Frame)
	{
		return false;
	}
	Run->Last = Frame;
	const bool bGate = Run->bMountain;
	const bool bCourt = Run->bCourt;
	const FName Recruit = bCourt ? TEXT("NGT_U02") : bGate ? TEXT("TAI_U02") : TEXT("ARC_U02");
	const FVector Center(-100,-11400,0);
	const int32 Widths[] = {45,100,180};
	if (!Run->Core)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Sanctum catalog"), Data))
		{
			return true;
		}
		FParse::Value(FCommandLine::Get(), bCourt ? TEXT("RealmNightCourtFrames=") : bGate ? TEXT("RealmMountainGateFrames=") : TEXT("RealmSanctumFrames="), Run->Prefix);
		Run->Core = Harvest->GetCore(0);
		auto* Core = Registry->Find(Run->Core);
		Core->SetActorLocation(Center);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(100.,-120.,0.));
		Run->Timing.Start();
		Run->Since = Now;
		return false;
	}
	auto* Core = Cast<ARealmBuilding>(Registry->Find(Run->Core));
	if (Run->Phase < 6 && !Test->TestNotNull(TEXT("Live sanctum"), Core))
	{
		return true;
	}
	const double Age = Now - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("%s phase %d step %d"), bCourt ? TEXT("NightCourt") : bGate ? TEXT("MountainGate") : TEXT("Sanctum"), Run->Phase, Frame));
		++Run->Phase;
		Run->Since = Now;
	};
	auto Part = [](AActor* Site, FName Tag)
	{
		auto Pieces = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	auto Pick = [&](AActor* Subject, uint32 Id)
	{
		FVector2D Pixel = FVector2D::ZeroVector;
		if (!Subject || !Player->ProjectWorldLocationToScreen(Subject->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		const bool bPicked = Player->GetSelectedIds().Contains(Id);
		Player->SelectScreen({-100,-100}, {-100,-100}, false, false);
		return bPicked;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > .25))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06d.png"), *Run->Prefix, Run->Phase, Frame), false, false);
	}
	if (Run->Phase < 2)
	{
		auto* Door = Part(Core, bCourt ? TEXT("NightCourtDoor") : bGate ? TEXT("MountainGateDoor") : TEXT("SanctumDoor"));
		auto* Pet = Part(Core, bCourt ? TEXT("NightCourtWraithScout") : bGate ? TEXT("MountainGateDisciple") : TEXT("SanctumFamiliar"));
		auto* Ring = Part(Core, bCourt ? TEXT("NightCourtPage") : bGate ? TEXT("MountainGateBell") : TEXT("SanctumRing"));
		auto* Scribe = Part(Core, bCourt ? TEXT("NightCourtKeeper") : bGate ? TEXT("MountainGateSweeper") : TEXT("SanctumScribe"));
		if (!Test->TestTrue(TEXT("Launch assembly"), Door && Pet && Ring && Scribe))
		{
			return true;
		}
		if (Run->Phase == 0)
		{
			const double Swing = (bGate || bCourt) ? Ring->GetRelativeRotation().Roll : Ring->GetRelativeRotation().Yaw;
			if (Age < .25)
			{
				Run->FirstYaw = Swing;
				Run->FirstScribe = Scribe->GetRelativeRotation().Yaw;
			}
			Run->MaxSwing = FMath::Max(Run->MaxSwing, FMath::Abs(Run->FirstYaw - Swing));
			Run->MaxSweep = FMath::Max(Run->MaxSweep, FMath::Abs(Run->FirstScribe - Scribe->GetRelativeRotation().Yaw));
			if (Age >= 1.3)
			{
				Test->TestTrue(TEXT("Both idle motions visible"), Run->MaxSwing > 1. && Run->MaxSweep > 1.);
				if (!Test->TestTrue(TEXT("Train scout"), Player->GetProduction()->Queue(0, Run->Core, Recruit) != 0))
				{
					return true;
				}
				Next();
			}
			return false;
		}
		int32 Lit = 0;
		for (auto* Light : Core->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("SanctumStep")))
		{
			Lit += CastChecked<UStaticMeshComponent>(Light)->IsVisible();
		}
		Run->bStaggered |= Lit > 0 && Lit < 6 && !Pet->IsVisible();
		const bool bClear = FMath::Abs(Door->GetRelativeLocation().Y) > 170. && (bGate || bCourt || Lit == 6);
		Run->bOpened |= bClear && Pet->IsVisible();
		Run->bSlid |= bClear && Pet->IsVisible() && Pet->GetRelativeLocation().X > 500.;
		if (Age > 8.9)
		{
			for (uint32 Id : Registry->OwnedIds(0))
			{
				auto* Actor = Registry->Find(Id);
				if (Actor && Actor->GetDefinitionId() == Recruit
					&& Actor->GetActorLocation().Equals(Center - FVector(0.,850.,0.), 1.))
				{
					Run->Scout = Id;
				}
			}
			Test->TestTrue(TEXT("Gate opens, scout exits and gate closes"), Run->bOpened && Run->bSlid
				&& !Pet->IsVisible() && FMath::Abs(Door->GetRelativeLocation().Y) < 60.
				&& (bGate || bCourt || Run->bStaggered) && !Lit && Run->Scout);
			Next();
		}
	}
	else if (Run->Phase <= 4 && Age > .85)
	{
		Test->TestTrue(TEXT("Core and scout independently selectable"), Pick(Core, Run->Core)
			&& Pick(Registry->Find(Run->Scout), Run->Scout));
		Test->TestTrue(TEXT("Width"), FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			Test->TestTrue(TEXT("Damage"), Combat->ScheduleImpact(1, Run->Core, 4500, State->Step() + 1));
		}
		Next();
	}
	else if (Run->Phase == 5 && Age > 1.2)
	{
		const auto* Beacon = Part(Core, bCourt ? TEXT("NightCourtBeacon") : bGate ? TEXT("MountainGateBeacon") : TEXT("SanctumBeacon"));
		const auto* Crack = Part(Core, bCourt ? TEXT("NightCourtCrack") : bGate ? TEXT("MountainGateCrack") : TEXT("SanctumCrack"));
		Test->TestTrue(TEXT("Structure cracks while beacon stays lit"), Core->GetHealth() == 2000
			&& Crack && Crack->IsVisible() && Beacon && Beacon->IsVisible());
		Test->TestTrue(TEXT("Destroy core"), Combat->ScheduleImpact(1, Run->Core, 2000, State->Step() + 1));
		Next();
	}
	else if (Run->Phase == 6 && !Core)
	{
		Test->TestTrue(TEXT("Eliminated"), State->Eliminated(0));
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(bCourt ? TEXT("NightCourtRemnant") : bGate ? TEXT("MountainGateRemnant") : TEXT("SanctumRemnant")))
			{
				Run->Remnant = *It;
			}
		}
		if (!Test->TestTrue(TEXT("Cosmetic remains"), Run->Remnant.IsValid() && !Run->Remnant->GetActorEnableCollision()))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 7 && bCourt && Age <= 2.)
	{
		auto* Prop = Run->Remnant.Get();
		if (!Test->TestNotNull(TEXT("Court remnant"), Prop))
		{
			return true;
		}
		const auto Wings = Prop->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("NightCourtArch"));
		const auto* Hall = Part(Prop, TEXT("NightCourtHall"));
		if (!Test->TestTrue(TEXT("Three vaults"), Hall && Wings.Num() == 2))
		{
			return true;
		}
		const double Left = CastChecked<UStaticMeshComponent>(Wings[0])->GetRelativeLocation().Z;
		const double Right = CastChecked<UStaticMeshComponent>(Wings[1])->GetRelativeLocation().Z;
		Run->bLeftFell |= Left < 0. && Right > 75.;
		Run->bRightFell |= Run->bLeftFell && Right < 0. && Hall->GetRelativeLocation().Z > 75.;
	}
	else if (Run->Phase == 7 && Age > 2.)
	{
		auto* Prop = Run->Remnant.Get();
		const auto* Beacon = Prop ? Part(Prop, bCourt ? TEXT("NightCourtBeacon") : bGate ? TEXT("MountainGateBeacon") : TEXT("SanctumBeacon")) : nullptr;
		const auto* Ring = Prop ? Part(Prop, bGate ? TEXT("MountainGateBell") : TEXT("SanctumRing")) : nullptr;
		const auto* Dome = Prop ? Part(Prop, bGate ? TEXT("MountainGateUpper") : TEXT("SanctumDome")) : nullptr;
		if (bCourt)
		{
			const auto* Glass = Prop ? Part(Prop, TEXT("NightCourtGlass")) : nullptr;
			const auto* Hall = Prop ? Part(Prop, TEXT("NightCourtHall")) : nullptr;
			Test->TestTrue(TEXT("Window lost, arches descend in order and crown goes dark"),
				Run->bLeftFell && Run->bRightFell && Hall && Hall->GetRelativeLocation().Z < -400.
				&& Glass && !Glass->IsVisible() && Beacon && !Beacon->IsVisible());
		}
		else if (bGate)
		{
			const auto* Front = Prop ? Part(Prop, TEXT("MountainGateLower")) : nullptr;
			const auto* Cord = Prop ? Part(Prop, TEXT("MountainGateThread")) : nullptr;
			Test->TestTrue(TEXT("Both roofs lean inward, thread breaks and beacon extinguishes"),
				Beacon && !Beacon->IsVisible() && Cord && !Cord->IsVisible()
				&& Front && Front->GetRelativeRotation().Pitch > 30. && Dome && Dome->GetRelativeRotation().Pitch < -30.);
		}
		else
		{
			Test->TestTrue(TEXT("Dark beacon and sunken dome"), Beacon && !Beacon->IsVisible()
				&& Dome && Dome->GetRelativeLocation().Z < 120. && Ring && Ring->GetRelativeLocation().Z < 145.);
		}
		Next();
	}
	else if (Run->Phase == 8 && Age > .95)
	{
		Test->TestFalse(TEXT("Cleared"), Run->Remnant.IsValid());
		Camera->SetActorTickEnabled(true);
		Run->Timing.Report(Test, bCourt ? TEXT("NGT_B01") : bGate ? TEXT("TAI_B01") : TEXT("ARC_B01"));
		Next();
		return true;
	}
	return false;
}

bool FRealmSanctumView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 3));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSanctum(this, MakeShared<FSanctumRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightCourtView, "GardenOfRealms.Art.NightCourtViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

bool FRealmNightCourtView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 3));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	auto Run = MakeShared<FSanctumRun>();
	Run->bCourt = true;
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSanctum(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMountainGateView, "GardenOfRealms.Art.MountainGateViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

bool FRealmMountainGateView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 3));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	auto Run = MakeShared<FSanctumRun>();
	Run->bMountain = true;
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSanctum(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSkyShieldView, "GardenOfRealms.Art.SkyShieldViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSkyShieldRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Ground = 0;
	uint32 Air = 0;
	int32 Cycles = 0;
	bool bFlying = false;
	bool bAlternated = true;
	bool bTilted = false;
	bool bScanned = false;
	FString Prefix;
	bool bDropped = false;
	bool bRising = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSkyShield, FAutomationTestBase*, Test, TSharedPtr<FSkyShieldRun>, Run);

bool FObserveSkyShield::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("SkyShield timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();

	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("FED_B09"), Center, 1000);
		auto* Ground = World->SpawnActor<ARealmUnit>(Center + FVector(-680.,0.,0.), FRotator::ZeroRotator);
		Run->Ground = Ground->Initialize(1, TEXT("NGT_U01"));
		Ground->SetMaxHealth(340);
		FRealmBlockout::Dress(Ground, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmSkyShieldFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("SkyShield phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center + FVector(0.,240.,0.));
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("SkyShieldRemnant")))
			{
				++Count;
				auto* Rack = Part(*It, TEXT("SkyShieldRackL"));
				Run->bDropped |= Rack && Rack->GetRelativeRotation().Pitch < -30. && Rack->GetRelativeLocation().Z < 69. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Launcher folded, wreck cleared and deselected"), Run->bDropped && !Count
				&& !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_B09"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Mount = Part(Station, TEXT("SkyShieldMount"));
	auto* Radar = Part(Station, TEXT("SkyShieldRadar"));
	auto* Left = Part(Station, TEXT("SkyShieldRackL"));
	auto* Right = Part(Station, TEXT("SkyShieldRackR"));
	auto* Bolt = Part(Station, TEXT("SkyShieldBolt"));
	auto* Ground = Cast<ARealmUnit>(Registry->Find(Run->Ground));
	if (!Test->TestTrue(TEXT("Live battery and ground target"), Mount && Radar && Left && Right && Bolt && Ground))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	if (Run->Phase == 0)
	{
		Run->bRising |= Mount->GetRelativeLocation().Z < 40. && Left->GetRelativeLocation().Z < 90.;
		Run->bScanned |= Radar->GetRelativeRotation().Yaw > 35. && Radar->GetRelativeRotation().Pitch > 30.;
		if (Age >= 66)
		{
			Test->TestTrue(TEXT("Standby sweep ignores ground"), Run->bRising && Run->bScanned && !Bolt->IsVisible()
				&& Radar->GetRelativeRotation().Yaw < -20. && Ground->GetHealth() == 340 && Pick(45));
			auto* Air = World->SpawnActor<ARealmUnit>(Center + FVector(0.,1120.,1200.), FRotator::ZeroRotator);
			Run->Air = Air->Initialize(1, TEXT("ARC_U10"));
			Air->SetMaxHealth(284);
			TArray<FString> Errors;
			FRealmBlockout::Dress(Air,URealmCatalogAsset::LoadValidated(Errors));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Air));
		if (!Test->TestNotNull(TEXT("Aircraft"), Air))
		{
			return true;
		}
		if (Bolt->IsVisible() && !Run->bFlying)
		{
			const auto Offset = Bolt->GetComponentLocation() - Center;
			const bool bRight = Run->Cycles % 2 != 0;
			Run->bAlternated &= Offset.X * (bRight ? -1. : 1.) > 40. && Offset.Y > 50.
				&& Offset.Z > 215. && FMath::Abs(Mount->GetRelativeRotation().Yaw - 90.) < 1.;
			++Run->Cycles;
		}
		Run->bFlying = Bolt->IsVisible();
		if (Age >= 54)
		{
			Test->AddInfo(FString::Printf(TEXT("SkyShield cycles %d ground HP %d air HP %d"), Run->Cycles, Ground->GetHealth(), Air->GetHealth()));
			Test->TestTrue(TEXT("Left-right-left, air only"), Run->Cycles == 3 && Run->bAlternated && !Run->bFlying
				&& Ground->GetHealth() == 340 && Air->GetHealth() == 77);
			Air->SetActorLocation(Center + FVector(0.,3000.,1200.));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 2 && Age >= 40)
	{
		Test->TestTrue(TEXT("Sweep resumes without further shots"), FMath::Abs(Mount->GetRelativeRotation().Yaw) < 2.
			&& !Bolt->IsVisible() && !Combat->RecentShots().ContainsByPredicate(
				[&](const FRealmShot& Shot) { return Shot.Source == Run->Station; }));
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 3 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit skyshield"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bTilted |= Left->GetRelativeRotation().Roll > 10. && Right->GetRelativeRotation().Roll < -10.;
		if (Age >= 35)
		{
			Test->TestTrue(TEXT("Damaged racks tilt apart"), Station->GetHealth() == 600 && Run->bTilted);
			Test->TestTrue(TEXT("Destroy skyshield"), Combat->ScheduleImpact(1, Run->Station, 2000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmSkyShieldView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSkyShield(this, MakeShared<FSkyShieldRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHeavenShrineView, "GardenOfRealms.Art.HeavenShrineViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FHeavenShrineRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Target = 0;
	int32 Previous = 0;
	uint32 Counts = 0;
	FVector Locked = FVector::ZeroVector;
	bool bRaised = false;
	int32 FlashCount = 0;
	bool bFlashing = false;
	double MinWind = 180.;
	double MaxWind = -180.;
	double WindError = 0.;
	bool bShattered = false;
	bool bDropped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveHeavenShrine, FAutomationTestBase*, Test, TSharedPtr<FHeavenShrineRun>, Run);

bool FObserveHeavenShrine::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	auto* Civ = Lines ? Lines->Civilization.Get() : nullptr;
	auto* State = World ? World->GetGameState<ARealmGameState>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 100.)
	{
		Test->AddError(FString::Printf(TEXT("HeavenShrine timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Civ || !State || !State->Step() || State->Step() == Run->Last)
	{
		return false;
	}
	const int64 Step = State->Step();
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	const FVector SitePoint = Center - FVector(0.,930.,0.);
	const FVector Aim = Center + FVector(0.,790.,0.);
	if (!Run->Site)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Site = World->SpawnActor<ARealmBuilding>(SitePoint, FRotator::ZeroRotator);
		Run->Site = Site->Initialize(0,TEXT("TAI_B12"));
		Site->SetMaxHealth(2500);
		FRealmBlockout::Dress(Site,Data);
		World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
		auto* Target = World->SpawnActor<ARealmBuilding>(Aim, FRotator::ZeroRotator);
		Run->Target = Target->Initialize(1,TEXT("FED_B10"));
		Target->SetMaxHealth(5000);
		FRealmBlockout::Dress(Target,Data);
		// Cooldowns follow the combat clock. Advance the complete simulation before recording.
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		for (int32 I = 0; I < 3601; ++I)
		{
			Nav->Step();
		}
		Test->TestEqual(TEXT("HeavenShrine charged"), Civ->AbilityCooldown(*Site), 0);
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->RefreshCurrent();
		Test->AddInfo(FString::Printf(TEXT("HeavenShrine initial sight %d"), Fog->Visible(0,Aim,0)));
		auto* Scout = World->SpawnActor<ARealmUnit>(Aim + FVector(0.,710.,0.),FRotator::ZeroRotator);
		Scout->Initialize(0,TEXT("TAI_U01"));
		Scout->SetMaxHealth(250);
		FRealmBlockout::Dress(Scout,Data);
		Fog->RefreshCurrent();
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center);
		FParse::Value(FCommandLine::Get(), TEXT("RealmHeavenShrineFrames="), Run->Prefix);
		Run->Timing.Start();
		Run->Last = Run->Since = Nav->SimulationStep();
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("HeavenShrine phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Owner, FName Tag)
	{
		const auto Pieces = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	auto* Target = Cast<ARealmBuilding>(Registry->Find(Run->Target));
	if (!Test->TestNotNull(TEXT("Durable target"),Target))
	{
		return true;
	}
	const auto* Cue = Player->BattleView().Areas.FindByPredicate([](const auto& Area)
	{
		return Area.Ability == TEXT("TAI_A17");
	});
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("ShrineRemnant")))
			{
				continue;
			}
			++Count;
			const auto* L = Part(*It, TEXT("ShrinePillarL"));
			const auto* R = Part(*It, TEXT("ShrinePillarR"));
			const auto* Flag = Part(*It, TEXT("ShrineBannerL"));
			Run->bShattered |= L && R && !It->GetActorEnableCollision()
				&& L->GetRelativeRotation().Roll < -15. && R->GetRelativeRotation().Roll > 15.;
			Run->bDropped |= Flag && Flag->GetRelativeLocation().Z < 60.;
		}
		if (Age >= 62)
		{
			Test->TestTrue(TEXT("Pillars lean inward and banners land without collision"), Run->bShattered && Run->bDropped);
			Test->TestTrue(TEXT("Wreck expires and selection clears"), !Site && !Count && !Player->GetSelectedIds().Contains(Run->Site));
			Test->TestTrue(TEXT("Four lightning strikes finish"), !Cue && Target->GetHealth() == 3480);
			Test->AddInfo(FString::Printf(TEXT("HeavenShrine final target health %d"), Target->GetHealth()));
			Run->Timing.Report(Test, TEXT("TAI_B12"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("HeavenShrine"), Site))
	{
		return true;
	}
	auto* Sword = Part(Site, TEXT("ShrineSword"));
	auto* Pillar = Part(Site, TEXT("ShrinePillarL"));
	auto* Flag = Part(Site, TEXT("ShrineBannerL"));
	auto* OtherFlag = Part(Site, TEXT("ShrineBannerR"));
	if (!Test->TestTrue(TEXT("Sword, pillar and flags"), Sword && Pillar && Flag && OtherFlag))
	{
		return true;
	}
	const FVector Emitter = Sword->GetSocketLocation(TEXT("Emitter"));
	const int32 Slot = Sword->GetMaterialIndex(TEXT("silk"));
	const bool bFlash = Slot >= 0 && Sword->GetMaterial(Slot) != Sword->GetStaticMesh()->GetMaterial(Slot);
	Run->FlashCount += bFlash && !Run->bFlashing ? 1 : 0;
	Run->bFlashing = bFlash;
	if (Run->Phase == 1)
	{
		const double Yaw = Flag->GetRelativeRotation().Yaw;
		Run->MinWind = FMath::Min(Run->MinWind, Yaw);
		Run->MaxWind = FMath::Max(Run->MaxWind, Yaw);
		Run->WindError = FMath::Max(Run->WindError, FMath::Abs(Yaw - OtherFlag->GetRelativeRotation().Yaw));
	}
	if (Run->Phase == 0)
	{
		Run->bRaised |= Pillar->GetRelativeScale3D().Z > .6 && !Sword->IsVisible();
		if (Age >= 58)
		{
			Test->TestTrue(TEXT("Pillars precede tilted sword"), Run->bRaised && Sword->IsVisible()
				&& Sword->GetRelativeRotation().Roll > 15. && FMath::Abs(Emitter.Y - SitePoint.Y) > 140.);
			Next();
		}
	}
	else if (Run->Phase <= 3 && Age >= 22)
	{
		const int32 Widths[] = {45,100,180};
		FVector2D Pixel;
		if (Player->ProjectWorldLocationToScreen(SitePoint, Pixel))
		{
			Player->SelectScreen(Pixel,Pixel,false,false);
		}
		Test->TestTrue(TEXT("HeavenShrine selected at each width"), Player->GetSelectedIds().Contains(Run->Site)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase-1] * 50., .1));
		if (Run->Phase == 1)
		{
			Test->AddInfo(FString::Printf(TEXT("HeavenShrine wind %.2f to %.2f divergence %.2f"),
				Run->MinWind, Run->MaxWind, Run->WindError));
			Test->TestTrue(TEXT("Both banners follow the wind"), Run->MaxWind - Run->MinWind > 4. && Run->WindError < .1);
		}
		Camera->SetViewWidth(Widths[Run->Phase % 3]);
		if (Run->Phase == 3)
		{
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = 1;
			Order.DefinitionId = TEXT("TAI_A17");
			Order.Destination = Aim;
			Order.UnitIds = {Run->Site};
			auto* Router = World->GetSubsystem<URealmOrderRouter>();
			const bool bVisible = World->GetSubsystem<URealmFogOfWarSubsystem>()->Visible(0,Aim,0);
			const auto Result = Router->Submit(0, Order);
			Test->AddInfo(FString::Printf(TEXT("HeavenShrine target visible %d result %d"),bVisible,int32(Result)));
			if (!Test->TestTrue(TEXT("Launch real public lightning cast"), bVisible && Result == ERealmOrderResult::Accepted))
			{
				Test->AddInfo(FString::Printf(TEXT("HeavenShrine cooldown %d"), Civ->AbilityCooldown(*Site)));
				return true;
			}
		}
		Next();
	}
	else if (Run->Phase == 4)
	{
		if (!Cue)
		{
			if (Age > 10)
			{
				Test->AddError(TEXT("No public lightning warning"));
				return true;
			}
			return false;
		}
		int32 Lit = 0;
		for (int32 I = 0; I < 4; ++I)
		{
			const auto* Mark = Part(Site,FName(*FString::Printf(TEXT("ShrineSeal%d"),I)));
			Lit += Mark && Mark->IsVisible() ? 1 : 0;
		}
		if (Age > 28 && Run->Locked.IsZero())
		{
			Run->Locked = Emitter;
			Test->TestTrue(TEXT("Upright sword"), Emitter.Equals(SitePoint + FVector(0., 0., 1042.), .2));
		}
		if (!Run->Locked.IsZero() && !Run->Locked.Equals(Emitter,.5))
		{
			Test->AddError(TEXT("Aim drifted while locked"));
			return true;
		}
		if (Lit == Cue->Pulses && Lit != Run->Previous)
		{
			Test->AddInfo(FString::Printf(TEXT("HeavenShrine lights %d warning %d health %d age %lld"),Lit,Cue->Steps,Target->GetHealth(),Age));
			Test->TestTrue(TEXT("Fixed warning geometry"), Cue->Radius == 1000 && Cue->Center.Equals(Aim,1.));
			Test->TestEqual(TEXT("One hit for each extinguished light"),Target->GetHealth(),5000 - (4 - Lit) * 380);
			Run->Counts |= 1u << Lit;
			Run->Previous = Lit;
			if (Lit == 4)
			{
				Test->TestTrue(TEXT("Eight second telegraph"), Cue->Steps >= 150 && Cue->Steps <= 160);
			}
			if (Lit == 1)
			{
				Test->TestEqual(TEXT("All four stages observed"), Run->Counts, uint32(30));
				Test->TestTrue(TEXT("Damage shrine"),Combat->ScheduleImpact(1,Run->Site,1500,Step+1));
				Next();
			}
		}
	}
	else if (Run->Phase == 5 && Age >= 42)
	{
		Test->AddInfo(FString::Printf(TEXT("HeavenShrine blade flashes %d"), Run->FlashCount));
		Test->TestEqual(TEXT("Blade flashes once per hit"), Run->FlashCount, 4);
		Test->TestTrue(TEXT("Damaged banner droops and blade returns to idle"), !Cue && !bFlash
			&& Flag->GetRelativeRotation().Pitch < -19. && Sword->GetRelativeRotation().Roll > 15.);
		Test->TestTrue(TEXT("Destroy shrine after final pulse"),Combat->ScheduleImpact(1,Run->Site,5000,Step+1));
		Next();
	}
	return false;
}

bool FRealmHeavenShrineView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveHeavenShrine(this, MakeShared<FHeavenShrineRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmObservatoryView, "GardenOfRealms.Art.ObservatoryViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FObservatoryRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Target = 0;
	int32 Previous = 0;
	uint32 Counts = 0;
	FVector Rest = FVector::ZeroVector;
	FVector Locked = FVector::ZeroVector;
	bool bRaised = false;
	bool bShattered = false;
	bool bDropped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveObservatory, FAutomationTestBase*, Test, TSharedPtr<FObservatoryRun>, Run);

bool FObserveObservatory::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	auto* Civ = Lines ? Lines->Civilization.Get() : nullptr;
	auto* State = World ? World->GetGameState<ARealmGameState>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 100.)
	{
		Test->AddError(FString::Printf(TEXT("Observatory timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Civ || !State || !State->Step() || State->Step() == Run->Last)
	{
		return false;
	}
	const int64 Step = State->Step();
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	const FVector SitePoint = Center - FVector(0.,930.,0.);
	const FVector Aim = Center + FVector(0.,790.,0.);
	if (!Run->Site)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Site = World->SpawnActor<ARealmBuilding>(SitePoint, FRotator::ZeroRotator);
		Run->Site = Site->Initialize(0,TEXT("ARC_B12"));
		Site->SetMaxHealth(2500);
		FRealmBlockout::Dress(Site,Data);
		World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
		auto* Target = World->SpawnActor<ARealmBuilding>(Aim, FRotator::ZeroRotator);
		Run->Target = Target->Initialize(1,TEXT("FED_B10"));
		Target->SetMaxHealth(5000);
		FRealmBlockout::Dress(Target,Data);
		// Cooldowns follow the combat clock. Advance the complete simulation before recording.
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		for (int32 I = 0; I < 3601; ++I)
		{
			Nav->Step();
		}
		Test->TestEqual(TEXT("Observatory charged"), Civ->AbilityCooldown(*Site), 0);
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->RefreshCurrent();
		Test->AddInfo(FString::Printf(TEXT("Observatory initial sight %d"), Fog->Visible(0,Aim,0)));
		auto* Scout = World->SpawnActor<ARealmUnit>(Aim + FVector(0.,710.,0.),FRotator::ZeroRotator);
		Scout->Initialize(0,TEXT("ARC_U01"));
		Scout->SetMaxHealth(250);
		FRealmBlockout::Dress(Scout,Data);
		Fog->RefreshCurrent();
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center);
		FParse::Value(FCommandLine::Get(), TEXT("RealmObservatoryFrames="), Run->Prefix);
		Run->Timing.Start();
		Run->Last = Run->Since = Nav->SimulationStep();
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Observatory phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Owner, FName Tag)
	{
		const auto Pieces = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	auto* Target = Cast<ARealmBuilding>(Registry->Find(Run->Target));
	if (!Test->TestNotNull(TEXT("Durable target"),Target))
	{
		return true;
	}
	const auto* Cue = Player->BattleView().Areas.FindByPredicate([](const auto& Area)
	{
		return Area.Ability == TEXT("ARC_A17");
	});
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("ObservatoryRemnant")))
			{
				continue;
			}
			++Count;
			auto* A = Part(*It,TEXT("ObservatoryLens0"));
			auto* B = Part(*It,TEXT("ObservatoryLens2"));
			auto* Tube = Part(*It,TEXT("ObservatoryScope"));
			Run->bShattered |= A && B && !It->GetActorEnableCollision()
				&& FVector::Dist(A->GetComponentLocation(), B->GetComponentLocation()) > 240.;
			Run->bDropped |= Tube && Tube->GetRelativeRotation().Pitch < -65.;
		}
		if (Age >= 62)
		{
			Test->TestTrue(TEXT("Lens separates and scope falls without collision"), Run->bShattered && Run->bDropped);
			Test->TestTrue(TEXT("Wreck expires and selection clears"), !Site && !Count && !Player->GetSelectedIds().Contains(Run->Site));
			Test->TestTrue(TEXT("Locked meteor strike finishes after observatory loss"), !Cue && Target->GetHealth() == 3400);
			Test->AddInfo(FString::Printf(TEXT("Observatory final target health %d"), Target->GetHealth()));
			Run->Timing.Report(Test, TEXT("ARC_B12"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Observatory"), Site))
	{
		return true;
	}
	auto* Scope = Part(Site,TEXT("ObservatoryScope"));
	auto* Orbit = Part(Site,TEXT("ObservatoryOrbit"));
	if (!Test->TestTrue(TEXT("Telescope and outer track"), Scope && Orbit))
	{
		return true;
	}
	const FVector Emitter = Scope->GetSocketLocation(TEXT("Emitter"));
	if (Run->Phase == 0)
	{
		Run->bRaised |= Scope->GetComponentLocation().Z < 350. && Orbit->GetRelativeLocation().Z > 168.;
		if (Age >= 45)
		{
			Test->TestTrue(TEXT("Track seated and bearing raised"), Run->bRaised
				&& FMath::IsNearlyEqual(Scope->GetComponentLocation().Z,534.,.1));
			Run->Rest = Emitter;
			Next();
		}
	}
	else if (Run->Phase <= 3 && Age >= 22)
	{
		const int32 Widths[] = {45,100,180};
		FVector2D Pixel;
		if (Player->ProjectWorldLocationToScreen(SitePoint, Pixel))
		{
			Player->SelectScreen(Pixel,Pixel,false,false);
		}
		Test->TestTrue(TEXT("Observatory selected at each width"), Player->GetSelectedIds().Contains(Run->Site)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase-1] * 50., .1));
		if (Run->Phase == 1)
		{
			Test->TestTrue(TEXT("Idle optics track sky"), FVector::Dist(Emitter,Run->Rest) > 32.);
		}
		Camera->SetViewWidth(Widths[Run->Phase % 3]);
		if (Run->Phase == 3)
		{
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = 1;
			Order.DefinitionId = TEXT("ARC_A17");
			Order.Destination = Aim;
			Order.UnitIds = {Run->Site};
			auto* Router = World->GetSubsystem<URealmOrderRouter>();
			const bool bVisible = World->GetSubsystem<URealmFogOfWarSubsystem>()->Visible(0,Aim,0);
			const auto Result = Router->Submit(0, Order);
			Test->AddInfo(FString::Printf(TEXT("Observatory target visible %d result %d"),bVisible,int32(Result)));
			if (!Test->TestTrue(TEXT("Launch real public meteor cast"), bVisible && Result == ERealmOrderResult::Accepted))
			{
				Test->AddInfo(FString::Printf(TEXT("Observatory cooldown %d"), Civ->AbilityCooldown(*Site)));
				return true;
			}
		}
		Next();
	}
	else if (Run->Phase == 4)
	{
		if (!Cue)
		{
			if (Age > 10)
			{
				Test->AddError(TEXT("No public meteor warning"));
				return true;
			}
			return false;
		}
		int32 Lit = 0;
		for (int32 I = 0; I < 6; ++I)
		{
			const auto* Mark = Part(Site,FName(*FString::Printf(TEXT("ObservatoryMark%d"),I)));
			Lit += Mark && Mark->IsVisible() ? 1 : 0;
		}
		if (Age > 28 && Run->Locked.IsZero())
		{
			Run->Locked = Emitter;
			Test->TestTrue(TEXT("Aim at warning centre"), Emitter.Y > SitePoint.Y + 240. && FMath::Abs(Emitter.X - SitePoint.X) < 1.);
		}
		if (!Run->Locked.IsZero() && !Run->Locked.Equals(Emitter,.5))
		{
			Test->AddError(TEXT("Aim drifted while locked"));
			return true;
		}
		if (Lit == Cue->Pulses && Lit != Run->Previous)
		{
			Test->AddInfo(FString::Printf(TEXT("Observatory lights %d warning %d health %d age %lld"),Lit,Cue->Steps,Target->GetHealth(),Age));
			Test->TestTrue(TEXT("Fixed warning geometry"), Cue->Radius == 1200 && Cue->Center.Equals(Aim,1.));
			Test->TestEqual(TEXT("One hit for each extinguished light"),Target->GetHealth(),5000 - (5 - Lit) * 320);
			Run->Counts |= 1u << Lit;
			Run->Previous = Lit;
			if (Lit == 5)
			{
				Test->TestTrue(TEXT("Eight second telegraph"), Cue->Steps >= 150 && Cue->Steps <= 160);
			}
			if (Lit == 1)
			{
				Test->TestEqual(TEXT("All five stages observed"), Run->Counts, uint32(62));
				Test->TestTrue(TEXT("Damage observatory"),Combat->ScheduleImpact(1,Run->Site,1500,Step+1));
				Next();
			}
		}
	}
	else if (Run->Phase == 5 && Age >= 9)
	{
		Test->TestTrue(TEXT("Damage lowers scope before final impact"), Cue && Cue->Pulses == 1 && Scope->GetRelativeRotation().Pitch < -10.);
		Test->TestTrue(TEXT("Destroy observatory during a locked strike"),Combat->ScheduleImpact(1,Run->Site,5000,Step+1));
		Next();
	}
	return false;
}

bool FRealmObservatoryView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveObservatory(this, MakeShared<FObservatoryRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcGateView, "GardenOfRealms.Art.ArcaneGateViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FGateRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 College = 0;
	double Low = 999.;
	double High = -999.;
	double Bearing = 0.;
	bool bMarch = false;
	bool bArrived = false;
	uint32 Beacon = 0;
	uint32 Blocker = 0;
	double PauseX = 0.;
	int32 PauseStep = -1;
	bool bRaised = false;
	bool bOpen = false;
	bool bFold = false;
	bool bSplit = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveGate, FAutomationTestBase*, Test, TSharedPtr<FGateRun>, Run);

bool FObserveGate::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 92.)
	{
		Test->AddError(FString::Printf(TEXT("Gate timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || !Lines || !Harvest->GetEconomy(0))
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(-100.,-11400.,0.);
	const FVector Hall = Center - FVector(495.,0.,0.);
	const FVector Post = Center + FVector(655.,0.,0.);
	const FVector Exit = Hall + FVector(0.,750.,0.);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Spawn = [&](FName Id, uint8 Seat, FVector Point, int32 Health)
	{
		TArray<FString> Errors;
		auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Id);
		Unit->SetMaxHealth(Health);
		FRealmBlockout::Dress(Unit, URealmCatalogAsset::LoadValidated(Errors));
		return Unit->GetEntityId();
	};
	if (!Run->College)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Build = [&](FName Id, FVector Point, int32 Health)
		{
			auto* Site = World->SpawnActor<ARealmBuilding>(Point, FRotator::ZeroRotator);
			Site->Initialize(0, Id);
			Site->SetMaxHealth(Health);
			FRealmBlockout::Dress(Site, Data);
			return Site->GetEntityId();
		};
		Harvest->GetEconomy(0)->Refund(15000);
		auto* Lab = World->SpawnActor<ARealmBuilding>(Center + FVector(4400.,0.,0.), FRotator::ZeroRotator);
		const uint32 LabId = Lab->Initialize(0, TEXT("ARC_B06"));
		Build(TEXT("ARC_B07"), Center + FVector(4400.,-1500.,0.), 1800);
		for (FName Research : {FName(TEXT("Age2")), FName(TEXT("Age3"))})
		{
			if (!Test->TestTrue(TEXT("Start research"), Lines->Queue(0, LabId, Research) != 0))
			{
				return true;
			}
			for (int32 I = 0; I < 1900; ++I)
			{
				Lines->AdvanceOneStep();
			}
		}
		Test->TestEqual(TEXT("Third age reached"), Lines->Age(0), 3);
		Run->College = Build(TEXT("ARC_B11"), Hall, 2300);
		Run->Beacon = Build(TEXT("ARC_B10"), Post, 1450);
		Test->TestEqual(TEXT("Titan requires observatory"), Lines->Queue(0,Run->College,TEXT("ARC_U15")), uint32(0));
		Build(TEXT("ARC_B12"), Center + FVector(4800.,1700.,0.), 2500);
		Fog->RefreshCurrent();
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(230.,130.,0.));
		FParse::Value(FCommandLine::Get(), TEXT("RealmArcGateFrames="), Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("ArcGate phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Site, FName Tag)
	{
		const auto Pieces = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* College = Registry->Find(Run->College);
	auto* Beacon = Registry->Find(Run->Beacon);
	if (Run->Phase == 12)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("HighCollegeRemnant")) || It->ActorHasTag(TEXT("SpatialBeaconRemnant")))
			{
				++Count;
				const auto* Track = Part(*It,TEXT("SpatialBeaconArcR"));
				const auto* Outer = Part(*It,TEXT("HighCollegeOuter"));
				const auto* Shard = Part(*It,TEXT("HighCollegeStone0"));
				Run->bFold |= Track && Track->GetRelativeLocation().Z < 205.
					&& FMath::Abs(Track->GetRelativeRotation().Roll) > 58. && !It->GetActorEnableCollision();
				Run->bSplit |= Outer && Shard && Outer->GetRelativeScale3D().Z < .25
					&& Shard->GetRelativeLocation().Size2D() > 214. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 46)
		{
			Test->TestTrue(TEXT("Beacon folds, stone splits and outer court settles"), Run->bFold && Run->bSplit);
			Test->TestTrue(TEXT("Shells expire and selection clears"), !College && !Beacon && !Count
				&& !Player->GetSelectedIds().Contains(Run->Beacon));
			Run->Timing.Report(Test, TEXT("ARC_B10_B11"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestTrue(TEXT("Both gate buildings present"), College && Beacon))
	{
		return true;
	}
	auto* Inner = Part(College,TEXT("HighCollegeInner"));
	auto* Outer = Part(College,TEXT("HighCollegeOuter"));
	auto* Right = Part(College,TEXT("HighCollegeGateR"));
	auto* Left = Part(College,TEXT("HighCollegeGateL"));
	auto* Stone = Part(College,TEXT("HighCollegeStone0"));
	auto* Lens = Part(Beacon,TEXT("SpatialBeaconLens"));
	auto* Track = Part(Beacon,TEXT("SpatialBeaconArcR"));
	if (!Test->TestTrue(TEXT("Complete gate rigs"), Inner && Outer && Left && Right && Stone && Lens && Track))
	{
		return true;
	}
	const auto& Jobs = Lines->GetJobs(Run->College);
	const double Out = Right->GetRelativeLocation().X;
	auto Start = [&](FName Id, int32 Left)
	{
		if (!Test->TestTrue(*Id.ToString(), Lines->Queue(0, Run->College, Id) != 0))
		{
			return false;
		}
		for (int32 I = 0; I < 1900; ++I)
		{
			const auto& Queue = Lines->GetJobs(Run->College);
			if (Queue.IsEmpty())
			{
				break;
			}
			if (Queue[0].Duration - Queue[0].Steps <= Left)
			{
				return true;
			}
			Lines->AdvanceOneStep();
		}
		Test->AddError(TEXT("Unable to stage college queue"));
		return false;
	};
	auto Pick = [&](ARealmEntity* Site)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Site->GetActorLocation(),Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Site->GetEntityId());
	};
	if (Run->Phase == 0)
	{
		Run->bRaised |= Inner->GetRelativeScale3D().Z > Outer->GetRelativeScale3D().Z + .23
			&& Track->GetRelativeLocation().Z < 330.;
		if (Age >= 44)
		{
			Test->TestTrue(TEXT("Staggered courts, joined octahedron and upright ring"), Run->bRaised
				&& Outer->GetRelativeScale3D().Z > .99 && Stone->GetRelativeLocation().Size2D() < 1.
				&& Track->GetRelativeLocation().Z > 360.);
			Run->Bearing = Stone->GetRelativeRotation().Yaw;
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		const FVector Pos = Lens->GetRelativeLocation();
		Run->Low = FMath::Min(Run->Low, Pos.Z);
		Run->High = FMath::Max(Run->High, Pos.Z);
		const FVector Normal = Track->GetRightVector();
		Test->TestTrue(TEXT("Open ring visible from the default camera and sensor facing out"),
			FMath::Abs(Normal.X) > .75 && FMath::IsNearlyEqual(FVector2D(Pos.X,Pos.Z).Size(), 212., .2)
			&& FVector::DotProduct(Lens->GetSocketLocation(TEXT("Sensor")) - Lens->GetComponentLocation(), Normal) > 32.);
		if (Age >= 103)
		{
			Test->TestTrue(TEXT("Survey both ends while the stone turns"), Run->Low < -150. && Run->High > 150.
				&& FMath::Abs(FMath::FindDeltaAngleDegrees(Run->Bearing, Stone->GetRelativeRotation().Yaw)) > 70.);
			if (!Start(TEXT("ARC_U12"), 30))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 2 && Age >= 9)
	{
		Test->TestTrue(TEXT("Opening doors and rising stone"), Out > 86. && Out < 242.
			&& Stone->GetRelativeLocation().Z > 735.);
		Test->TestTrue(TEXT("Pause training"), Lines->SetPaused(0, Run->College, true));
		Next();
	}
	else if (Run->Phase == 3 && Age >= 4)
	{
		if (!Test->TestTrue(TEXT("Held queue"), !Jobs.IsEmpty()))
		{
			return true;
		}
		if (Run->PauseStep < 0)
		{
			Run->PauseX = Out;
			Run->PauseStep = Jobs[0].Steps;
		}
		if (Age >= 18)
		{
			Test->TestTrue(TEXT("Paused doors hold"), FMath::IsNearlyEqual(Run->PauseX, Out, .1)
				&& Jobs[0].Steps == Run->PauseStep && Lines->Cancel(Jobs[0].Id));
			Next();
		}
	}
	else if (Run->Phase == 4 && Age >= 19)
	{
		Test->TestTrue(TEXT("Cancellation resets doors and stone"), Jobs.IsEmpty() && Out < 81. && Stone->GetRelativeLocation().Z < 674.);
		Run->Blocker = Spawn(TEXT("ARC_U02"), 0, Exit, 200);
		if (!Start(TEXT("ARC_U14"), 58))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bOpen |= Out > 244. && Left->GetRelativeLocation().X < -244.;
		if (Age >= 72)
		{
			Test->TestTrue(TEXT("Heavy unit held by blocked ground lane"), Run->bOpen && Out > 244. && Stone->GetRelativeLocation().Z > 779.
				&& Jobs.Num() == 1 && Jobs[0].Duration == Jobs[0].Steps);
			if (auto* Guard = Registry->Find(Run->Blocker))
			{
				Guard->SetActorLocation(Exit + FVector(-5800.,0.,0.));
			}
			Next();
		}
	}
	else if (Run->Phase == 6 || Run->Phase == 7)
	{
		const bool bTitan = Run->Phase == 7;
		ARealmUnit* Heavy = nullptr;
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 0 && It->GetDefinitionId() == (bTitan ? TEXT("ARC_U15") : TEXT("ARC_U14")))
			{
				Heavy = *It;
				break;
			}
		}
		if (Heavy)
		{
			const auto* Visual = Heavy->FindComponentByClass<URealmColossusVisual>();
			if (Visual)
			{
				const double Y = Visual->GetComponentLocation().Y - Hall.Y;
				Run->bMarch |= Y > 96. && Y < 390. && Out > 240.;
				Run->bArrived |= FMath::Abs(Y - 750.) < 1.;
			}
		}
		if (Age >= (bTitan ? 114 : 61))
		{
			Test->AddInfo(FString::Printf(TEXT("ArcGate titan %d march %d deployed %d door %.2f"),
				bTitan, Run->bMarch, Run->bArrived, Out));
			Test->TestTrue(bTitan ? TEXT("Titan walks out of portico") : TEXT("Sentinel walks out of portico"),
				Run->bMarch && Run->bArrived && Jobs.IsEmpty() && Heavy && Heavy->GetActorLocation().Equals(Exit,1.) && Out < 81.);
			if (Heavy)
			{
				Heavy->SetActorLocation(Exit + FVector(4700.,0.,0.));
			}
			Run->bMarch = Run->bArrived = false;
			if (!bTitan && !Start(TEXT("ARC_U15"), 52))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase >= 8 && Run->Phase <= 10 && Age >= 22)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Both sites pick independently at three zooms"), Pick(College) && Pick(Beacon)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 8] * 50., .1));
		if (Run->Phase == 10)
		{
			Test->TestTrue(TEXT("Hit gate buildings"), Combat->ScheduleImpact(1,Run->College,1380,Step+1)
				&& Combat->ScheduleImpact(1,Run->Beacon,900,Step+1));
		}
		Camera->SetViewWidth(Width[(Run->Phase - 7) % 3]);
		Next();
	}
	else if (Run->Phase == 11)
	{
		if (Age >= 33)
		{
			Test->TestTrue(TEXT("Damaged ring twists and seams open"), FMath::Abs(Track->GetRelativeRotation().Yaw) > 6.
				&& Stone->GetRelativeLocation().Size2D() > 25.);
			Test->TestTrue(TEXT("Destroy gate buildings"), Combat->ScheduleImpact(1,Run->College,5000,Step+1)
				&& Combat->ScheduleImpact(1,Run->Beacon,5000,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmArcGateView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveGate(this, MakeShared<FGateRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcSkyView, "GardenOfRealms.Art.ArcaneSkyViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSkyRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ground = 0;
	uint32 Air = 0;
	uint32 Altar = 0;
	int32 Pulses = 0;
	bool bWasLit = false;
	bool bLeft = false;
	bool bRight = false;
	bool bLaunch = false;
	bool bMiddle = false;
	bool bSpread = false;
	double PeakSway = 0.;
	uint32 Spire = 0;
	uint32 Blocker = 0;
	double PauseX = 0.;
	int32 PauseStep = -1;
	bool bRaised = false;
	bool bOpen = false;
	bool bFold = false;
	bool bSplit = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSky, FAutomationTestBase*, Test, TSharedPtr<FSkyRun>, Run);

bool FObserveSky::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 92.)
	{
		Test->AddError(FString::Printf(TEXT("Sky timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || !Lines || !Harvest->GetEconomy(0))
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(-100.,-11400.,0.);
	const FVector Platform = Center - FVector(495.,0.,0.);
	const FVector Tower = Center + FVector(655.,0.,0.);
	const FVector Exit = Platform + FVector(0.,750.,1200.);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto Spawn = [&](FName Id, uint8 Seat, FVector Point, int32 Health)
	{
		TArray<FString> Errors;
		auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Id);
		Unit->SetMaxHealth(Health);
		FRealmBlockout::Dress(Unit, URealmCatalogAsset::LoadValidated(Errors));
		return Unit->GetEntityId();
	};
	if (!Run->Altar)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Build = [&](FName Id, FVector Point, int32 Health)
		{
			auto* Site = World->SpawnActor<ARealmBuilding>(Point, FRotator::ZeroRotator);
			Site->Initialize(0, Id);
			Site->SetMaxHealth(Health);
			FRealmBlockout::Dress(Site, Data);
			return Site->GetEntityId();
		};
		Harvest->GetEconomy(0)->Refund(15000);
		auto* Lab = World->SpawnActor<ARealmBuilding>(Center + FVector(4400.,0.,0.), FRotator::ZeroRotator);
		const uint32 LabId = Lab->Initialize(0, TEXT("ARC_B06"));
		if (!Test->TestTrue(TEXT("Start second age"), Lines->Queue(0, LabId, TEXT("Age2")) != 0))
		{
			return true;
		}
		for (int32 I = 0; I < 1500 && Lines->Age(0) < 2; ++I)
		{
			Lines->AdvanceOneStep();
		}
		Test->TestEqual(TEXT("Second age reached"), Lines->Age(0), 2);
		Run->Altar = Build(TEXT("ARC_B08"), Platform, 1700);
		Run->Spire = Build(TEXT("ARC_B09"), Tower, 1000);
		Run->Ground = Spawn(TEXT("FED_U01"), 1, Tower + FVector(0.,-890.,0.), 340);
		Fog->RefreshCurrent();
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(230.,130.,0.));
		FParse::Value(FCommandLine::Get(), TEXT("RealmArcSkyFrames="), Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("ArcSky phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Site, FName Tag)
	{
		const auto Pieces = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Altar = Registry->Find(Run->Altar);
	auto* Spire = Registry->Find(Run->Spire);
	if (Run->Phase == 12)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("SkyAltarRemnant")) || It->ActorHasTag(TEXT("StormSpireRemnant")))
			{
				++Count;
				const auto* Top = Part(*It,TEXT("SkyAltarDeck2"));
				const auto* A = Part(*It,TEXT("StormSpireArmL"));
				const auto* B = Part(*It,TEXT("StormSpireArmR"));
				Run->bFold |= Top && Top->GetRelativeLocation().Z < 220. && !It->GetActorEnableCollision();
				Run->bSplit |= A && B && A->GetRelativeLocation().Y - B->GetRelativeLocation().Y > 380.
					&& !It->GetActorEnableCollision();
			}
		}
		if (Age >= 46)
		{
			Test->TestTrue(TEXT("Discs settle and both arms break free"), Run->bFold && Run->bSplit);
			Test->TestTrue(TEXT("Shells expire and selection clears"), !Altar && !Spire && !Count
				&& !Player->GetSelectedIds().Contains(Run->Spire));
			Run->Timing.Report(Test, TEXT("ARC_B08_B09"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestTrue(TEXT("Both sky buildings present"), Altar && Spire))
	{
		return true;
	}
	auto* Deck = Part(Altar,TEXT("SkyAltarDeck2"));
	auto* Flag = Part(Altar,TEXT("SkyAltarFlag0"));
	auto* Rim = Part(Altar,TEXT("SkyAltarRimR"));
	auto* LeftRim = Part(Altar,TEXT("SkyAltarRimL"));
	auto* Shaft = Part(Spire,TEXT("StormSpireShaft"));
	auto* Fork = Part(Spire,TEXT("StormSpireFork"));
	auto* A = Part(Spire,TEXT("StormSpireTipL"));
	auto* B = Part(Spire,TEXT("StormSpireTipR"));
	auto* First = Part(Spire,TEXT("StormSegment0"));
	auto* Last = Part(Spire,TEXT("StormSegment5"));
	if (!Test->TestTrue(TEXT("Both rigs are complete"), Deck && Flag && Rim && LeftRim && Shaft && Fork && A && B && First && Last))
	{
		return true;
	}
	const auto& Jobs = Lines->GetJobs(Run->Altar);
	const double Out = Rim->GetRelativeLocation().X;
	auto Start = [&](FName Id, int32 Left)
	{
		if (!Test->TestTrue(*Id.ToString(), Lines->Queue(0, Run->Altar, Id) != 0))
		{
			return false;
		}
		for (int32 I = 0; I < 900; ++I)
		{
			const auto& Queue = Lines->GetJobs(Run->Altar);
			if (Queue.IsEmpty())
			{
				break;
			}
			if (Queue[0].Duration - Queue[0].Steps <= Left)
			{
				return true;
			}
			Lines->AdvanceOneStep();
		}
		Test->AddError(TEXT("Unable to stage air queue"));
		return false;
	};
	auto Pick = [&](ARealmEntity* Site)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Site->GetActorLocation(),Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Site->GetEntityId());
	};
	if (Run->Phase == 0)
	{
		Run->bRaised |= Deck->GetRelativeLocation().Z < 260. && Shaft->GetRelativeScale3D().Z < .65;
		if (Age > 33)
		{
			Run->bLeft |= A->GetMaterial(0) != A->GetStaticMesh()->GetMaterial(0) && B->GetMaterial(0) == B->GetStaticMesh()->GetMaterial(0);
			Run->bRight |= B->GetMaterial(0) != B->GetStaticMesh()->GetMaterial(0) && A->GetMaterial(0) == A->GetStaticMesh()->GetMaterial(0);
		}
		if (Age >= 73)
		{
			auto* Ground = Cast<ARealmUnit>(Registry->Find(Run->Ground));
			Test->TestTrue(TEXT("Raise decks, flags and shaft"), Run->bRaised && Deck->GetRelativeLocation().Z > 385.
				&& Flag->GetComponentLocation().Z > 520. && Shaft->GetRelativeScale3D().Z > .99);
			Test->TestTrue(TEXT("Alternating charges ignore ground targets"), Run->bLeft && Run->bRight
				&& Ground && Ground->GetHealth() == 340 && !First->IsVisible());
			Run->Air = Spawn(TEXT("FED_U10"), 1, Tower + FVector(0.,1120.,1200.), 600);
			Fog->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		auto* Enemy = Cast<ARealmUnit>(Registry->Find(Run->Air));
		if (!Test->TestNotNull(TEXT("Live target"), Enemy))
		{
			return true;
		}
		if (First->IsVisible() && !Run->bWasLit)
		{
			++Run->Pulses;
			const FVector Muzzle = Fork->GetSocketLocation(TEXT("Muzzle"));
			const FVector Hit = Last->GetComponentTransform().TransformPosition({100.,0.,0.});
			Test->TestTrue(TEXT("Lightning joins fork to visible air target"), Last->IsVisible()
				&& First->GetComponentLocation().Equals(Muzzle,1.) && Muzzle.Y - Tower.Y > 145.
				&& Hit.Equals(Enemy->GetActorLocation(),1.));
		}
		Run->bWasLit = First->IsVisible();
		if (Age >= 54)
		{
			Test->AddInfo(FString::Printf(TEXT("ArcSky pulses %d HP %d"),Run->Pulses,Enemy->GetHealth()));
			// Anti-air against aviation armor rounds 55 x 1.25 to 69 per impact.
			Test->TestEqual(TEXT("Three visible lightning pulses"), Run->Pulses, 3);
			Test->TestEqual(TEXT("Three adjusted hits on aviation armor"), Enemy->GetHealth(), 393);
			Enemy->SetActorLocation(Tower + FVector(0.,6200.,1200.));
			Fog->RefreshCurrent();
			if (!Start(TEXT("ARC_U10"), 42))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 2 && Age >= 6)
	{
		Test->TestTrue(TEXT("Opening and no lingering discharge"), Out > 420. && Out < 518. && !First->IsVisible());
		Test->TestTrue(TEXT("Pause launch"), Lines->SetPaused(0, Run->Altar, true));
		Next();
	}
	else if (Run->Phase == 3 && Age >= 4)
	{
		if (!Test->TestTrue(TEXT("Held queue"), !Jobs.IsEmpty()))
		{
			return true;
		}
		if (Run->PauseStep < 0)
		{
			Run->PauseX = Out;
			Run->PauseStep = Jobs[0].Steps;
		}
		if (Age >= 18)
		{
			Test->TestTrue(TEXT("Paused rim holds"), FMath::IsNearlyEqual(Run->PauseX, Out, .1)
				&& Jobs[0].Steps == Run->PauseStep && Lines->Cancel(Jobs[0].Id));
			Next();
		}
	}
	else if (Run->Phase == 4 && Age >= 19)
	{
		Test->TestTrue(TEXT("Cancelled launch closes the rim"), Jobs.IsEmpty() && Out < 413.);
		Run->Blocker = Spawn(TEXT("ARC_U11"), 0, Exit, 369);
		if (!Start(TEXT("ARC_U10"), 58))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bOpen |= Out > 515. && LeftRim->GetRelativeLocation().X < -515.;
		if (Age >= 72)
		{
			Test->TestTrue(TEXT("Air lane blocked, two rims wait"), Run->bOpen && Out > 515.
				&& Jobs.Num() == 1 && Jobs[0].Duration == Jobs[0].Steps);
			if (auto* Guard = Registry->Find(Run->Blocker))
			{
				Guard->SetActorLocation(Exit + FVector(-5800.,0.,0.));
			}
			Next();
		}
	}
	else if (Run->Phase == 6 || Run->Phase == 7)
	{
		const bool bDragon = Run->Phase == 7;
		ARealmUnit* Flyer = nullptr;
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 0 && It->GetEntityId() != Run->Blocker
				&& It->GetDefinitionId() == (bDragon ? TEXT("ARC_U11") : TEXT("ARC_U10")))
			{
				Flyer = *It;
				break;
			}
		}
		auto* Body = Flyer ? Part(Flyer,TEXT("AerieBody")) : nullptr;
		auto* Wing = Flyer ? Part(Flyer,TEXT("AerieWingL")) : nullptr;
		if (Body && Wing)
		{
			const FVector Pos = Body->GetComponentLocation();
			Run->bLaunch |= Pos.Z < 560. && FMath::Abs(Pos.Y - Platform.Y) < 160. && Out > 505.
				&& FMath::Abs(Wing->GetRelativeRotation().Roll) > 26.;
			Run->bMiddle |= Pos.Z > 640. && Pos.Z < 1080. && Pos.Y > Platform.Y && Pos.Y < Exit.Y;
			Run->bSpread |= Pos.Z > 1160. && FMath::Abs(Wing->GetRelativeRotation().Roll) < 18.;
		}
		if (Age >= (bDragon ? 105 : 53))
		{
			Test->AddInfo(FString::Printf(TEXT("ArcSky launch dragon %d low %d climb %d spread %d rim %.2f"), bDragon,
				Run->bLaunch, Run->bMiddle, Run->bSpread, Out));
			Test->TestTrue(bDragon ? TEXT("Wyvern spreads wings from platform") : TEXT("Griffin spreads wings from platform"),
				Run->bLaunch && Run->bMiddle && Run->bSpread && Jobs.IsEmpty() && Flyer && Flyer->GetActorLocation().Equals(Exit,1.));
			if (Flyer)
			{
				Flyer->SetActorLocation(Exit + FVector(4700.,0.,0.));
			}
			Run->bLaunch = Run->bMiddle = Run->bSpread = false;
			if (!bDragon && !Start(TEXT("ARC_U11"), 52))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase >= 8 && Run->Phase <= 10 && Age >= 22)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Both sites pick independently at three zooms"), Pick(Altar) && Pick(Spire)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 8] * 50., .1));
		if (Run->Phase == 10)
		{
			Test->TestTrue(TEXT("Hit sky buildings"), Combat->ScheduleImpact(1,Run->Altar,960,Step+1)
				&& Combat->ScheduleImpact(1,Run->Spire,620,Step+1));
		}
		Camera->SetViewWidth(Width[(Run->Phase - 7) % 3]);
		Next();
	}
	else if (Run->Phase == 11)
	{
		Run->PeakSway = FMath::Max(Run->PeakSway,FMath::Abs(Deck->GetRelativeRotation().Roll));
		if (Age >= 33)
		{
			Test->TestTrue(TEXT("Damaged deck sways, conductors darken"), Run->PeakSway > 4.
				&& A->GetMaterial(0) == B->GetMaterial(0) && A->GetMaterial(0) != A->GetStaticMesh()->GetMaterial(0));
			Test->TestTrue(TEXT("Destroy sky buildings"), Combat->ScheduleImpact(1,Run->Altar,5000,Step+1)
				&& Combat->ScheduleImpact(1,Run->Spire,5000,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmArcSkyView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSky(this, MakeShared<FSkyRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcIndustryView, "GardenOfRealms.Art.ArcaneIndustryViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FIndustryRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Library = 0;
	uint32 Works = 0;
	uint32 Blocker = 0;
	double PauseX = 0.;
	int32 PauseStep = -1;
	double Turn = 0.;
	FRotator Previous;
	bool bRaised = false;
	bool bOpen = false;
	bool bFold = false;
	bool bSplit = false;
	bool bSignal = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveIndustry, FAutomationTestBase*, Test, TSharedPtr<FIndustryRun>, Run);

bool FObserveIndustry::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 92.)
	{
		Test->AddError(FString::Printf(TEXT("Industry timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || !Lines || !Harvest->GetEconomy(0))
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(-100.,-11400.,0.);
	const FVector Workshop = Center + FVector(585.,0.,0.);
	const FVector Exit = Workshop + FVector(0.,650.,0.);
	if (!Run->Library)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Build = [&](FName Id, FVector Location, int32 Health)
		{
			auto* Site = World->SpawnActor<ARealmBuilding>(Location, FRotator::ZeroRotator);
			Site->Initialize(0, Id);
			Site->SetMaxHealth(Health);
			FRealmBlockout::Dress(Site, Data);
			return Site->GetEntityId();
		};
		Run->Library = Build(TEXT("ARC_B06"), Center - FVector(585.,0.,0.), 1350);
		Run->Works = Build(TEXT("ARC_B07"), Workshop, 2100);
		auto* Guard = World->SpawnActor<ARealmUnit>(Exit, FRotator::ZeroRotator);
		Run->Blocker = Guard->Initialize(0, TEXT("ARC_U02"));
		FRealmBlockout::Dress(Guard, Data);
		Harvest->GetEconomy(0)->Refund(20000);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(220.,110.,0.));
		FParse::Value(FCommandLine::Get(), TEXT("RealmIndustryFrames="), Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Industry phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Site, FName Tag)
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Library = Registry->Find(Run->Library);
	auto* Works = Registry->Find(Run->Works);
	if (Run->Phase == 14)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("ArchiveHallRemnant")) || It->ActorHasTag(TEXT("GolemWorksRemnant")))
			{
				++Count;
				const auto* Book = Part(*It, TEXT("ArchiveHallWheel"));
				const auto* Hoop = Part(*It, TEXT("GolemWorksHoop"));
				const auto* Hand = Part(*It, TEXT("GolemWorksHandL"));
				Run->bFold |= Book && Book->GetRelativeScale3D().X < .25 && !It->GetActorEnableCollision();
				Run->bSplit |= Hoop && Hand && Hoop->GetRelativeLocation().Z < 360.
					&& Hand->GetRelativeLocation().Z < 210. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 45)
		{
			Test->TestTrue(TEXT("Wheel collapses and hands separate from axle"), Run->bFold && Run->bSplit);
			Test->TestTrue(TEXT("Sites, selection and debris removed"), !Library && !Works && !Count
				&& !Player->GetSelectedIds().Contains(Run->Works));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("ARC_B06_B07"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestTrue(TEXT("Both facilities alive"), Library && Works))
	{
		return true;
	}
	auto* Wheel = Part(Library, TEXT("ArchiveHallWheel"));
	auto* Early = Part(Library, TEXT("ArchiveHallShelf0"));
	auto* Late = Part(Library, TEXT("ArchiveHallShelf7"));
	auto* Ribbon = Part(Library, TEXT("ArchiveHallBookmark"));
	auto* Roof = Part(Library, TEXT("ArchiveHallRoof"));
	auto* Frame = Part(Works, TEXT("GolemWorksFrameL"));
	auto* Hoop = Part(Works, TEXT("GolemWorksHoop"));
	auto* HandL = Part(Works, TEXT("GolemWorksHandL"));
	auto* HandR = Part(Works, TEXT("GolemWorksHandR"));
	auto* GateL = Part(Works, TEXT("GolemWorksGateL"));
	auto* GateR = Part(Works, TEXT("GolemWorksGateR"));
	auto* Guard = Registry->Find(Run->Blocker);
	if (!Test->TestTrue(TEXT("Complete moving parts"), Wheel && Early && Late && Ribbon && Roof && Frame
		&& Hoop && HandL && HandR && GateL && GateR && Guard))
	{
		return true;
	}
	auto Prepare = [&](uint32 Site, FName Type, int32 Remaining)
	{
		if (!Test->TestTrue(*Type.ToString(), Lines->Queue(0, Site, Type) != 0))
		{
			return false;
		}
		const auto& Queue = Lines->GetJobs(Site);
		for (int32 I = 0; I < 3000 && !Queue.IsEmpty() && Queue[0].Duration - Queue[0].Steps > Remaining; ++I)
		{
			Lines->AdvanceOneStep();
		}
		return Test->TestTrue(TEXT("Active production"), !Queue.IsEmpty() && Queue[0].Duration - Queue[0].Steps <= Remaining);
	};
	const auto& Jobs = Lines->GetJobs(Run->Works);
	const auto& Studies = Lines->GetJobs(Run->Library);
	const double GateX = GateR->GetRelativeLocation().X;
	const FRotator Current = Wheel->GetRelativeRotation();
	const double Delta = FMath::RadiansToDegrees(Current.Quaternion().AngularDistance(Run->Previous.Quaternion()));
	Run->Previous = Current;
	auto Pick = [&](ARealmEntity* Site)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Site->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Site->GetEntityId());
	};
	if (Run->Phase == 0)
	{
		Run->bRaised |= Early->GetRelativeScale3D().Z > .8 && Late->GetRelativeScale3D().Z < .25
			&& Frame->GetRelativeScale3D().Z > .25 && Hoop->GetRelativeScale3D().Z < .3;
		if (Age >= 48)
		{
			Test->TestTrue(TEXT("Ordered assembly with idle wheel and suspended hoop"), Run->bRaised
				&& Late->GetRelativeScale3D().Z > .99 && Roof->GetRelativeLocation().Z < 343.
				&& Hoop->GetRelativeLocation().Z > 760. && Wheel->GetRightVector().X < -.55
				&& Wheel->GetRightVector().Z > .28 && Current.Pitch > 10. && Current.Pitch < 28.);
			if (!Prepare(Run->Library, TEXT("Age2"), 95))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		Run->Turn += Delta;
		if (Age >= 24)
		{
			Test->TestTrue(TEXT("Research turns wheel faster than idle"), Run->Turn > 58.);
			if (!Test->TestTrue(TEXT("Cancel upgrade"), !Studies.IsEmpty() && Lines->Cancel(Studies[0].Id)))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 2)
	{
		Test->TestFalse(TEXT("Cancellation never drops ribbon"), Ribbon->IsVisible());
		if (Age >= 18)
		{
			if (!Prepare(Run->Library, TEXT("Age2"), 33))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 3)
	{
		Run->bSignal |= Lines->Age(0) == 2 && Ribbon->IsVisible() && Ribbon->GetRelativeScale3D().Z > .92;
		if (Age >= 58)
		{
			Test->TestTrue(TEXT("Completed age upgrade drops bookmark"), Run->bSignal);
			if (!Prepare(Run->Library, TEXT("ARC_T01"), 51))
			{
				return true;
			}
			Run->bSignal = false;
			Next();
		}
	}
	else if (Run->Phase == 4)
	{
		Run->bSignal |= Lines->HasTechnology(0, TEXT("ARC_T01")) && Ribbon->IsVisible() && Ribbon->GetRelativeScale3D().Z > .92;
		if (Age >= 74)
		{
			Test->TestTrue(TEXT("Completed technology drops bookmark"), Run->bSignal);
			if (!Prepare(Run->Works, TEXT("ARC_U06"), 88))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 5 && Age >= 15)
	{
		Test->TestTrue(TEXT("Stone hands meet before gate opens"), HandL->GetRelativeLocation().X > -330.
			&& HandR->GetRelativeLocation().X < 330. && GateX < 83.
			&& HandR->GetComponentLocation().Y - HandL->GetComponentLocation().Y > 480.);
		if (!Test->TestTrue(TEXT("Suspend golem"), !Jobs.IsEmpty() && Lines->SetPaused(0, Run->Works, true)))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 6 && Age >= 5)
	{
		if (!Test->TestTrue(TEXT("Paused production retained"), !Jobs.IsEmpty()))
		{
			return true;
		}
		if (Run->PauseStep == -1)
		{
			Run->PauseX = HandL->GetRelativeLocation().X;
			Run->PauseStep = Jobs[0].Steps;
		}
		if (Age >= 20)
		{
			Test->TestTrue(TEXT("Paused hands hold"), Run->PauseStep == Jobs[0].Steps
				&& FMath::IsNearlyEqual(Run->PauseX, HandL->GetRelativeLocation().X, .01));
			Test->TestTrue(TEXT("Resume golem"), Lines->SetPaused(0, Run->Works, false));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bOpen |= GateX > 232. && GateL->GetRelativeLocation().X < -232.;
		if (Age >= 89)
		{
			Test->TestTrue(TEXT("Blocked golem holds both doors open"), Run->bOpen && Jobs.Num() == 1
				&& Jobs[0].Steps == Jobs[0].Duration && GateX > 232.);
			Guard->SetActorLocation(Center + FVector(3300.,0.,0.));
			Next();
		}
	}
	else if (Run->Phase == 8 && Age >= 23)
	{
		bool bDelivered = false;
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->GetDefinitionId() == TEXT("ARC_U06") && It->GetOwnerSeat() == 0)
			{
				bDelivered |= It->GetActorLocation().Equals(Exit, 1.);
			}
		}
		Test->TestTrue(TEXT("Golem deployed at socket, doors closed"), bDelivered && Jobs.IsEmpty() && GateX < 83.);
		if (!Prepare(Run->Works, TEXT("ARC_U07"), 40))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 9 && Age >= 13)
	{
		Test->TestTrue(TEXT("Cancel second order while opening"), GateX > 162. && !Jobs.IsEmpty() && Lines->Cancel(Jobs[0].Id));
		Next();
	}
	else if (Run->Phase >= 10 && Run->Phase <= 12 && Age >= 22)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Doors shut, independent picks at three zooms"), Jobs.IsEmpty() && GateX < 83.
			&& Pick(Library) && Pick(Works) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase-10] * 50., .1));
		if (Run->Phase == 12)
		{
			Test->TestTrue(TEXT("Damage both sites"), Combat->ScheduleImpact(1,Run->Library,650,Step+1)
				&& Combat->ScheduleImpact(1,Run->Works,900,Step+1));
		}
		Camera->SetViewWidth(Width[(Run->Phase - 9) % 3]);
		Next();
	}
	else if (Run->Phase == 13 && Age >= 30)
	{
		const auto Cracks = Library->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ArchiveHallCrack"));
		Test->TestTrue(TEXT("Gallery cracks and axle tips"), Cracks.Num() == 8
			&& !Cracks.ContainsByPredicate([](auto* C) { return !CastChecked<UStaticMeshComponent>(C)->IsVisible(); })
			&& FMath::Abs(Hoop->GetRelativeRotation().Pitch) > 5.);
		Test->TestTrue(TEXT("Destroy both sites"), Combat->ScheduleImpact(1,Run->Library,5000,Step+1)
			&& Combat->ScheduleImpact(1,Run->Works,5000,Step+1));
		Next();
	}
	return false;
}

bool FRealmArcIndustryView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveIndustry(this, MakeShared<FIndustryRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArcTowersView, "GardenOfRealms.Art.ArcaneTowersViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FArcTowersRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Store = 0;
	uint32 Prism = 0;
	uint32 Air = 0;
	uint32 Ground = 0;
	uint32 Casters[3] = {};
	int32 Cycles = 0;
	bool bBeam = false;
	bool bAssembling = false;
	bool bSweep = false;
	double PeakLens = 0.;
	double PeakMirror = 0.;
	bool bDropped = false;
	bool bSplit = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveArcTowers, FAutomationTestBase*, Test, TSharedPtr<FArcTowersRun>, Run);

bool FObserveArcTowers::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 75.)
	{
		Test->AddError(FString::Printf(TEXT("Towers timeout phase %d"),Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto& Field = Router->Civilization->Elements;
	const FVector Center(-100.,-11400.,0.);
	const FVector Gun = Center + FVector(490.,0.,0.);
	auto Spawn = [&](FName Type, uint8 Seat, FVector At, int32 Health)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(At,FRotator::ZeroRotator);
		Unit->Initialize(Seat,Type);
		Unit->SetMaxHealth(Health);
		TArray<FString> Errors;
		FRealmBlockout::Dress(Unit,URealmCatalogAsset::LoadValidated(Errors));
		return Unit->GetEntityId();
	};
	if (!Run->Store)
	{
		auto Building = [&](FName Type, FVector At, int32 Health)
		{
			auto* Site = World->SpawnActor<ARealmBuilding>(At,FRotator::ZeroRotator);
			Site->Initialize(0,Type);
			Site->SetMaxHealth(Health);
			Field.RegisterTower(Site);
			TArray<FString> Errors;
			FRealmBlockout::Dress(Site,URealmCatalogAsset::LoadValidated(Errors));
			return Site->GetEntityId();
		};
		Run->Store = Building(TEXT("ARC_B04"), Center - FVector(490.,0.,0.), 950);
		Run->Prism = Building(TEXT("ARC_B05"), Gun, 820);
		// Keep every simulation clock aligned during charging, but exclude AI patrol orders from this scene.
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		for (int32 I = 0; I < 900; ++I)
		{
			Nav->Step();
		}
		Test->TestEqual(TEXT("One tower stores fifteen points after 45 s"), Field.Energy(0),15);
		Run->Air = Spawn(TEXT("FED_U10"),1,Gun + FVector(0.,-820.,0.),284);
		Fog->RefreshCurrent();
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(0.,130.,0.));
		FParse::Value(FCommandLine::Get(),TEXT("RealmTowersFrames="),Run->Prefix);
		Run->Timing.Start();
		Run->Since = Nav->SimulationStep();
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Towers phase %d step %lld reserve %d"),Run->Phase,Step,Field.Energy(0)));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"),*Run->Prefix,Run->Phase,Step),false,false);
	}
	auto Part = [](AActor* Actor,FName Tag)
	{
		const auto Found = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(),Tag);
		return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
	};
	auto* Store = Registry->Find(Run->Store);
	auto* Prism = Registry->Find(Run->Prism);
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("ReservoirRemnant")) || It->ActorHasTag(TEXT("PrismRemnant")))
			{
				++Count;
				auto* Top = Part(*It,TEXT("ReservoirRing2"));
				auto* Shard = Part(*It,TEXT("PrismFacet1"));
				Run->bDropped |= Top && Top->GetRelativeLocation().Z < 215. && !It->GetActorEnableCollision();
				Run->bSplit |= Shard && Shard->GetRelativeLocation().X < -172. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 44)
		{
			Test->TestTrue(TEXT("Rings fall and prism separates"),Run->bDropped && Run->bSplit);
			Test->TestTrue(TEXT("Clear both and remove reserve"), !Count && !Store && !Prism
				&& !Player->GetSelectedIds().Contains(Run->Prism) && !Field.Capacity(0) && !Field.Energy(0));
			Run->Timing.Report(Test,TEXT("ARC_B04_B05"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestTrue(TEXT("Both towers present"), Store && Prism))
	{
		return true;
	}
	auto* Ring = Part(Store,TEXT("ReservoirRing2"));
	auto* Mirror = Part(Store,TEXT("ReservoirMirror0"));
	auto* Dial = Part(Store,TEXT("ReservoirDial"));
	auto* Mount = Part(Prism,TEXT("PrismTurntable"));
	auto* Beam = Part(Prism,TEXT("PrismBeam"));
	auto* Lens = Part(Prism,TEXT("PrismLens"));
	if (!Test->TestTrue(TEXT("Tower assemblies"),Ring && Mirror && Dial && Mount && Beam && Lens))
	{
		return true;
	}
	for (const auto& Shot : Combat->RecentShots())
	{
		if (Shot.Source == Run->Prism)
		{
			Test->TestEqual(TEXT("Only fire at the staged ground unit"),Shot.Target,Run->Ground);
		}
	}
	auto Lit = [&]()
	{
		int32 Count = 0;
		for (auto* PartEntry : Store->GetComponentsByTag(UStaticMeshComponent::StaticClass(),TEXT("ReservoirGauge")))
		{
			Count += CastChecked<UStaticMeshComponent>(PartEntry)->IsVisible();
		}
		return Count;
	};
	auto Pick = [&](ARealmEntity* Target)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Target->GetActorLocation(),Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Target->GetEntityId());
	};
	if (Run->Phase == 0)
	{
		Run->bAssembling |= Ring->GetRelativeLocation().Z < 250. && Mount->GetRelativeScale3D().Z < .75;
		Run->bSweep |= Mount->GetRelativeRotation().Yaw > 40.;
		if (Age >= 71)
		{
			auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Air));
			Test->TestTrue(TEXT("Assemble and sweep without shooting aircraft"), Run->bAssembling && Run->bSweep
				&& Air && Air->GetHealth() == 284 && !Beam->IsVisible() && Mount->GetRelativeRotation().Yaw < -20.);
			Test->TestTrue(TEXT("Raised crown and advancing dial"), Ring->GetRelativeLocation().Z > 630.
				&& Dial->GetRelativeRotation().Yaw > 20. && Lit() == 16 && Field.Energy(0) == 16);
			if (Air)
			{
				Air->SetActorLocation(Center + FVector(-5400.,0.,0.));
			}
			Run->Ground = Spawn(TEXT("FED_U01"),1,Gun + FVector(0.,1120.,0.),340);
			Fog->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		auto* Ground = Cast<ARealmUnit>(Registry->Find(Run->Ground));
		if (!Test->TestNotNull(TEXT("Ground target"),Ground))
		{
			return true;
		}
		if (Beam->IsVisible() && !Run->bBeam)
		{
			const FVector Tip = Lens->GetSocketLocation(TEXT("Muzzle"));
			const FVector Hit = Beam->GetComponentTransform().TransformPosition({100.,0.,0.});
			Test->TestTrue(TEXT("Ray starts at moving optic and ends at visible ground target"),
				Beam->GetComponentLocation().Equals(Tip,1.) && (Tip - Gun).Y > 135.
				&& Hit.Equals(Ground->GetActorLocation() + FVector(0.,0.,95.),1.));
			++Run->Cycles;
			if (Run->Cycles == 3)
			{
				// Hide the firing site mid-pulse, before the next visibility refresh.
				auto* Rig = Prism->FindComponentByClass<URealmArcaneTowerVisual>();
				if (!Test->TestNotNull(TEXT("Prism visual"),Rig))
				{
					return true;
				}
				Prism->SetActorHiddenInGame(true);
				Rig->TickComponent(.01f,LEVELTICK_All,&Rig->PrimaryComponentTick);
				Prism->SetActorHiddenInGame(false);
				Rig->TickComponent(.01f,LEVELTICK_All,&Rig->PrimaryComponentTick);
				Test->TestFalse(TEXT("No residual beam when the tower reappears"),Beam->IsVisible());
			}
		}
		Run->bBeam = Beam->IsVisible();
		if (Age >= 54)
		{
			Test->AddInfo(FString::Printf(TEXT("Towers pulses %d HP %d"),Run->Cycles,Ground->GetHealth()));
			Test->TestTrue(TEXT("Three pulses, 35 per hit"), Run->Cycles == 3 && Ground->GetHealth() == 235);
			Ground->SetActorLocation(Center + FVector(-2340.,0.,0.));
			for (int32 I = 0; I < 3; ++I)
			{
				Run->Casters[I] = Spawn(*FString::Printf(TEXT("ARC_U0%d"),I + 3),0,
					Center + FVector(-930.,(I - 1)*490.,0.),122 - I * 9);
			}
			Fog->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4)
	{
		const int32 Index = Run->Phase - 2;
		const FName Ability(*FString::Printf(TEXT("ARC_A0%d"),Index + 3));
		if (Age >= 10 && !Field.Cooldown(Run->Casters[Index]))
		{
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Casters[Index]};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = Ability;
			if (Index == 2)
			{
				Order.TargetEntityId = Run->Ground;
			}
			else
			{
				Order.Destination = Center + FVector(-1100.,430.,0.);
			}
			if (!Test->TestTrue(TEXT("Real spell order"),Router->Submit(0,Order) == ERealmOrderResult::Accepted))
			{
				return true;
			}
		}
		if (Age >= 39)
		{
			const FName Names[] = {TEXT("ARC_B04_Drop"),TEXT("ARC_B04_Frost"),TEXT("ARC_B04_Bolt")};
			for (int32 I = 0; I < 3; ++I)
			{
				const auto* Sign = Part(Store,FName(*FString::Printf(TEXT("ReservoirSymbol%d"),I)));
				Test->TestTrue(TEXT("All three mirrors show last cast"), Sign && Sign->GetStaticMesh()->GetFName() == Names[Index]);
			}
			Test->AddInfo(FString::Printf(TEXT("Towers after %s: gauge %d, reserve %d, beam %d, bearing %.2f"),
				*Ability.ToString(), Lit(), Field.Energy(0), Beam->IsVisible(), Mount->GetRelativeRotation().Yaw));
			Test->TestEqual(TEXT("Last cast recorded"),Field.LastElement(0),Ability);
			Test->TestEqual(TEXT("Reserve matches dial"),Lit(),Field.Energy(0));
			Test->TestFalse(TEXT("No beam at distant target"),Beam->IsVisible());
			Test->TestTrue(TEXT("Scan within arc"), FMath::Abs(FRotator::NormalizeAxis(Mount->GetRelativeRotation().Yaw)) <= 63.);
			Next();
		}
	}
	else if (Run->Phase >= 5 && Run->Phase <= 7 && Age >= 22)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Pick towers independently"), Pick(Store) && Pick(Prism)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width[Run->Phase-5] * 50.,.1));
		if (Run->Phase == 7)
		{
			Test->TestTrue(TEXT("Hit towers"), Combat->ScheduleImpact(1,Run->Store,240,Step+1)
				&& Combat->ScheduleImpact(1,Run->Prism,230,Step+1));
		}
		Camera->SetViewWidth(Width[(Run->Phase - 4) % 3]);
		Next();
	}
	else if (Run->Phase == 8)
	{
		Run->PeakMirror = FMath::Max(Run->PeakMirror,FMath::Abs(Mirror->GetRelativeRotation().Roll));
		Run->PeakLens = FMath::Max(Run->PeakLens,FMath::Abs(Lens->GetRelativeRotation().Yaw));
		if (Age >= 27)
		{
			Test->AddInfo(FString::Printf(TEXT("Towers mirror/lens peaks %.2f %.2f final %.3f %.3f HP %d %d"),
				Run->PeakMirror,Run->PeakLens,Mirror->GetRelativeRotation().Roll,Lens->GetRelativeRotation().Yaw,
				CastChecked<ARealmBuilding>(Store)->GetHealth(),CastChecked<ARealmBuilding>(Prism)->GetHealth()));
			Test->TestEqual(TEXT("Store took the scheduled hit"),CastChecked<ARealmBuilding>(Store)->GetHealth(),710);
			Test->TestEqual(TEXT("Prism took the scheduled hit"),CastChecked<ARealmBuilding>(Prism)->GetHealth(),590);
			Test->TestTrue(TEXT("Mirror shakes and settles"),Run->PeakMirror > 2. && Mirror->GetRelativeRotation().IsNearlyZero());
			Test->TestTrue(TEXT("Lens deflects and settles"),Run->PeakLens > 2. && Lens->GetRelativeRotation().IsNearlyZero());
			Test->TestTrue(TEXT("Lethal impact"),Combat->ScheduleImpact(1,Run->Store,2000,Step+1)
				&& Combat->ScheduleImpact(1,Run->Prism,2000,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmArcTowersView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this,FName(TEXT("ARC")),2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveArcTowers(this,MakeShared<FArcTowersRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWorldBloomView, "GardenOfRealms.Art.WorldBloomViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FWorldBloomRun
{
	FArtFrameSample Timing;
	FString Prefix;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int64 Skipped = 0;
	uint32 Site = 0;
	uint32 Patient = 0;
	int32 Phase = 0;
	double Minimum = 90.;
	double Maximum = 0.;
	double Peak = 0.;
	bool bRaised = false;
	bool bHalf = false;
	bool bWilting = false;
	bool bScattered = false;
	int32 PulseCount = 0;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveWorldBloom, FAutomationTestBase*, Test, TSharedPtr<FWorldBloomRun>, Run);

bool FObserveWorldBloom::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	auto* Civ = Lines ? Lines->Civilization.Get() : nullptr;
	auto* State = World ? World->GetGameState<ARealmGameState>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 125.)
	{
		Test->AddError(FString::Printf(TEXT("WorldBloom timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Civ || !State || !State->Step() || State->Step() == Run->Last)
	{
		return false;
	}
	const int64 Step = State->Step();
	Run->Last = Step;
	const FVector Point(-100., -11900., 0.);
	const FVector Aim = Point + FVector(0., 1060., 0.);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto CastBloom = [&]()
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.DefinitionId = TEXT("EMR_A17");
		Order.Destination = Aim;
		Order.UnitIds = {Run->Site};
		return Router->Submit(0, Order);
	};
	if (!Run->Site)
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Point, FRotator::ZeroRotator);
		Run->Site = Site->Initialize(0, TEXT("EMR_B12"));
		Site->SetMaxHealth(2500);
		auto* Construction = World->GetSubsystem<URealmConstructionSubsystem>();
		Construction->Rules.OnBuilt.Broadcast(Site);
		auto* Unit = World->SpawnActor<ARealmUnit>(Aim, FRotator::ZeroRotator);
		Run->Patient = Unit->Initialize(0, TEXT("EMR_U14"));
		Unit->SetMaxHealth(1344);
		Unit->ApplyDamagePoints(1000);
		FRealmBlockout::Dress(Unit, Construction->Rules.GetData());
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Test->TestTrue(TEXT("Fresh flower requires full charge"), Civ->AbilityCooldown(*Site) == 3600
			&& CastBloom() == ERealmOrderResult::InvalidSource);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Point + FVector(340., 370., 0.));
		FParse::Value(FCommandLine::Get(), TEXT("RealmWorldBloomFrames="), Run->Prefix);
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	const int64 Frame = Step - Run->Skipped;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("WorldBloom phase %d step %lld frame %lld"), Run->Phase, Step, Frame));
		Run->Since = Step;
		++Run->Phase;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Frame), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	auto* Patient = Cast<ARealmUnit>(Registry->Find(Run->Patient));
	if (!Test->TestNotNull(TEXT("Mammoth remains in the healing area"), Patient))
	{
		return true;
	}
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("BloomRemnant")))
			{
				++Count;
				const auto* Cup = Part(*It, TEXT("BloomBowl"));
				const auto* Petal = Part(*It, TEXT("BloomPetal0"));
				const auto* Seeds = Part(*It, TEXT("BloomSeeds"));
				Run->bWilting |= Cup && Seeds && !It->GetActorEnableCollision()
					&& Cup->GetRelativeRotation().Roll > 60. && !Seeds->IsVisible();
				Run->bScattered |= Petal && Petal->GetRelativeLocation().Z < 100.;
			}
		}
		Test->TestTrue(TEXT("One wreck at most"), Count <= 1);
		if (Age >= 50)
		{
			Test->TestTrue(TEXT("Petals fall, bowl tips and selection clears"), Run->bWilting && Run->bScattered
				&& !Count && !Site && !Player->GetSelectedIds().Contains(Run->Site));
			Run->Timing.Report(Test, TEXT("EMR_B12"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("World tree altar"), Site))
	{
		return true;
	}
	const auto* Base = Part(Site, TEXT("BloomBase"));
	const auto* Trunk = Part(Site, TEXT("BloomStump"));
	const auto* Bowl = Part(Site, TEXT("BloomBowl"));
	const auto* Heart = Part(Site, TEXT("BloomHeart"));
	const auto* Seeds = Part(Site, TEXT("BloomSeeds"));
	const auto* Petal = Part(Site, TEXT("BloomPetal0"));
	if (!Test->TestTrue(TEXT("Assembled world bloom"), Base && Trunk && Bowl && Heart && Seeds && Petal))
	{
		return true;
	}
	const int32 Remaining = Civ->AbilityCooldown(*Site);
	const double Angle = -Petal->GetRelativeRotation().Pitch;
	const FVector Emitter = Heart->GetSocketLocation(TEXT("Emitter"));
	const auto* Area = Player->BattleView().Areas.FindByPredicate([](const auto& Cue) { return Cue.Ability == TEXT("EMR_A17"); });
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	if (Run->Phase < 5)
	{
		Test->TestTrue(TEXT("No premature seeds, ward or healing"), !Seeds->IsVisible() && !Area
			&& !Civ->Abilities.Protected(Run->Patient) && Patient->GetHealth() == 344);
	}
	if (Run->Phase == 0)
	{
		Run->bRaised |= Trunk->GetRelativeScale3D().Z > .67 && !Heart->IsVisible();
		if (Age >= 46)
		{
			Run->Minimum = FMath::Min(Run->Minimum, Angle);
			Run->Maximum = FMath::Max(Run->Maximum, Angle);
		}
		if (Age >= 108)
		{
			Test->TestTrue(TEXT("Stump lifts a breathing bud before charge"), Run->bRaised && Run->Maximum < 12.
				&& Run->Maximum - Run->Minimum > 2. && Emitter.Equals(Base->GetSocketLocation(TEXT("Emitter")), .2));
			Test->AddInfo(FString::Printf(TEXT("WorldBloom idle %.2f to %.2f emitter Z %.2f"),
				Run->Minimum, Run->Maximum, Emitter.Z - Point.Z));
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		// Compress only the waiting interval. Keep each authoritative charge step and label the capture separately.
		if (!Run->bHalf && FMath::Abs(Remaining - 1800) < 45)
		{
			Run->bHalf = true;
			Test->TestTrue(TEXT("Half charged petals are between idle and ready"), Angle > 20. && Angle < 33.);
			Test->AddInfo(FString::Printf(TEXT("WorldBloom partial %d angle %.2f"), Remaining, Angle));
		}
		if (Remaining > 0)
		{
			auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
			const int32 Extra = FMath::Min(24, Remaining);
			for (int32 I = 0; I < Extra; ++I)
			{
				Nav->Step();
			}
			Run->Skipped += Extra;
			Run->Last = Nav->SimulationStep();
		}
		else
		{
			Test->TestTrue(TEXT("Fully charged before launch"), Run->bHalf && Angle > 43. && Angle <= 45.1);
			Test->AddInfo(FString::Printf(TEXT("WorldBloom full %.2f skipped capture steps %lld"), Angle, Run->Skipped));
			for (int32 I = 0; I < 8; ++I)
			{
				const auto* Blade = Part(Site, *FString::Printf(TEXT("BloomPetal%d"), I));
				const FVector Radial = FRotator(0., I * 45., 0.).RotateVector(FVector::ForwardVector);
				Test->TestTrue(TEXT("Eight petals open radially"), Blade && Blade->IsVisible()
					&& FVector::DotProduct(Blade->GetUpVector(), Radial) > .67);
			}
			Run->Timing.Start();
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 26)
	{
		const int32 Widths[] = {45, 100, 180};
		Test->TestTrue(TEXT("Select charged bloom at each view width"), Pick(Widths[Run->Phase - 2]));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			if (!Test->TestTrue(TEXT("Launch once at a visible ally"), CastBloom() == ERealmOrderResult::Accepted
				&& CastBloom() == ERealmOrderResult::InvalidSource && Civ->AbilityCooldown(*Site) == 3600))
			{
				return true;
			}
			auto* Rig = Site->FindComponentByClass<URealmWorldBloomVisual>();
			if (!Test->TestNotNull(TEXT("Live bloom rig"), Rig))
			{
				return true;
			}
			// Exercise the frame between order acceptance and the next offline vision update.
			Rig->TickComponent(0.f, LEVELTICK_All, nullptr);
			Test->TestTrue(TEXT("Launch from the emitter before the next area update"),
				!Area && Seeds->IsVisible() && Seeds->GetComponentLocation().Equals(Emitter, .2));
			Test->TestTrue(TEXT("Compare identical impacts during and after protection"),
				Combat->ScheduleImpact(1, Run->Patient, 100, Step + 30)
				&& Combat->ScheduleImpact(1, Run->Patient, 100, Step + 250));
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		if (Seeds->IsVisible())
		{
			Run->Peak = FMath::Max(Run->Peak, Seeds->GetComponentLocation().Z - Emitter.Z);
		}
		if (Age >= 3 && Age < 240)
		{
			if (!Test->TestTrue(TEXT("Owner sees only the active restoration circle"), Area && Area->Radius == 1500
				&& Area->Center.Equals(Aim, .1) && Civ->Abilities.Protected(Run->Patient)))
			{
				return true;
			}
			const int32 Pulses = 12 - Area->Pulses;
			if (Pulses > Run->PulseCount)
			{
				Test->TestEqual(TEXT("One pulse per second"), Pulses, Run->PulseCount + 1);
				Run->PulseCount = Pulses;
			}
			const int32 Expected = 344 + 60 * Pulses - (Age >= 30 ? 80 : 0);
			if (!Test->TestEqual(TEXT("Healing and 20 percent reduction"), Patient->GetHealth(), Expected))
			{
				return true;
			}
		}
		if (Age >= 55 && Age < 240)
		{
			Test->TestTrue(TEXT("Petals reset while restoration continues"), !Seeds->IsVisible() && Angle < 12.);
		}
		if (Age >= 244)
		{
			Test->AddInfo(FString::Printf(TEXT("WorldBloom peak %.2f ward %d health %d cooldown %d"),
				Run->Peak, Civ->Abilities.Protected(Run->Patient), Patient->GetHealth(), Remaining));
			Test->TestTrue(TEXT("Seed flight and twelve pulses end, protection expires"),
				Run->Peak > 300. && !Seeds->IsVisible() && Run->PulseCount == 11 && !Area
				&& !Civ->Abilities.Protected(Run->Patient) && Patient->GetHealth() == 984 && Remaining > 3300);
			Next();
		}
	}
	else if (Run->Phase == 6 && Age >= 18)
	{
		Test->TestEqual(TEXT("Expired ward permits full hit"), Patient->GetHealth(), 884);
		Test->TestTrue(TEXT("Hit altar"), Combat->ScheduleImpact(1, Run->Site, 1400, Step + 1));
		Next();
	}
	else if (Run->Phase == 7 && Age >= 24)
	{
		Test->TestTrue(TEXT("Damaged cup carries emitter with it"), Site->GetHealth() == 1100
			&& FMath::IsNearlyEqual(Bowl->GetRelativeRotation().Roll, 12., .2)
			&& FMath::Abs(Emitter.Y - Point.Y) > 65. && !Seeds->IsVisible());
		Test->AddInfo(FString::Printf(TEXT("WorldBloom tilted %.2f emitter offset %.2f health %d"),
			Bowl->GetRelativeRotation().Roll, Emitter.Y - Point.Y, Site->GetHealth()));
		Next();
	}
	else if (Run->Phase == 8 && Age >= 10)
	{
		Test->TestTrue(TEXT("Fell altar"), Combat->ScheduleImpact(1, Run->Site, 2500, Step + 1));
		Next();
	}
	return false;
}

bool FRealmWorldBloomView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveWorldBloom(this, MakeShared<FWorldBloomRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAncientGroveView, "GardenOfRealms.Art.AncientGroveViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FAncientGroveRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Guard = 0;
	uint32 Job = 0;
	int32 PaidSteps = 0;
	int32 Delivered = 0;
	TSet<uint32> Seen;
	int64 BlockedSteps = 0;
	double MoteMin = 5000.;
	double MoteMax = -5000.;
	bool bRooted = false;
	bool bCrownFirst = false;
	bool bFell = false;
	bool bDark = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveAncientGrove, FAutomationTestBase*, Test, TSharedPtr<FAncientGroveRun>, Run);

bool FObserveAncientGrove::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 165.)
	{
		Test->AddError(FString::Printf(TEXT("Grove timeout in phase %d after %d deliveries"),Run->Phase,Run->Delivered));
		return true;
	}
	if (!Camera || !Combat || !Lines || !Lines->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center = TaixuProductionScenario::Center;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (!Run->Site)
	{
		if (!Test->TestTrue(TEXT("Advance to age three, require the shrine for U15, block the grove"),
			TaixuProductionScenario::StageSite(World,0,Run->Site,Run->Guard,TEXT("EMR_B11"),false)))
		{
			return true;
		}
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(240.,250.,0.));
		FParse::Value(FCommandLine::Get(),TEXT("RealmAncientGroveFrames="),Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("AncientGrove phase %d step %lld"),Run->Phase,Step));
		Run->Since = Step;
		++Run->Phase;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"),*Run->Prefix,Run->Phase,Step),false,false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(),Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	if (Run->Phase == 10)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("GroveRemnant")))
			{
				++Count;
				const auto* L = Part(*It, TEXT("GroveTrunkL"));
				const auto* R = Part(*It, TEXT("GroveTrunkR"));
				const auto* Lights = Part(*It, TEXT("GroveMotes"));
				Run->bFell |= L && R && !It->GetActorEnableCollision() && L->GetRelativeRotation().Pitch < -42.
					&& R->GetRelativeRotation().Pitch > 42.;
				Run->bDark |= Lights && !Lights->IsVisible();
			}
		}
		Test->TestTrue(TEXT("No duplicate grove remnant"), Count <= 1);
		if (Age >= 46)
		{
			Test->TestTrue(TEXT("Arches fold inwards, motes fade and selection clears"), Run->bFell && Run->bDark
				&& !Count && !Site && !Player->GetSelectedIds().Contains(Run->Site));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("EMR_B11"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Grove still present"), Site))
	{
		return true;
	}
	const auto* Base = Part(Site, TEXT("GroveBase"));
	const auto* RootL = Part(Site, TEXT("GroveRootL"));
	const auto* RootR = Part(Site, TEXT("GroveRootR"));
	const auto* TrunkL = Part(Site, TEXT("GroveTrunkL"));
	const auto* TrunkR = Part(Site, TEXT("GroveTrunkR"));
	const auto* CrownL = Part(Site, TEXT("GroveCrownL"));
	const auto* CrownR = Part(Site, TEXT("GroveCrownR"));
	const auto* CrackL = Part(Site, TEXT("GroveCrackL"));
	const auto* CrackR = Part(Site, TEXT("GroveCrackR"));
	const auto* Bridge = Part(Site, TEXT("GroveBridge"));
	const auto* Motes = Part(Site, TEXT("GroveMotes"));
	if (!Test->TestTrue(TEXT("All grove parts"), Base && RootL && RootR && TrunkL && TrunkR
		&& CrownL && CrownR && CrackL && CrackR && Bridge && Motes))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center,Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Contains(Run->Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width * 50.,.1);
	};
	const FVector Exit = Base->GetSocketLocation(TEXT("Exit"));
	const double Left = Base->GetSocketLocation(TEXT("CrownL")).X - CrownL->GetComponentLocation().X;
	const double Right = CrownR->GetComponentLocation().X - Base->GetSocketLocation(TEXT("CrownR")).X;
	const double Roll = Bridge->GetRelativeRotation().Roll;
	const FVector Landing = Bridge->GetSocketLocation(TEXT("Landing")) - Center;
	const bool bOpen = Left > 107.9 && Right > 107.9 && FMath::Abs(Roll) < .1;
	const bool bShut = FMath::Abs(Left) < .1 && FMath::Abs(Right) < .1 && FMath::Abs(Roll + 64.) < .1;
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const FName Types[] = {TEXT("EMR_U12"), TEXT("EMR_U13"), TEXT("EMR_U14"), TEXT("EMR_U15")};
	auto Recruit = [&](FName Type) -> ARealmUnit*
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
			if (Unit && !Run->Seen.Contains(Id) && Unit->GetDefinitionId() == Type)
			{
				return Unit;
			}
		}
		return nullptr;
	};
	if (Run->Phase == 0)
	{
		Run->bRooted |= RootL->GetRelativeScale3D().Z > .92 && RootR->GetRelativeScale3D().Z > .92
			&& TrunkL->GetRelativeScale3D().Z < .3 && TrunkR->GetRelativeScale3D().Z < .3;
		if (Age > 46 && Motes->IsVisible())
		{
			Run->MoteMin = FMath::Min(Run->MoteMin, Motes->GetRelativeLocation().Z);
			Run->MoteMax = FMath::Max(Run->MoteMax, Motes->GetRelativeLocation().Z);
		}
		if (Age >= 86)
		{
			Test->TestTrue(TEXT("Roots settle before trunks, grove lights drift"), Run->bRooted && bShut
				&& Run->MoteMax - Run->MoteMin > 12. && !CrackL->IsVisible() && !CrackR->IsVisible());
			Test->TestTrue(TEXT("Pick at 45 m"), Pick(45));
			Run->Job = TaixuProductionScenario::PrepareRecruit(Lines, 0, Run->Site, Types[0]);
			if (!Test->TestTrue(TEXT("Prepare first hunter"), Run->Job != 0))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		Run->bCrownFirst |= Left > 106. && Right > 106. && Roll < -63.;
		if (!Jobs.IsEmpty() && Jobs[0].Duration - Jobs[0].Steps <= 30)
		{
			Test->TestTrue(TEXT("Crowns clear the lane before the bridge moves"), Run->bCrownFirst);
			Test->TestTrue(TEXT("Pause before touchdown"), Lines->SetPaused(0, Run->Site, true));
			Run->PaidSteps = Jobs[0].Steps;
			Next();
		}
	}
	else if (Run->Phase == 2)
	{
		if (!Test->TestTrue(TEXT("Hold payment"), Jobs.Num() == 1 && Jobs[0].bPaused && Jobs[0].Steps == Run->PaidSteps))
		{
			return true;
		}
		const double Expected = -64. * (1. - FMath::SmoothStep(0., 32., 40. - (Jobs[0].Duration - Run->PaidSteps)));
		if (Age >= 5)
		{
			Test->TestTrue(TEXT("Frozen bridge angle follows paid work"), Roll > -63. && Roll < -1.
				&& FMath::Abs(Roll - Expected) < .1 && Left > 107.9 && Right > 107.9);
		}
		if (Age >= 24)
		{
			Test->AddInfo(FString::Printf(TEXT("Grove pause steps %d roll %.2f landing Z %.2f"), Run->PaidSteps, Roll, Landing.Z));
			Test->TestTrue(TEXT("Resume hunter"), Lines->SetPaused(0, Run->Site, false));
			Next();
		}
	}
	else if (Run->Phase == 3 && Age >= 12)
	{
		Test->TestTrue(TEXT("Bridge lowers after resume"), !Jobs.IsEmpty() && Jobs[0].Steps > Run->PaidSteps && Roll > -31.);
		Test->TestTrue(TEXT("Cancel before delivery"), Lines->Cancel(Run->Job));
		Next();
	}
	else if (Run->Phase == 4)
	{
		if (Run->Job && Age >= 25)
		{
			Test->TestTrue(TEXT("Cancel retracts the empty lane"), Jobs.IsEmpty() && bShut && !Recruit(Types[0]));
			if (!Test->TestTrue(TEXT("Restart hunter"), Lines->Queue(0, Run->Site, Types[0]) != 0))
			{
				return true;
			}
			Run->Job = 0;
		}
		if (!Run->Job && Jobs.Num() == 1 && Jobs[0].Steps == Jobs[0].Duration)
		{
			auto* Blocker = Registry->Find(Run->Guard);
			if (!Test->TestTrue(TEXT("Paid hunter waits, lane clear to ground"), Blocker && bOpen && !Recruit(Types[0])
				&& CrownL->Bounds.GetBox().Min.X >= Center.X - 500. && CrownR->Bounds.GetBox().Max.X <= Center.X + 500.
				&& Jobs[0].Steps == 460 && Landing.Equals({0.,472.,0.}, .2) && Exit.Equals(Center + FVector(0.,750.,0.), .2)))
			{
				return true;
			}
			if (!Run->BlockedSteps)
			{
				Run->BlockedSteps = Step;
			}
			if (Step - Run->BlockedSteps >= 24)
			{
				Test->AddInfo(FString::Printf(TEXT("Grove blocked %lld steps crown offsets %.2f %.2f landing %s"),
					Step - Run->BlockedSteps, Left, Right, *Landing.ToString()));
				Blocker->SetActorLocation(Center + FVector(0.,1520.,0.));
				Next();
			}
		}
	}
	else if (Run->Phase == 5)
	{
		if (auto* Unit = Recruit(Types[Run->Delivered]))
		{
			Test->AddInfo(FString::Printf(TEXT("Grove delivered %s step %lld offset %s roll %.2f"), *Unit->GetDefinitionId().ToString(),
				Step, *(Unit->GetActorLocation() - Center).ToString(), Roll));
			Test->TestTrue(TEXT("Delivered on the lowered bridge axis"), Jobs.IsEmpty() && Left > 105. && Right > 105.
				&& FMath::Abs(Roll) < .1 && Unit->GetActorLocation().Equals(Exit, .2));
			Run->Seen.Add(Unit->GetEntityId());
			Unit->SetActorLocation(Center + FVector(-960. + 640. * Run->Delivered,1180.,0.));
			++Run->Delivered;
			if (Run->Delivered == 4)
			{
				Test->TestEqual(TEXT("Only one avatar per seat"), Lines->Queue(0,Run->Site,Types[3]), 0u);
				Next();
			}
			else if (!Test->TestTrue(TEXT("Queue next elite"), TaixuProductionScenario::PrepareRecruit(Lines,0,Run->Site,Types[Run->Delivered]) != 0))
			{
				return true;
			}
		}
	}
	else if (Run->Phase == 6 && Age >= 27)
	{
		Test->TestTrue(TEXT("All four deployed and lane reset"),Run->Seen.Num() == 4 && bShut);
		for (const FName Type : Types)
		{
			Test->TestNull(TEXT("No duplicate recruit"),Recruit(Type));
		}
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"),Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 8 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"),Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Damage grove"), Combat->ScheduleImpact(1, Run->Site, 800, Step + 1));
		Next();
	}
	else if (Run->Phase == 9 && Age >= 32)
	{
		Test->TestTrue(TEXT("Both trunks split, exit stays fixed"), Site->GetHealth() == 1500
			&& CrackL->IsVisible() && CrackR->IsVisible() && Exit.Equals(Center + FVector(0.,750.,0.), .1));
		Test->TestTrue(TEXT("Destroy grove"), Combat->ScheduleImpact(1, Run->Site, 3000, Step + 1));
		Next();
	}
	return false;
}

bool FRealmAncientGroveView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this,FName(TEXT("EMR")),2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveAncientGrove(this,MakeShared<FAncientGroveRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMigrationCampView, "GardenOfRealms.Art.MigrationCampViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FMigrationCampRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	double InitialYaw = 0.;
	double FlameMin = 10.;
	double FlameMax = 0.;
	double FlagMin = 180.;
	double FlagMax = -180.;
	double RibbonHeight = 0.;
	FString Prefix;
	bool bFolding = false;
	bool bTentBeforeFlag = false;
	bool bSank = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveMigrationCamp, FAutomationTestBase*, Test, TSharedPtr<FMigrationCampRun>, Run);

bool FObserveMigrationCamp::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("MigrationCamp timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Camp catalog"), Data))
		{
			return true;
		}
		auto* Camp = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Run->Station = Camp->Initialize(0, TEXT("EMR_B10"));
		Camp->SetMaxHealth(1450);
		FRealmBlockout::Dress(Camp, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmMigrationCampFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("MigrationCamp phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center + FVector(260.,200.,0.));
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("MigrationCampRemnant")))
			{
				++Count;
				const auto* Roof = Part(*It, TEXT("MigrationCampRoof"));
				const auto* Flame = Part(*It, TEXT("MigrationCampFire"));
				Run->bSank |= Roof && Flame && !Flame->IsVisible() && Roof->GetRelativeScale3D().Z < .24
					&& Roof->GetRelativeLocation().Z < 45. && !It->GetActorEnableCollision();
			}
		}
		Test->TestTrue(TEXT("At most one camp remnant"), Count <= 1);
		if (Age >= 44)
		{
			Test->TestTrue(TEXT("Roof crumpled and campfire went out"), Run->bSank);
			Test->TestEqual(TEXT("Remnants cleared"), Count, 0);
			Test->TestTrue(TEXT("Camp removed and deselected"), !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("EMR_B10"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Camp"), Station))
	{
		return true;
	}
	const auto* Base = Part(Station, TEXT("MigrationCampBase"));
	const auto* Tent = Part(Station, TEXT("MigrationCampTent"));
	const auto* Roof = Part(Station, TEXT("MigrationCampRoof"));
	const auto* Watch = Part(Station, TEXT("MigrationCampWatch"));
	const auto* Flag = Part(Station, TEXT("MigrationCampFlag"));
	const auto* Fire = Part(Station, TEXT("MigrationCampFire"));
	const auto* Left = Part(Station, TEXT("MigrationCampRibbonL"));
	const auto* Right = Part(Station, TEXT("MigrationCampRibbonR"));
	if (!Test->TestTrue(TEXT("Complete camp assembly"), Base && Tent && Roof && Watch && Flag && Fire && Left && Right))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	auto SpreadIs = [&](double Expected)
	{
		return FMath::IsNearlyEqual(Left->GetRelativeScale3D().X, Expected, .01)
			&& FMath::IsNearlyEqual(Right->GetRelativeScale3D().X, Expected, .01);
	};
	if (Run->Phase == 0)
	{
		Run->bFolding |= Tent->GetRelativeScale3D().Z < .65 && !Flag->IsVisible();
		Run->bTentBeforeFlag |= Roof->GetRelativeScale3D().Z > .93 && !Flag->IsVisible();
		if (Age >= 55)
		{
			Test->TestTrue(TEXT("Tent opens before the high pennant"), Run->bFolding && Run->bTentBeforeFlag
				&& Flag->IsVisible() && Watch->IsVisible() && Fire->IsVisible() && SpreadIs(.28)
				&& Watch->GetComponentLocation().Equals(Base->GetSocketLocation(TEXT("Sensor")), .1));
			Run->InitialYaw = Watch->GetRelativeRotation().Yaw;
			Run->RibbonHeight = Left->GetRelativeLocation().Z;
			Test->TestTrue(TEXT("Pick at 45 m"), Pick(45));
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		Run->FlameMin = FMath::Min(Run->FlameMin, Fire->GetRelativeScale3D().Z);
		Run->FlameMax = FMath::Max(Run->FlameMax, Fire->GetRelativeScale3D().Z);
		Run->FlagMin = FMath::Min(Run->FlagMin, Flag->GetRelativeRotation().Yaw);
		Run->FlagMax = FMath::Max(Run->FlagMax, Flag->GetRelativeRotation().Yaw);
		if (Age >= 38)
		{
			const double Sweep = FMath::Abs(FMath::FindDeltaAngleDegrees(Run->InitialYaw, Watch->GetRelativeRotation().Yaw));
			Test->AddInfo(FString::Printf(TEXT("Camp sweep %.2f flag %.2f fire %.2f to %.2f ribbon %.2f"),
				Sweep, Run->FlagMax - Run->FlagMin, Run->FlameMin, Run->FlameMax, Left->GetRelativeScale3D().X));
			Test->TestTrue(TEXT("Stationary pivot, rotating watch, wind, flame and selected streamers"), Sweep > 75.
				&& Watch->GetComponentLocation().Equals(Base->GetSocketLocation(TEXT("Sensor")), .1)
				&& Run->FlameMax - Run->FlameMin > .1 && Run->FlagMax - Run->FlagMin > 4. && SpreadIs(1.));
			Camera->SetViewWidth(100);
			Next();
		}
	}
	else if (Run->Phase == 2 && Age >= 32)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 3 && Age >= 32)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Player->SelectScreen(FVector2D(50.,50.),FVector2D(50.,50.),false,false);
		Camera->SetViewWidth(45);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 24)
	{
		Test->TestTrue(TEXT("Deselect retracts both boundary streamers"), SpreadIs(.28));
		Test->TestTrue(TEXT("Return to camp"), Pick(45));
		Test->TestTrue(TEXT("Hit camp"), Combat->ScheduleImpact(1, Run->Station, 800, Step + 1));
		Next();
	}
	else if (Run->Phase == 5 && Age >= 40)
	{
		Test->AddInfo(FString::Printf(TEXT("Camp damaged HP %d ribbons %.2f -> %.2f %.2f"),
			Station->GetHealth(), Run->RibbonHeight, Left->GetRelativeLocation().Z, Right->GetRelativeLocation().Z));
		Test->TestTrue(TEXT("Both cords fall without moving the watch"), Station->GetHealth() == 650
			&& Left->GetRelativeLocation().Z < Run->RibbonHeight - 35.
			&& Right->GetRelativeLocation().Z < Run->RibbonHeight - 35.
			&& Watch->GetComponentLocation().Equals(Base->GetSocketLocation(TEXT("Sensor")), .1));
		Test->TestTrue(TEXT("Destroy camp"), Combat->ScheduleImpact(1, Run->Station, 2000, Step + 1));
		Next();
	}
	return false;
}

bool FRealmMigrationCampView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveMigrationCamp(this, MakeShared<FMigrationCampRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWindTreeView, "GardenOfRealms.Art.WindTreeViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FWindTreeRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Ground = 0;
	uint32 Air = 0;
	int32 Cycles = 0;
	bool bDraw = false;
	bool bRelease = false;
	bool bSplit = false;
	bool bShook = false;
	bool bTurn = false;
	FString Prefix;
	bool bDropped = false;
	bool bFolded = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveWindTree, FAutomationTestBase*, Test, TSharedPtr<FWindTreeRun>, Run);

bool FObserveWindTree::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("WindTree timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();

	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("EMR_B09"), Center, 1000);
		auto* Ground = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-670.,0.), FRotator::ZeroRotator);
		Run->Ground = Ground->Initialize(1, TEXT("NGT_U01"));
		Ground->SetMaxHealth(340);
		FRealmBlockout::Dress(Ground,Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmWindTreeFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("WindTree phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center + FVector(300.,230.,0.));
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("WindRemnant")))
			{
				++Count;
				const auto* Vane = Part(*It,TEXT("WindVane"));
				const auto* Top = Part(*It,TEXT("WindUpper"));
				const auto* Bottom = Part(*It,TEXT("WindLower"));
				Run->bDropped |= Vane && Vane->GetRelativeLocation().Z < 100. && !It->GetActorEnableCollision();
				Run->bSplit |= Top && Bottom && FVector::Dist(Top->GetComponentLocation(),Bottom->GetComponentLocation()) > 165.;
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Bow splits, vane falls, wreck clears and deselects"), Run->bDropped && Run->bSplit && !Count
				&& !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("EMR_B09"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Grip = Part(Station,TEXT("WindGrip"));
	auto* Vane = Part(Station,TEXT("WindVane"));
	auto* Ground = Cast<ARealmUnit>(Registry->Find(Run->Ground));
	auto* Upper = Part(Station,TEXT("WindUpper"));
	auto* Lower = Part(Station,TEXT("WindLower"));
	auto* Arrow = Part(Station,TEXT("WindArrow"));
	if (!Test->TestTrue(TEXT("Bow and nearby ground unit"),Grip && Vane && Ground && Upper && Lower && Arrow))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const FVector Tip = Grip->GetSocketLocation(TEXT("Muzzle")) - Center;
	const FVector Nock = Arrow->GetComponentLocation();
	const FVector Pivot = Grip->GetComponentLocation();
	const double Draw = FVector::Dist(Pivot,Nock);
	const double Span = FVector::Dist(Upper->GetSocketLocation(TEXT("Notch")),Lower->GetSocketLocation(TEXT("Notch")));
	if (Grip->IsVisible())
	{
		for (const auto* End : {TEXT("Upper"),TEXT("Lower")})
		{
			const auto* Cord = Part(Station,*FString::Printf(TEXT("WindString%s"),End));
			const auto* Limb = FName(End) == TEXT("Upper") ? Upper : Lower;
			if (!Test->TestTrue(TEXT("Moving cord follows its notch and the arrow nock"), Cord
				&& Cord->GetComponentLocation().Equals(Nock,.2)
				&& Cord->GetComponentTransform().TransformPosition({0.,0.,100.}).Equals(Limb->GetSocketLocation(TEXT("Notch")),.2)))
			{
				return true;
			}
		}
	}
	if (Run->Phase == 0)
	{
		Run->bFolded |= Grip->IsVisible() && !Vane->IsVisible();
		Run->bTurn |= Age > 34 && FMath::Abs(Vane->GetRelativeRotation().Yaw) > 45.;
		if (Age >= 66)
		{
			Test->TestTrue(TEXT("Raise bow before turning vane and ignore ground"),Run->bFolded && Run->bTurn
				&& Ground->GetHealth() == 340 && Tip.Equals({185.,0.,440.},.1) && Pick(45));
			auto* Air = World->SpawnActor<ARealmUnit>(Center + FVector(0.,1120.,1200.),FRotator::ZeroRotator);
			Run->Air = Air->Initialize(1,TEXT("ARC_U10"));
			Air->SetMaxHealth(1200);
			TArray<FString> Errors;
			FRealmBlockout::Dress(Air,URealmCatalogAsset::LoadValidated(Errors));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Air));
		if (!Test->TestNotNull(TEXT("Airborne target"),Air))
		{
			return true;
		}
		if (Tip.Y > 145. && Tip.Z > 528. && Draw > 134. && Span < 295. && Arrow->IsVisible()
			&& Grip->GetForwardVector().Equals((Air->GetActorLocation() - Pivot).GetSafeNormal(),.012))
		{
			if (Run->Cycles >= 3)
			{
				Test->AddInfo(FString::Printf(TEXT("WindTree cycles %d ground HP %d air HP %d draw %.2f span %.2f"),
					Run->Cycles,Ground->GetHealth(),Air->GetHealth(),Draw,Span));
				Test->TestTrue(TEXT("Only aircraft take damage"),Ground->GetHealth() == 340 && Air->GetHealth() < 1200);
				auto* Rig = Station->FindComponentByClass<URealmWindTreeVisual>();
				if (!Test->TestNotNull(TEXT("Wind rig"),Rig))
				{
					return true;
				}
				Station->SetActorHiddenInGame(true);
				Rig->TickComponent(.01f,LEVELTICK_All,nullptr);
				Station->SetActorHiddenInGame(false);
				Test->TestTrue(TEXT("Hidden source clears aim immediately"),Grip->GetForwardVector().Equals(FVector::ForwardVector,.01)
					&& Arrow->IsVisible() && Arrow->GetComponentLocation().Equals(Center + FVector(-80.,0.,440.),.1));
				Air->SetActorLocation(Center + FVector(0.,2650.,1200.));
				World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
				Next();
				return false;
			}
			Run->bDraw = true;
		}
		Run->bRelease |= Run->bDraw && !Arrow->IsVisible() && Draw < 90. && Span > 323.;
		if (Run->bRelease && Arrow->IsVisible() && FMath::Abs(Draw - 80.) < .2)
		{
			Run->bDraw = Run->bRelease = false;
			++Run->Cycles;
		}
		if (Age >= 160)
		{
			Test->AddError(FString::Printf(TEXT("Missing wind cycles %d ground %d air %d draw %.1f span %.1f"),
				Run->Cycles,Ground->GetHealth(),Air->GetHealth(),Draw,Span));
			return true;
		}
	}
	else if (Run->Phase == 2 && Age >= 40)
	{
		Test->TestTrue(TEXT("Reset once the target leaves range"), Tip.Equals({185.,0.,440.},.1) && Arrow->IsVisible()
			&& Ground->GetHealth() == 340 && !Combat->RecentShots().ContainsByPredicate(
				[&](const FRealmShot& Shot) { return Shot.Source == Run->Station; }));
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 3 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit tree"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bShook |= Vane->GetUpVector().Size2D() > .08;
		if (Age >= 35)
		{
			Test->TestTrue(TEXT("Damaged vane shakes then settles"), Station->GetHealth() == 600 && Run->bShook
				&& Vane->GetUpVector().Size2D() < .05);
			Test->TestTrue(TEXT("Destroy tree"),Combat->ScheduleImpact(1,Run->Station,2000,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmWindTreeView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveWindTree(this, MakeShared<FWindTreeRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmThunderArrayView, "GardenOfRealms.Art.ThunderArrayViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FThunderArrayRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Ground = 0;
	uint32 Air = 0;
	int32 Cycles = 0;
	bool bGathered = false;
	bool bSpread = false;
	bool bDark = false;
	bool bShook = false;
	bool bSway = false;
	FString Prefix;
	bool bDropped = false;
	bool bFolded = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveThunderArray, FAutomationTestBase*, Test, TSharedPtr<FThunderArrayRun>, Run);

bool FObserveThunderArray::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("ThunderArray timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();

	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("TAI_B09"), Center, 1000);
		auto* Ground = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-670.,0.), FRotator::ZeroRotator);
		Run->Ground = Ground->Initialize(1, TEXT("NGT_U01"));
		Ground->SetMaxHealth(340);
		FRealmBlockout::Dress(Ground,Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmThunderArrayFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("ThunderArray phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center + FVector(300.,230.,0.));
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("ThunderRemnant")))
			{
				++Count;
				const auto* Needle = Part(*It,TEXT("ThunderNeedle0"));
				const auto* Ring = Part(*It,TEXT("ThunderRing"));
				const int32 Lamp = Ring ? Ring->GetMaterialIndex(TEXT("lamp")) : INDEX_NONE;
				Run->bDropped |= Needle && Needle->GetUpVector().Z < -.1 && !It->GetActorEnableCollision();
				Run->bDark |= Lamp != INDEX_NONE && Ring->GetMaterial(Lamp) && Ring->GetMaterial(Lamp) != Ring->GetStaticMesh()->GetMaterial(Lamp);
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Needles fall, ring extinguishes, wreck clears and deselects"), Run->bDropped && Run->bDark && !Count
				&& !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("TAI_B09"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Spindle = Part(Station,TEXT("ThunderSpindle"));
	auto* Ring = Part(Station,TEXT("ThunderRing"));
	auto* Ground = Cast<ARealmUnit>(Registry->Find(Run->Ground));
	auto* First = Part(Station,TEXT("ThunderNeedle0"));
	auto* Last = Part(Station,TEXT("ThunderNeedle5"));
	if (!Test->TestTrue(TEXT("Crown and nearby ground unit"), Spindle && Ring && Ground && First && Last))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const FVector Tip = Spindle->GetSocketLocation(TEXT("Muzzle")) - Center;
	double MeanRadius = 0.;
	double MeanY = 0.;
	for (int32 I = 0; I < 6; ++I)
	{
		const auto* Needle = Part(Station,*FString::Printf(TEXT("ThunderNeedle%d"),I));
		if (!Test->TestNotNull(TEXT("Articulated needle"),Needle))
		{
			return true;
		}
		const FVector Point = Needle->GetSocketLocation(TEXT("Tip")) - Center;
		MeanY += Point.Y / 6.;
		MeanRadius += FVector::Dist2D(Point,FVector(Tip.X,Tip.Y,0.) * .71) / 6.;
	}
	if (Run->Phase == 0)
	{
		Run->bFolded |= First->IsVisible() && !Last->IsVisible();
		Run->bSway |= Age > 34 && First->GetUpVector().Size2D() > .03;
		if (Age >= 66)
		{
			Test->TestTrue(TEXT("Raise needles in order, sway and ignore ground"),Run->bFolded && Run->bSway
				&& Ground->GetHealth() == 340 && Tip.Equals({0.,0.,812.},.1) && Pick(45));
			auto* Air = World->SpawnActor<ARealmUnit>(Center + FVector(0.,1120.,1200.),FRotator::ZeroRotator);
			Run->Air = Air->Initialize(1,TEXT("ARC_U10"));
			Air->SetMaxHealth(1200);
			TArray<FString> Errors;
			FRealmBlockout::Dress(Air,URealmCatalogAsset::LoadValidated(Errors));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Air));
		if (!Test->TestNotNull(TEXT("Airborne target"),Air))
		{
			return true;
		}
		if (Tip.Y > 115. && MeanY > 81. && MeanRadius < 105. && FMath::Abs(Tip.X) < 2.)
		{
			if (Run->Cycles >= 3)
			{
				Test->AddInfo(FString::Printf(TEXT("ThunderArray cycles %d ground HP %d air HP %d tip Y %.2f radius %.2f"),
					Run->Cycles,Ground->GetHealth(),Air->GetHealth(),Tip.Y,MeanRadius));
				Test->TestTrue(TEXT("Only aircraft take damage"),Ground->GetHealth() == 340 && Air->GetHealth() < 1200);
				auto* Rig = Station->FindComponentByClass<URealmThunderArrayVisual>();
				if (!Test->TestNotNull(TEXT("Thunder rig"),Rig))
				{
					return true;
				}
				Station->SetActorHiddenInGame(true);
				Rig->TickComponent(.01f,LEVELTICK_All,nullptr);
				Station->SetActorHiddenInGame(false);
				Test->TestTrue(TEXT("Hidden source clears aim immediately"),First->GetUpVector().Equals(FVector::UpVector,.01)
					&& Last->GetUpVector().Equals(FVector::UpVector,.01) && Spindle->GetUpVector().Equals(FVector::UpVector,.01));
				Air->SetActorLocation(Center + FVector(0.,2650.,1200.));
				World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
				Next();
				return false;
			}
			Run->bGathered = true;
		}
		Run->bSpread |= Run->bGathered && MeanRadius > 192.;
		if (Run->bSpread && MeanRadius < 155. && Tip.Size2D() < 1.)
		{
			Run->bGathered = Run->bSpread = false;
			++Run->Cycles;
		}
		if (Age >= 160)
		{
			Test->AddError(FString::Printf(TEXT("Missing thunder cycles %d ground %d air %d tip %.1f radius %.1f"),
				Run->Cycles,Ground->GetHealth(),Air->GetHealth(),Tip.Y,MeanRadius));
			return true;
		}
	}
	else if (Run->Phase == 2 && Age >= 40)
	{
		Test->TestTrue(TEXT("Return upright once the target leaves range"), Tip.Size2D() < 1.
			&& Ground->GetHealth() == 340 && !Combat->RecentShots().ContainsByPredicate(
				[&](const FRealmShot& Shot) { return Shot.Source == Run->Station; }));
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 3 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit array"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bShook |= First->GetUpVector().Size2D() > .063 || Last->GetUpVector().Size2D() > .063;
		if (Age >= 35)
		{
			Test->TestTrue(TEXT("Damaged crown shakes then settles"), Station->GetHealth() == 600 && Run->bShook
				&& First->GetUpVector().Size2D() < .05);
			Test->TestTrue(TEXT("Destroy array"),Combat->ScheduleImpact(1,Run->Station,2000,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmThunderArrayView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveThunderArray(this, MakeShared<FThunderArrayRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordWardView, "GardenOfRealms.Art.SwordWardViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSwordWardRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Ground = 0;
	uint32 Air = 0;
	int32 Cycles = 0;
	bool bFlying = false;
	bool bConverged = false;
	bool bChecked = false;
	bool bShook = false;
	bool bOrbited = false;
	FString Prefix;
	bool bDropped = false;
	bool bFolded = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSwordWard, FAutomationTestBase*, Test, TSharedPtr<FSwordWardRun>, Run);

bool FObserveSwordWard::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("SwordWard timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();

	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("TAI_B05"), Center, 820);
		auto* Air = World->SpawnActor<ARealmUnit>(Center + FVector(-680.,0.,0.), FRotator::ZeroRotator);
		Run->Air = Air->Initialize(1, TEXT("ARC_U10"));
		Air->SetMaxHealth(284);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmSwordWardFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("SwordWard phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center + FVector(0.,240.,0.));
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("WardRemnant")))
			{
				++Count;
				auto* Rack = Part(*It, TEXT("WardRack1"));
				Run->bDropped |= Rack && Rack->GetRelativeRotation().Roll > 65. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Rack toppled, wreck cleared and deselected"), Run->bDropped && !Count
				&& !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("TAI_B05"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Base = Part(Station, TEXT("WardBase"));
	auto* Rack = Part(Station, TEXT("WardRack1"));
	auto* Blade = Part(Station, TEXT("WardBlade0"));
	auto* Left = Part(Station, TEXT("WardBlade1"));
	auto* Right = Part(Station, TEXT("WardBlade2"));
	auto* Patrol = Part(Station, TEXT("WardPatrol0"));
	auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Air));
	if (!Test->TestTrue(TEXT("Live ward and air target"), Base && Rack && Blade && Left && Right && Patrol && Air))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const auto Tip = Base->GetSocketLocation(TEXT("Muzzle")) - Center;
	const double Slide = Blade->GetRelativeLocation().X;
	if (Run->Phase == 0)
	{
		Run->bFolded |= Rack->GetRelativeLocation().Y < 40.;
		Run->bOrbited |= Patrol->GetRelativeRotation().Yaw < -80.;
		if (Age >= 66)
		{
			Test->TestTrue(TEXT("Spread racks, orbit and ignore nearby aircraft"), Run->bFolded && Run->bOrbited
				&& Rack->GetRelativeLocation().Y > 85. && Air->GetHealth() == 284 && Slide < .1 && Pick(45));
			auto* Target = World->SpawnActor<ARealmUnit>(Center + FVector(0.,1120.,0.), FRotator::ZeroRotator);
			Run->Ground = Target->Initialize(1, TEXT("NGT_U01"));
			Target->SetMaxHealth(340);
			TArray<FString> Errors;
			FRealmBlockout::Dress(Target, URealmCatalogAsset::LoadValidated(Errors));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		auto* Target = Cast<ARealmUnit>(Registry->Find(Run->Ground));
		if (!Test->TestNotNull(TEXT("Ground target"), Target))
		{
			return true;
		}
		if (Slide > 870. && Tip.Y > 180. && FMath::Abs(Tip.X) < 2.)
		{
			Run->bFlying = true;
			Run->bConverged |= Left->GetRelativeLocation().X > 850. && Right->GetRelativeLocation().X > 850.
				&& FVector::Dist2D(Left->GetComponentLocation(),Right->GetComponentLocation()) > 100.
				&& FVector::Dist2D(Left->GetComponentTransform().TransformPosition(FVector(143.,0.,0.)),
					Right->GetComponentTransform().TransformPosition(FVector(143.,0.,0.))) < 25.;
			Test->TestTrue(TEXT("Level flight"), FMath::Abs(Blade->GetComponentLocation().Z - 154.) < 1.);
		}
		if (Run->bChecked && Run->Cycles == 3 && Slide > 450.)
		{
			auto* Rig = Station->FindComponentByClass<URealmSwordWardVisual>();
			if (!Test->TestNotNull(TEXT("Ward rig"), Rig))
			{
				return true;
			}
			Station->SetActorHiddenInGame(true);
			Rig->TickComponent(.01f, LEVELTICK_All, nullptr);
			Station->SetActorHiddenInGame(false);
			Test->TestTrue(TEXT("Hidden source immediately retracts every blade"), Blade->GetRelativeLocation().X < .1
				&& Left->GetRelativeLocation().X < .1 && Right->GetRelativeLocation().X < .1);
			Target->SetActorLocation(Center + FVector(0.,2250.,0.));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Next();
			return false;
		}
		if (Run->bFlying && Slide < .1 && Left->GetRelativeLocation().X < 1. && Right->GetRelativeLocation().X < 1.)
		{
			Run->bFlying = false;
			++Run->Cycles;
		}
		if (Age >= 58 && !Run->bChecked)
		{
			Run->bChecked = true;
			Test->AddInfo(FString::Printf(TEXT("SwordWard cycles %d ground HP %d air HP %d"), Run->Cycles, Target->GetHealth(), Air->GetHealth()));
			Test->TestTrue(TEXT("Ground only, three full volleys"), Run->Cycles == 3 && Run->bConverged
				&& Target->GetHealth() == 235 && Air->GetHealth() == 284);
		}
		if (Age >= 85)
		{
			Test->AddError(TEXT("No fourth launch for visibility check"));
			return true;
		}
	}
	else if (Run->Phase == 2 && Age >= 40)
	{
		Test->TestTrue(TEXT("Dock when target leaves reach"), FMath::Abs(Base->GetRelativeRotation().Yaw) < 1.
			&& Slide < .1 && Air->GetHealth() == 284 && !Combat->RecentShots().ContainsByPredicate(
				[&](const FRealmShot& Shot) { return Shot.Source == Run->Station; }));
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 3 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit ward"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bShook |= FMath::Abs(Rack->GetRelativeRotation().Roll) > .5;
		if (Age >= 35)
		{
			Test->TestTrue(TEXT("Damaged mount shakes then settles"), Station->GetHealth() == 420 && Run->bShook
				&& FMath::Abs(Rack->GetRelativeRotation().Roll) < .01);
			Test->TestTrue(TEXT("Destroy ward"), Combat->ScheduleImpact(1, Run->Station, 2000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmSwordWardView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSwordWard(this, MakeShared<FSwordWardRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmVineTowerView, "GardenOfRealms.Art.VineTowerViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FVineTowerRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Ground = 0;
	uint32 Air = 0;
	int32 Cycles = 0;
	bool bFlying = false;
	bool bRewound = false;
	bool bReleased = false;
	bool bFlexed = false;
	bool bChecked = false;
	bool bShook = false;
	bool bScanned = false;
	FString Prefix;
	bool bDropped = false;
	bool bFolded = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveVineTower, FAutomationTestBase*, Test, TSharedPtr<FVineTowerRun>, Run);

bool FObserveVineTower::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("VineTower timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();

	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("EMR_B05"), Center, 820);
		auto* Air = World->SpawnActor<ARealmUnit>(Center + FVector(-680.,0.,0.), FRotator::ZeroRotator);
		Run->Air = Air->Initialize(1, TEXT("ARC_U10"));
		Air->SetMaxHealth(284);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmVineTowerFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("VineTower phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center + FVector(0.,240.,0.));
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("VineRemnant")))
			{
				++Count;
				auto* Rack = Part(*It, TEXT("VinePlatform"));
				Run->bDropped |= Rack && Part(*It, TEXT("VineString")) && !Part(*It, TEXT("VineString"))->IsVisible()
					&& Rack->GetRelativeRotation().Roll > 65. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Rack toppled, wreck cleared and deselected"), Run->bDropped && !Count
				&& !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("EMR_B05"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Base = Part(Station, TEXT("VineStock"));
	auto* Rack = Part(Station, TEXT("VinePlatform"));
	auto* Bolt = Part(Station, TEXT("VineBolt"));
	auto* String = Part(Station, TEXT("VineString"));
	auto* Spool = Part(Station, TEXT("VineSpool"));
	auto* Vines = Part(Station, TEXT("VineVines"));
	auto* Limbs = Part(Station, TEXT("VineLimbs"));
	auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Air));
	if (!Test->TestTrue(TEXT("Live bow, strings and air target"), Base && Rack && Bolt && String && Spool && Vines && Limbs && Air))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel = FVector2D::ZeroVector;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const auto Tip = Base->GetSocketLocation(TEXT("Muzzle")) - Center;
	const double Slide = Bolt->GetRelativeLocation().X + 78.;
	if (Run->Phase == 0)
	{
		Run->bFolded |= Rack->GetRelativeScale3D().Z < .6 && Vines->GetRelativeScale3D().Z < .6;
		Run->bScanned |= FMath::Abs(Base->GetRelativeRotation().Yaw) > 25.;
		if (Age >= 66)
		{
			Test->TestTrue(TEXT("Raise post, bind vines, scan and ignore nearby aircraft"), Run->bFolded && Run->bScanned
				&& Rack->GetRelativeScale3D().Z > .99 && Vines->GetRelativeScale3D().Z > .99 && Air->GetHealth() == 284 && Slide < .1 && Pick(45));
			auto* Target = World->SpawnActor<ARealmUnit>(Center + FVector(0.,1120.,0.), FRotator::ZeroRotator);
			Run->Ground = Target->Initialize(1, TEXT("NGT_U01"));
			Target->SetMaxHealth(340);
			TArray<FString> Errors;
			FRealmBlockout::Dress(Target, URealmCatalogAsset::LoadValidated(Errors));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		auto* Target = Cast<ARealmUnit>(Registry->Find(Run->Ground));
		if (!Test->TestNotNull(TEXT("Ground target"), Target))
		{
			return true;
		}
		Run->bReleased |= String->GetRelativeScale3D().X < .26;
		Run->bFlexed |= Limbs->GetRelativeScale3D().X < .85;
		Run->bRewound |= FMath::Abs(Spool->GetRelativeRotation().Pitch) > 28.;
		if (Slide > 700. && Tip.Y > 180. && FMath::Abs(Tip.X) < 2. && FMath::Abs(Tip.Z - 159.) < .1)
		{
			Run->bFlying = true;
		}
		if (Run->bChecked && Run->bFlying)
		{
			auto* Rig = Station->FindComponentByClass<URealmVineTowerVisual>();
			if (!Test->TestNotNull(TEXT("Crossbow rig"), Rig))
			{
				return true;
			}
			Station->SetActorHiddenInGame(true);
			Rig->TickComponent(.01f,LEVELTICK_All,nullptr);
			Station->SetActorHiddenInGame(false);
			Test->AddInfo(FString::Printf(TEXT("VineTower reset visible %d bolt %.10f string %.10f"), Bolt->IsVisible(),
				Bolt->GetRelativeLocation().X, String->GetRelativeScale3D().X));
			Test->TestTrue(TEXT("Hidden source clears the shot"), Bolt->IsVisible()
				&& Bolt->GetRelativeLocation().Equals(FVector(-78.,0.,39.), .01)
				&& String->GetRelativeScale3D().Equals(FVector::OneVector));
			Target->SetActorLocation(Center + FVector(0.,2250.,0.));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Next();
			return false;
		}
		if (Run->bFlying && Bolt->IsVisible() && Slide < .1 && String->GetRelativeScale3D().X > .99)
		{
			Run->bFlying = false;
			++Run->Cycles;
		}
		if (Age >= 58 && !Run->bChecked)
		{
			Run->bChecked = true;
			Test->AddInfo(FString::Printf(TEXT("VineTower cycles %d ground HP %d air HP %d"), Run->Cycles, Target->GetHealth(), Air->GetHealth()));
			Test->TestTrue(TEXT("Ground only, three complete draw cycles"), Run->Cycles == 3 && Run->bRewound && Run->bReleased && Run->bFlexed
				&& Target->GetHealth() == 235 && Air->GetHealth() == 284);
		}
		if (Age >= 85)
		{
			Test->AddError(TEXT("No fourth launch for visibility check"));
			return true;
		}
	}
	else if (Run->Phase == 2 && Age >= 40)
	{
		Test->TestTrue(TEXT("Dock when target leaves reach"), FMath::Abs(Base->GetRelativeRotation().Yaw) <= 48.
			&& Slide < .1 && Air->GetHealth() == 284 && !Combat->RecentShots().ContainsByPredicate(
				[&](const FRealmShot& Shot) { return Shot.Source == Run->Station; }));
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 3 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit tower"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bShook |= FMath::Abs(Rack->GetRelativeRotation().Roll) > .5;
		if (Age >= 35)
		{
			Test->TestTrue(TEXT("Damaged mount shakes then settles"), Station->GetHealth() == 420 && Run->bShook
				&& FMath::Abs(Rack->GetRelativeRotation().Roll) < .01);
			Test->TestTrue(TEXT("Destroy tower"), Combat->ScheduleImpact(1, Run->Station, 2000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmVineTowerView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveVineTower(this, MakeShared<FVineTowerRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBoneWatchView, "GardenOfRealms.Art.BoneWatchViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FBoneWatchRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int64 LastShot = -1;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Ground = 0;
	uint32 Air = 0;
	int32 GroundHP = 340;
	int32 Cycles = 0;
	double MinYaw = 180.;
	double MaxYaw = -180.;
	double Furthest = 0.;
	bool bRising = false;
	bool bClamped = false;
	bool bFlying = false;
	bool bShook = false;
	bool bDropped = false;
	FString Prefix;

	static UStaticMeshComponent* Part(AActor* Actor, const TCHAR* Name)
	{
		const FName Tag(*(FString(TEXT("BoneWatch")) + Name));
		const auto Parts = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	}
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveBoneWatch, FAutomationTestBase*, Test, TSharedPtr<FBoneWatchRun>, Run);

bool FObserveBoneWatch::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("BoneWatch timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Lines || !Lines->Civilization.IsValid())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Run->Last == Step)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0., -11500., 0.);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	auto Spawn = [&](uint8 Seat, FName Type, FVector Offset)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset, FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		return Id;
	};
	if (!Run->Station)
	{
		// Keep the two unarmed contacts stationary for the range and sight checks.
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		auto* Site = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Run->Station = Site->Initialize(0, TEXT("NGT_B05"));
		Site->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B05")).Health);
		FRealmBlockout::Dress(Site, Data);
		Run->Air = Spawn(1, TEXT("FED_U09"), {-250., -720., 1200.});
		Fog->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmBoneWatchFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(180., 300., 0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("BoneWatch phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 10)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("BoneWatchRemnant")))
			{
				continue;
			}
			++Count;
			const auto* Left = Run->Part(*It, TEXT("RibL"));
			const auto* Right = Run->Part(*It, TEXT("RibR"));
			const auto* Rack = Run->Part(*It, TEXT("Rack"));
			const auto* Heart = Run->Part(*It, TEXT("Heart"));
			const auto* Spike = Run->Part(*It, TEXT("Spike"));
			if (!Test->TestTrue(TEXT("One dark, disarmed, nonblocking wreck"), Count == 1 && Left && Right && Rack && Heart && Spike
				&& !Heart->IsVisible() && !Spike->IsVisible() && !It->GetActorEnableCollision()
				&& !Rack->CanEverAffectNavigation() && Rack->GetCollisionEnabled() == ECollisionEnabled::NoCollision))
			{
				return true;
			}
			Run->bDropped |= Rack->GetRelativeLocation().Z < 85.
				&& Left->GetRelativeLocation().Y < -125. && Right->GetRelativeLocation().Y > 125.;
		}
		if (Age >= 46)
		{
			Test->TestTrue(TEXT("Ribs scatter, rack drops, wreck and selection clear"), Run->bDropped && !Count
				&& !Site && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("NGT_B05"));
			Next();
			return true;
		}
		return false;
	}
	auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Air));
	auto* Ground = Run->Ground ? Cast<ARealmUnit>(Registry->Find(Run->Ground)) : nullptr;
	if (!Test->TestTrue(TEXT("Live tower and visible, unharmed aircraft"), Site && Air && Air->GetHealth() == 255
		&& Fog->CanObserve(0, Run->Air) && (!Run->Phase || Ground)))
	{
		return true;
	}
	const auto* Left = Run->Part(Site, TEXT("RibL"));
	const auto* Right = Run->Part(Site, TEXT("RibR"));
	const auto* Rack = Run->Part(Site, TEXT("Rack"));
	const auto* JawL = Run->Part(Site, TEXT("JawL"));
	const auto* JawR = Run->Part(Site, TEXT("JawR"));
	const auto* Heart = Run->Part(Site, TEXT("Heart"));
	const auto* Spike = Run->Part(Site, TEXT("Spike"));
	if (!Test->TestTrue(TEXT("Complete rack with a rotating muzzle"), Left && Right && Rack && JawL && JawR && Heart
		&& Spike && Rack->DoesSocketExist(TEXT("Muzzle")) && Spike->GetAttachParent() == Rack))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectionCount() == 1 && Player->GetSelectedIds().Contains(Run->Station)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const double Yaw = Rack->GetRelativeRotation().Yaw;
	const double L = JawL->GetRelativeLocation().Y;
	const double R = JawR->GetRelativeLocation().Y;
	const FVector Dart = Spike->GetRelativeLocation();
	const bool bLoaded = Spike->IsVisible() && Dart.Equals(FVector(55., 0., 50.), .5)
		&& FMath::Abs(L + 76.) < .5 && FMath::Abs(R - 76.) < .5;
	const auto* Shot = Combat->RecentShots().FindByPredicate([&](const FRealmShot& Event)
	{
		return Event.Source == Run->Station;
	});
	if (Shot && Shot->Step != Run->LastShot)
	{
		if (!Test->TestTrue(TEXT("Only sighted ground targets trigger fire"), Ground && Shot->Target == Run->Ground
			&& (Run->Phase == 1 || Run->Phase == 4) && Fog->CanObserve(0, Run->Ground)))
		{
			return true;
		}
		Test->AddInfo(FString::Printf(TEXT("BoneWatch shot %lld target HP %d air HP %d"), Shot->Step, Ground->GetHealth(), Air->GetHealth()));
		if (Run->Phase == 1 && Run->LastShot >= 0)
		{
			Test->TestTrue(TEXT("Shot cadence respects the 20-step cooldown"),
				Shot->Step > Run->LastShot && (Shot->Step - Run->LastShot) % 20 == 0);
		}
		Run->LastShot = Shot->Step;
	}
	if (Run->Phase == 0)
	{
		Run->bRising |= Left->GetRelativeScale3D().Z < .9 && Right->GetRelativeScale3D().Z < .9 && Rack->GetRelativeLocation().Z < 117.;
		if (Age >= 26)
		{
			Run->MinYaw = FMath::Min(Run->MinYaw, Yaw);
			Run->MaxYaw = FMath::Max(Run->MaxYaw, Yaw);
		}
		if (Age >= 82)
		{
			Test->AddInfo(FString::Printf(TEXT("BoneWatch patrol %.1f to %.1f degrees"), Run->MinYaw, Run->MaxYaw));
			Test->TestTrue(TEXT("Ribs lift a scanning rack, ignoring aircraft"), Run->bRising && Run->MaxYaw - Run->MinYaw > 15.
				&& Left->GetRelativeScale3D().Z > .99 && Right->GetRelativeScale3D().Z > .99
				&& FMath::Abs(Rack->GetRelativeLocation().Z - 124.) < .5 && Heart->IsVisible() && bLoaded && Pick(45));
			Run->Ground = Spawn(1, TEXT("FED_U01"), {0., 1120., 0.});
			Fog->RefreshCurrent();
			Next();
		}
		return false;
	}
	if (Run->Phase == 1 || Run->Phase == 4)
	{
		const int32 HP = Ground->GetHealth();
		if (HP != Run->GroundHP)
		{
			Test->TestEqual(TEXT("One light hit per volley"), Run->GroundHP - HP, 35);
			Run->GroundHP = HP;
		}
		if (FMath::Abs(L + 40.) < 5. && FMath::Abs(R - 40.) < 5.)
		{
			Run->bClamped = true;
		}
		if (Spike->IsVisible() && Dart.X > 220.)
		{
			const FVector Tip = Rack->GetSocketLocation(TEXT("Muzzle")) - Center;
			Test->TestTrue(TEXT("Horizontal shot follows the rotating muzzle"), Tip.Equals(FVector(0., 168., 174.), 2.)
				&& FMath::Abs(Dart.Z - 50.) < .5 && FMath::Abs(Dart.Y) < .5 && Fog->CanObserve(0, Run->Ground));
			Run->Furthest = FMath::Max(Run->Furthest, Dart.X);
			if (!Run->bFlying)
			{
				Test->AddInfo(FString::Printf(TEXT("BoneWatch flight step %lld spike %.1f jaws %.1f/%.1f"), Step, Dart.X, L, R));
				Run->bFlying = true;
			}
		}
		if (Run->bFlying && bLoaded)
		{
			Run->bFlying = false;
			++Run->Cycles;
		}
		if (Run->Phase == 1 && HP <= 235 && bLoaded && !Shot)
		{
			Test->AddInfo(FString::Printf(TEXT("BoneWatch reloaded cycles %d max spike %.1f HP %d"), Run->Cycles, Run->Furthest, HP));
			Test->TestTrue(TEXT("Three hits with jaw closure, flight and reload"), HP == 235 && Run->bClamped && Run->Cycles >= 2);
			Ground->SetActorLocation(Center + FVector(0., 1500., 0.));
			Fog->RefreshCurrent();
			Next();
		}
		else if (Run->Phase == 4 && HP < 235 && Run->bFlying)
		{
			// Interrupt the visible flight by crossing the range boundary without breaking sight.
			Test->AddInfo(FString::Printf(TEXT("BoneWatch border shot at 1700 cm HP %d"), HP));
			Ground->SetActorLocation(Center + FVector(0., 1701., 0.));
			Fog->RefreshCurrent();
			Next();
		}
		else if (Age >= (Run->Phase == 1 ? 90 : 55))
		{
			Test->AddError(FString::Printf(TEXT("BoneWatch missing volley in phase %d HP %d"), Run->Phase, HP));
			return true;
		}
		return false;
	}
	if (Age >= 6 && !Test->TestTrue(TEXT("No fire or tracking outside sight or range"), !Shot && Ground->GetHealth() == Run->GroundHP
		&& bLoaded && FMath::Abs(Yaw) <= 26. && Fog->CanObserve(0, Run->Ground) == (Run->Phase != 2)))
	{
		return true;
	}
	if (Run->Phase == 2 && Age >= 32)
	{
		// A friendly unarmed collector grants vision beyond the tower's 12 m sight radius.
		Test->AddInfo(FString::Printf(TEXT("BoneWatch fog at 1500 cm HP %d spike %.1f"), Ground->GetHealth(), Dart.X));
		Ground->SetActorLocation(Center + FVector(0., 1701., 0.));
		Spawn(0, TEXT("NGT_U01"), {750., 1360., 0.});
		Fog->RefreshCurrent();
		Next();
	}
	else if (Run->Phase == 3 && Age >= 32)
	{
		Test->AddInfo(FString::Printf(TEXT("BoneWatch seen at 1701 cm HP %d"), Ground->GetHealth()));
		Ground->SetActorLocation(Center + FVector(0., 1700., 0.));
		Fog->RefreshCurrent();
		Next();
	}
	else if (Run->Phase == 5 && Age >= 32)
	{
		Test->AddInfo(FString::Printf(TEXT("BoneWatch stopped at 1701 cm HP %d spike %.1f"), Ground->GetHealth(), Dart.X));
		Next();
	}
	else if (Run->Phase >= 6 && Run->Phase <= 8 && Age >= 22)
	{
		const int32 Widths[] = {45, 100, 180};
		Test->TestTrue(TEXT("Pick only the tower"), Pick(Widths[Run->Phase - 6]));
		Camera->SetViewWidth(Run->Phase == 8 ? 45 : Widths[Run->Phase - 5]);
		if (Run->Phase == 8)
		{
			Test->TestTrue(TEXT("Hit tower"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 9)
	{
		const double RollL = Left->GetRelativeRotation().Roll;
		const double RollR = Right->GetRelativeRotation().Roll;
		Run->bShook |= FMath::Abs(RollL) > .5 && FMath::Abs(RollR) > .5;
		if (Age >= 30)
		{
			Test->TestTrue(TEXT("Damaged ribs shake and settle"), Site->GetHealth() == 420 && Run->bShook
				&& FMath::Abs(RollL) < .1 && FMath::Abs(RollR) < .1);
			Test->TestTrue(TEXT("Destroy tower"), Combat->ScheduleImpact(1, Run->Station, 2000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmBoneWatchView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveBoneWatch(this, MakeShared<FBoneWatchRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSentryView, "GardenOfRealms.Art.SentryViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSentryRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Ground = 0;
	uint32 Air = 0;
	int32 Cycles = 0;
	bool bRecoil = false;
	bool bShook = false;
	bool bScanned = false;
	FString Prefix;
	bool bDropped = false;
	bool bRising = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSentry, FAutomationTestBase*, Test, TSharedPtr<FSentryRun>, Run);

bool FObserveSentry::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("Sentry timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();

	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("FED_B05"), Center, 820);
		auto* Air = World->SpawnActor<ARealmUnit>(Center + FVector(-680.,0.,0.), FRotator::ZeroRotator);
		Run->Air = Air->Initialize(1, TEXT("ARC_U10"));
		Air->SetMaxHealth(284);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmSentryFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Sentry phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center + FVector(0.,240.,0.));
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("SentryRemnant")))
			{
				++Count;
				auto* Head = Part(*It, TEXT("SentryHead"));
				Run->bDropped |= Head && Head->GetRelativeRotation().Pitch < -30. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Muzzle lowered, wreck cleared and deselected"), Run->bDropped && !Count
				&& !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_B05"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Mount = Part(Station, TEXT("SentryMount"));
	auto* Head = Part(Station, TEXT("SentryHead"));
	auto* Barrel = Part(Station, TEXT("SentryBarrel"));
	auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Air));
	if (!Test->TestTrue(TEXT("Live sentry and air target"), Mount && Head && Barrel && Air))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const auto Tip = Barrel->GetSocketLocation(TEXT("Muzzle")) - Center;
	const double Slide = Barrel->GetRelativeLocation().X;
	if (Run->Phase == 0)
	{
		Run->bRising |= Mount->GetRelativeLocation().Z < 40. && Head->GetRelativeLocation().Z < 90.;
		Run->bScanned |= Mount->GetRelativeRotation().Yaw > 35.;
		if (Age >= 66)
		{
			Test->TestTrue(TEXT("Rise, sweep past neutral and ignore nearby aircraft"), Run->bRising && Run->bScanned
				&& Mount->GetRelativeRotation().Yaw < -20. && Air->GetHealth() == 284 && Slide > 51. && Pick(45));
			auto* Target = World->SpawnActor<ARealmUnit>(Center + FVector(0.,1120.,0.), FRotator::ZeroRotator);
			Run->Ground = Target->Initialize(1, TEXT("NGT_U01"));
			Target->SetMaxHealth(340);
			TArray<FString> Errors;
			FRealmBlockout::Dress(Target, URealmCatalogAsset::LoadValidated(Errors));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		auto* Target = Cast<ARealmUnit>(Registry->Find(Run->Ground));
		if (!Test->TestNotNull(TEXT("Ground target"), Target))
		{
			return true;
		}
		if (Slide < 40. && Tip.Y > 150. && FMath::Abs(Tip.X) < 2.)
		{
			Run->bRecoil = true;
		}
		if (Run->bRecoil && Slide > 51.)
		{
			Run->bRecoil = false;
			++Run->Cycles;
		}
		if (Age >= 54)
		{
			Test->AddInfo(FString::Printf(TEXT("Sentry cycles %d ground HP %d air HP %d"), Run->Cycles, Target->GetHealth(), Air->GetHealth()));
			Test->TestTrue(TEXT("Ground only, three full recoil cycles"), Run->Cycles == 3
				&& Target->GetHealth() == 235 && Air->GetHealth() == 284);
			Target->SetActorLocation(Center + FVector(0.,2250.,0.));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 2 && Age >= 40)
	{
		Test->TestTrue(TEXT("Sweep resumes when target leaves reach"), FMath::Abs(Mount->GetRelativeRotation().Yaw) <= 59.
			&& Slide > 51. && Air->GetHealth() == 284 && !Combat->RecentShots().ContainsByPredicate(
				[&](const FRealmShot& Shot) { return Shot.Source == Run->Station; }));
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 3 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit sentry"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bShook |= FMath::Abs(Mount->GetRelativeRotation().Roll) > .5;
		if (Age >= 35)
		{
			Test->TestTrue(TEXT("Damaged mount shakes then settles"), Station->GetHealth() == 420 && Run->bShook
				&& FMath::Abs(Mount->GetRelativeRotation().Roll) < .01);
			Test->TestTrue(TEXT("Destroy sentry"), Combat->ScheduleImpact(1, Run->Station, 2000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmSentryView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSentry(this, MakeShared<FSentryRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRelayView, "GardenOfRealms.Art.RelayViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FRelayRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	bool bFocusing = false;
	bool bOpening = false;
	FString Prefix;
	bool bSealed = false;
	bool bRising = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveRelay, FAutomationTestBase*, Test, TSharedPtr<FRelayRun>, Run);

bool FObserveRelay::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 120.)
	{
		Test->AddError(FString::Printf(TEXT("Relay timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Building = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Run->Station = Building->Initialize(0, TEXT("FED_B12"));
		Building->SetMaxHealth(2200);
		auto& Abilities = Lines->Civilization->Abilities;
		Abilities.Register(Building, false);
		Test->TestEqual(TEXT("Full initial charge"), Abilities.Remaining(Run->Station), 3600);
		// Advance the entire match, including vision and combat, before sampling frames.
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		for (int32 I = 0; I < 3280; ++I)
		{
			Nav->Step();
		}
		Test->TestEqual(TEXT("Charge before presentation"), Abilities.Remaining(Run->Station), 320);
		FRealmBlockout::Dress(Building, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmRelayFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Nav->SimulationStep();
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Relay phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center);
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 7)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("RelayRemnant")))
			{
				++Count;
				auto* Mast = Part(*It, TEXT("RelayMast"));
				auto* Panel = Part(*It, TEXT("RelayPetal0"));
				auto* Line = Part(*It, TEXT("RelayCalibration"));
				Run->bSealed |= Mast && Panel && Line && !Line->IsVisible() && !It->GetActorEnableCollision()
					&& Panel->GetRelativeRotation().Pitch > 35. && Mast->GetRelativeScale3D().Z < .2;
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Fold and retract"), Run->bSealed);
			Test->TestEqual(TEXT("Remnants cleared"), Count, 0);
			Test->TestTrue(TEXT("Relay removed and deselected"), !Station && !Player->GetSelectedIds().Contains(Run->Station));
			auto* Replacement = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
			const auto Id = Replacement->Initialize(0, TEXT("FED_B12"));
			Lines->Civilization->Abilities.Register(Replacement, false);
			Test->TestEqual(TEXT("Rebuilding requires full charge"), Lines->Civilization->AbilityCooldown(*Replacement), 3600);
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_B12"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Mast = Part(Station, TEXT("RelayMast"));
	auto* Head = Part(Station, TEXT("RelayHead"));
	auto* Line = Part(Station, TEXT("RelayCalibration"));
	auto* Panel = Part(Station, TEXT("RelayPetal0"));
	if (!Test->TestTrue(TEXT("Relay assembly"), Mast && Head && Line && Panel))
	{
		return true;
	}
	const double Pitch = Panel->GetRelativeRotation().Pitch;
	const double Lift = Mast->GetRelativeScale3D().Z;
	for (int32 I = 1; I < 6; ++I)
	{
		auto* Other = Part(Station, *FString::Printf(TEXT("RelayPetal%d"), I));
		if (!Test->TestTrue(TEXT("Six synchronized panels"), Other
			&& FMath::IsNearlyEqual(Other->GetRelativeRotation().Pitch,Pitch,.1)
			&& FMath::IsNearlyEqual(Other->GetRelativeLocation().Z,Head->GetRelativeLocation().Z,.1)))
		{
			return true;
		}
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const int32 Charge = Lines->Civilization->AbilityCooldown(*Station);
	if (Run->Phase == 0)
	{
		Run->bRising |= Lift < .85 && Pitch > 35.;
		Run->bOpening |= Lift > .99 && Pitch > 8. && Pitch < 32.;
		if (Age >= 56)
		{
			Test->TestTrue(TEXT("Raise before unfolding"), Run->bRising && Run->bOpening && Line->IsVisible()
				&& FMath::Abs(Pitch) < 3.1 && Head->GetSocketLocation(TEXT("Emitter")).Z > 989.);
			Test->TestTrue(TEXT("Pick at 45 m"), Pick(45));
			Camera->SetViewWidth(100);
			Next();
		}
	}
	else if (Run->Phase == 1 && Age >= 30)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 2 && Age >= 30)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Next();
	}
	else if (Run->Phase == 3)
	{
		Run->bFocusing |= Charge > 40 && Charge < 100 && Pitch > 5. && Pitch < 21.;
		if (Charge == 0)
		{
			Test->TestTrue(TEXT("Progressive focus"), Run->bFocusing && Pitch > 21.8);
			Next();
		}
	}
	else if (Run->Phase == 4 && Age >= 22)
	{
		FVector2D Pixel;
		Test->TestTrue(TEXT("Launch orbital strike"), Pick(45) && Player->ProjectWorldLocationToScreen(Center, Pixel)
			&& Player->CastElementAt(Pixel));
		Next();
	}
	else if (Run->Phase == 5 && Age >= 30)
	{
		Test->TestTrue(TEXT("Warning, recharge and release"), Player->ObservedAreas() == 1
			&& Charge > 3500 && FMath::Abs(Pitch) < 3.1);
		Test->TestTrue(TEXT("Hit relay"), Combat->ScheduleImpact(1,Run->Station,500,Step + 1));
		Next();
	}
	else if (Run->Phase == 6 && Age >= 32)
	{
		Test->TestTrue(TEXT("Calibration lost"), Station->GetHealth() == 1700 && !Line->IsVisible());
		Test->TestTrue(TEXT("Destroy relay"), Combat->ScheduleImpact(1,Run->Station,2200,Step + 1));
		Next();
	}
	return false;
}

bool FRealmRelayView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveRelay(this, MakeShared<FRelayRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOutpostView, "GardenOfRealms.Art.OutpostViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FOutpostRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	double InitialYaw = 0.;
	bool bBraced = false;
	FString Prefix;
	bool bSealed = false;
	bool bRising = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveOutpost, FAutomationTestBase*, Test, TSharedPtr<FOutpostRun>, Run);

bool FObserveOutpost::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("Outpost timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("FED_B10"), Center, 1450);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmOutpostFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Outpost phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center);
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("OutpostRemnant")))
			{
				++Count;
				auto* Mast = Part(*It, TEXT("OutpostMast"));
				auto* Base = Part(*It, TEXT("OutpostBase"));
				auto* Sensor = Part(*It, TEXT("OutpostSensor"));
				if (Mast && Base && Sensor)
				{
					const auto Tip = Mast->GetComponentTransform().TransformPosition(FVector(0.,0.,261.));
					Test->TestTrue(TEXT("Sensor follows the tilted mast during retraction"),
						Sensor->GetComponentLocation().Equals(Tip, .5));
					Run->bSealed |= Mast->GetRelativeScale3D().Z < .12 && Base->GetComponentLocation().Z < -160.
						&& !It->GetActorEnableCollision();
				}
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Mast retracted and base sank"), Run->bSealed);
			Test->TestEqual(TEXT("Remnants cleared"), Count, 0);
			Test->TestTrue(TEXT("Outpost removed and deselected"), !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_B10"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Mast = Part(Station, TEXT("OutpostMast"));
	auto* Sensor = Part(Station, TEXT("OutpostSensor"));
	auto* Foot = Part(Station, TEXT("OutpostFoot0"));
	auto* Ring = Part(Station, TEXT("OutpostBoundary"));
	if (!Test->TestTrue(TEXT("Assembly"), Mast && Sensor && Foot && Ring))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const double Height = Sensor->GetSocketLocation(TEXT("Sensor")).Z - Center.Z;
	if (Run->Phase == 0)
	{
		Run->bBraced |= Foot->GetRelativeScale3D().X > .93 && Height < 265.;
		Run->bRising |= Foot->GetRelativeScale3D().X < .65 && Height < 260.;
		if (Age >= 55)
		{
			Test->TestTrue(TEXT("Feet unfold before mast"), Run->bBraced && Run->bRising && Height > 474.
				&& Sensor->IsVisible() && !Ring->IsVisible());
			Run->InitialYaw = Sensor->GetRelativeRotation().Yaw;
			Test->TestTrue(TEXT("Pick at 45 m"), Pick(45));
			Next();
		}
	}
	else if (Run->Phase == 1 && Age >= 33)
	{
		Test->TestTrue(TEXT("Sweep and selected boundary"), Ring->IsVisible()
			&& FMath::Abs(FMath::FindDeltaAngleDegrees(Run->InitialYaw,Sensor->GetRelativeRotation().Yaw)) > 90.);
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 2 && Age >= 32)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 3 && Age >= 32)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Player->SelectScreen(FVector2D(50.,50.),FVector2D(50.,50.),false,false);
		Camera->SetViewWidth(45);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 24)
	{
		Test->TestFalse(TEXT("Deselect hides boundary"), Ring->IsVisible());
		Test->TestTrue(TEXT("Return to outpost"), Pick(45));
		Test->TestTrue(TEXT("Hit mast"), Combat->ScheduleImpact(1,Run->Station,500,Step + 1));
		Next();
	}
	else if (Run->Phase == 5 && Age >= 45)
	{
		Test->TestTrue(TEXT("Sensor follows damaged mast"), Station->GetHealth() == 950
			&& Mast->GetRelativeRotation().Roll > 14. && Sensor->GetRelativeLocation().Size2D() > 60.);
		Test->TestTrue(TEXT("Destroy outpost"), Combat->ScheduleImpact(1,Run->Station,2000,Step + 1));
		Next();
	}
	return false;
}

bool FRealmOutpostView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveOutpost(this, MakeShared<FOutpostRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTribulationAltarView, "GardenOfRealms.Art.TribulationAltarViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FTribulationAltarRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Guard = 0;
	uint32 Job = 0;
	int32 PaidSteps = 0;
	double StoppedYaw = 0.;
	int32 Delivered = 0;
	TSet<uint32> Seen;
	bool bRock = false;
	bool bBind = false;
	bool bCrown = false;
	bool bOrbit = false;
	bool bCrack = false;
	bool bSink = false;
	double Yaw = 0.;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveTribulationAltar, FAutomationTestBase*, Test, TSharedPtr<FTribulationAltarRun>, Run);

bool FObserveTribulationAltar::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 165.)
	{
		Test->AddError(FString::Printf(TEXT("Altar timeout in phase %d after %d deliveries"),Run->Phase,Run->Delivered));
		return true;
	}
	if (!Camera || !Combat || !Lines || !Lines->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center = TaixuProductionScenario::Center;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (!Run->Site)
	{
		if (!Test->TestTrue(TEXT("Stage a third-age altar with blocked steps"),
			TaixuProductionScenario::Stage(World,0,Run->Site,Run->Guard,false,true)))
		{
			return true;
		}
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(240.,180.,0.));
		FParse::Value(FCommandLine::Get(),TEXT("RealmTribulationAltarFrames="),Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("TribulationAltar phase %d step %lld"),Run->Phase,Step));
		Run->Since = Step;
		++Run->Phase;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"),*Run->Prefix,Run->Phase,Step),false,false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(),Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	if (Run->Phase == 10)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("AltarRemnant")))
			{
				++Count;
				const auto* Left = Part(*It, TEXT("AltarStepsL"));
				const auto* Right = Part(*It, TEXT("AltarStepsR"));
				const auto* Ring = Part(*It, TEXT("AltarRing"));
				Run->bCrack |= Left && Right && !It->GetActorEnableCollision()
					&& Right->GetRelativeLocation().X - Left->GetRelativeLocation().X > 320.;
				Run->bSink |= Ring && Ring->GetRelativeLocation().Z < 125.;
			}
		}
		if (Age >= 47)
		{
			Test->TestTrue(TEXT("Stairs split, sword ring lands and wreck clears"),Run->bCrack && Run->bSink
				&& !Count && !Site && !Player->GetSelectedIds().Contains(Run->Site));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test,TEXT("TAI_B11"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Altar still present"),Site))
	{
		return true;
	}
	auto* Base = Part(Site,TEXT("AltarBase"));
	auto* Lower = Part(Site,TEXT("AltarLower"));
	auto* Upper = Part(Site,TEXT("AltarUpper"));
	auto* Ring = Part(Site, TEXT("AltarRing"));
	auto* Disc = Part(Site, TEXT("AltarLift"));
	auto* Left = Part(Site, TEXT("AltarGateL"));
	auto* Right = Part(Site, TEXT("AltarGateR"));
	auto* Steps = Part(Site, TEXT("AltarStepsL"));
	if (!Test->TestTrue(TEXT("Complete altar"), Base && Lower && Upper && Ring && Disc && Left && Right && Steps))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center,Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Contains(Run->Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width * 50.,.1);
	};
	const FVector Exit = Center + FVector(0., 750., 0.);
	const FVector AirExit = Exit + FVector(0., 0., 1200.);
	const double Z = Disc->GetRelativeLocation().Z;
	const double Yaw = Ring->GetRelativeRotation().Yaw;
	const double Swing = Left->GetRelativeRotation().Yaw;
	const bool bRest = FMath::Abs(Z - 248.) < .1 && FMath::Abs(Swing) < .1;
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const FName Types[] = {TEXT("TAI_U12"), TEXT("TAI_U13"), TEXT("TAI_U14"), TEXT("TAI_U15")};
	if (!Test->TestTrue(TEXT("Both sockets fixed and gates mirrored"), Base->GetSocketLocation(TEXT("Exit")).Equals(Exit, .1)
		&& Base->GetSocketLocation(TEXT("AirExit")).Equals(AirExit, .1)
		&& FMath::Abs(Swing + Right->GetRelativeRotation().Yaw) < .1))
	{
		return true;
	}
	auto Queue = [&](FName Type) { return TaixuProductionScenario::PrepareRecruit(Lines, 0, Run->Site, Type); };
	auto Recruit = [&](FName Type) -> ARealmUnit*
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
			if (Id != Run->Guard && Unit && !Run->Seen.Contains(Id) && Unit->GetDefinitionId() == Type)
			{
				return Unit;
			}
		}
		return nullptr;
	};
	if (Run->Phase == 0)
	{
		Run->bRock |= Lower->GetRelativeScale3D().Z > .25 && !Upper->IsVisible();
		Run->bBind |= Upper->IsVisible() && Steps->IsVisible() && !Ring->IsVisible();
		Run->bCrown |= Ring->IsVisible() && Ring->GetRelativeScale3D().Z < .95;
		if (Age <= 55)
		{
			Run->Yaw = Yaw;
		}
		Run->bOrbit |= Age > 65 && FMath::Abs(FMath::UnwindDegrees(Yaw - Run->Yaw)) > 6.;
		if (Age >= 80)
		{
			Test->TestTrue(TEXT("Stack stone, install the ring and hover"),Run->bRock && Run->bBind && Run->bCrown
				&& Run->bOrbit && Ring->IsVisible() && Ring->GetRelativeScale3D().Z > .99 && bRest);
			Test->TestTrue(TEXT("Pick at 45 m"),Pick(45));
			Run->Job = Queue(Types[0]);
			if (!Test->TestTrue(TEXT("Queue shade"),Run->Job != 0))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 1 && Swing > 18.)
	{
		Test->TestTrue(TEXT("Pause opening doors"),Swing < 54. && Lines->SetPaused(0,Run->Site,true));
		Run->PaidSteps = Jobs.IsEmpty() ? -1 : Jobs[0].Steps;
		Next();
	}
	else if (Run->Phase == 2)
	{
		if (Age <= 6)
		{
			Run->StoppedYaw = Swing;
		}
		if (Age >= 25)
		{
			Test->TestTrue(TEXT("Paused gates and paid steps hold"), !Jobs.IsEmpty() && Jobs[0].bPaused
				&& Jobs[0].Steps == Run->PaidSteps && FMath::Abs(Swing - Run->StoppedYaw) < .1);
			Test->TestTrue(TEXT("Cancel before delivery"),Lines->Cancel(Run->Job));
			Next();
		}
	}
	else if (Run->Phase == 3 && Age >= 29)
	{
		Test->TestTrue(TEXT("Gate shuts without deploying"),Jobs.IsEmpty() && bRest && !Recruit(Types[0]));
		Test->TestTrue(TEXT("Restart shade"),Queue(Types[0]) != 0);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 125)
	{
		auto* Blocker = Registry->Find(Run->Guard);
		if (!Test->TestTrue(TEXT("Blocked steps hold the completed shade with doors open"),Blocker && Swing > 60. && Z < 249.
			&& !Recruit(Types[0]) && Jobs.Num() == 1 && Jobs[0].Steps == 460 && Jobs[0].Duration == 460))
		{
			return true;
		}
		Blocker->SetActorLocation(Center + FVector(0.,1810.,0.));
		Next();
	}
	else if (Run->Phase == 5)
	{
		if (auto* Unit = Recruit(Types[Run->Delivered]))
		{
			const bool bAir = Run->Delivered == 3;
			Test->AddInfo(FString::Printf(TEXT("Altar delivered %s step %lld offset %s disc %.2f gate %.2f"),
				*Unit->GetDefinitionId().ToString(), Step, *(Unit->GetActorLocation() - Center).ToString(), Z, Swing));
			Test->TestTrue(TEXT("Correct lane and mechanism"), Jobs.IsEmpty()
				&& (bAir ? Z > 545. && Swing < .1 : Swing > 45. && Z < 249.)
				&& Unit->GetActorLocation().Equals(bAir ? AirExit : Exit, 5.));
			Run->Seen.Add(Unit->GetEntityId());
			// Leave the sword lord directly below the dragon to check layer isolation.
			if (Run->Delivered < 2)
			{
				Unit->SetActorLocation(Center + FVector(-1020. + 1800. * Run->Delivered, 1190., 0.));
			}
			if (++Run->Delivered == 4)
			{
				Next();
			}
			else
			{
				Test->TestTrue(TEXT("Queue next recruit"), Queue(Types[Run->Delivered]) != 0);
				if (Run->Delivered == 3)
				{
					Test->TestEqual(TEXT("Only one dragon"), Lines->Queue(0, Run->Site, Types[3]), 0u);
				}
			}
		}
	}
	else if (Run->Phase == 6 && Age >= 27)
	{
		Test->TestTrue(TEXT("Four deliveries and both mechanisms reset"),Run->Seen.Num() == 4 && bRest);
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"),Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 8 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"),Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Damage altar"),Combat->ScheduleImpact(1,Run->Site,600,Step+1));
		Next();
	}
	else if (Run->Phase == 9 && Age >= 30)
	{
		Test->TestTrue(TEXT("Sword ring tilts on hit"),Site->GetHealth() == 1700 && Ring->GetRelativeRotation().Roll > 8.);
		Test->TestTrue(TEXT("Destroy altar"),Combat->ScheduleImpact(1,Run->Site,3000,Step+1));
		Next();
	}
	return false;
}

bool FRealmTribulationAltarView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this,FName(TEXT("TAI")),2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveTribulationAltar(this,MakeShared<FTribulationAltarRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEagleNestView, "GardenOfRealms.Art.EagleNestViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FEagleNestRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Guard = 0;
	uint32 Job = 0;
	int32 PaidSteps = 0;
	double StoppedAngle = 0.;
	int32 Delivered = 0;
	TSet<uint32> Seen;
	bool bTrunk = false;
	bool bRise = false;
	bool bHinge = false;
	bool bFlutter = false;
	bool bCrack = false;
	bool bSink = false;
	bool bResumed = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveEagleNest, FAutomationTestBase*, Test, TSharedPtr<FEagleNestRun>, Run);

bool FObserveEagleNest::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 165.)
	{
		Test->AddError(FString::Printf(TEXT("Nest timeout in phase %d after %d deliveries"),Run->Phase,Run->Delivered));
		return true;
	}
	if (!Camera || !Combat || !Lines || !Lines->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center = TaixuProductionScenario::Center;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (!Run->Site)
	{
		if (!Test->TestTrue(TEXT("Advance to age two and stage a blocked nest"),
			TaixuProductionScenario::StageSite(World,0,Run->Site,Run->Guard,TEXT("EMR_B08"),true)))
		{
			return true;
		}
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(240.,180.,0.));
		FParse::Value(FCommandLine::Get(),TEXT("RealmEagleNestFrames="),Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("EagleNest phase %d step %lld"),Run->Phase,Step));
		Run->Since = Step;
		++Run->Phase;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"),*Run->Prefix,Run->Phase,Step),false,false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(),Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	if (Run->Phase == 10)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("NestRemnant")))
			{
				++Count;
				const auto* Fork = Part(*It,TEXT("NestForkL"));
				const auto* Bowl = Part(*It,TEXT("NestBowl"));
				Run->bCrack |= Fork && Bowl && !It->GetActorEnableCollision()
					&& Fork->GetRelativeRotation().Pitch > 20. && Bowl->GetRelativeLocation().Z > 460.;
				Run->bSink |= Bowl && Bowl->GetRelativeLocation().Z < 160. && Bowl->GetUpVector().Z < 0.;
			}
		}
		if (Age >= 47)
		{
			Test->TestTrue(TEXT("Fork breaks before the bowl overturns and clears"),Run->bCrack && Run->bSink
				&& !Count && !Site && !Player->GetSelectedIds().Contains(Run->Site));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test,TEXT("EMR_B08"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Nest still present"),Site))
	{
		return true;
	}
	auto* Base = Part(Site,TEXT("NestBase"));
	auto* Trunk = Part(Site,TEXT("NestTrunk"));
	auto* Fork = Part(Site,TEXT("NestForkL"));
	auto* Bowl = Part(Site,TEXT("NestBowl"));
	auto* Feather = Part(Site,TEXT("NestPlumeL"));
	auto* Left = Part(Site,TEXT("NestPerchL"));
	auto* Right = Part(Site,TEXT("NestPerchR"));
	if (!Test->TestTrue(TEXT("Complete eagle nest"),Base && Trunk && Fork && Bowl && Feather && Left && Right))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center,Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Contains(Run->Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width * 50.,.1);
	};
	const FVector Exit = Center + FVector(0.,750.,1200.);
	const double Z = Bowl->GetRelativeLocation().Z;
	const double Yaw = Left->GetRelativeRotation().Yaw;
	const bool bReady = Yaw > 103.;
	const bool bRest = FMath::Abs(Z - 545.) < .1 && FMath::Abs(Yaw) < .1;
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const FName Types[] = {TEXT("EMR_U10"),TEXT("EMR_U11")};
	if (!Test->TestTrue(TEXT("Lift leaves the launch socket fixed"),Base->GetSocketLocation(TEXT("AirExit")).Equals(Exit,.1)))
	{
		return true;
	}
	if (!Test->TestTrue(TEXT("Perches stay attached and open symmetrically"),
		FMath::Abs(Yaw + Right->GetRelativeRotation().Yaw) < .1
		&& Bowl->GetComponentTransform().TransformPosition({-172.,256.,85.}).Equals(Left->GetComponentLocation(), .1)
		&& Bowl->GetComponentTransform().TransformPosition({172.,256.,85.}).Equals(Right->GetComponentLocation(), .1)))
	{
		return true;
	}
	auto Recruit = [&](FName Type) -> ARealmUnit*
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
			if (Id != Run->Guard && Unit && !Run->Seen.Contains(Id) && Unit->GetDefinitionId() == Type)
			{
				return Unit;
			}
		}
		return nullptr;
	};
	if (Run->Phase == 0)
	{
		Run->bTrunk |= Trunk->GetRelativeScale3D().Z > .25 && !Fork->IsVisible();
		Run->bRise |= Fork->IsVisible() && Bowl->IsVisible() && Z > 290. && Z < 460.;
		Run->bHinge |= Bowl->IsVisible() && Z > 540. && Left->IsVisible() && Right->IsVisible();
		Run->bFlutter |= Age > 40 && FMath::Abs(Feather->GetRelativeRotation().Pitch) > 3.;
		if (Age >= 80)
		{
			Test->TestTrue(TEXT("Grow trunk and forks, raise bowl, flutter plumes"),Run->bTrunk && Run->bRise
				&& Run->bHinge && Run->bFlutter && bRest);
			Test->TestTrue(TEXT("Pick at 45 m"),Pick(45));
			Run->Job = TaixuProductionScenario::PrepareRecruit(Lines,0,Run->Site,Types[0]);
			if (!Test->TestTrue(TEXT("Queue rider"),Run->Job != 0))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 1 && Yaw > 20.)
	{
		Test->TestTrue(TEXT("Pause during release"),Yaw < 70. && Lines->SetPaused(0,Run->Site,true));
		Run->PaidSteps = Jobs.IsEmpty() ? -1 : Jobs[0].Steps;
		Run->StoppedAngle = 104. * FMath::SmoothStep(0.,48.,double(Run->PaidSteps - 420));
		Next();
	}
	else if (Run->Phase == 2)
	{
		Test->TestTrue(TEXT("Payment holds"),!Jobs.IsEmpty() && Jobs[0].bPaused && Jobs[0].Steps == Run->PaidSteps);
		if (Age >= 4)
		{
			Test->TestTrue(TEXT("Hinges hold the paid angle"),FMath::Abs(Yaw - Run->StoppedAngle) < .1);
		}
		if (Age >= 25)
		{
			Test->TestTrue(TEXT("Resume before release"),Lines->SetPaused(0,Run->Site,false));
			Next();
		}
	}
	else if (Run->Phase == 3)
	{
		if (!Run->bResumed && Yaw > Run->StoppedAngle + 16.)
		{
			Test->TestTrue(TEXT("Cancel after resuming"),Lines->Cancel(Run->Job));
			Run->bResumed = true;
		}
		if (Age >= 32)
		{
			Test->TestTrue(TEXT("Perches reset without deploying"),Run->bResumed && Jobs.IsEmpty() && bRest && !Recruit(Types[0]));
			Test->TestTrue(TEXT("Restart rider"),Lines->Queue(0,Run->Site,Types[0]) != 0);
			Next();
		}
	}
	else if (Run->Phase == 4 && Age >= 505)
	{
		auto* Blocker = Registry->Find(Run->Guard);
		if (!Test->TestTrue(TEXT("Occupied air lane holds completed rider with open perches"),Blocker && bReady
			&& !Recruit(Types[0]) && Jobs.Num() == 1 && Jobs[0].Steps == 480 && Jobs[0].Duration == 480))
		{
			return true;
		}
		Blocker->SetActorLocation(Center + FVector(0.,1810.,1200.));
		Next();
	}
	else if (Run->Phase == 5)
	{
		if (auto* Unit = Recruit(Types[Run->Delivered]))
		{
			Test->AddInfo(FString::Printf(TEXT("Nest delivered %s step %lld offset %s bowl %.2f perch %.2f"),
				*Unit->GetDefinitionId().ToString(),Step,*(Unit->GetActorLocation() - Center).ToString(),Z,Yaw));
			Test->TestTrue(TEXT("One delivery at fixed flight altitude"),Jobs.IsEmpty() && Z > 544. && Yaw > 75.
				&& Unit->GetActorLocation().Equals(Exit,5.));
			Run->Seen.Add(Unit->GetEntityId());
			Unit->SetActorLocation(Center + FVector(-1020. + 1220. * Run->Delivered,1190.,1200.));
			if (++Run->Delivered == 2)
			{
				Next();
			}
			else
			{
				Test->TestTrue(TEXT("Queue thunder eagle"),Lines->Queue(0,Run->Site,Types[1]) != 0);
			}
		}
	}
	else if (Run->Phase == 6 && Age >= 27)
	{
		Test->TestTrue(TEXT("Both launched, perches reset without duplicates"),Run->Seen.Num() == 2 && bRest
			&& !Recruit(Types[0]) && !Recruit(Types[1]));
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"),Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 8 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"),Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Damage nest"),Combat->ScheduleImpact(1,Run->Site,600,Step+1));
		Next();
	}
	else if (Run->Phase == 9 && Age >= 30)
	{
		Test->TestTrue(TEXT("Bowl tilts on hit"),Site->GetHealth() == 1100 && Bowl->GetRelativeRotation().Roll > 10.);
		Test->TestTrue(TEXT("Destroy nest"),Combat->ScheduleImpact(1,Run->Site,3000,Step+1));
		Next();
	}
	return false;
}

bool FRealmEagleNestView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this,FName(TEXT("EMR")),2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveEagleNest(this,MakeShared<FEagleNestRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightWingNestView, "GardenOfRealms.Art.NightWingNestViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FNightWingNestRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Cart = 0;
	uint32 Blocker = 0;
	uint32 Cancelled = 0;
	uint32 Flyer = 0;
	int32 Population = 0;
	int32 PausedAt = 0;
	double Minimum = 7.;
	double Maximum = -7.;
	double WorkingPeak = 0.;
	TOptional<double> Held;
	bool bRaised = false;
	bool bResumed = false;
	bool bReleased = false;
	bool bShook = false;
	bool bCollapsed = false;
	FString Prefix;

	static const UStaticMeshComponent* Part(AActor* Actor, const TCHAR* Name)
	{
		const FName Tag(*(FString(TEXT("NightWingNest")) + Name));
		const auto Parts = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	}
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveNightWingNest, FAutomationTestBase*, Test, TSharedPtr<FNightWingNestRun>, Run);

bool FObserveNightWingNest::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 95.)
	{
		Test->AddError(FString::Printf(TEXT("NightWingNest timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || !Lines || !Lines->Civilization.IsValid() || Harvest->GetWorkers(0).IsEmpty())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100., -11400., 0.);
	const FVector Ground = Center + FVector(0., 750., 0.);
	const FVector Exit = Ground + FVector(0., 0., 1200.);
	const FName Type(TEXT("NGT_U10"));
	if (!Run->Site)
	{
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		// Advance only the prerequisite. Both orders below run on the regular battle clock.
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		auto* Lab = World->SpawnActor<ARealmBuilding>(Center + FVector(7300., 0., 0.), FRotator::ZeroRotator);
		const uint32 Id = Lab->Initialize(0, TEXT("NGT_B06"));
		Lab->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B06")).Health);
		if (!Test->TestTrue(TEXT("Start the second age"), Lines->Queue(0, Id, TEXT("Age2")) != 0))
		{
			return true;
		}
		for (int32 I = 0; I < 1200 && !Lines->GetJobs(Id).IsEmpty(); ++I)
		{
			Lines->AdvanceOneStep();
		}
		if (!Test->TestTrue(TEXT("Second age reached"), Lines->Age(0) == 2 && Lines->GetJobs(Id).IsEmpty()))
		{
			return true;
		}
		auto* Nest = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Run->Site = Nest->Initialize(0, TEXT("NGT_B08"));
		Nest->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B08")).Health);
		FRealmBlockout::Dress(Nest, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Run->Cart = Harvest->GetWorkers(0)[0];
		Run->Population = Lines->Population(0);
		FParse::Value(FCommandLine::Get(), TEXT("RealmNightWingNestFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(210., 200., 0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("NightWingNest phase %d step %lld"), Run->Phase, Step));
		Run->Since = Step;
		++Run->Phase;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	const bool bWreck = Run->Phase == 12;
	AActor* Display = Site;
	if (bWreck)
	{
		Display = nullptr;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("NightWingNestRemnant")))
			{
				if (!Test->TestTrue(TEXT("One nonblocking nest wreck"), !Display && !It->GetActorEnableCollision()))
				{
					return true;
				}
				Display = *It;
			}
		}
		if (Age >= 46)
		{
			Test->TestTrue(TEXT("Cave sealed, eaves down, wreck and selection cleared"), Run->bCollapsed && !Display
				&& !Site && !Player->GetSelectedIds().Contains(Run->Site) && Registry->Find(Run->Flyer));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("NGT_B08"));
			Next();
			return true;
		}
		if (!Display)
		{
			return false;
		}
	}
	if (!Test->TestNotNull(TEXT("Night wing nest"), Display))
	{
		return true;
	}
	const auto* Base = Run->Part(Display, TEXT("Base"));
	const auto* FrameL = Run->Part(Display, TEXT("FrameL"));
	const auto* FrameR = Run->Part(Display, TEXT("FrameR"));
	const auto* EaveL = Run->Part(Display, TEXT("EaveL"));
	const auto* EaveR = Run->Part(Display, TEXT("EaveR"));
	const auto* RoofL = Run->Part(Display, TEXT("RoofL"));
	const auto* RoofR = Run->Part(Display, TEXT("RoofR"));
	const auto* ClawL = Run->Part(Display, TEXT("ClawL"));
	const auto* ClawR = Run->Part(Display, TEXT("ClawR"));
	const auto* SlabL = Run->Part(Display, TEXT("SlabL"));
	const auto* SlabR = Run->Part(Display, TEXT("SlabR"));
	if (!Test->TestTrue(TEXT("Two hanging racks, paired claws and a nonblocking foundation"), Base && FrameL && FrameR
		&& EaveL && EaveR && RoofL && RoofR && ClawL && ClawR && SlabL && SlabR
		&& Base->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Base->CanEverAffectNavigation()))
	{
		return true;
	}
	const double RiseL = FrameL->GetRelativeScale3D().Z;
	const double RiseR = FrameR->GetRelativeScale3D().Z;
	const double Wing = EaveL->GetRelativeRotation().Roll;
	const double Other = EaveR->GetRelativeRotation().Roll;
	const double Roof = RoofR->GetRelativeRotation().Roll;
	const double Claw = ClawL->GetRelativeRotation().Roll;
	const double L = SlabL->GetRelativeLocation().Y;
	const double R = SlabR->GetRelativeLocation().Y;
	const bool bClosed = FMath::Abs(Roof) < .1 && FMath::Abs(Claw) < .1
		&& FMath::Abs(RoofL->GetRelativeRotation().Roll) < .1 && FMath::Abs(ClawR->GetRelativeRotation().Roll) < .1;
	if (bWreck)
	{
		if (!Run->bCollapsed && bClosed && RiseL < .7 && RiseR < .7 && FMath::Abs(L + 90.) < 1. && FMath::Abs(R - 90.) < 1.
			&& EaveL->GetRelativeLocation().Z < 65. && EaveR->GetRelativeLocation().Z < 65. && Wing * Other < 0.)
		{
			Run->bCollapsed = true;
			Test->AddInfo(FString::Printf(TEXT("NightWingNest collapse step %lld slabs %.1f/%.1f eaves Z %.1f/%.1f"), Step,
				L, R, EaveL->GetRelativeLocation().Z, EaveR->GetRelativeLocation().Z));
		}
		return false;
	}
	// Require the same ordering in both directions without depending on sampling every simulation step.
	if (!Test->TestTrue(TEXT("Only witnessed departure opens the racks and the roof clears before the claws"),
		Base->GetSocketLocation(TEXT("AirExit")).Equals(Exit, .1) && FMath::Abs(L + 270.) < .1 && FMath::Abs(R - 270.) < .1
		&& (Run->Phase == 7 || bClosed) && FMath::Abs(Roof + RoofL->GetRelativeRotation().Roll) < .1
		&& FMath::Abs(Claw + ClawR->GetRelativeRotation().Roll) < .1 && Roof >= -.1 && Roof <= 78.1
		&& Claw >= -.1 && Claw <= 52.1 && (Claw < .1 || Roof > 77.9)))
	{
		return true;
	}
	if (Run->Phase || Age >= 40)
	{
		if (!Test->TestTrue(TEXT("Open eaves flank a fully built hanging rack"), RiseL > .99 && RiseR > .99
			&& EaveL->IsVisible() && EaveR->IsVisible() && ClawL->IsVisible() && ClawR->IsVisible()
			&& RoofL->IsVisible() && RoofR->IsVisible() && FMath::Abs(Wing + Other) < .1))
		{
			return true;
		}
	}
	auto Pick = [&](ARealmEntity* Entity, int32 Meters)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Entity->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectionCount() == 1 && Player->GetSelectedIds().Contains(Entity->GetEntityId())
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Meters * 50., .1);
	};
	const auto& Jobs = Lines->GetJobs(Run->Site);
	ARealmUnit* Flyer = nullptr;
	for (uint32 Id : Registry->OwnedIds(0))
	{
		auto* Candidate = Cast<ARealmUnit>(Registry->Find(Id));
		if (Candidate && Candidate->GetDefinitionId() == Type)
		{
			if (!Test->TestTrue(TEXT("One gargoyle, only after the air lane clears"), Run->Phase >= 7 && !Flyer))
			{
				return true;
			}
			Flyer = Candidate;
		}
	}
	if (Run->Phase == 0)
	{
		Run->bRaised |= RiseL > RiseR + .08;
		if (Age >= 40)
		{
			Run->Minimum = FMath::Min(Run->Minimum, Wing);
			Run->Maximum = FMath::Max(Run->Maximum, Wing);
		}
		if (Age >= 102)
		{
			Test->AddInfo(FString::Printf(TEXT("NightWingNest idle eave %.2f to %.2f"), Run->Minimum, Run->Maximum));
			if (!Test->TestTrue(TEXT("Left rack rises first, idle eaves swing and a player orders training"), Run->bRaised
				&& Run->Minimum >= -7.1 && Run->Maximum <= 7.1 && Run->Maximum - Run->Minimum > 6.
				&& Pick(Site, 45) && Player->OrderProduction(Type)))
			{
				return true;
			}
			Next();
		}
		return false;
	}
	auto* Cart = Registry->Find(Run->Cart);
	if (!Test->TestNotNull(TEXT("Ground worker"), Cart))
	{
		return true;
	}
	if (Run->Phase == 4)
	{
		if (!Test->TestTrue(TEXT("Cancellation stows the nest without flight"), Jobs.IsEmpty()
			&& (Age < 3 || FMath::Abs(Wing) <= 7.1) && Lines->Population(0) == Run->Population))
		{
			return true;
		}
		if (Age >= 28)
		{
			// Both layers occupy the same XY. Clear only the aircraft after the paid job stalls.
			Cart->SetActorLocation(Ground);
			auto* Guard = World->SpawnActor<ARealmUnit>(Exit, FRotator::ZeroRotator);
			const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
			Run->Blocker = Guard->Initialize(0, TEXT("NGT_U11"));
			Guard->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("NGT_U11")).Health);
			FRealmBlockout::Dress(Guard, Data);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Run->Population = Lines->Population(0);
			Test->TestTrue(TEXT("Restart with air and ground occupied"), Player->OrderProduction(Type));
			Next();
		}
		return false;
	}
	if (Run->Phase <= 6)
	{
		if (!Test->TestTrue(TEXT("One paid gargoyle order and no premature delivery"), Jobs.Num() == 1
			&& Jobs[0].Definition == Type && Jobs[0].Duration == 480 && Jobs[0].Cost == 520
			&& Jobs[0].Paid == 520 * Jobs[0].Steps / 480 && Lines->Population(0) == Run->Population))
		{
			return true;
		}
		const auto& Job = Jobs[0];
		if (Run->Phase == 1 && Job.Steps >= 110)
		{
			Run->Cancelled = Job.Id;
			Run->PausedAt = Job.Steps;
			Test->TestTrue(TEXT("Pause gargoyle training"), Lines->SetPaused(0, Run->Site, true));
			Next();
		}
		else if (Run->Phase == 2)
		{
			Test->TestTrue(TEXT("Pause holds the paid step"), Job.bPaused && Job.Steps == Run->PausedAt);
			if (Age >= 3)
			{
				if (!Run->Held.IsSet())
				{
					Run->Held = Wing;
				}
				Test->TestTrue(TEXT("Pause freezes both eaves"), FMath::Abs(Wing - Run->Held.GetValue()) < .01);
			}
			if (Age >= 26)
			{
				Test->AddInfo(FString::Printf(TEXT("NightWingNest paused %d paid %d eaves %.2f/%.2f"), Job.Steps, Job.Paid, Wing, Other));
				Test->TestTrue(TEXT("Resume training"), Lines->SetPaused(0, Run->Site, false));
				Next();
			}
		}
		else if (Run->Phase == 3)
		{
			Run->bResumed |= FMath::Abs(Wing - Run->Held.GetValue()) > 1.;
			if (Job.Steps >= Run->PausedAt + 24)
			{
				auto* Economy = Harvest->GetEconomy(0);
				const int64 Before = Economy->GetRefunded();
				const int32 Paid = Job.Paid;
				Test->TestTrue(TEXT("Resume then cancel with one refund"), Run->bResumed && Paid > 0
					&& Player->CancelProduction() && !Player->CancelProduction() && Economy->GetRefunded() - Before == Paid);
				Test->AddInfo(FString::Printf(TEXT("NightWingNest cancel refund %d"), Paid));
				Next();
			}
		}
		else if (Run->Phase == 5)
		{
			Run->WorkingPeak = FMath::Max(Run->WorkingPeak, FMath::Abs(Wing));
			if (Job.Steps == Job.Duration)
			{
				Test->TestTrue(TEXT("Fresh training order increases the eave swing"), Job.Id != Run->Cancelled
					&& Run->WorkingPeak > 14. && Run->WorkingPeak <= 17.1);
				Next();
			}
		}
		else if (Run->Phase == 6)
		{
			auto* Guard = Registry->Find(Run->Blocker);
			if (!Test->TestTrue(TEXT("Air blocker holds a fully paid job above the ground cart"), Job.Steps == 480
				&& Job.Paid == 520 && Guard && Guard->GetActorLocation().Equals(Exit, .5) && Cart->GetActorLocation().Equals(Ground, .5)))
			{
				return true;
			}
			if (Age >= 26)
			{
				Test->AddInfo(FString::Printf(TEXT("NightWingNest blocked %lld steps paid %d peak %.2f roof %.1f claw %.1f"),
					Age, Job.Paid, Run->WorkingPeak, Roof, Claw));
				Guard->SetActorLocation(Exit + FVector(0., 940., 0.));
				Next();
			}
		}
		return false;
	}
	if (Run->Phase == 7 && Flyer && !Run->Flyer)
	{
		Run->Flyer = Flyer->GetEntityId();
		Test->TestTrue(TEXT("Selectable gargoyle arrives above the unmoved worker"),
			Flyer->GetActorLocation().Equals(Exit, 1.) && Cart->GetActorLocation().Equals(Ground, .5) && Pick(Flyer, 45));
		Test->AddInfo(FString::Printf(TEXT("NightWingNest delivery step %lld offset %s"), Step, *(Flyer->GetActorLocation() - Center).ToString()));
	}
	if (!Test->TestTrue(TEXT("One delivery adds one population"), Flyer && Run->Flyer == Flyer->GetEntityId()
		&& Lines->Population(0) == Run->Population + 1 && Jobs.IsEmpty()))
	{
		return true;
	}
	if (Run->Phase == 7)
	{
		if (!Run->bReleased && Roof > 77.9 && Claw > 51.9)
		{
			Run->bReleased = true;
			Test->AddInfo(FString::Printf(TEXT("NightWingNest release step %lld roofs %.1f/%.1f claws %.1f/%.1f"), Step,
				RoofL->GetRelativeRotation().Roll, Roof, Claw, ClawR->GetRelativeRotation().Roll));
		}
		if (Age >= 32)
		{
			Test->TestTrue(TEXT("Released talons and roof return to rest"), Run->bReleased && bClosed);
			Next();
		}
	}
	else if (Run->Phase >= 8 && Run->Phase <= 10 && Age >= 22)
	{
		const int32 Widths[] = {45, 100, 180, 45};
		Test->TestTrue(TEXT("Select only the nest"), Pick(Site, Widths[Run->Phase - 8]));
		Camera->SetViewWidth(Widths[Run->Phase - 7]);
		if (Run->Phase == 10)
		{
			Test->TestTrue(TEXT("Hit nest"), Combat->ScheduleImpact(1, Run->Site, 400, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 11)
	{
		const double Shake = FMath::Max(FMath::Abs(FrameL->GetRelativeRotation().Roll), FMath::Abs(FrameR->GetRelativeRotation().Roll));
		Run->bShook |= Shake > 2.;
		if (Age >= 30)
		{
			Test->TestTrue(TEXT("Hanging frames shake and settle"), Run->bShook && Shake < .1 && Site->GetHealth() == 1300);
			Test->TestTrue(TEXT("Destroy nest"), Combat->ScheduleImpact(1, Run->Site, 3000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmNightWingNestView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveNightWingNest(this, MakeShared<FNightWingNestRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordPeakView, "GardenOfRealms.Art.SwordPeakViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSwordPeakRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Guard = 0;
	uint32 Job = 0;
	int32 PaidSteps = 0;
	double StoppedZ = 0.;
	int32 Delivered = 0;
	TSet<uint32> Seen;
	bool bRock = false;
	bool bBind = false;
	bool bBridge = false;
	bool bOrbit = false;
	bool bCrack = false;
	bool bSink = false;
	double Yaw = 0.;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSwordPeak, FAutomationTestBase*, Test, TSharedPtr<FSwordPeakRun>, Run);

bool FObserveSwordPeak::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 165.)
	{
		Test->AddError(FString::Printf(TEXT("Peak timeout in phase %d after %d deliveries"),Run->Phase,Run->Delivered));
		return true;
	}
	if (!Camera || !Combat || !Lines || !Lines->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center = TaixuProductionScenario::Center;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (!Run->Site)
	{
		if (!Test->TestTrue(TEXT("Advance to age two and stage a blocked peak"),
			TaixuProductionScenario::Stage(World,0,Run->Site,Run->Guard,true)))
		{
			return true;
		}
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(240.,180.,0.));
		FParse::Value(FCommandLine::Get(),TEXT("RealmSwordPeakFrames="),Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("SwordPeak phase %d step %lld"),Run->Phase,Step));
		Run->Since = Step;
		++Run->Phase;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"),*Run->Prefix,Run->Phase,Step),false,false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(),Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	if (Run->Phase == 10)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("PeakRemnant")))
			{
				++Count;
				const auto* Outer = Part(*It,TEXT("PeakSpan2"));
				const auto* Inner = Part(*It,TEXT("PeakSpan0"));
				const auto* Deck = Part(*It,TEXT("PeakDeck"));
				Run->bCrack |= Outer && Inner && !It->GetActorEnableCollision()
					&& Outer->GetRelativeLocation().Z + 65. < Inner->GetRelativeLocation().Z;
				Run->bSink |= Deck && Deck->GetRelativeLocation().Z < 110.;
			}
		}
		if (Age >= 47)
		{
			Test->TestTrue(TEXT("Bridge breaks before the peak sinks and clears"),Run->bCrack && Run->bSink
				&& !Count && !Site && !Player->GetSelectedIds().Contains(Run->Site));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test,TEXT("TAI_B08"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Peak still present"),Site))
	{
		return true;
	}
	auto* Base = Part(Site,TEXT("PeakBase"));
	auto* Lower = Part(Site,TEXT("PeakLower"));
	auto* Upper = Part(Site,TEXT("PeakUpper"));
	auto* Jade = Part(Site,TEXT("PeakJade"));
	auto* Deck = Part(Site,TEXT("PeakDeck"));
	auto* Threads = Part(Site,TEXT("PeakThreads"));
	auto* Inner = Part(Site,TEXT("PeakSpan0"));
	auto* Middle = Part(Site,TEXT("PeakSpan1"));
	auto* Outer = Part(Site,TEXT("PeakSpan2"));
	auto* Left = Part(Site,TEXT("PeakCloudL"));
	auto* Right = Part(Site,TEXT("PeakCloudR"));
	if (!Test->TestTrue(TEXT("Complete flight platform"),Base && Lower && Upper && Jade && Deck
		&& Threads && Inner && Middle && Outer && Left && Right))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center,Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Contains(Run->Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width * 50.,.1);
	};
	const FVector Exit = Center + FVector(0.,750.,1200.);
	const double Z = Deck->GetRelativeLocation().Z;
	const double Yaw = Left->GetRelativeRotation().Yaw;
	const double Gap = FMath::UnwindDegrees(Yaw - Right->GetRelativeRotation().Yaw);
	const bool bReady = Z > 848. && Gap > 68.;
	const bool bRest = FMath::Abs(Z - 694.) < .1 && FMath::Abs(Gap) < .1;
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const FName Types[] = {TEXT("TAI_U10"),TEXT("TAI_U11")};
	if (!Test->TestTrue(TEXT("Lift leaves the launch socket fixed"),Base->GetSocketLocation(TEXT("AirExit")).Equals(Exit,.1)))
	{
		return true;
	}
	if (Age > 60 || Run->Phase > 0)
	{
		const FTransform T = Threads->GetRelativeTransform();
		if (!Test->TestTrue(TEXT("Suspension stays pinned at both ends and the bridge follows the deck"),
			FMath::Abs(T.TransformPosition({0.,0.,39.}).Z - 595.) < .2
			&& FMath::Abs(T.TransformPosition({0.,0.,156.}).Z - Z - 18.) < .2
			&& FMath::Abs(Outer->GetRelativeLocation().Z - Z - 46.) < .2))
		{
			return true;
		}
	}
	auto Recruit = [&](FName Type) -> ARealmUnit*
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
			if (Id != Run->Guard && Unit && !Run->Seen.Contains(Id) && Unit->GetDefinitionId() == Type)
			{
				return Unit;
			}
		}
		return nullptr;
	};
	if (Run->Phase == 0)
	{
		Run->bRock |= Lower->GetRelativeScale3D().Z > .25 && !Upper->IsVisible();
		Run->bBind |= Jade->IsVisible() && Threads->IsVisible() && !Inner->IsVisible();
		Run->bBridge |= Inner->IsVisible() && Middle->IsVisible() && !Outer->IsVisible();
		if (Age <= 55)
		{
			Run->Yaw = Yaw;
		}
		Run->bOrbit |= Age > 65 && FMath::Abs(FMath::UnwindDegrees(Yaw - Run->Yaw)) > 6.;
		if (Age >= 80)
		{
			Test->TestTrue(TEXT("Stack, suspend, extend in order and orbit"),Run->bRock && Run->bBind && Run->bBridge
				&& Run->bOrbit && Outer->IsVisible() && Outer->GetRelativeScale3D().Y > .99 && bRest);
			Test->TestTrue(TEXT("Pick at 45 m"),Pick(45));
			Run->Job = Lines->Queue(0,Run->Site,Types[0]);
			if (!Test->TestTrue(TEXT("Queue guard"),Run->Job != 0))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 1 && Z > 745.)
	{
		Test->TestTrue(TEXT("Pause during lift"),Z < 830. && Lines->SetPaused(0,Run->Site,true));
		Run->PaidSteps = Jobs.IsEmpty() ? -1 : Jobs[0].Steps;
		Next();
	}
	else if (Run->Phase == 2)
	{
		if (Age <= 6)
		{
			Run->StoppedZ = Z;
		}
		if (Age >= 25)
		{
			Test->TestTrue(TEXT("Paused lift and paid steps hold"), !Jobs.IsEmpty() && Jobs[0].bPaused
				&& Jobs[0].Steps == Run->PaidSteps && FMath::Abs(Z - Run->StoppedZ) < .1);
			Test->TestTrue(TEXT("Cancel before launch"),Lines->Cancel(Run->Job));
			Next();
		}
	}
	else if (Run->Phase == 3 && Age >= 29)
	{
		Test->TestTrue(TEXT("Deck settles without deploying"),Jobs.IsEmpty() && bRest && !Recruit(Types[0]));
		Test->TestTrue(TEXT("Restart guard"),Lines->Queue(0,Run->Site,Types[0]) != 0);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 505)
	{
		auto* Blocker = Registry->Find(Run->Guard);
		if (!Test->TestTrue(TEXT("Occupied air lane holds completed guard and split clouds"),Blocker && bReady
			&& !Recruit(Types[0]) && Jobs.Num() == 1 && Jobs[0].Steps == 480 && Jobs[0].Duration == 480))
		{
			return true;
		}
		Blocker->SetActorLocation(Center + FVector(0.,1810.,1200.));
		Next();
	}
	else if (Run->Phase == 5)
	{
		if (auto* Unit = Recruit(Types[Run->Delivered]))
		{
			Test->AddInfo(FString::Printf(TEXT("Peak delivered %s step %lld offset %s deck %.2f gap %.2f"),
				*Unit->GetDefinitionId().ToString(),Step,*(Unit->GetActorLocation() - Center).ToString(),Z,Gap));
			Test->TestTrue(TEXT("One delivery at fixed flight altitude"),Jobs.IsEmpty() && Z > 810. && Gap > 54.
				&& Unit->GetActorLocation().Equals(Exit,5.));
			Run->Seen.Add(Unit->GetEntityId());
			Unit->SetActorLocation(Center + FVector(-1020. + 1220. * Run->Delivered,1190.,1200.));
			if (++Run->Delivered == 2)
			{
				Next();
			}
			else
			{
				Test->TestTrue(TEXT("Queue sky junk"),Lines->Queue(0,Run->Site,Types[1]) != 0);
			}
		}
	}
	else if (Run->Phase == 6 && Age >= 27)
	{
		Test->TestTrue(TEXT("Both launched, platform and cloud gap reset"),Run->Seen.Num() == 2 && bRest);
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"),Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 8 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"),Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Damage bridge"),Combat->ScheduleImpact(1,Run->Site,600,Step+1));
		Next();
	}
	else if (Run->Phase == 9 && Age >= 30)
	{
		Test->TestTrue(TEXT("Outer span tilts on hit"),Site->GetHealth() == 1100 && Outer->GetRelativeRotation().Roll > 10.);
		Test->TestTrue(TEXT("Destroy peak"),Combat->ScheduleImpact(1,Run->Site,3000,Step+1));
		Next();
	}
	return false;
}

bool FRealmSwordPeakView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this,FName(TEXT("TAI")),2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSwordPeak(this,MakeShared<FSwordPeakRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBeastPenView, "GardenOfRealms.Art.BeastPenViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FBeastPenRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Guard = 0;
	uint32 Job = 0;
	int32 PaidSteps = 0;
	int32 Delivered = 0;
	TSet<uint32> Seen;
	bool bRails = false;
	bool bSwing = false;
	bool bUp = false;
	bool bDown = false;
	bool bInnerFirst = false;
	bool bUnseated = false;
	bool bCave = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveBeastPen, FAutomationTestBase*, Test, TSharedPtr<FBeastPenRun>, Run);

bool FObserveBeastPen::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 165.)
	{
		Test->AddError(FString::Printf(TEXT("Pen timeout in phase %d after %d deliveries"),Run->Phase,Run->Delivered));
		return true;
	}
	if (!Camera || !Combat || !Lines || !Lines->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center = TaixuProductionScenario::Center;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (!Run->Site)
	{
		if (!Test->TestTrue(TEXT("Advance to age two and stage a blocked pen"),
			TaixuProductionScenario::StageSite(World,0,Run->Site,Run->Guard,TEXT("EMR_B07"),false)))
		{
			return true;
		}
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(0.,130.,0.));
		FParse::Value(FCommandLine::Get(),TEXT("RealmBeastPenFrames="),Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("BeastPen phase %d step %lld"),Run->Phase,Step));
		Run->Since = Step;
		++Run->Phase;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"),*Run->Prefix,Run->Phase,Step),false,false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(),Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	if (Run->Phase == 10)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("PenRemnant")))
			{
				++Count;
				const auto* Roof = Part(*It,TEXT("PenRoof"));
				const auto* Fence = Part(*It,TEXT("PenFenceL"));
				Run->bUnseated |= Fence && Fence->GetRelativeRotation().Pitch > 45. && !It->GetActorEnableCollision();
				Run->bCave |= Roof && Roof->GetRelativeLocation().Z < 90.;
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Posts loosen, roof falls, remains clear"), Run->bUnseated && Run->bCave
				&& !Count && !Site && !Player->GetSelectedIds().Contains(Run->Site));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test,TEXT("EMR_B07"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Pen still present"),Site))
	{
		return true;
	}
	auto* Base = Part(Site,TEXT("PenBase"));
	auto* Fence = Part(Site,TEXT("PenFenceL"));
	auto* Roof = Part(Site,TEXT("PenRoof"));
	auto* Bar = Part(Site,TEXT("PenBar"));
	auto* Bells = Part(Site,TEXT("PenBells"));
	auto* Brace = Part(Site,TEXT("PenBrace"));
	auto* Inner = Part(Site,TEXT("PenInner"));
	auto* Outer = Part(Site,TEXT("PenOuter"));
	if (!Test->TestTrue(TEXT("Complete pen"),Base && Fence && Roof && Bar && Bells && Brace && Inner && Outer))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center,Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Contains(Run->Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width * 50.,.1);
	};
	const FVector Exit = Base->GetSocketLocation(TEXT("Exit"));
	const double Lift = Brace->GetRelativeLocation().Z;
	const double A = Inner->GetRelativeLocation().X;
	const double B = -Outer->GetRelativeLocation().X;
	const bool bOpen = A > 315. && B > 315.;
	const bool bShut = A < .1 && B < .1;
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const FName Types[] = {TEXT("EMR_U07"),TEXT("EMR_U06"),TEXT("EMR_U08"),TEXT("EMR_U09")};
	auto Recruit = [&](FName Type) -> ARealmUnit*
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
			if (Unit && !Run->Seen.Contains(Id) && Unit->GetDefinitionId() == Type)
			{
				return Unit;
			}
		}
		return nullptr;
	};
	if (Run->Phase == 0)
	{
		Run->bRails |= Fence->GetRelativeScale3D().Z > .95 && !Roof->IsVisible();
		Run->bSwing |= Age >= 40 && FMath::Abs(Bells->GetRelativeRotation().Pitch) > 6.
			&& FMath::Abs(Bar->GetRelativeRotation().Roll) > .5;
		if (Age >= 70)
		{
			Test->TestTrue(TEXT("Enclose before roofing, bells and rail sway"),Run->bRails && Run->bSwing
				&& Roof->IsVisible() && !Brace->IsVisible() && bShut);
			Test->TestTrue(TEXT("Pick at 45 m"),Pick(45));
			Run->Job = Lines->Queue(0,Run->Site,Types[0]);
			if (!Test->TestTrue(TEXT("Start rider"),Run->Job != 0))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		Run->bUp |= Brace->IsVisible() && Lift > 268.;
		Run->bDown |= Brace->IsVisible() && Lift < 228.;
		if (Age >= 56)
		{
			Test->TestTrue(TEXT("Fit the brace before opening"),Run->bUp && Run->bDown && bShut);
			Test->TestTrue(TEXT("Pause"),Lines->SetPaused(0,Run->Site,true));
			Run->PaidSteps = Jobs.IsEmpty() ? -1 : Jobs[0].Steps;
			Next();
		}
	}
	else if (Run->Phase == 2)
	{
		const double Expected = 248. + 27. * FMath::Cos(double(Run->PaidSteps % 32) * UE_DOUBLE_PI / 16.);
		Test->TestTrue(TEXT("Pause holds payment"),!Jobs.IsEmpty() && Jobs[0].bPaused && Jobs[0].Steps == Run->PaidSteps);
		if (Age >= 4)
		{
			Test->TestTrue(TEXT("Brace follows frozen payment"),Brace->IsVisible() && FMath::Abs(Lift - Expected) < .1 && bShut);
		}
		if (Age >= 25)
		{
			Test->TestTrue(TEXT("Resume"),Lines->SetPaused(0,Run->Site,false));
			Next();
		}
	}
	else if (Run->Phase == 3 && Age >= 20)
	{
		Test->TestTrue(TEXT("Work resumed"),!Jobs.IsEmpty() && Jobs[0].Steps > Run->PaidSteps && Brace->IsVisible());
		Test->TestTrue(TEXT("Cancel"),Lines->Cancel(Run->Job));
		Next();
	}
	else if (Run->Phase == 4)
	{
		if (Run->Job && Age >= 15)
		{
			Test->TestTrue(TEXT("Cancel clears brace without delivery"),Jobs.IsEmpty() && bShut && !Brace->IsVisible() && !Recruit(Types[0]));
			if (!Test->TestTrue(TEXT("Restart rider"),Lines->Queue(0,Run->Site,Types[0]) != 0))
			{
				return true;
			}
			Run->Job = 0;
		}
		Run->bInnerFirst |= A > 270. && B < .1;
		if (B > .1)
		{
			Test->TestTrue(TEXT("Outer gate waits for inner"),A > 315.);
		}
		if (Age >= 325)
		{
			auto* Blocker = Registry->Find(Run->Guard);
			if (!Test->TestTrue(TEXT("Blocked rider waits behind open gates"),Blocker && Run->bInnerFirst && bOpen
				&& !Brace->IsVisible() && !Recruit(Types[0]) && Jobs.Num() == 1 && Jobs[0].Steps == 280 && Jobs[0].Duration == 280))
			{
				return true;
			}
			Blocker->SetActorLocation(Center + FVector(0.,1520.,0.));
			Next();
		}
	}
	else if (Run->Phase == 5)
	{
		if (auto* Unit = Recruit(Types[Run->Delivered]))
		{
			Test->AddInfo(FString::Printf(TEXT("Pen delivered %s step %lld offset %s"),*Unit->GetDefinitionId().ToString(),
				Step,*(Unit->GetActorLocation() - Center).ToString()));
			Test->TestTrue(TEXT("Clear gate and exactly one completed job"),Jobs.IsEmpty() && A > 190. && B > 190.
				&& FVector::Dist2D(Unit->GetActorLocation(),Exit) < 5.);
			Run->Seen.Add(Unit->GetEntityId());
			Unit->SetActorLocation(Center + FVector(-930. + 620. * Run->Delivered,1020.,0.));
			++Run->Delivered;
			if (Run->Delivered == 4)
			{
				Next();
			}
			else if (!Test->TestTrue(TEXT("Queue next unit"),TaixuProductionScenario::PrepareRecruit(Lines,0,Run->Site,Types[Run->Delivered]) != 0))
			{
				return true;
			}
		}
	}
	else if (Run->Phase == 6 && Age >= 27)
	{
		Test->TestTrue(TEXT("All four deployed and gates closed"),Run->Seen.Num() == 4 && bShut && !Brace->IsVisible());
		for (const FName Type : Types)
		{
			Test->TestNull(TEXT("No duplicate recruit"),Recruit(Type));
		}
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"),Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 8 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"),Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Damage pen"),Combat->ScheduleImpact(1,Run->Site,600,Step+1));
		Next();
	}
	else if (Run->Phase == 9 && Age >= 30)
	{
		Test->TestTrue(TEXT("Fence leans on hit"),Site->GetHealth() == 1500 && Fence->GetRelativeRotation().Pitch > 8.);
		Test->TestTrue(TEXT("Destroy pen"),Combat->ScheduleImpact(1,Run->Site,3000,Step+1));
		Next();
	}
	return false;
}

bool FRealmBeastPenView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this,FName(TEXT("EMR")),2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveBeastPen(this,MakeShared<FBeastPenRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBlackIronFoundryView, "GardenOfRealms.Art.BlackIronFoundryViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FBlackIronFoundryRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Blocker = 0;
	uint32 Cancelled = 0;
	uint32 Rider = 0;
	int32 Population = 0;
	int32 PausedAt = 0;
	double HeldBellows = 0.;
	double HeldRoll = 0.;
	double Minimum = 1.;
	double Maximum = 0.;
	double IdleRoll = 0.;
	bool bRaised = false;
	bool bTurning = false;
	bool bResumed = false;
	bool bHoisted = false;
	bool bPoured = false;
	bool bDrained = false;
	bool bLowered = false;
	bool bOpened = false;
	bool bShook = false;
	bool bCollapsed = false;
	FString Prefix;

	static const UStaticMeshComponent* Part(AActor* Actor, const TCHAR* Name)
	{
		const FName Tag(*(FString(TEXT("BlackIronFoundry")) + Name));
		const auto Parts = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	}
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveBlackIronFoundry, FAutomationTestBase*, Test, TSharedPtr<FBlackIronFoundryRun>, Run);

bool FObserveBlackIronFoundry::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 75.)
	{
		Test->AddError(FString::Printf(TEXT("BlackIronFoundry timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || !Lines || !Lines->Civilization.IsValid() || Harvest->GetWorkers(0).IsEmpty())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100., -11400., 0.);
	const FVector Exit = Center + FVector(0., 650., 0.);
	const FName Type(TEXT("NGT_U07"));
	if (!Run->Site)
	{
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		// Advance only the prerequisite. Both orders below run on the regular battle clock.
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		auto* Lab = World->SpawnActor<ARealmBuilding>(Center + FVector(7300., 0., 0.), FRotator::ZeroRotator);
		const uint32 Id = Lab->Initialize(0, TEXT("NGT_B06"));
		Lab->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B06")).Health);
		if (!Test->TestTrue(TEXT("Start the second age"), Lines->Queue(0, Id, TEXT("Age2")) != 0))
		{
			return true;
		}
		for (int32 I = 0; I < 1200 && !Lines->GetJobs(Id).IsEmpty(); ++I)
		{
			Lines->AdvanceOneStep();
		}
		if (!Test->TestTrue(TEXT("Second age reached"), Lines->Age(0) == 2 && Lines->GetJobs(Id).IsEmpty()))
		{
			return true;
		}
		auto* Foundry = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Run->Site = Foundry->Initialize(0, TEXT("NGT_B07"));
		Foundry->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B07")).Health);
		FRealmBlockout::Dress(Foundry, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Run->Blocker = Harvest->GetWorkers(0)[0];
		Run->Population = Lines->Population(0);
		FParse::Value(FCommandLine::Get(), TEXT("RealmBlackIronFoundryFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(125., 200., 0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("BlackIronFoundry phase %d step %lld"), Run->Phase, Step));
		Run->Since = Step;
		++Run->Phase;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	if (Run->Phase == 12)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("BlackIronFoundryRemnant")))
			{
				continue;
			}
			++Count;
			const auto* Left = Run->Part(*It, TEXT("StackL"));
			const auto* Right = Run->Part(*It, TEXT("StackR"));
			const auto* Stream = Run->Part(*It, TEXT("Stream"));
			const auto* Pool = Run->Part(*It, TEXT("Pool"));
			const auto* A = Run->Part(*It, TEXT("SpillL"));
			const auto* B = Run->Part(*It, TEXT("SpillR"));
			if (!Test->TestTrue(TEXT("One nonblocking wreck, no active casting"), Count == 1 && Left && Right && A && B
				&& Pool && Stream && !Stream->IsVisible() && !Pool->IsVisible() && !It->GetActorEnableCollision()
				&& !Left->CanEverAffectNavigation() && Left->GetCollisionEnabled() == ECollisionEnabled::NoCollision))
			{
				return true;
			}
			if (!Run->bCollapsed && A->IsVisible() && B->IsVisible() && Left->GetRelativeRotation().Roll > 41.
				&& Right->GetRelativeRotation().Roll < -41.)
			{
				Run->bCollapsed = true;
				Test->AddInfo(FString::Printf(TEXT("BlackIronFoundry overflow step %lld rolls %.1f/%.1f"), Step,
					Left->GetRelativeRotation().Roll, Right->GetRelativeRotation().Roll));
			}
		}
		if (Age >= 46)
		{
			Test->TestTrue(TEXT("Inward flue collapse, both spills, cleanup and deselection"), Run->bCollapsed && !Count
				&& !Site && !Player->GetSelectedIds().Contains(Run->Site) && Registry->Find(Run->Rider));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("NGT_B07"));
			Next();
			return true;
		}
		return false;
	}
	auto* Blocker = Registry->Find(Run->Blocker);
	if (!Test->TestTrue(TEXT("Live foundry and mine cart"), Site && Blocker))
	{
		return true;
	}
	const auto* Base = Run->Part(Site, TEXT("Base"));
	const auto* Left = Run->Part(Site, TEXT("StackL"));
	const auto* Right = Run->Part(Site, TEXT("StackR"));
	const auto* Bellows = Run->Part(Site, TEXT("Bellows"));
	const auto* Wheel = Run->Part(Site, TEXT("Wheel"));
	const auto* Chain = Run->Part(Site, TEXT("Chain"));
	const auto* Mold = Run->Part(Site, TEXT("Mold"));
	const auto* Stream = Run->Part(Site, TEXT("Stream"));
	const auto* Pool = Run->Part(Site, TEXT("Pool"));
	const auto* GateL = Run->Part(Site, TEXT("GateL"));
	const auto* GateR = Run->Part(Site, TEXT("GateR"));
	const auto* SpillL = Run->Part(Site, TEXT("SpillL"));
	const auto* SpillR = Run->Part(Site, TEXT("SpillR"));
	if (!Test->TestTrue(TEXT("Full foundry with unlit spillways and aligned exit"), Base && Left && Right && Bellows
		&& Wheel && Chain && Mold && Stream && Pool && GateL && GateR && SpillL && SpillR && !SpillL->IsVisible()
		&& !SpillR->IsVisible() && Base->GetSocketLocation(TEXT("Exit")).Equals(Exit, .1)))
	{
		return true;
	}
	auto Pick = [&](ARealmEntity* Entity, int32 Meters)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Entity->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectionCount() == 1 && Player->GetSelectedIds().Contains(Entity->GetEntityId())
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Meters * 50., .1);
	};
	const double Roll = Wheel->GetRelativeRotation().Roll;
	const double Pump = Bellows->GetRelativeScale3D().Z;
	const double Height = Mold->GetRelativeLocation().Z;
	const double Link = Chain->GetRelativeScale3D().Z;
	const double L = GateL->GetRelativeLocation().X;
	const double R = GateR->GetRelativeLocation().X;
	const bool bClosed = FMath::Abs(L + 112.) < .5 && FMath::Abs(R - 112.) < .5;
	const bool bRest = FMath::Abs(Height - 124.) < .5 && !Stream->IsVisible() && !Pool->IsVisible();
	const bool bCasting = FMath::Abs(Height - 236.) < .5 && Stream->IsVisible() && Pool->IsVisible();
	if (!Test->TestTrue(TEXT("Chain length, raised pour, pool height and mirrored doors"),
		FMath::Abs(Height + Link * 192. - 316.) < .5 && Height >= 123.9 && Height <= 236.1
		&& (!Stream->IsVisible() || Height > 235.5) && (!Pool->IsVisible() || FMath::Abs(Pool->GetRelativeLocation().Z - Height) < .5)
		&& FMath::Abs(L + R) < .5 && (Run->Phase == 7 || bClosed)))
	{
		return true;
	}
	const auto& Jobs = Lines->GetJobs(Run->Site);
	ARealmUnit* Rider = nullptr;
	for (uint32 Id : Registry->OwnedIds(0))
	{
		auto* Candidate = Cast<ARealmUnit>(Registry->Find(Id));
		if (Candidate && Candidate->GetDefinitionId() == Type)
		{
			if (!Test->TestTrue(TEXT("Only one trained rider, only after unblocking"), Run->Phase >= 7 && !Rider))
			{
				return true;
			}
			Rider = Candidate;
		}
	}
	if (Run->Phase == 0)
	{
		Run->bRaised |= FMath::Abs(Left->GetRelativeScale3D().Z - Right->GetRelativeScale3D().Z) > .08;
		if (Age >= 36)
		{
			if (Run->Minimum > Run->Maximum)
			{
				Run->IdleRoll = Roll;
			}
			Run->Minimum = FMath::Min(Run->Minimum, Pump);
			Run->Maximum = FMath::Max(Run->Maximum, Pump);
			Run->bTurning |= FMath::Abs(FMath::UnwindDegrees(Roll - Run->IdleRoll)) > 2.;
		}
		if (Age >= 86)
		{
			Test->AddInfo(FString::Printf(TEXT("BlackIronFoundry idle bellows %.3f to %.3f"), Run->Minimum, Run->Maximum));
			if (!Test->TestTrue(TEXT("Flues rise in sequence, idle wheel and bellows, select and order a rider"),
				Run->bRaised && Run->bTurning && Run->Maximum - Run->Minimum > .15 && Left->GetRelativeScale3D().Z > .99
				&& Right->GetRelativeScale3D().Z > .99 && bRest && Pick(Site, 45) && Player->OrderProduction(Type)))
			{
				return true;
			}
			Next();
		}
		return false;
	}
	if (Run->Phase == 4)
	{
		if (!Test->TestTrue(TEXT("Cancellation resets the mold and never opens the doors"),
			Jobs.IsEmpty() && (Age < 3 || bRest) && Lines->Population(0) == Run->Population))
		{
			return true;
		}
		if (Age >= 28)
		{
			Blocker->SetActorLocation(Exit);
			Test->TestTrue(TEXT("Restart with blocked exit"), Player->OrderProduction(Type));
			Next();
		}
		return false;
	}
	if (Run->Phase <= 6)
	{
		if (!Test->TestTrue(TEXT("One real 260-crystal, 280-step nightmare order"),
			Jobs.Num() == 1 && Jobs[0].Definition == Type && Jobs[0].Duration == 280 && Jobs[0].Cost == 260
			&& Jobs[0].Paid == 260 * Jobs[0].Steps / 280 && Lines->Population(0) == Run->Population))
		{
			return true;
		}
		const auto& Job = Jobs[0];
		if (Run->Phase == 1 && Job.Steps >= 126)
		{
			Run->PausedAt = Job.Steps;
			Run->Cancelled = Job.Id;
			Test->TestTrue(TEXT("Pause during the pour"), bCasting && Lines->SetPaused(0, Run->Site, true));
			Next();
		}
		else if (Run->Phase == 2)
		{
			Test->TestTrue(TEXT("Paused work retains the raised, filled mold"), Job.bPaused && Job.Steps == Run->PausedAt && bCasting);
			if (Age >= 3)
			{
				if (!Run->HeldBellows)
				{
					Run->HeldBellows = Pump;
					Run->HeldRoll = Roll;
				}
				Test->TestTrue(TEXT("Wheel and bellows freeze on paid step"),
					FMath::Abs(Run->HeldBellows - Pump) < .001 && FMath::Abs(FMath::UnwindDegrees(Run->HeldRoll - Roll)) < .1);
			}
			if (Age >= 24)
			{
				Test->AddInfo(FString::Printf(TEXT("BlackIronFoundry paused %d mold %.1f chain %.3f wheel %.1f pump %.3f"),
					Job.Steps, Height, Link, Roll, Pump));
				Test->TestTrue(TEXT("Resume casting"), Lines->SetPaused(0, Run->Site, false));
				Next();
			}
		}
		else if (Run->Phase == 3)
		{
			Run->bResumed |= FMath::Abs(Run->HeldBellows - Pump) > .01 || FMath::Abs(FMath::UnwindDegrees(Run->HeldRoll - Roll)) > 1.;
			if (Job.Steps >= Run->PausedAt + 16)
			{
				auto* Economy = Harvest->GetEconomy(0);
				const int64 Before = Economy->GetRefunded();
				const int32 Paid = Job.Paid;
				Test->TestTrue(TEXT("Resumed work cancels and refunds once"), Run->bResumed && bCasting
					&& Player->CancelProduction() && !Player->CancelProduction() && Economy->GetRefunded() - Before == Paid);
				Test->AddInfo(FString::Printf(TEXT("BlackIronFoundry cancelled during pour refund %d"), Paid));
				Next();
			}
		}
		else if (Run->Phase == 5)
		{
			Run->bHoisted |= Height > 140. && Height < 220. && Job.Steps < 90;
			Run->bPoured |= Run->bHoisted && bCasting;
			Run->bDrained |= Run->bPoured && !Stream->IsVisible() && Pool->IsVisible() && Height < 230.;
			Run->bLowered |= Run->bDrained && bRest;
			if (Job.Steps == Job.Duration)
			{
				Test->TestTrue(TEXT("Fresh cast lifts, pours, drains and lowers before release"),
					Job.Id != Run->Cancelled && Run->bLowered && Job.Paid == 260 && bRest);
				Next();
			}
		}
		else if (Run->Phase == 6)
		{
			Test->TestTrue(TEXT("Paid job waits behind closed gates at the obstructed exit"),
				Job.Steps == 280 && Job.Paid == 260 && bRest && Blocker->GetActorLocation().Equals(Exit, .5));
			if (Age >= 24)
			{
				Test->AddInfo(FString::Printf(TEXT("BlackIronFoundry blocked %lld steps paid %d gates %.1f/%.1f"), Age, Job.Paid, L, R));
				Blocker->SetActorLocation(Center + FVector(0., 1600., 0.));
				Next();
			}
		}
		return false;
	}
	if (Run->Phase == 7 && Rider && !Run->Rider)
	{
		Run->Rider = Rider->GetEntityId();
		Test->TestTrue(TEXT("Selectable rider arrives at the 650 cm exit"), Rider->GetActorLocation().Equals(Exit, 1.) && Pick(Rider, 45));
		Test->AddInfo(FString::Printf(TEXT("BlackIronFoundry delivery step %lld offset %s"), Step, *(Rider->GetActorLocation() - Center).ToString()));
	}
	if (!Test->TestTrue(TEXT("Only the delivered rider can trigger the doors"), Rider && Run->Rider == Rider->GetEntityId()
		&& Lines->Population(0) == Run->Population + 1 && Jobs.IsEmpty() && bRest))
	{
		return true;
	}
	if (Run->Phase == 7)
	{
		if (!Run->bOpened && L < -342. && R > 342.)
		{
			Run->bOpened = true;
			Test->AddInfo(FString::Printf(TEXT("BlackIronFoundry open step %lld gates %.1f/%.1f"), Step, L, R));
		}
		if (Age >= 32)
		{
			Test->TestTrue(TEXT("Heavy doors fully open then close once"), Run->bOpened && bClosed);
			Next();
		}
	}
	else if (Run->Phase >= 8 && Run->Phase <= 10 && Age >= 22)
	{
		const int32 Widths[] = {45, 100, 180, 45};
		Test->TestTrue(TEXT("Select only the foundry"), Pick(Site, Widths[Run->Phase - 8]));
		Camera->SetViewWidth(Widths[Run->Phase - 7]);
		if (Run->Phase == 10)
		{
			Test->TestTrue(TEXT("Hit foundry"), Combat->ScheduleImpact(1, Run->Site, 400, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 11)
	{
		const double Shake = FMath::Max(FMath::Abs(Left->GetRelativeRotation().Roll), FMath::Abs(Right->GetRelativeRotation().Roll));
		Run->bShook |= Shake > .5;
		if (Age >= 30)
		{
			Test->TestTrue(TEXT("Stacks shake and settle"), Run->bShook && Shake < .1 && Site->GetHealth() == 1700);
			Test->TestTrue(TEXT("Destroy foundry"), Combat->ScheduleImpact(1, Run->Site, 3000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmBlackIronFoundryView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveBlackIronFoundry(this, MakeShared<FBlackIronFoundryRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpiritForgeView, "GardenOfRealms.Art.SpiritForgeViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSpiritForgeRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Guard = 0;
	uint32 Job = 0;
	int32 PaidSteps = 0;
	double StoppedZ = 0.;
	int32 Delivered = 0;
	TSet<uint32> Seen;
	bool bHung = false;
	bool bSwing = false;
	bool bFeed = false;
	bool bStrike = false;
	bool bUnseated = false;
	bool bCave = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSpiritForge, FAutomationTestBase*, Test, TSharedPtr<FSpiritForgeRun>, Run);

bool FObserveSpiritForge::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 165.)
	{
		Test->AddError(FString::Printf(TEXT("Forge timeout in phase %d after %d deliveries"),Run->Phase,Run->Delivered));
		return true;
	}
	if (!Camera || !Combat || !Lines || !Lines->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center = SpiritForgeScenario::Center;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (!Run->Site)
	{
		if (!Test->TestTrue(TEXT("Advance to age two and stage a blocked forge"),
			SpiritForgeScenario::Stage(World,0,Run->Site,Run->Guard)))
		{
			return true;
		}
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(0.,130.,0.));
		FParse::Value(FCommandLine::Get(),TEXT("RealmSpiritForgeFrames="),Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("SpiritForge phase %d step %lld"),Run->Phase,Step));
		Run->Since = Step;
		++Run->Phase;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"),*Run->Prefix,Run->Phase,Step),false,false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(),Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	if (Run->Phase == 10)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("ForgeRemnant")))
			{
				++Count;
				const auto* Handle = Part(*It,TEXT("ForgeHandle"));
				const auto* Mouth = Part(*It,TEXT("ForgeFurnace"));
				Run->bUnseated |= Handle && Handle->GetRelativeLocation().Z < 120. && !It->GetActorEnableCollision();
				Run->bCave |= Mouth && Mouth->GetRelativeScale3D().Z < .12;
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Handle falls, furnace caves in, remains clear"), Run->bUnseated && Run->bCave
				&& !Count && !Site && !Player->GetSelectedIds().Contains(Run->Site));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test,TEXT("TAI_B07"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Forge still present"),Site))
	{
		return true;
	}
	auto* Base = Part(Site,TEXT("ForgeBase"));
	auto* Hammer = Part(Site,TEXT("ForgeHammer"));
	auto* Handle = Part(Site,TEXT("ForgeHandle"));
	auto* Wing = Part(Site,TEXT("ForgeWing0"));
	auto* Fire = Part(Site,TEXT("ForgeFire"));
	auto* Billet = Part(Site,TEXT("ForgeBillet"));
	auto* Left = Part(Site,TEXT("ForgeDoor0"));
	auto* Right = Part(Site,TEXT("ForgeDoor1"));
	auto* Furnace = Part(Site,TEXT("ForgeFurnace"));
	if (!Test->TestTrue(TEXT("Complete forge"),Base && Hammer && Handle && Wing && Fire && Billet && Left && Right && Furnace))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center,Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Contains(Run->Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width * 50.,.1);
	};
	const FVector Exit = Base->GetSocketLocation(TEXT("Exit"));
	const double Lift = Hammer->GetRelativeLocation().Z;
	const bool bOpen = Left->GetRelativeRotation().Yaw > 83. && Right->GetRelativeRotation().Yaw < -83.;
	const bool bShut = FMath::Abs(Left->GetRelativeRotation().Yaw) < .1 && FMath::Abs(Right->GetRelativeRotation().Yaw) < .1;
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const FName Types[] = {TEXT("TAI_U07"),TEXT("TAI_U06"),TEXT("TAI_U08"),TEXT("TAI_U09")};
	auto Recruit = [&](FName Type) -> ARealmUnit*
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
			if (Unit && !Run->Seen.Contains(Id) && Unit->GetDefinitionId() == Type)
			{
				return Unit;
			}
		}
		return nullptr;
	};
	if (Run->Phase == 0)
	{
		Run->bHung |= Hammer->IsVisible() && Handle->IsVisible() && Wing->GetRelativeScale3D().Z < .1;
		Run->bSwing |= Age >= 40 && FMath::Abs(Hammer->GetRelativeLocation().Y + 36.) > 9.
			&& Hammer->GetUpVector().Equals(Handle->GetUpVector(),.01);
		if (Age >= 70)
		{
			Test->TestTrue(TEXT("Hang before wings, then sway at rest"),Run->bHung && Run->bSwing
				&& Wing->GetRelativeScale3D().Z > .99 && !Fire->IsVisible() && !Billet->IsVisible() && bShut);
			Test->TestTrue(TEXT("Pick at 45 m"),Pick(45));
			Run->Job = Lines->Queue(0,Run->Site,Types[0]);
			if (!Test->TestTrue(TEXT("Start rider"),Run->Job != 0))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		Run->bFeed |= Billet->IsVisible() && Billet->GetRelativeLocation().Y < -100.;
		Run->bStrike |= Fire->IsVisible() && Lift < 244. && FMath::Abs(Billet->GetRelativeLocation().Y + 36.) < 1.
			&& FMath::Abs(Hammer->Bounds.GetBox().Min.Z - Billet->Bounds.GetBox().Max.Z) < 3.
			&& Handle->Bounds.GetBox().Min.Z <= Hammer->Bounds.GetBox().Max.Z;
		if (Age >= 56)
		{
			Test->TestTrue(TEXT("Feed from furnace and forge on anvil"),Run->bFeed && Run->bStrike && bShut);
			Test->TestTrue(TEXT("Pause"),Lines->SetPaused(0,Run->Site,true));
			Run->PaidSteps = Jobs.IsEmpty() ? -1 : Jobs[0].Steps;
			Next();
		}
	}
	else if (Run->Phase == 2)
	{
		if (Age <= 6)
		{
			Run->StoppedZ = Lift;
		}
		if (Age >= 25)
		{
			Test->TestTrue(TEXT("Paused stroke holds, fire off"),!Jobs.IsEmpty() && Jobs[0].bPaused
				&& Jobs[0].Steps == Run->PaidSteps && FMath::Abs(Lift - Run->StoppedZ) < .1 && !Fire->IsVisible());
			Test->TestTrue(TEXT("Cancel paused job"),Lines->Cancel(Run->Job));
			Next();
		}
	}
	else if (Run->Phase == 3 && Age >= 24)
	{
		Test->TestTrue(TEXT("No delivery on cancellation"),Jobs.IsEmpty() && bShut && !Recruit(Types[0]) && !Billet->IsVisible());
		if (!Test->TestTrue(TEXT("Restart rider"),Lines->Queue(0,Run->Site,Types[0]) != 0))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 4 && Age >= 302)
	{
		auto* Blocker = Registry->Find(Run->Guard);
		if (!Test->TestTrue(TEXT("Blocked rider waits behind open gates"),Blocker && bOpen && !Fire->IsVisible()
			&& !Billet->IsVisible() && !Recruit(Types[0]) && Jobs.Num() == 1 && Jobs[0].Steps == 280 && Jobs[0].Duration == 280))
		{
			return true;
		}
		Blocker->SetActorLocation(Center + FVector(0.,1520.,0.));
		Next();
	}
	else if (Run->Phase == 5)
	{
		if (auto* Unit = Recruit(Types[Run->Delivered]))
		{
			Test->AddInfo(FString::Printf(TEXT("Forge delivered %s step %lld offset %s"),*Unit->GetDefinitionId().ToString(),
				Step,*(Unit->GetActorLocation() - Center).ToString()));
			Test->TestTrue(TEXT("Clear gate and exactly one completed job"),Jobs.IsEmpty() && bOpen
				&& FVector::Dist2D(Unit->GetActorLocation(),Exit) < 5.);
			Run->Seen.Add(Unit->GetEntityId());
			Unit->SetActorLocation(Center + FVector(-930. + 620. * Run->Delivered,1020.,0.));
			++Run->Delivered;
			if (Run->Delivered == 4)
			{
				Next();
			}
			else if (!Test->TestTrue(TEXT("Queue next unit"),Lines->Queue(0,Run->Site,Types[Run->Delivered]) != 0))
			{
				return true;
			}
		}
	}
	else if (Run->Phase == 6 && Age >= 27)
	{
		Test->TestTrue(TEXT("All four deployed and gates closed"),Run->Seen.Num() == 4 && bShut && !Billet->IsVisible());
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"),Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 8 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"),Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Damage workshop"),Combat->ScheduleImpact(1,Run->Site,600,Step+1));
		Next();
	}
	else if (Run->Phase == 9 && Age >= 30)
	{
		Test->TestTrue(TEXT("Furnace buckles on hit"),Site->GetHealth() == 1500 && Furnace->GetRelativeScale3D().Z < .8);
		Test->TestTrue(TEXT("Destroy workshop"),Combat->ScheduleImpact(1,Run->Site,3000,Step+1));
		Next();
	}
	return false;
}

bool FRealmSpiritForgeView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this,FName(TEXT("TAI")),2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSpiritForge(this,MakeShared<FSpiritForgeRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmScriptureHallView, "GardenOfRealms.Art.ScriptureHallViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FScriptureHallRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Job = 0;
	int32 PausedAt = 0;
	bool bUpperFell = false;
	bool bRestored = false;
	bool bIdle = false;
	bool bRaised = false;
	FString Prefix;
	bool bSealed = false;
	bool bRising = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveScriptureHall, FAutomationTestBase*, Test, TSharedPtr<FScriptureHallRun>, Run);

bool FObserveScriptureHall::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("ScriptureHall timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("TAI_B06"), Center, 1350);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmScriptureHallFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("ScriptureHall phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center);
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("HallRemnant")))
			{
				++Count;
				auto* Top = Part(*It, TEXT("HallFloor2"));
				auto* Bottom = Part(*It, TEXT("HallFloor0"));
				auto* Shelf = Part(*It, TEXT("HallShelf0"));
				if (Top && Bottom && Shelf)
				{
					Run->bUpperFell |= Top->GetRelativeScale3D().Z < .72 && Bottom->GetRelativeScale3D().Z > .96;
					Run->bSealed |= Top->GetRelativeLocation().Z < 190. && Bottom->GetRelativeScale3D().Z < .24
						&& FMath::Abs(Shelf->GetRelativeRotation().Pitch) > 45. && !It->GetActorEnableCollision();
				}
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Top first, shelves toppled, cleared and deselected"), Run->bUpperFell && Run->bSealed && !Count
				&& !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("TAI_B06"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Floor = Part(Station, TEXT("HallFloor0"));
	auto* Roof = Part(Station, TEXT("HallRoof0"));
	auto* Crown = Part(Station, TEXT("HallRoof2"));
	auto* Scroll = Part(Station, TEXT("HallScroll0"));
	auto* Roll = Part(Station, TEXT("HallRoll0"));
	auto* Blind = Part(Station, TEXT("HallBlind"));
	auto* Rod = Part(Station, TEXT("HallRod"));
	auto* Shelf = Part(Station, TEXT("HallShelf1"));
	if (!Test->TestTrue(TEXT("Assembly"), Floor && Roof && Crown && Scroll && Roll && Blind && Rod && Shelf))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const double Height = Rod->GetComponentLocation().Z;
	const double Silk = Scroll->GetRelativeScale3D().Z;
	const auto& Jobs = Lines->GetJobs(Run->Station);
	const FName Tech(TEXT("TAI_T01"));
	if (Run->Phase > 0)
	{
		Test->TestTrue(TEXT("Blind ends on rod"), FMath::Abs(299. - 214. * Blind->GetRelativeScale3D().Z - Height) < .2);
		Test->TestTrue(TEXT("Roll follows swinging silk"), Roll->GetComponentLocation().Equals(
			Scroll->GetComponentTransform().TransformPosition(FVector(0.,0.,-236.)),.2));
	}
	if (Run->Phase == 0)
	{
		Run->bRising |= Floor->GetRelativeScale3D().Z > .94 && Roof->GetRelativeScale3D().X < .74
			&& Crown->GetRelativeScale3D().X < .1;
		Run->bIdle |= Age > 46 && FMath::Abs(Scroll->GetRelativeRotation().Roll) > 2.;
		if (Age >= 74)
		{
			Test->TestTrue(TEXT("Columns before tiles, silk sways above a closed blind"), Run->bRising && Run->bIdle
				&& Crown->GetRelativeScale3D().X > .99 && Silk > .99 && Height < 86.);
			Test->TestTrue(TEXT("Pick at 45 m"), Pick(45));
			Run->Job = Lines->Queue(0, Run->Station, Tech);
			Test->TestTrue(TEXT("Start study"), Run->Job != 0);
			Next();
		}
	}
	else if (Run->Phase == 1 && Age >= 35)
	{
		Test->TestTrue(TEXT("Raise blind during research"), !Jobs.IsEmpty() && Jobs[0].Duration == 400
			&& Height > 260. && Silk > .99);
		Test->TestTrue(TEXT("Pause"), Lines->SetPaused(0, Run->Station, true));
		Run->PausedAt = Jobs.IsEmpty() ? -1 : Jobs[0].Steps;
		Next();
	}
	else if (Run->Phase == 2 && Age >= 25)
	{
		Test->TestTrue(TEXT("Study paused, blind half open"), !Jobs.IsEmpty() && Jobs[0].bPaused
			&& Jobs[0].Steps == Run->PausedAt && Height > 165. && Height < 200. && Silk > .99);
		Test->TestTrue(TEXT("Resume"), Lines->SetPaused(0, Run->Station, false));
		Next();
	}
	else if (Run->Phase == 3 && Age >= 25)
	{
		Test->TestTrue(TEXT("Resume and reopen"), !Jobs.IsEmpty() && Jobs[0].Steps > Run->PausedAt && Height > 260.);
		Test->TestTrue(TEXT("Cancel first study"), Lines->Cancel(Run->Job));
		Next();
	}
	else if (Run->Phase == 4)
	{
		Test->TestTrue(TEXT("Cancel does not wind the scrolls"), Silk > .99);
		if (Age >= 36)
		{
			Test->TestTrue(TEXT("Blind closes after cancellation"), Jobs.IsEmpty() && Height < 86. && !Lines->HasTechnology(0, Tech));
			Test->TestTrue(TEXT("Restart study"), Lines->Queue(0, Run->Station, Tech) != 0);
			Next();
		}
	}
	else if (Run->Phase == 5)
	{
		const bool bLearned = Lines->HasTechnology(0, Tech);
		if (!bLearned)
		{
			Test->TestTrue(TEXT("No premature windup"), Silk > .99);
		}
		if (!Run->bRaised && Silk < .14 && bLearned)
		{
			Run->bRaised = true;
			Test->AddInfo(FString::Printf(TEXT("Hall scrolls wound at step %lld"), Step));
		}
		Run->bRestored |= Run->bRaised && Silk > .99 && Height < 86.;
		if (Age >= 460)
		{
			Test->TestTrue(TEXT("Complete, wind, reopen scrolls and close entrance"), Run->bRestored && Jobs.IsEmpty() && bLearned);
			Camera->SetViewWidth(100);
			Next();
		}
	}
	else if (Run->Phase == 6 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit lab"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 8 && Age >= 35)
	{
		Test->TestTrue(TEXT("Shelf tilts when hit"), FMath::Abs(Shelf->GetRelativeRotation().Pitch) > 6. && Station->GetHealth() == 950);
		Test->TestTrue(TEXT("Destroy lab"), Combat->ScheduleImpact(1, Run->Station, 2000, Step + 1));
		Next();
	}
	return false;
}

bool FRealmScriptureHallView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveScriptureHall(this, MakeShared<FScriptureHallRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmElderCouncilView, "GardenOfRealms.Art.ElderCouncilViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FElderCouncilRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Job = 0;
	int32 PausedAt = 0;
	bool bSplit = false;
	bool bRestored = false;
	bool bIdle = false;
	bool bWinding = false;
	FString Prefix;
	bool bTilted = false;
	bool bRising = false;
	double PausedWidth = 0.;
	double BeforePause = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveElderCouncil, FAutomationTestBase*, Test, TSharedPtr<FElderCouncilRun>, Run);

bool FObserveElderCouncil::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("ElderCouncil timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("EMR_B06"), Center, 1350);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmElderCouncilFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("ElderCouncil phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center);
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("ElderRemnant")))
			{
				++Count;
				auto* Left = Part(*It, TEXT("ElderTableL"));
				auto* Right = Part(*It, TEXT("ElderTableR"));
				auto* Seats = Part(*It, TEXT("ElderSeatsR"));
				auto* Map = Part(*It, TEXT("ElderMap"));
				if (Left && Right && Seats && Map)
				{
					Run->bSplit |= Left->GetRelativeLocation().Y < -38. && Right->GetRelativeLocation().Y > 38.
						&& Left->GetRelativeRotation().Roll * Right->GetRelativeRotation().Roll < -280.;
					Run->bTilted |= FMath::Abs(Seats->GetRelativeRotation().Pitch) > 34.
						&& !Map->IsVisible() && !It->GetActorEnableCollision();
				}
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Split table, fallen benches, cleanup and deselection"), Run->bSplit && Run->bTilted && !Count
				&& !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("EMR_B06"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Seats = Part(Station, TEXT("ElderSeatsL"));
	auto* Table = Part(Station, TEXT("ElderTableL"));
	auto* Banner = Part(Station, TEXT("ElderBanners"));
	auto* Map = Part(Station, TEXT("ElderMap"));
	auto* Left = Part(Station, TEXT("ElderRollL"));
	auto* Right = Part(Station, TEXT("ElderRollR"));
	if (!Test->TestTrue(TEXT("Assembly"), Seats && Table && Banner && Map && Left && Right))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel = FVector2D::ZeroVector;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const double Width = Right->GetRelativeLocation().Y;
	const auto& Jobs = Lines->GetJobs(Run->Station);
	const FName Tech(TEXT("EMR_T01"));
	Test->TestTrue(TEXT("Spindles track both document edges"), FMath::Abs(Left->GetRelativeLocation().Y + Width) < .2
		&& FMath::Abs(Map->GetRelativeScale3D().Y * 178. - Width) < .2);
	if (Run->Phase == 0)
	{
		Run->bRising |= Seats->GetRelativeScale3D().Z > .78 && Table->GetRelativeScale3D().Z < .64;
		Run->bIdle |= Age > 44 && FMath::Abs(Banner->GetRelativeRotation().Roll) > 1.5;
		if (Age >= 68)
		{
			Test->TestTrue(TEXT("Seat arc, table and swaying banners"), Run->bRising && Run->bIdle
				&& Table->GetRelativeScale3D().Z > .99 && !Map->IsVisible() && Width < 19.);
			Test->TestTrue(TEXT("Pick at 45 m"), Pick(45));
			Run->Job = Lines->Queue(0, Run->Station, Tech);
			Test->TestTrue(TEXT("Start study"), Run->Job != 0);
			Next();
		}
	}
	else if (Run->Phase == 1 && Age >= 14)
	{
		Test->TestTrue(TEXT("Partially unrolled during research"), !Jobs.IsEmpty() && Jobs[0].Duration == 400
			&& Width > 42. && Width < 164. && Map->IsVisible());
		Test->TestTrue(TEXT("Pause"), Lines->SetPaused(0, Run->Station, true));
		Run->PausedAt = Jobs.IsEmpty() ? -1 : Jobs[0].Steps;
		Run->BeforePause = Width;
		Next();
	}
	else if (Run->Phase == 2)
	{
		// The latent command can read a pose from before the last paid step.
		// Check the queue immediately and the pose on every subsequent sample.
		if (!Test->TestTrue(TEXT("Study stays paused at its paid step"), !Jobs.IsEmpty()
			&& Jobs[0].bPaused && Jobs[0].Steps == Run->PausedAt))
		{
			return true;
		}
		if (Age >= 3)
		{
			if (!Run->PausedWidth)
			{
				Run->PausedWidth = Width;
				Test->AddInfo(FString::Printf(TEXT("ElderCouncil pause paid %d before %.3f held %.3f"),
					Run->PausedAt, Run->BeforePause, Width));
			}
			const double T = FMath::Clamp(Run->PausedAt / 32., 0., 1.);
			const double Expected = 18. + 160. * T * T * (3. - 2. * T);
			Test->TestTrue(TEXT("Paused scroll matches the paid step and holds"), Map->IsVisible()
				&& FMath::Abs(Width - Run->PausedWidth) < .2 && FMath::Abs(Width - Expected) < .2);
		}
		if (Age >= 25)
		{
			Test->TestTrue(TEXT("Resume"), Lines->SetPaused(0, Run->Station, false));
			Next();
		}
	}
	else if (Run->Phase == 3 && Age >= 33)
	{
		Test->TestTrue(TEXT("Resume and fully open"), !Jobs.IsEmpty() && Jobs[0].Steps > Run->PausedAt && Width > 177.);
		Test->TestTrue(TEXT("Cancel first study"), Lines->Cancel(Run->Job));
		Next();
	}
	else if (Run->Phase == 4 && Age >= 25)
	{
		Test->TestTrue(TEXT("Cancelled chart stowed without granting technology"),
			Jobs.IsEmpty() && Width < 19. && !Map->IsVisible() && !Lines->HasTechnology(0, Tech));
		Test->TestTrue(TEXT("Restart study"), Lines->Queue(0, Run->Station, Tech) != 0);
		Next();
	}
	else if (Run->Phase == 5)
	{
		const bool bLearned = Lines->HasTechnology(0, Tech);
		if (!bLearned && Age > 40)
		{
			Test->TestTrue(TEXT("No premature windup"), Width > 177. && Map->IsVisible());
		}
		Run->bWinding |= bLearned && Width > 36. && Width < 167. && Map->IsVisible();
		Run->bRestored |= Run->bWinding && Width < 19. && !Map->IsVisible();
		if (Age >= 434)
		{
			Test->TestTrue(TEXT("Complete study and wind chart"), Run->bRestored && Jobs.IsEmpty() && bLearned);
			Camera->SetViewWidth(100);
			Next();
		}
	}
	else if (Run->Phase == 6 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit lab"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 8 && Age >= 35)
	{
		Test->TestTrue(TEXT("Seat tilts when hit"), FMath::Abs(Seats->GetRelativeRotation().Pitch) > 6. && Station->GetHealth() == 950);
		Test->TestTrue(TEXT("Destroy lab"), Combat->ScheduleImpact(1, Run->Station, 2000, Step + 1));
		Next();
	}
	return false;
}

bool FRealmElderCouncilView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveElderCouncil(this, MakeShared<FElderCouncilRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMemoryGalleryView, "GardenOfRealms.Art.MemoryGalleryViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FMemoryGalleryRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 FirstJob = 0;
	int32 PausedAt = 0;
	int32 LastPaidStep = 0;
	double PausedWidth = 0.;
	int64 OpeningFunds = 0;
	int32 Brightest = -1;
	int32 Transitions = 0;
	uint8 Lit = 0;
	uint8 Staggered = 0;
	bool bStamped = false;
	bool bRetracting = false;
	bool bShook = false;
	bool bSplit = false;
	bool bPartial = false;
	int32 Dark = 0;
	FString Prefix;

	static const UStaticMeshComponent* Part(AActor* Actor, const TCHAR* Name, int32 Index = -1)
	{
		FString Tag = FString(TEXT("MemoryGallery")) + Name;
		if (Index >= 0)
		{
			Tag += FString::FromInt(Index + 1);
		}
		const auto Parts = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), FName(*Tag));
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	}
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveMemoryGallery, FAutomationTestBase*, Test, TSharedPtr<FMemoryGalleryRun>, Run);

bool FObserveMemoryGallery::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Economy = Harvest ? Harvest->GetEconomy(0) : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 85.)
	{
		Test->AddError(FString::Printf(TEXT("MemoryGallery timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Economy || !Lines || !Lines->Civilization.IsValid())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0., -11500., 0.);
	if (!Run->Site)
	{
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		auto* Site = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Run->Site = Site->Initialize(0, TEXT("NGT_B06"));
		Site->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B06")).Health);
		FRealmBlockout::Dress(Site, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmMemoryGalleryFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(135., 0., 0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("MemoryGallery phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Site = Cast<ARealmBuilding>(World->GetSubsystem<URealmEntityRegistry>()->Find(Run->Site));
	AActor* Display = Site;
	const bool bWreck = Run->Phase == 11;
	if (bWreck)
	{
		Display = nullptr;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("MemoryGalleryRemnant")))
			{
				if (!Test->TestTrue(TEXT("One gallery wreck"), !Display && !It->GetActorEnableCollision()))
				{
					return true;
				}
				Display = *It;
			}
		}
		if (Age >= 46)
		{
			Test->TestTrue(TEXT("Lights extinguish in sequence, vaults split, selection and wreck clear"),
				Run->bPartial && Run->Dark == 5 && Run->bSplit && !Display && !Site && !Player->GetSelectedIds().Contains(Run->Site));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("NGT_B06"));
			Next();
			return true;
		}
		if (!Display)
		{
			return false;
		}
	}
	if (!Test->TestNotNull(TEXT("Gallery"), Display))
	{
		return true;
	}
	const auto* Base = Run->Part(Display, TEXT("Base"));
	const auto* Scroll = Run->Part(Display, TEXT("Scroll"));
	const auto* Roller = Run->Part(Display, TEXT("Roller"));
	const auto* Seal = Run->Part(Display, TEXT("Seal"));
	if (!Test->TestTrue(TEXT("Lab and manuscript parts"), Base && Scroll && Roller && Seal && Base->DoesSocketExist(TEXT("Lab"))))
	{
		return true;
	}
	const bool bStowed = !Scroll->IsVisible() && !Roller->IsVisible() && !Seal->IsVisible();
	const double Width = Scroll->GetRelativeScale3D().Y;
	const double Edge = Roller->GetRelativeLocation().Y;
	int32 Dark = 0;
	int32 Peak = -1;
	double Bright = 0.;
	double LastHeight = 1.;
	double LastRoll = 0.;
	double Shake = 0.;
	bool bSplit = true;
	for (int32 I = 0; I < 5; ++I)
	{
		const auto* Arch = Run->Part(Display, TEXT("Arch"), I);
		const auto* Light = Run->Part(Display, TEXT("Light"), I);
		if (!Test->TestTrue(TEXT("Five nonblocking bays and lamps"), Arch && Light && !Arch->CanEverAffectNavigation()
			&& Arch->GetCollisionEnabled() == ECollisionEnabled::NoCollision))
		{
			return true;
		}
		const double Roll = Arch->GetRelativeRotation().Roll;
		if (bWreck)
		{
			// Only a prefix may be dark. A slow capture can skip several transitions.
			if (!Light->IsVisible())
			{
				Test->TestEqual(TEXT("Lights go out from the first bay"), Dark, I);
				++Dark;
			}
			const double Y = Arch->GetRelativeLocation().Y;
			bSplit &= FMath::Abs(Roll) > 30. && (!I || Roll * LastRoll < 0.) && (I != 0 || Y < -285.) && (I != 4 || Y > 285.);
			LastRoll = Roll;
			continue;
		}
		const double Height = Arch->GetRelativeScale3D().Z;
		if (I && LastHeight - Height > .08)
		{
			Run->Staggered |= 1u << (I - 1);
		}
		if (!Test->TestTrue(TEXT("Vaults rise in order"), Height <= LastHeight + .01))
		{
			return true;
		}
		LastHeight = Height;
		Shake = FMath::Max(Shake, FMath::Abs(Roll));
		if (Run->Phase || Age >= 38)
		{
			const FVector Scale = Light->GetRelativeScale3D();
			if (!Test->TestTrue(TEXT("Standing arches and independently lit reading lamps"), Height > .99 && Light->IsVisible()
				&& Scale.Equals(FVector(Scale.X), .01) && Scale.X >= .34 && Scale.X <= 1.21))
			{
				return true;
			}
			if (Scale.X > 1.)
			{
				Run->Lit |= 1u << I;
			}
			if (Scale.X > Bright)
			{
				Bright = Scale.X;
				Peak = I;
			}
		}
	}
	if (bWreck)
	{
		Test->TestTrue(TEXT("Wreck hides private research and no lamp rekindles"), bStowed && Dark >= Run->Dark);
		Run->bSplit |= bSplit;
		Run->bPartial |= Dark > 0 && Dark < 5;
		if (Dark != Run->Dark)
		{
			Test->AddInfo(FString::Printf(TEXT("MemoryGallery dark %d step %lld"), Dark, Step));
			Run->Dark = Dark;
		}
		return false;
	}
	if (Bright > 1. && Peak != Run->Brightest)
	{
		if (Run->Brightest >= 0 && Peak == (Run->Brightest + 1) % 5)
		{
			++Run->Transitions;
		}
		Run->Brightest = Peak;
	}
	auto Pick = [&](int32 Meters)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectionCount() == 1 && Player->GetSelectedIds().Contains(Run->Site)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Meters * 50., .1);
	};
	const FName Tech(TEXT("NGT_T01"));
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const bool bLearned = Lines->HasTechnology(0, Tech);
	if (!Test->TestTrue(TEXT("The leading rod stays on the scroll edge and only a completed study may be sealed"),
		Scroll->IsVisible() == Roller->IsVisible() && (!Scroll->IsVisible() || FMath::Abs(Edge + 308. - 616. * Width) < .25)
		&& (bLearned || !Seal->IsVisible())))
	{
		return true;
	}
	if (Run->Phase == 0)
	{
		if (Age >= 105)
		{
			Test->TestTrue(TEXT("Five staggered arches and idle reading lights without research"),
				Run->Staggered == 15 && Run->Transitions > 0 && bStowed && Jobs.IsEmpty() && !bLearned);
			Test->TestTrue(TEXT("Pick and start research"), Pick(45) && Player->OrderProduction(Tech));
			Next();
		}
		return false;
	}
	if (Run->Phase == 4)
	{
		if (!Test->TestTrue(TEXT("Cancellation has no completion animation"), Jobs.IsEmpty() && !bLearned && (Age < 3 || bStowed)))
		{
			return true;
		}
		if (Age >= 28)
		{
			Run->OpeningFunds = Economy->GetBalance() - Economy->GetIncome();
			Run->LastPaidStep = 0;
			Test->TestTrue(TEXT("Start a fresh study"), Player->OrderProduction(Tech));
			Next();
		}
		return false;
	}
	if (Run->Phase <= 5 && !bLearned)
	{
		if (!Test->TestTrue(TEXT("One authentic NGT_T01 order"), Jobs.Num() == 1 && Jobs[0].Definition == Tech
			&& Jobs[0].Cost == 250 && Jobs[0].Duration == 400 && Jobs[0].Paid == 250 * Jobs[0].Steps / 400))
		{
			return true;
		}
		const auto& Job = Jobs[0];
		// The pose may still reflect the preceding rendered frame. Bound it by the observed paid steps.
		if (Run->LastPaidStep > 0 && !Test->TestTrue(TEXT("Unrolling follows actual paid progress"),
			Scroll->IsVisible() && Width >= FMath::Max(.01, Run->LastPaidStep / 400.) - .001
			&& Width <= FMath::Max(.01, Job.Steps / 400.) + .001))
		{
			return true;
		}
		Run->LastPaidStep = Job.Steps;
		if (Run->Phase == 1 && Job.Steps >= 90)
		{
			Run->FirstJob = Job.Id;
			Run->PausedAt = Job.Steps;
			Test->TestTrue(TEXT("Pause partial study"), Lines->SetPaused(0, Run->Site, true));
			Next();
		}
		else if (Run->Phase == 2)
		{
			Test->TestTrue(TEXT("Paused paid progress"), Job.bPaused && Job.Steps == Run->PausedAt);
			if (Age >= 3)
			{
				Run->PausedWidth = Width;
				Test->TestTrue(TEXT("Paused manuscript stays on the paid step"), FMath::Abs(Width - Run->PausedAt / 400.) < .0001);
			}
			if (Age >= 26)
			{
				Test->AddInfo(FString::Printf(TEXT("MemoryGallery paused at %d width %.4f roller %.2f"), Job.Steps, Width, Edge));
				Test->TestTrue(TEXT("Resume study"), Lines->SetPaused(0, Run->Site, false));
				Next();
			}
		}
		else if (Run->Phase == 3 && Job.Steps >= Run->PausedAt + 42)
		{
			const int32 Paid = Job.Paid;
			const int64 Before = Economy->GetRefunded();
			Test->TestTrue(TEXT("Resume, cancel and refund exactly once"), Width > Run->PausedWidth && Paid > 0
				&& Player->CancelProduction() && !Player->CancelProduction() && Economy->GetRefunded() - Before == Paid);
			Test->AddInfo(FString::Printf(TEXT("MemoryGallery cancel refund %d width %.4f"), Paid, Width));
			Next();
		}
		else if (Run->Phase == 5)
		{
			Test->TestTrue(TEXT("Restart has a new job and no seal"), Job.Id != Run->FirstJob && !Job.bPaused && !Seal->IsVisible());
		}
		return false;
	}
	if (!Test->TestTrue(TEXT("Research completed once for 250 crystals"), Run->Phase >= 5 && Jobs.IsEmpty() && bLearned
		&& Run->OpeningFunds - (Economy->GetBalance() - Economy->GetIncome()) == 250))
	{
		return true;
	}
	if (Run->Phase == 5)
	{
		Test->AddInfo(FString::Printf(TEXT("MemoryGallery lamp mask %u transitions %d"), uint32(Run->Lit), Run->Transitions));
		Test->TestTrue(TEXT("Every lamp pulses in the circulating sequence"), Run->Lit == 31 && Run->Transitions >= 5);
		Next();
	}
	if (Run->Phase == 6)
	{
		if (Seal->IsVisible())
		{
			const double Z = Seal->GetRelativeLocation().Z;
			Test->TestTrue(TEXT("Seal drops onto a fully extended page"), Scroll->IsVisible() && Width > .999 && Z >= 148.9 && Z <= 225.1);
			if (!Run->bStamped && Seal->GetComponentLocation().Equals(Base->GetSocketLocation(TEXT("Lab")), 1.))
			{
				Test->AddInfo(FString::Printf(TEXT("MemoryGallery sealed at step %lld height %.1f"), Step, Z));
				Run->bStamped = true;
			}
		}
		Run->bRetracting |= Run->bStamped && Scroll->IsVisible() && !Seal->IsVisible() && Width < .99 && Width > .01;
		if (Step - Run->Since >= 32)
		{
			Test->TestTrue(TEXT("Archive after stamping and retract"), Run->bStamped && Run->bRetracting && bStowed);
			Next();
		}
		return false;
	}
	if (!Test->TestTrue(TEXT("No repeated archive animation"), bStowed))
	{
		return true;
	}
	if (Run->Phase >= 7 && Run->Phase <= 9 && Age >= 22)
	{
		const int32 Widths[] = {45, 100, 180, 45};
		Test->TestTrue(TEXT("Select the gallery alone"), Pick(Widths[Run->Phase - 7]));
		Camera->SetViewWidth(Widths[Run->Phase - 6]);
		if (Run->Phase == 9)
		{
			Test->TestTrue(TEXT("Damage gallery"), Combat->ScheduleImpact(1, Run->Site, 400, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 10)
	{
		Run->bShook |= Shake > .5;
		if (Age >= 30)
		{
			Test->TestTrue(TEXT("Arches tremble then settle"), Site->GetHealth() == 950 && Run->bShook && Shake < .1);
			Test->TestTrue(TEXT("Destroy gallery"), Combat->ScheduleImpact(1, Run->Site, 2000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmMemoryGalleryView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveMemoryGallery(this, MakeShared<FMemoryGalleryRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmResearchLabView, "GardenOfRealms.Art.ResearchLabViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FResearchLabRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Job = 0;
	double PausedAt = 0.;
	bool bIdle = false;
	bool bRaised = false;
	FString Prefix;
	bool bSealed = false;
	bool bRising = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveResearchLab, FAutomationTestBase*, Test, TSharedPtr<FResearchLabRun>, Run);

bool FObserveResearchLab::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("ResearchLab timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("FED_B06"), Center, 1350);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmResearchLabFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("ResearchLab phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center);
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("ResearchLabRemnant")))
			{
				++Count;
				auto* Gauge = Part(*It, TEXT("ResearchLabGauge"));
				Run->bSealed |= Gauge && Gauge->GetRelativeScale3D().Z < .05 && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Gauge retracted, cleared and deselected"), Run->bSealed && !Count
				&& !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_B06"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Hall = Part(Station, TEXT("ResearchLabHall"));
	auto* Scan = Part(Station, TEXT("ResearchLabScanner"));
	auto* Gauge = Part(Station, TEXT("ResearchLabGauge"));
	auto* Glass = Part(Station, TEXT("ResearchLabGlass"));
	auto* Cracks = Part(Station, TEXT("ResearchLabCracks"));
	if (!Test->TestTrue(TEXT("Assembly"), Hall && Scan && Gauge && Glass && Cracks))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const double X = Scan->GetRelativeLocation().X;
	const double Height = Gauge->GetRelativeScale3D().Z;
	const auto& Jobs = Lines->GetJobs(Run->Station);
	const FName Tech(TEXT("FED_T01"));
	if (Run->Phase == 0)
	{
		Run->bRising |= Hall->GetRelativeScale3D().Z < .8 && Glass->GetRelativeScale3D().Z < .8;
		Run->bIdle |= Age > 28 && X > 80.;
		if (Age >= 58)
		{
			Test->TestTrue(TEXT("Observation hall rises, scanner moves at rest"), Run->bRising && Run->bIdle
				&& Hall->GetRelativeScale3D().Z > .99 && Glass->GetRelativeScale3D().Z > .99
				&& Scan->GetRelativeLocation().Z > 382. && !Cracks->IsVisible());
			Test->TestTrue(TEXT("Pick at 45 m"), Pick(45));
			Run->Job = Lines->Queue(0, Run->Station, Tech);
			Test->TestTrue(TEXT("Start study"), Run->Job != 0);
			Next();
		}
	}
	else if (Run->Phase == 1 && Age >= 35)
	{
		Test->TestTrue(TEXT("Active sweep reverses"), X < -80. && Height < .3);
		Test->TestTrue(TEXT("Pause"), Lines->SetPaused(0, Run->Station, true));
		Next();
	}
	else if (Run->Phase == 2)
	{
		if (Age <= 6)
		{
			Run->PausedAt = X;
		}
		if (Age >= 25)
		{
			Test->TestTrue(TEXT("Scanner holds position"), !Jobs.IsEmpty() && Jobs[0].bPaused
				&& FMath::Abs(X - Run->PausedAt) < .1);
			Test->TestTrue(TEXT("Resume"), Lines->SetPaused(0, Run->Station, false));
			Next();
		}
	}
	else if (Run->Phase == 3 && Age >= 25)
	{
		Test->TestTrue(TEXT("Resumed sweep"), X > 80.);
		Test->TestTrue(TEXT("Cancel first study"), Lines->Cancel(Run->Job));
		Next();
	}
	else if (Run->Phase == 4 && Age >= 22)
	{
		Test->TestTrue(TEXT("Cancellation leaves gauge down"), Jobs.IsEmpty() && Height < .3 && !Lines->HasTechnology(0, Tech));
		Test->TestTrue(TEXT("Restart study"), Lines->Queue(0, Run->Station, Tech) != 0);
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bRaised |= Height > .97 && Lines->HasTechnology(0, Tech);
		if (Age >= 460)
		{
			Test->TestTrue(TEXT("Completed study raises then resets gauge"), Run->bRaised && Height < .3 && Jobs.IsEmpty());
			Camera->SetViewWidth(100);
			Next();
		}
	}
	else if (Run->Phase == 6 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit lab"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 8 && Age >= 35)
	{
		Test->TestTrue(TEXT("Cracked skylight"), Cracks->IsVisible() && Station->GetHealth() == 950);
		Test->TestTrue(TEXT("Destroy lab"), Combat->ScheduleImpact(1, Run->Station, 2000, Step + 1));
		Next();
	}
	return false;
}

bool FRealmResearchLabView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveResearchLab(this, MakeShared<FResearchLabRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFusionView, "GardenOfRealms.Art.FusionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FFusionRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Station = 0;
	uint32 Load = 0;
	FString Prefix;
	bool bSealed = false;
	bool bRising = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveFusion, FAutomationTestBase*, Test, TSharedPtr<FFusionRun>, Run);

bool FObserveFusion::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("Fusion timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto& Grid = Lines->Civilization->Power;
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(0.,-11500.,0.);
	if (!Run->Station)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, FVector Position, int32 HP)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			Building->SetMaxHealth(HP);
			FRealmBlockout::Dress(Building, Data);
			return Id;
		};
		Run->Station = Spawn(TEXT("FED_B04"), Center, 950);
		Run->Load = Spawn(TEXT("FED_B03"), Center + FVector(0.,1050.,0.), 1100);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmFusionFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Fusion phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	Camera->FocusGround(Center + FVector(0.,240.,0.));
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Station = Cast<ARealmBuilding>(Registry->Find(Run->Station));
	if (Run->Phase == 6)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("FusionRemnant")))
			{
				++Count;
				auto* Core = Part(*It, TEXT("FusionChamber"));
				auto* Cap = Part(*It, TEXT("FusionUpper"));
				Run->bSealed |= Core && Cap && Core->GetRelativeScale3D().Z < .52
					&& Cap->GetRelativeLocation().Z < 220. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Chamber sealed, cleared and deselected"), Run->bSealed && !Count
				&& !Station && !Player->GetSelectedIds().Contains(Run->Station));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_B04"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Station"), Station))
	{
		return true;
	}
	auto* Top = Part(Station, TEXT("FusionUpper"));
	auto* Bottom = Part(Station, TEXT("FusionLower"));
	auto* Arm = Part(Station, TEXT("FusionArm"));
	auto* Core = Part(Station, TEXT("FusionChamber"));
	if (!Test->TestTrue(TEXT("Assembly"), Top && Bottom && Arm && Core))
	{
		return true;
	}
	auto Pick = [&](int32 Width)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Station) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1);
	};
	const auto Tip = Arm->GetSocketLocation(TEXT("Relay")) - Center;
	if (Run->Phase == 0)
	{
		Run->bRising |= Core->GetRelativeScale3D().Z < .8 && Top->GetRelativeLocation().Z < 300.;
		if (Age >= 58)
		{
			Test->TestTrue(TEXT("Two counter-rotating rings lock around the chamber"), Run->bRising
				&& Core->GetRelativeScale3D().Z > .99 && Top->GetRelativeLocation().Z > 350.
				&& Top->GetRelativeRotation().Yaw < -20. && Bottom->GetRelativeRotation().Yaw > 20.);
			Test->TestTrue(TEXT("Standby relay and 45 m selection"), Tip.X > 260. && Pick(45));
			Test->TestTrue(TEXT("Assign barracks"), Grid.Assign(Run->Station, Run->Load));
			Next();
		}
	}
	else if (Run->Phase == 1 && Age >= 44)
	{
		Test->TestTrue(TEXT("Relay points at boosted barracks"), Tip.Y > 260. && FMath::Abs(Tip.X) < 1.
			&& Grid.Rate(Run->Load) > 1.f);
		Test->TestTrue(TEXT("Destroy powered target"), Combat->ScheduleImpact(1, Run->Load, 2000, Step + 1));
		Next();
	}
	else if (Run->Phase == 2 && Age >= 44)
	{
		Test->TestTrue(TEXT("Loss disconnects and centers the arm"), !Registry->Find(Run->Load)
			&& !Grid.Links().Contains(Run->Station) && Tip.X > 260. && FMath::Abs(Tip.Y) < 1.);
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 3 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(100));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 4 && Age >= 22)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(180));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit reactor"), Combat->ScheduleImpact(1, Run->Station, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 5 && Age >= 35)
	{
		for (auto* Ring : {Top, Bottom})
		{
			const int32 Slot = Ring->GetMaterialIndex(TEXT("ceramic"));
			Test->TestTrue(TEXT("Damaged cooling tiles darken"), Station->GetHealth() == 550 && Slot != INDEX_NONE
				&& Ring->GetMaterial(Slot) != Ring->GetStaticMesh()->GetMaterial(Slot));
		}
		Test->TestTrue(TEXT("Destroy station"), Combat->ScheduleImpact(1, Run->Station, 2000, Step + 1));
		Next();
	}
	return false;
}

bool FRealmFusionView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveFusion(this, MakeShared<FFusionRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmQuantumView, "GardenOfRealms.Art.QuantumViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FQuantumRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Blocker = 0;
	FString Prefix;
	bool bFolded = false;
	bool bLift = false;
	bool bWalls = false;
	bool bGround = false;
	bool bAir = false;
	bool bRaised = false;
	bool bClimb = false;
	int32 PausedSteps = INDEX_NONE;
	double Gap = 1000.;
	TOptional<double> PausedPose;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveQuantum, FAutomationTestBase*, Test, TSharedPtr<FQuantumRun>, Run);

bool FObserveQuantum::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 82.)
	{
		Test->AddError(FString::Printf(TEXT("Quantum timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Harvest || !Lines || !Combat || Harvest->GetWorkers(0).Num() < 2)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	if (!Run->Site)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Site = World->SpawnActor<ARealmBuilding>(FVector(-100.,-11400.,0.), FRotator::ZeroRotator);
		Run->Site = Site->Initialize(0, TEXT("FED_B11"));
		Site->SetMaxHealth(2300);
		FRealmBlockout::Dress(Site, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		auto* Lab = World->SpawnActor<ARealmBuilding>(FVector(-2900.,-11200.,0.), FRotator::ZeroRotator);
		const auto LabId = Lab->Initialize(0, TEXT("FED_B06"));
		Harvest->GetEconomy(0)->Refund(20000);
		auto* Plant = World->SpawnActor<ARealmBuilding>(FVector(3400.,-11400.,0.), FRotator::ZeroRotator);
		Plant->Initialize(0, TEXT("FED_B07"));
		for (FName Research : {FName(TEXT("Age2")), FName(TEXT("Age3"))})
		{
			if (!Test->TestTrue(TEXT("Start research"), Lines->Queue(0, LabId, Research) != 0))
			{
				return true;
			}
			for (int32 I = 0; I < 1900; ++I)
			{
				Lines->AdvanceOneStep();
			}
		}
		if (!Test->TestEqual(TEXT("Third age"), Lines->Age(0), 3))
		{
			return true;
		}
		Test->TestEqual(TEXT("Carrier requires relay"), Lines->Queue(0,Run->Site,TEXT("FED_U15")), uint32(0));
		auto* Relay = World->SpawnActor<ARealmBuilding>(FVector(3400.,-9700.,0.), FRotator::ZeroRotator);
		Relay->Initialize(0, TEXT("FED_B12"));
		auto* Blocker = World->SpawnActor<ARealmUnit>(Site->GetActorLocation() + FVector(0.,750.,0.), FRotator::ZeroRotator);
		Run->Blocker = Blocker->Initialize(0, TEXT("FED_U02"));
		FRealmBlockout::Dress(Blocker, Data);
		FParse::Value(FCommandLine::Get(), TEXT("RealmQuantumFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Quantum phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	auto Part = [](AActor* Target, FName Tag)
	{
		const auto Pieces = Target->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("QuantumRemnant")))
			{
				++Count;
				const auto* Front = Part(*It, TEXT("QuantumFront"));
				const auto* Rear = Part(*It, TEXT("QuantumRear"));
				Run->bFolded |= Front && Rear && Front->GetRelativeLocation().Z < -300.
					&& Front->GetRelativeLocation().Y - Rear->GetRelativeLocation().Y < 218.
					&& !It->GetActorEnableCollision();
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Folded, deselected and cleared"), Run->bFolded && !Count && !Site
				&& !Player->GetSelectedIds().Contains(Run->Site));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_B11"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Starting quantum works"), Site))
	{
		return true;
	}
	const auto Center = Site->GetActorLocation();
	Camera->FocusGround(Center + FVector(0.,140.,0.));
	auto* Left = Part(Site, TEXT("QuantumRoofL"));
	auto* Right = Part(Site, TEXT("QuantumRoofR"));
	auto* Gate = Part(Site, TEXT("QuantumGateL"));
	auto* Opposite = Part(Site, TEXT("QuantumGateR"));
	auto* Front = Part(Site, TEXT("QuantumFront"));
	auto* Wall = Part(Site, TEXT("QuantumWallR"));
	auto* A = Part(Site, TEXT("QuantumClampL"));
	auto* B = Part(Site, TEXT("QuantumClampR"));
	auto* Blocker = Registry->Find(Run->Blocker);
	if (!Test->TestTrue(TEXT("Production rig assembled"), Left && Right && Gate && Opposite && Front && Wall && A && B && Blocker))
	{
		return true;
	}
	auto Pick = [&](ARealmEntity* Target)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Target->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Target->GetEntityId());
	};
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const double Door = Gate->GetRelativeScale3D().X;
	const double Roof = Left->GetRelativeScale3D().X;
	auto Prepare = [&](FName Type, int32 Remaining)
	{
		if (!Test->TestTrue(*Type.ToString(), Lines->Queue(0, Run->Site, Type) != 0))
		{
			return false;
		}
		for (int32 I = 0; I < 3500 && !Lines->GetJobs(Run->Site).IsEmpty() && Lines->GetJobs(Run->Site)[0].Duration - Lines->GetJobs(Run->Site)[0].Steps > Remaining; ++I)
		{
			Lines->AdvanceOneStep();
		}
		return Test->TestTrue(TEXT("Job in progress"), !Lines->GetJobs(Run->Site).IsEmpty());
	};
	if (Run->Phase == 0)
	{
		Run->bLift |= Front->GetRelativeScale3D().Z < .77 && Wall->GetRelativeScale3D().Z < .2;
		Run->bWalls |= Front->GetRelativeScale3D().Z > .96 && Wall->GetRelativeScale3D().Z < .7;
		if (Age >= 46)
		{
			Test->TestTrue(TEXT("Lift portals before sealing walls"), Run->bLift && Run->bWalls && Wall->GetRelativeScale3D().Z > .99);
			if (!Prepare(TEXT("FED_U12"),20))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 1 && Door < .6)
	{
		if (Jobs.IsEmpty() || !Test->TestTrue(TEXT("Cancel mech"), Lines->Cancel(Jobs[0].Id)))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 2 && Age >= 8)
	{
		Test->TestTrue(TEXT("Cancellation closes both doors"), Jobs.IsEmpty() && Door > .99 && Roof > .99);
		if (!Prepare(TEXT("FED_U14"),98))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 3)
	{
		Run->bRaised |= A->GetRelativeLocation().X > -270. && FMath::Abs(A->GetRelativeLocation().X + B->GetRelativeLocation().X) < .5;
		if (Door < .72 && Run->PausedSteps == INDEX_NONE)
		{
			Test->TestTrue(TEXT("Synchronous work before side opening"), Run->bRaised && Roof > .99);
			if (Jobs.IsEmpty() || !Test->TestTrue(TEXT("Pause"), Lines->SetPaused(0,Run->Site,true)))
			{
				return true;
			}
			Run->PausedSteps = Jobs[0].Steps;
			Run->Since = Step;
		}
		else if (Run->PausedSteps != INDEX_NONE)
		{
			if (!Test->TestTrue(TEXT("Paid work frozen"), Jobs.Num() == 1 && Jobs[0].bPaused
				&& Jobs[0].Steps == Run->PausedSteps))
			{
				return true;
			}
			// The latent command can pause after the previous post-physics pose was drawn.
			// Compare all poses from the first frame that has seen the paused job.
			if (!Run->PausedPose.IsSet())
			{
				Run->PausedPose = Door;
			}
			Test->TestTrue(TEXT("Both gates hold while paused"), FMath::IsNearlyEqual(Door, Run->PausedPose.GetValue(), .001)
				&& FMath::IsNearlyEqual(Door, Opposite->GetRelativeScale3D().X, .001) && Door > .04 && Door < .99);
			if (Age >= 18)
			{
				Test->AddInfo(FString::Printf(TEXT("Quantum paused step %d gate %.3f"), Run->PausedSteps, Door));
				Test->TestTrue(TEXT("Resume"), Lines->SetPaused(0,Run->Site,false));
				Next();
			}
		}
	}
	else if (Run->Phase == 4 && Age >= 44)
	{
		if (!Run->bGround)
		{
			Test->TestTrue(TEXT("Blocked exit keeps only side gate open"), Jobs.Num() == 1 && Jobs[0].Steps == Jobs[0].Duration
				&& Door < .04 && Opposite->GetRelativeScale3D().X < .04 && Roof > .99);
			Blocker->SetActorLocation(Center + FVector(2800.,900.,0.));
			Run->bGround = true;
			Run->Since = Step - 44;
			return false;
		}
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Unit = Registry->Find(Id);
			if (!Unit || Unit->GetDefinitionId() != TEXT("FED_U14"))
			{
				continue;
			}
			auto* Mount = Unit->FindComponentByClass<URealmQuantumVisual>();
			if (!Test->TestNotNull(TEXT("Ground rollout"), Mount))
			{
				return true;
			}
			const FVector Offset = Mount->GetComponentLocation() - Center;
			if (Offset.Y < 600.)
			{
				Test->TestTrue(TEXT("Ground layer and clear doorway"), Offset.Z > 0. && Door < .04
					&& Unit->GetActorLocation().Equals(Center + FVector(0.,750.,0.),1.));
				Run->Gap = FMath::Min(Run->Gap, Opposite->Bounds.GetBox().Min.X - Gate->Bounds.GetBox().Max.X);
			}
			if (Age > 78 && Door > .99)
			{
				Test->TestTrue(TEXT("Ground rollout finished"), Run->Gap > 458. && Run->Gap < 600.
					&& Offset.Equals(FVector(0.,750.,0.),1.));
				Test->AddInfo(FString::Printf(TEXT("Quantum ground door %.1f cm"), Run->Gap));
				Unit->SetActorLocation(Center + FVector(-2400.,920.,0.));
				if (!Prepare(TEXT("FED_U15"),58))
				{
					return true;
				}
				Next();
			}
			break;
		}
	}
	else if (Run->Phase == 5)
	{
		if (Roof < .04 && Right->GetRelativeScale3D().X < .04 && Door > .99)
		{
			Run->bAir = true;
		}
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Unit = Registry->Find(Id);
			if (!Unit || Unit->GetDefinitionId() != TEXT("FED_U15"))
			{
				continue;
			}
			const auto* Mount = Unit->FindComponentByClass<URealmQuantumVisual>();
			if (!Test->TestNotNull(TEXT("Air rollout"), Mount))
			{
				return true;
			}
			const auto Offset = Mount->GetComponentLocation() - Center;
			if (Offset.Z < 850.)
			{
				Test->TestTrue(TEXT("Clear overhead launch"), Offset.Z > Front->Bounds.GetBox().Max.Z && Roof < .04
					&& Unit->GetActorLocation().Equals(Center + FVector(0.,750.,1200.),1.));
				Run->bClimb = true;
			}
			if (Jobs.IsEmpty() && Roof > .99 && Age > 80)
			{
				Test->TestTrue(TEXT("Lift carrier through roof and reset"), Run->bAir && Run->bClimb
					&& Offset.Equals(FVector(0.,750.,1200.),1.));
				Unit->SetActorLocation(Center + FVector(2900.,1800.,1200.));
				Test->TestTrue(TEXT("Pick at 45 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,2250.,.1));
				Camera->SetViewWidth(100);
				Next();
			}
			break;
		}
	}
	else if (Run->Phase == 6 && Age >= 20)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,5000.,.1));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 20)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,9000.,.1));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit"), Combat->ScheduleImpact(1, Run->Site, 900, Step + 1));
		Next();
	}
	else if (Run->Phase == 8 && Age >= 27)
	{
		Test->TestTrue(TEXT("Damaged clamps out of alignment"), Site->GetHealth() == 1400
			&& A->GetRelativeLocation().Z - B->GetRelativeLocation().Z > 30.);
		Test->TestTrue(TEXT("Destroy quantum works"), Combat->ScheduleImpact(1, Run->Site, 2000, Step + 1));
		Next();
	}
	return false;
}

bool FRealmQuantumView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveQuantum(this, MakeShared<FQuantumRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAirbaseView, "GardenOfRealms.Art.AirbaseViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FAirbaseRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Blocker = 0;
	FString Prefix;
	bool bFolded = false;
	bool bDeck = false;
	bool bRoll = false;
	bool bClimb = false;
	double MinLight = 1000.;
	double MaxLight = -1000.;
	double Gap = 1000.;
	TOptional<double> PausedPose;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveAirbase, FAutomationTestBase*, Test, TSharedPtr<FAirbaseRun>, Run);

bool FObserveAirbase::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 82.)
	{
		Test->AddError(FString::Printf(TEXT("Airbase timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Harvest || !Lines || !Combat || Harvest->GetWorkers(0).Num() < 2)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	if (!Run->Site)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Site = World->SpawnActor<ARealmBuilding>(FVector(-100.,-11400.,0.), FRotator::ZeroRotator);
		Run->Site = Site->Initialize(0, TEXT("FED_B08"));
		Site->SetMaxHealth(1700);
		FRealmBlockout::Dress(Site, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		auto* Lab = World->SpawnActor<ARealmBuilding>(FVector(-2900.,-11200.,0.), FRotator::ZeroRotator);
		Lines->Queue(0, Lab->Initialize(0, TEXT("FED_B06")), TEXT("Age2"));
		for (int32 I = 0; I < 1200; ++I)
		{
			Lines->AdvanceOneStep();
		}
		if (!Test->TestEqual(TEXT("Second age"), Lines->Age(0), 2))
		{
			return true;
		}
		Harvest->GetEconomy(0)->Refund(300);
		auto* Drone = World->SpawnActor<ARealmUnit>(FRealmPlacement::ExitPoint(*Data->GetCatalog().FindBuilding(TEXT("FED_B08")),
			Site->GetActorLocation(), true), FRotator::ZeroRotator);
		Run->Blocker = Drone->Initialize(0, TEXT("FED_U09"));
		FRealmBlockout::Dress(Drone, Data);
		FParse::Value(FCommandLine::Get(), TEXT("RealmAirbaseFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Airbase phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	auto Part = [](AActor* Target, FName Tag)
	{
		const auto Pieces = Target->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("AirbaseRemnant")))
			{
				++Count;
				const auto* Shield = Part(*It, TEXT("AirbaseDeflector"));
				Run->bFolded |= Shield && Shield->GetRelativeLocation().Z < 13. && FMath::Abs(Shield->GetRelativeRotation().Roll) < 1. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Folded, deselected and cleared"), Run->bFolded && !Count && !Site
				&& !Player->GetSelectedIds().Contains(Run->Site));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("FED_B08"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Starting airbase"), Site))
	{
		return true;
	}
	const auto Center = Site->GetActorLocation();
	Camera->FocusGround(Center + FVector(0.,140.,0.));
	auto* Left = Part(Site, TEXT("AirbaseRoofL"));
	auto* Right = Part(Site, TEXT("AirbaseRoofR"));
	auto* Shield = Part(Site, TEXT("AirbaseDeflector"));
	auto* Lights = Part(Site, TEXT("AirbaseLights"));
	auto* Deck = Part(Site, TEXT("AirbaseDeck"));
	auto* Blocker = Registry->Find(Run->Blocker);
	if (!Test->TestTrue(TEXT("Hangar assembled"), Left && Right && Shield && Lights && Deck && Blocker))
	{
		return true;
	}
	auto Pick = [&](ARealmEntity* Target)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Target->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Target->GetEntityId());
	};
	const FVector Exit = Center + FVector(0.,750.,1200.);
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const double Width = Left->GetRelativeScale3D().X;
	const double Angle = Shield->GetRelativeRotation().Roll;
	auto Prepare = [&](FName Type, int32 Steps)
	{
		if (!Test->TestTrue(*Type.ToString(), Lines->Queue(0, Run->Site, Type) != 0))
		{
			return false;
		}
		// Skip only the inactive portion. Run the entire opening and launch at normal speed.
		for (int32 I = 0; I < Steps; ++I)
		{
			Lines->AdvanceOneStep();
		}
		return true;
	};
	if (Run->Phase == 0)
	{
		Run->bDeck |= Deck->GetRelativeScale3D().Y < .75;
		if (Lights->IsVisible())
		{
			Run->MinLight = FMath::Min(Run->MinLight,Lights->GetRelativeLocation().Y);
			Run->MaxLight = FMath::Max(Run->MaxLight,Lights->GetRelativeLocation().Y);
		}
		if (Age >= 68)
		{
			Test->TestTrue(TEXT("Apron assembled, lights travel, roof closed"), Run->bDeck
				&& Deck->GetRelativeScale3D().Y > .99 && Run->MaxLight - Run->MinLight > 350. && Width > .99);
			if (!Prepare(TEXT("FED_U10"),430))
			{
				return true;
			}
			Next();
		}
	}
	else if (Run->Phase == 1 && Width < .65)
	{
		Test->TestTrue(TEXT("Leading roof movement before deflector"), Width > .15 && Angle < 1.);
		Test->TestTrue(TEXT("Pause production"), Lines->SetPaused(0, Run->Site, true));
		Next();
	}
	else if (Run->Phase == 2)
	{
		if (Age >= 4 && !Run->PausedPose.IsSet())
		{
			Run->PausedPose = Width;
		}
		if (Age >= 23)
		{
			Test->TestTrue(TEXT("Both halves hold"), Run->PausedPose.IsSet() && FMath::IsNearlyEqual(Width, Run->PausedPose.GetValue(), .001)
				&& FMath::IsNearlyEqual(Width, Right->GetRelativeScale3D().X, .001));
			Test->TestTrue(TEXT("Resume production"), Lines->SetPaused(0, Run->Site, false));
			Next();
		}
	}
	else if (Run->Phase == 3 && Age >= 45)
	{
		Test->TestTrue(TEXT("Blocked exit holds launch pose"), Jobs.Num() == 1 && Jobs[0].Steps == Jobs[0].Duration
			&& Width < .04 && Angle > 70. && Shield->Bounds.GetBox().Max.Z > 145.);
		Blocker->SetActorLocation(Center + FVector(2150.,900.,1200.));
		Next();
	}
	else if (Run->Phase == 4 || Run->Phase == 5)
	{
		const bool bHeavy = Run->Phase == 5;
		const FName Type = bHeavy ? TEXT("FED_U11") : TEXT("FED_U10");
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Plane = Registry->Find(Id);
			if (!Plane || Plane->GetDefinitionId() != Type)
			{
				continue;
			}
			auto* Body = Part(Plane, TEXT("FlightBody"));
			auto* WingL = Part(Plane, TEXT("FlightWingL"));
			auto* WingR = Part(Plane, TEXT("FlightWingR"));
			if (!Test->TestTrue(TEXT("Flight rig at rule exit"), Body && WingL && WingR && Plane->GetActorLocation().Equals(Exit,1.)))
			{
				return true;
			}
			const auto Pos = Body->GetComponentLocation() - Center;
			if (Pos.Z < 230.)
			{
				Run->bRoll |= Pos.Y < 110. && Angle > 70.;
				const FBox Span = WingL->Bounds.GetBox() + WingR->Bounds.GetBox();
				const double Clearance = FMath::Min(Span.Min.X - Left->Bounds.GetBox().Max.X,
					Right->Bounds.GetBox().Min.X - Span.Max.X);
				Run->Gap = FMath::Min(Run->Gap, Clearance);
			}
			Run->bClimb |= Pos.Z > 300. && Pos.Z < 1080. && Pos.Y > 0. && Pos.Y < 750.;
			if (Jobs.IsEmpty() && Width > .99 && Age > 40)
			{
				Test->AddInfo(FString::Printf(TEXT("Airbase %s roof clearance %.1f cm"), *Type.ToString(), Run->Gap));
				Test->TestTrue(TEXT("Roll, climb, reach exit, reset"), Run->bRoll && Run->bClimb && Run->Gap > 0.
					&& Body->GetComponentLocation().Equals(Exit,.2) && Angle < 1.);
				Plane->SetActorLocation(Center + FVector(bHeavy ? 2000. : -2000.,1300.,1200.));
				if (!bHeavy)
				{
					Run->bRoll = Run->bClimb = false;
					Run->Gap = 1000.;
					if (!Prepare(TEXT("FED_U11"),550))
					{
						return true;
					}
				}
				else
				{
					Test->TestTrue(TEXT("Pick at 45 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,2250.,.1));
					Camera->SetViewWidth(100);
				}
				Next();
			}
			break;
		}
	}
	else if (Run->Phase == 6 && Age >= 20)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,5000.,.1));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 20)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,9000.,.1));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit"), Combat->ScheduleImpact(1, Run->Site, 900, Step + 1));
		Next();
	}
	else if (Run->Phase == 8 && Age >= 27)
	{
		Test->TestTrue(TEXT("Runway lights off after damage"), Site->GetHealth() == 800 && !Lights->IsVisible());
		Test->TestTrue(TEXT("Destroy airbase"), Combat->ScheduleImpact(1, Run->Site, 2000, Step + 1));
		Next();
	}
	return false;
}

bool FRealmAirbaseView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveAirbase(this, MakeShared<FAirbaseRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCampusView, "GardenOfRealms.Art.ArcaneCampusViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FCampusRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Tower = 0;
	uint32 School = 0;
	uint32 Worker = 0;
	uint32 Blocker = 0;
	FString Prefix;
	bool bAssembling = false;
	bool bClamped = false;
	bool bScattered = false;
	bool bFirst = false;
	bool bSecond = false;
	bool bFractured = false;
	bool bFallen = false;
	int32 Recruits = 0;
	TOptional<FVector> Paused;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveCampus, FAutomationTestBase*, Test, TSharedPtr<FCampusRun>, Run);

bool FObserveCampus::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 95.)
	{
		Test->AddError(FString::Printf(TEXT("Campus timeout phase %d, recruits %d"), Run->Phase, Run->Recruits));
		return true;
	}
	if (!Camera || !Harvest || !Lines || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	if (!Run->Tower)
	{
		if (Harvest->GetWorkers(0).Num() < 2)
		{
			return false;
		}
		Run->Tower = Harvest->GetStation(0);
		Run->Worker = Harvest->GetWorkers(0)[0];
		Run->Blocker = Harvest->GetWorkers(0)[1];
		auto* Tower = Registry->Find(Run->Tower);
		if (!Test->TestNotNull(TEXT("Starting tower"), Tower))
		{
			return true;
		}
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* School = World->SpawnActor<ARealmBuilding>(Tower->GetActorLocation() + FVector(1500.,0.,0.), FRotator::ZeroRotator);
		Run->School = School->Initialize(0, TEXT("ARC_B03"));
		School->SetMaxHealth(1100);
		FRealmBlockout::Dress(School, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmCampusFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Tower->GetActorLocation() + FVector(750.,180.,0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Campus phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Piece = [](AActor* Actor, FName Tag)
	{
		const auto Parts = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Tower = Registry->Find(Run->Tower);
	auto* School = Registry->Find(Run->School);
	if (Run->Phase == 8)
	{
		int32 Remains = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("PurifierRemnant")) || It->ActorHasTag(TEXT("AcademyRemnant")))
			{
				++Remains;
				const auto* Arch = Piece(*It, TEXT("AcademyArch1"));
				const auto Shards = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PurifierShard"));
				Run->bFractured |= Shards.Num() == 6 && CastChecked<UStaticMeshComponent>(Shards[0])->IsVisible()
					&& CastChecked<UStaticMeshComponent>(Shards[0])->GetRelativeLocation().Size2D() > 140. && !It->GetActorEnableCollision();
				Run->bFallen |= Arch && FMath::Abs(Arch->GetRelativeRotation().Roll) > 45. && !It->GetActorEnableCollision();
			}
		}
		if (Age >= 45)
		{
			Test->TestTrue(TEXT("Crystal scatters without collision"), Run->bFractured);
			Test->TestTrue(TEXT("Vault falls without collision"), Run->bFallen);
			Test->TestEqual(TEXT("Both remnants cleared"), Remains, 0);
			Test->TestTrue(TEXT("Both sites removed and receiver lost"), !Tower && !School && Harvest->NeedsStation(0));
			Test->TestFalse(TEXT("Academy deselected"), Player->GetSelectedIds().Contains(Run->School));
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("ARC_B02_B03"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestTrue(TEXT("Campus present"), Tower && School))
	{
		return true;
	}
	auto* Tray = Piece(Tower, TEXT("PurifierTray"));
	auto* Clamp = Piece(Tower, TEXT("PurifierClaspR"));
	auto* Gem = Piece(Tower, TEXT("PurifierSpindle"));
	auto* Tier = Piece(School, TEXT("AcademyTier2"));
	auto* Arch = Piece(School, TEXT("AcademyArch0"));
	auto* Left = Piece(School, TEXT("AcademyDoor0"));
	auto* Middle = Piece(School, TEXT("AcademyDoor1"));
	auto* Right = Piece(School, TEXT("AcademyDoor2"));
	auto* Worker = Registry->Find(Run->Worker);
	auto* Blocker = Registry->Find(Run->Blocker);
	if (!Test->TestTrue(TEXT("Working receiver and three independent portals"), Tray && Clamp && Gem
		&& Tier && Arch && Left && Middle && Right && Worker && Blocker))
	{
		return true;
	}
	auto Pick = [&](ARealmEntity* Target)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Target->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Target->GetEntityId());
	};
	const FVector Doors(Left->GetRelativeScale3D().Z, Middle->GetRelativeScale3D().Z, Right->GetRelativeScale3D().Z);
	const FVector Exit = School->GetActorLocation() + FVector(0.,550.,0.);
	const auto& Jobs = Lines->GetJobs(Run->School);
	const FName Mages[] = {TEXT("ARC_U03"), TEXT("ARC_U04"), TEXT("ARC_U05")};
	if (Run->Phase == 0)
	{
		Run->bAssembling |= Tier->GetRelativeScale3D().Z < .6 && Arch->GetRelativeScale3D().Z < .6;
		if (Age >= 40)
		{
			Test->TestTrue(TEXT("Rising tiers, vault and rotating crystal"), Run->bAssembling && Tier->GetRelativeScale3D().Z > .99
				&& Arch->GetRelativeScale3D().Z > .99 && FMath::Abs(Gem->GetRelativeRotation().Yaw) > 4.);
			if (!Test->TestTrue(TEXT("Train collector and select worker"), Lines->Queue(0, Run->Tower, TEXT("ARC_U01")) != 0 && Pick(Worker)))
			{
				return true;
			}
			for (TActorIterator<ARealmDeposit> It(World); It; ++It)
			{
				if (FVector::Dist2D(It->GetActorLocation(), Worker->GetActorLocation()) < 1200.
					&& Player->Issue(ERealmOrderKind::Interact, It->GetActorLocation(), It->GetEntityId(), false) == ERealmOrderResult::Accepted)
				{
					Next();
					return false;
				}
			}
			Test->AddError(TEXT("No local deposit"));
			return true;
		}
	}
	else if (Run->Phase == 1)
	{
		Run->bClamped |= Harvest->Cargo(Run->Worker) > 0 && Clamp->GetRelativeLocation().X < 90.
			&& Tray->GetRelativeLocation().Y > 340. && Worker->GetActorLocation().Equals(Tower->GetActorLocation() + FVector(0.,550.,0.), 1.);
		for (auto* Dust : Tower->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PurifierImpurity")))
		{
			Run->bScattered |= CastChecked<UStaticMeshComponent>(Dust)->IsVisible();
		}
		if (Harvest->GetEconomy(0)->GetCollected() > 0)
		{
			Test->TestTrue(TEXT("Unload and disperse impurities"), Run->bClamped && Run->bScattered && !Harvest->Cargo(Run->Worker));
			Blocker->SetActorLocation(Exit);
			for (FName Type : Mages)
			{
				if (!Test->TestTrue(*Type.ToString(), Lines->Queue(0, Run->School, Type) != 0))
				{
					return true;
				}
			}
			Next();
		}
	}
	else if (Run->Phase == 2 && Doors.X < .65 && Doors.Y > .99)
	{
		Test->TestTrue(TEXT("Pause first arch"), Lines->SetPaused(0, Run->School, true));
		Next();
	}
	else if (Run->Phase == 3)
	{
		if (!Run->Paused.IsSet())
		{
			Run->Paused = Doors;
		}
		if (Age > 16)
		{
			Test->TestTrue(TEXT("Paused gate holds"), Doors.Equals(Run->Paused.GetValue(), .01) && Lines->SetPaused(0, Run->School, false));
			Next();
		}
	}
	else if (Run->Phase == 4)
	{
		Run->bSecond |= Doors.Y < .7 && Doors.Z > .99;
		if (Age > 65)
		{
			const auto* Preview = Piece(School, TEXT("AcademyRecruit"));
			Test->TestTrue(TEXT("Ordered gates, blocked mage stays inside"), Run->bSecond && Doors.GetMax() < .1
				&& Jobs.Num() == 3 && Jobs[0].Steps == Jobs[0].Duration && Preview && Preview->IsVisible()
				&& Preview->GetRelativeLocation().Y < 300.);
			Blocker->SetActorLocation(Exit + FVector(900.,0.,0.));
			Next();
		}
	}
	else if (Run->Phase == 5)
	{
		Run->bFirst |= Doors.X < .65 && Doors.Y > .99;
		if (Run->Recruits < 3)
		{
			for (uint32 Id : Registry->OwnedIds(0))
			{
				auto* Recruit = Registry->Find(Id);
				if (Recruit && Recruit->GetDefinitionId() == Mages[Run->Recruits] && Recruit->GetActorLocation().Equals(Exit, 1.))
				{
					Test->TestTrue(TEXT("Recruit selectable after ordered opening"), Pick(Recruit) && (!Run->Recruits || Run->bFirst));
					Recruit->SetActorLocation(Exit + FVector(400. * (Run->Recruits - 1),430.,0.));
					++Run->Recruits;
					Run->bFirst = false;
					break;
				}
			}
		}
		if (Run->Recruits == 3 && Doors.GetMin() > .99)
		{
			const auto Workers = Harvest->GetWorkers(0);
			auto* NewWorker = Workers.Num() == 3 ? Registry->Find(Workers.Last()) : nullptr;
			Test->TestTrue(TEXT("Receiver released and collector deployed"), NewWorker && NewWorker->GetActorLocation().Equals(
				Tower->GetActorLocation() + FVector(0.,650.,0.), 1.) && Lines->GetJobs(Run->Tower).IsEmpty()
				&& FMath::IsNearlyEqual(Tray->GetRelativeLocation().Y,267.,.1) && Clamp->GetRelativeLocation().X > 107.);
			Test->TestTrue(TEXT("45 m picks"), Jobs.IsEmpty() && Pick(Tower) && Pick(School) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,2250.,.1));
			Camera->SetViewWidth(100);
			Next();
		}
	}
	else if (Run->Phase == 6 && Age >= 18)
	{
		Test->TestTrue(TEXT("100 m picks"), Pick(Tower) && Pick(School) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,5000.,.1));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 18)
	{
		if (Camera->GetViewExtent().Y > 8000.)
		{
			Test->TestTrue(TEXT("180 m picks"), Pick(Tower) && Pick(School) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,9000.,.1));
			Camera->SetViewWidth(45);
			Test->TestTrue(TEXT("Hit pair"), Combat->ScheduleImpact(1, Run->Tower, 840, Step + 1)
				&& Combat->ScheduleImpact(1, Run->School, 620, Step + 1));
		}
		if (Age >= 46)
		{
			const auto Cracks = Tower->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PurifierCrack"));
			Test->TestTrue(TEXT("Damaged faces crack"), Cracks.Num() == 6 && !Cracks.ContainsByPredicate([](const auto* Part)
			{
				return !CastChecked<UStaticMeshComponent>(Part)->IsVisible();
			}));
			Test->TestTrue(TEXT("Crystal tilts and masonry buckles"), FMath::Abs(Gem->GetRelativeRotation().Pitch) > 5.
				&& FMath::Abs(Arch->GetRelativeRotation().Roll) > 5.);
			Test->TestTrue(TEXT("Destroy pair"), Combat->ScheduleImpact(1, Run->Tower, 2000, Step + 1)
				&& Combat->ScheduleImpact(1, Run->School, 2000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmCampusView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveCampus(this, MakeShared<FCampusRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBranchView, "GardenOfRealms.Art.BranchSanctumViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FBranchSanctumRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Pupil = 0;
	FString Prefix;
	double PreviousAngle = 0.;
	bool bRising = false;
	bool bDisc = false;
	bool bScanning = false;
	bool bBroken = false;
	double FlagAngle = 0.;
	bool bFell = false;
	bool bRetreated = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveBranch, FAutomationTestBase*, Test, TSharedPtr<FBranchSanctumRun>, Run);

bool FObserveBranch::Update()
{
	using namespace SpiritCircleScenario;
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 95.)
	{
		Test->AddError(FString::Printf(TEXT("Branch timeout phase %d"),Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	if (!Run->Site)
	{
		if (!Test->TestTrue(TEXT("Three disciples and 100 cultivation"),Stage(World,0,Run->Site,Run->Pupil,true)))
		{
			return true;
		}
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(SpiritCircleScenario::Center + FVector(215.,0.,0.));
		FParse::Value(FCommandLine::Get(),TEXT("RealmBranchSanctumFrames="),Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Site = Registry->Find(Run->Site);
	auto* Unit = Registry->Find(Run->Pupil);
	const auto& Rules = Router->Civilization->Cultivation;
	const int64 Age = Step - Run->Since;
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"),*Run->Prefix,Run->Phase,Step),false,false);
	}
	auto Part = [](AActor* Owner, FName Tag) -> UStaticMeshComponent*
	{
		const auto Parts = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(),Tag);
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Branch phase %d step %lld remaining %d rank %d"),Run->Phase,Step,
			Rules.Remaining(Run->Site),Rules.Rank(Run->Pupil)));
		++Run->Phase;
		Run->Since = Step;
	};
	if (Run->Phase == 11)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("BranchRemnant")))
			{
				++Count;
				const auto* Banner = Part(*It,TEXT("BranchBanner"));
				const auto* Cord = Part(*It,TEXT("BranchCord"));
				const auto* Left = Part(*It,TEXT("BranchDiscL"));
				const auto* Right = Part(*It,TEXT("BranchDiscR"));
				Run->bFell |= Banner && Cord && Banner->GetRelativeLocation().Z < 145.
					&& Cord->GetRelativeLocation().Z < 168. && !It->GetActorEnableCollision();
				Run->bBroken |= Left && Right && Right->GetRelativeLocation().Y - Left->GetRelativeLocation().Y > 148.;
			}
		}
		if (Age < 44)
		{
			return false;
		}
		Test->TestTrue(TEXT("Fallen banner, split disc, formation loss and cleanup"),Run->bFell && Run->bBroken && !Count && !Site
			&& !Player->GetSelectedIds().Contains(Run->Site) && Rules.Formation(Run->Pupil) == ERealmFormationKind::None);
		Camera->SetActorTickEnabled(true);
		Run->Timing.Report(Test,TEXT("TAI_B10"));
		Next();
		return true;
	}
	if (!Test->TestTrue(TEXT("Anchor and disciple"),Site && Unit))
	{
		return true;
	}
	const auto* Post = Part(Site,TEXT("BranchPost0"));
	const auto* Disc = Part(Site,TEXT("BranchDiscR"));
	const auto* Room = Part(Site,TEXT("BranchChamber"));
	const auto* Cord = Part(Site,TEXT("BranchCord"));
	const auto* Banner = Part(Site,TEXT("BranchBanner"));
	const auto* Seal = Part(Site,TEXT("BranchSeal"));
	const auto* Progress = Part(Site,TEXT("BranchProgress"));
	const auto* Left = Part(Site,TEXT("BranchDoorL"));
	const auto* Right = Part(Site,TEXT("BranchDoorR"));
	if (!Test->TestTrue(TEXT("Complete branch sanctum"),Post && Disc && Room && Cord && Banner && Seal && Progress && Left && Right))
	{
		return true;
	}
	int32 Glyph = -1;
	for (int32 I = 0; I < 3; ++I)
	{
		const auto Bars = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(),*FString::Printf(TEXT("BranchGlyph%d"),I));
		const int32 Expected[] = {4,5,16};
		const int32 Shown = Bars.FilterByPredicate([](const auto* Bar){return CastChecked<UStaticMeshComponent>(Bar)->IsVisible();}).Num();
		if (Shown)
		{
			if (!Test->TestTrue(TEXT("Only one complete formation sign"),Shown == Expected[I] && Glyph == -1))
			{
				return true;
			}
			Glyph = I;
		}
	}
	const bool Lit = Seal->IsVisible();
	const double Gap = Right->GetRelativeLocation().Y - Left->GetRelativeLocation().Y;
	const bool Closed = Gap < 119. && Left->GetRelativeScale3D().Y > .99;
	const bool Open = Gap > 225. && Right->GetRelativeScale3D().Y < .1;
	const double Angle = Seal->GetRelativeRotation().Yaw;
	const double Delta = FMath::FindDeltaAngleDegrees(Run->PreviousAngle,Angle);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Site->GetActorLocation(),Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Contains(Run->Site);
	};
	if (Run->Phase == 0)
	{
		Run->bRising |= Post->GetRelativeScale3D().Z > .4 && !Disc->IsVisible();
		if (Age <= 25)
		{
			Test->AddInfo(FString::Printf(TEXT("Branch assembly step %lld post %.2f disc %d chamber %d"),Age,
				Post->GetRelativeScale3D().Z,Disc->IsVisible(),Room->IsVisible()));
		}
		Run->bDisc |= Disc->IsVisible() && !Room->IsVisible();
		if (Age <= 46)
		{
			Run->FlagAngle = Banner->GetRelativeRotation().Yaw;
		}
		Run->bScanning |= Age > 56 && FMath::Abs(FMath::FindDeltaAngleDegrees(Run->FlagAngle,
			Banner->GetRelativeRotation().Yaw)) > 12. && Cord->GetRelativeRotation().Equals(Banner->GetRelativeRotation(),.01);
		if (Age >= 72)
		{
			Test->TestTrue(TEXT("Posts before disc"),Run->bRising);
			Test->TestTrue(TEXT("Disc before chamber"),Run->bDisc);
			Test->TestTrue(TEXT("Banner scans with cord"),Run->bScanning && Banner->IsVisible());
			Test->TestTrue(TEXT("Chamber built, empty and open"),Room->GetRelativeScale3D().Z > .99 && !Lit && Open);
			Test->TestTrue(TEXT("Select branch at 45 m"),Pick());
			Test->TestTrue(TEXT("Activate sword formation"),Submit(World,0,Run->Site));
			Run->PreviousAngle = Angle;
			Next();
		}
	}
	else if (Run->Phase >= 1 && Run->Phase <= 3 && Age >= 24)
	{
		const ERealmFormationKind Kinds[] = {ERealmFormationKind::Sword,ERealmFormationKind::Defense,ERealmFormationKind::Gathering};
		Test->TestTrue(TEXT("All runes track formation and direction"),Lit && Open
			&& Glyph == Run->Phase - 1 && Rules.Formation(Run->Site) == Kinds[Run->Phase-1] && (Run->Phase == 2 ? Delta < -10. : Delta > 20.));
		Run->PreviousAngle = Angle;
		if (Run->Phase < 3)
		{
			Test->TestTrue(TEXT("Switch formation"),Submit(World,0,Run->Site));
		}
		else
		{
			Test->TestTrue(TEXT("Retreat drops below quorum"),Submit(World,0,Run->Pupil,Run->Site)
				&& Rules.Remaining(Run->Site) == 400 && Rules.Formation(Run->Site) == ERealmFormationKind::None);
		}
		Next();
	}
	else if (Run->Phase == 4 && Age >= 25)
	{
		Test->TestTrue(TEXT("Closed private screen, hidden occupant and no active runes"),Closed && !Lit
			&& Glyph == -1 && Progress->IsVisible() && Progress->GetRelativeScale3D().Y < .3 && Unit->IsHidden() && Rules.Retreating(Run->Pupil));
		Test->TestTrue(TEXT("Stop retreat"),Submit(World,0,Run->Pupil,0,true));
		Next();
	}
	else if (Run->Phase == 5 && Age >= 22)
	{
		Test->TestTrue(TEXT("Interrupt opens panels without promotion"),Open && Lit
			&& !Progress->IsVisible() && !Unit->IsHidden() && Rules.Rank(Run->Pupil) == 0 && Rules.Points(Run->Pupil) >= 100);
		Test->TestTrue(TEXT("Retry"),Submit(World,0,Run->Pupil,Run->Site) && Rules.Remaining(Run->Site) == 400);
		Next();
	}
	else if (Run->Phase == 6)
	{
		Run->bRetreated |= Age > 340 && Age < 400 && Progress->IsVisible() && Progress->GetRelativeScale3D().Y > 1.6 && Closed && !Lit && Rules.Retreating(Run->Pupil);
		if (Age >= 418)
		{
			Test->TestTrue(TEXT("Full retreat releases and promotes once"),Run->bRetreated && Rules.Rank(Run->Pupil) == 1
				&& !Rules.Retreating(Run->Pupil) && Open && Lit && !Progress->IsVisible() && !Unit->IsHidden());
			Camera->SetViewWidth(100);
			Next();
		}
	}
	else if ((Run->Phase == 7 || Run->Phase == 8) && Age >= 22)
	{
		Test->TestTrue(TEXT("Distant selection"),Pick() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,
			Run->Phase == 7 ? 5000. : 9000.,.1));
		Camera->SetViewWidth(Run->Phase == 7 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 9 && Age >= 12)
	{
		Test->TestTrue(TEXT("Damage"),Combat->ScheduleImpact(1,Run->Site,800,Step+1));
		Next();
	}
	else if (Run->Phase == 10 && Age >= 22)
	{
		const auto* Building = Cast<ARealmBuilding>(Site);
		Test->TestTrue(TEXT("Cracked sector without cancelling formation"),Building && Building->GetHealth() == 650
			&& Disc->GetRelativeRotation().Roll > 10. && Lit);
		Test->TestTrue(TEXT("Destroy anchor"),Combat->ScheduleImpact(1,Run->Site,1250,Step+1));
		Next();
	}
	return false;
}

bool FRealmBranchView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this,FName(TEXT("TAI")),2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveBranch(this,MakeShared<FBranchSanctumRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCircleView, "GardenOfRealms.Art.SpiritCircleViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSpiritCircleRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Pupil = 0;
	FString Prefix;
	double PreviousAngle = 0.;
	bool bRising = false;
	bool bFell = false;
	bool bRetreated = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveCircle, FAutomationTestBase*, Test, TSharedPtr<FSpiritCircleRun>, Run);

bool FObserveCircle::Update()
{
	using namespace SpiritCircleScenario;
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 95.)
	{
		Test->AddError(FString::Printf(TEXT("Circle timeout phase %d"),Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	if (!Run->Site)
	{
		if (!Test->TestTrue(TEXT("Three disciples and 100 cultivation"),Stage(World,0,Run->Site,Run->Pupil)))
		{
			return true;
		}
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(SpiritCircleScenario::Center);
		FParse::Value(FCommandLine::Get(),TEXT("RealmSpiritCircleFrames="),Run->Prefix);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Site = Registry->Find(Run->Site);
	auto* Unit = Registry->Find(Run->Pupil);
	const auto& Rules = Router->Civilization->Cultivation;
	const int64 Age = Step - Run->Since;
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"),*Run->Prefix,Run->Phase,Step),false,false);
	}
	auto Part = [](AActor* Owner, FName Tag) -> UStaticMeshComponent*
	{
		const auto Parts = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(),Tag);
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Circle phase %d step %lld remaining %d rank %d"),Run->Phase,Step,
			Rules.Remaining(Run->Site),Rules.Rank(Run->Pupil)));
		++Run->Phase;
		Run->Since = Step;
	};
	if (Run->Phase == 11)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("CircleRemnant")))
			{
				++Count;
				const auto* Shard = Part(*It,TEXT("CircleJade0"));
				Run->bFell |= Shard && Shard->GetRelativeLocation().Z < 42.
					&& Shard->GetRelativeLocation().Size2D() > 70. && !It->GetActorEnableCollision();
			}
		}
		if (Age < 44)
		{
			return false;
		}
		Test->TestTrue(TEXT("Broken jade, formation loss and cleanup"), Run->bFell && !Count && !Site
			&& !Player->GetSelectedIds().Contains(Run->Site) && Rules.Formation(Run->Pupil) == ERealmFormationKind::None);
		Camera->SetActorTickEnabled(true);
		Run->Timing.Report(Test,TEXT("TAI_B04"));
		Next();
		return true;
	}
	if (!Test->TestTrue(TEXT("Anchor and disciple"),Site && Unit))
	{
		return true;
	}
	const auto* Stone = Part(Site,TEXT("CircleStele2"));
	const auto* Rim = Part(Site,TEXT("CircleJade1"));
	if (!Test->TestTrue(TEXT("Stone and rotating ring"),Stone && Rim))
	{
		return true;
	}
	int32 Lit = 0;
	int32 Closed = 0;
	int32 Open = 0;
	for (int32 I = 0; I < 3; ++I)
	{
		const auto* Light = Part(Site,*FString::Printf(TEXT("CircleLight%d"),I));
		const auto* Panel = Part(Site,*FString::Printf(TEXT("CircleScreen%d"),I));
		if (!Test->TestTrue(TEXT("Rune and panel"),Light && Panel))
		{
			return true;
		}
		Lit += Light->IsVisible();
		Closed += Panel->GetRelativeScale3D().Z > 5.9;
		Open += Panel->GetRelativeScale3D().Z < 1.1;
	}
	const double Angle = Rim->GetRelativeRotation().Yaw;
	const double Delta = FMath::FindDeltaAngleDegrees(Run->PreviousAngle,Angle);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Site->GetActorLocation(),Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Contains(Run->Site);
	};
	if (Run->Phase == 0)
	{
		Run->bRising |= Stone->GetRelativeScale3D().Z < .8;
		if (Age >= 37)
		{
			Test->TestTrue(TEXT("Idle rotation, raised steles and near selection"), Run->bRising
				&& Stone->GetRelativeScale3D().Z > .99 && Angle > 8. && Lit == 0 && Open == 3 && Pick());
			Test->TestTrue(TEXT("Activate sword formation"),Submit(World,0,Run->Site));
			Run->PreviousAngle = Angle;
			Next();
		}
	}
	else if (Run->Phase >= 1 && Run->Phase <= 3 && Age >= 24)
	{
		const ERealmFormationKind Kinds[] = {ERealmFormationKind::Sword,ERealmFormationKind::Defense,ERealmFormationKind::Gathering};
		Test->TestTrue(TEXT("All runes track formation and direction"),Lit == 3 && Open == 3
			&& Rules.Formation(Run->Site) == Kinds[Run->Phase-1] && (Run->Phase == 2 ? Delta < -10. : Delta > 20.));
		Run->PreviousAngle = Angle;
		if (Run->Phase < 3)
		{
			Test->TestTrue(TEXT("Switch formation"),Submit(World,0,Run->Site));
		}
		else
		{
			Test->TestTrue(TEXT("Retreat drops below quorum"),Submit(World,0,Run->Pupil,Run->Site)
				&& Rules.Remaining(Run->Site) == 400 && Rules.Formation(Run->Site) == ERealmFormationKind::None);
		}
		Next();
	}
	else if (Run->Phase == 4 && Age >= 25)
	{
		Test->TestTrue(TEXT("Closed private screen, hidden occupant and no active runes"),Closed == 3 && !Lit
			&& Unit->IsHidden() && Rules.Retreating(Run->Pupil));
		Test->TestTrue(TEXT("Stop retreat"),Submit(World,0,Run->Pupil,0,true));
		Next();
	}
	else if (Run->Phase == 5 && Age >= 22)
	{
		Test->TestTrue(TEXT("Interrupt opens panels without promotion"),Open == 3 && Lit == 3
			&& !Unit->IsHidden() && Rules.Rank(Run->Pupil) == 0 && Rules.Points(Run->Pupil) >= 100);
		Test->TestTrue(TEXT("Retry"),Submit(World,0,Run->Pupil,Run->Site) && Rules.Remaining(Run->Site) == 400);
		Next();
	}
	else if (Run->Phase == 6)
	{
		Run->bRetreated |= Age > 340 && Age < 400 && Closed == 3 && !Lit && Rules.Retreating(Run->Pupil);
		if (Age >= 418)
		{
			Test->TestTrue(TEXT("Full retreat releases and promotes once"),Run->bRetreated && Rules.Rank(Run->Pupil) == 1
				&& !Rules.Retreating(Run->Pupil) && Open == 3 && Lit == 3 && !Unit->IsHidden());
			Camera->SetViewWidth(100);
			Next();
		}
	}
	else if ((Run->Phase == 7 || Run->Phase == 8) && Age >= 22)
	{
		Test->TestTrue(TEXT("Distant selection"),Pick() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,
			Run->Phase == 7 ? 5000. : 9000.,.1));
		Camera->SetViewWidth(Run->Phase == 7 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 9 && Age >= 12)
	{
		Test->TestTrue(TEXT("Damage"),Combat->ScheduleImpact(1,Run->Site,520,Step+1));
		Next();
	}
	else if (Run->Phase == 10 && Age >= 22)
	{
		Test->TestTrue(TEXT("Cracked sector without cancelling formation"),Rim->GetRelativeScale3D().X < .8 && Lit == 3);
		Test->TestTrue(TEXT("Destroy anchor"),Combat->ScheduleImpact(1,Run->Site,1250,Step+1));
		Next();
	}
	return false;
}

bool FRealmCircleView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this,FName(TEXT("TAI")),2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveCircle(this,MakeShared<FSpiritCircleRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBarracksView, "GardenOfRealms.Art.BarracksViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmYardView, "GardenOfRealms.Art.DiscipleYardViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightGraveyardView, "GardenOfRealms.Art.NightGraveyardViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FBarracksViewSpec
{
	const TCHAR* Faction;
	const TCHAR* Frames;
	const TCHAR* Remnant;
	const TCHAR* DoorL;
	const TCHAR* DoorR;
	const TCHAR* Drill;
	const TCHAR* Wall;
	const TCHAR* Top;
};

static constexpr FBarracksViewSpec BarracksSpec = {
	TEXT("FED"), TEXT("RealmBarracksFrames="), TEXT("BarracksRemnant"), TEXT("BarracksDoorL"), TEXT("BarracksDoorR"),
	TEXT("BarracksTarget"), TEXT("BarracksWallL"), TEXT("BarracksRoof")};
static constexpr FBarracksViewSpec YardSpec = {
	TEXT("TAI"), TEXT("RealmDiscipleYardFrames="), TEXT("YardRemnant"), TEXT("YardDoorL"), TEXT("YardDoorR"),
	TEXT("YardSwords"), TEXT("YardWingL"), TEXT("YardGallery")};
static constexpr FBarracksViewSpec GraveyardSpec = {
	TEXT("NGT"), TEXT("RealmNightGraveyardFrames="), TEXT("GraveyardRemnant"), TEXT("GraveyardDoorL"), TEXT("GraveyardDoorR"),
	TEXT("GraveyardSigil"), TEXT("GraveyardWallL"), TEXT("GraveyardBack")};

struct FBarracksRun
{
	explicit FBarracksRun(const FBarracksViewSpec& InSpec)
		: Spec(InSpec), Building(*(FString(Spec.Faction) + TEXT("_B03")))
	{
	}

	const FBarracksViewSpec& Spec;
	const FName Building;
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Blocker = 0;
	FString Prefix;
	bool bFolded = false;
	bool bStaggered = false;
	bool bTrained = false;
	bool bSwing = false;
	bool bSteppedOut = false;
	bool bStartedInside = false;
	bool bBuilt = false;
	int32 Lights = 0;
	TOptional<FVector> PausedPose;
	int32 PausedSteps = 0;
	int32 Recruits = 0;
	bool bFirstRow = false;
	bool bSecondRow = false;
	bool bShook = false;
	bool bGateOpen = false;
	int32 Population = 0;
	double FlameMin[2] = {DBL_MAX, DBL_MAX};
	double FlameMax[2] = {-DBL_MAX, -DBL_MAX};
	double GateAngle = 0.;
	double Shift = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveBarracks, FAutomationTestBase*, Test, TSharedPtr<FBarracksRun>, Run);

bool FObserveBarracks::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 82.)
	{
		Test->AddError(FString::Printf(TEXT("Barracks timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Harvest || !Lines || !Combat || Harvest->GetWorkers(0).Num() < 2)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const auto& Spec = Run->Spec;
	const bool bYard = &Spec == &YardSpec;
	const bool bGraveyard = &Spec == &GraveyardSpec;
	if (!Run->Site)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Site = World->SpawnActor<ARealmBuilding>(FVector(-100.,-11400.,0.), FRotator::ZeroRotator);
		Run->Site = Site->Initialize(0, Run->Building);
		Site->SetMaxHealth(1100);
		FRealmBlockout::Dress(Site, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Run->Blocker = Harvest->GetWorkers(0)[1];
		FParse::Value(FCommandLine::Get(), Spec.Frames, Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("%s phase %d step %lld"), bGraveyard ? TEXT("NightGraveyard") : TEXT("Barracks"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	auto Part = [](AActor* Target, FName Tag)
	{
		const auto Pieces = Target->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(Spec.Remnant))
			{
				++Count;
				const auto* Roof = Part(*It, Spec.Top);
				if (bGraveyard)
				{
					const auto* Front = Part(*It, TEXT("GraveyardFront"));
					const auto* WallL = Part(*It, Spec.Wall);
					const auto* WallR = Part(*It, TEXT("GraveyardWallR"));
					const auto* RowA = Part(*It, TEXT("GraveyardRowA"));
					const auto* RowB = Part(*It, TEXT("GraveyardRowB"));
					const auto* FlameL = Part(*It, TEXT("GraveyardFlameL"));
					const auto* FlameR = Part(*It, TEXT("GraveyardFlameR"));
					const auto* Sigil = Part(*It, Spec.Drill);
					if (!Test->TestTrue(TEXT("One unlit, nonblocking graveyard wreck"), Count == 1 && !It->GetActorEnableCollision()
						&& Front && Roof && WallL && WallR && RowA && RowB && FlameL && FlameR && Sigil
						&& !FlameL->IsVisible() && !FlameR->IsVisible() && !Sigil->IsVisible()
						&& !WallL->CanEverAffectNavigation() && !WallR->CanEverAffectNavigation()))
					{
						return true;
					}
					const double Shift = FMath::Abs(RowA->GetRelativeLocation().X - RowB->GetRelativeLocation().X);
					Run->Shift = FMath::Max(Run->Shift, Shift);
					Run->bFolded |= Shift > 25. && WallL->GetRelativeRotation().Pitch < -35. && WallR->GetRelativeRotation().Pitch > 35.
						&& Front->GetRelativeRotation().Roll < -35. && Roof->GetRelativeRotation().Roll > 35.;
					continue;
				}
				const auto* Dummy = Part(*It, TEXT("YardDummy"));
				Run->bFolded |= Roof && Roof->GetRelativeRotation().Roll > 35. && !It->GetActorEnableCollision()
					&& (!bYard || (Dummy && Dummy->GetRelativeRotation().Roll > 60.));
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Folded, deselected and cleared"), Run->bFolded && !Count && !Site
				&& !Player->GetSelectedIds().Contains(Run->Site));
			if (bGraveyard)
			{
				Test->AddInfo(FString::Printf(TEXT("NightGraveyard stagger %.1f cm, wrecks %d"), Run->Shift, Count));
			}
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, *Run->Building.ToString());
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Starting barracks"), Site))
	{
		return true;
	}
	const auto Center = Site->GetActorLocation();
	Camera->FocusGround(Center + FVector(0.,240.,0.));
	auto* Left = Part(Site, Spec.DoorL);
	auto* Right = Part(Site, Spec.DoorR);
	auto* Target = Part(Site, Spec.Drill);
	auto* Wall = Part(Site, Spec.Wall);
	auto* Roof = Part(Site, Spec.Top);
	auto* Blocker = Registry->Find(Run->Blocker);
	if (!Test->TestTrue(TEXT("Training shed assembled"), Left && Right && Target && Wall && Roof && Blocker))
	{
		return true;
	}
	auto Pick = [&](ARealmEntity* Target)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Target->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Target->GetEntityId());
	};
	const FVector Exit = Center + FVector(0.,550.,0.);
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const double L = bGraveyard ? Left->GetRelativeRotation().Yaw : -Left->GetRelativeLocation().X;
	const double R = bGraveyard ? -Right->GetRelativeRotation().Yaw : Right->GetRelativeLocation().X;
	const bool bClosed = bGraveyard ? FMath::Abs(L) < 1. && FMath::Abs(R) < 1. : L < 80. && R < 80.;
	const FString Faction(Spec.Faction);
	const FName Types[] = {FName(*(Faction + TEXT("_U03"))), FName(*(Faction + TEXT("_U04"))), FName(*(Faction + TEXT("_U05")))};
	if (bGraveyard)
	{
		const auto* RowA = Part(Site, TEXT("GraveyardRowA"));
		const auto* RowB = Part(Site, TEXT("GraveyardRowB"));
		const auto* RowC = Part(Site, TEXT("GraveyardRowC"));
		const auto* Front = Part(Site, TEXT("GraveyardFront"));
		const auto* WallR = Part(Site, TEXT("GraveyardWallR"));
		const auto* Base = Part(Site, TEXT("GraveyardBase"));
		const auto* FlameL = Part(Site, TEXT("GraveyardFlameL"));
		const auto* FlameR = Part(Site, TEXT("GraveyardFlameR"));
		if (!Test->TestTrue(TEXT("Headstones, candles, gate and true exit"), RowA && RowB && RowC && Front && WallR
			&& FlameL && FlameR && Base && Base->GetSocketLocation(TEXT("Exit")).Equals(Exit, .1)))
		{
			return true;
		}
		if (Run->Phase == 0)
		{
			const bool bEnclosed = Wall->GetRelativeScale3D().Z > .99 && WallR->GetRelativeScale3D().Z > .99
				&& Front->GetRelativeScale3D().Z > .99 && Roof->GetRelativeScale3D().Z > .99;
			const double A = RowA->GetRelativeScale3D().Z;
			const double B = RowB->GetRelativeScale3D().Z;
			const double C = RowC->GetRelativeScale3D().Z;
			Run->bBuilt |= !bEnclosed && A < .5;
			Run->bFirstRow |= bEnclosed && A > B + .1;
			Run->bSecondRow |= Run->bFirstRow && B > C + .1;
			if (Age >= 30 && FlameL->IsVisible() && FlameR->IsVisible())
			{
				for (int32 I = 0; I < 2; ++I)
				{
					const double Angle = (I ? FlameR : FlameL)->GetRelativeRotation().Pitch;
					Run->FlameMin[I] = FMath::Min(Run->FlameMin[I], Angle);
					Run->FlameMax[I] = FMath::Max(Run->FlameMax[I], Angle);
				}
			}
			if (Age >= 65)
			{
				const double SweepL = Run->FlameMax[0] - Run->FlameMin[0];
				const double SweepR = Run->FlameMax[1] - Run->FlameMin[1];
				Test->TestTrue(TEXT("Stone rails enclose three successive rows, both candle banks sway"),
					Run->bBuilt && Run->bSecondRow && bEnclosed && A > .99 && B > .99 && C > .99 && SweepL > 2. && SweepR > 2.);
				Test->AddInfo(FString::Printf(TEXT("NightGraveyard candle sweeps %.1f and %.1f degrees"), SweepL, SweepR));
				Run->Population = Lines->Population(0);
			}
		}
		if ((Run->Phase == 0 || Run->Phase >= 5) && !Test->TestTrue(TEXT("No recruitment sign at rest"), !Target->IsVisible() && bClosed))
		{
			return true;
		}
		if (!Jobs.IsEmpty() && Jobs[0].Steps >= 6 && Jobs[0].Steps < Jobs[0].Duration)
		{
			const int32 Remaining = Jobs[0].Duration - Jobs[0].Steps;
			if (!Test->TestTrue(TEXT("Recruitment sign during training, gate stays closed until final 36 steps"),
				Target->IsVisible() && (Remaining <= 36 || Jobs[0].Steps < 25 || bClosed)))
			{
				return true;
			}
			Run->bTrained |= Remaining > 36 && bClosed;
			if (Remaining <= 36)
			{
				Run->GateAngle = FMath::Max(Run->GateAngle, FMath::Min(L, R));
				Run->bGateOpen |= L > 82. && R > 82.;
			}
		}
		if (Run->Phase == 7)
		{
			const bool bSettled = RowA->GetRelativeRotation().IsNearlyZero(.1) && RowB->GetRelativeRotation().IsNearlyZero(.1)
				&& FMath::Abs(RowA->GetRelativeLocation().X) < .1 && FMath::Abs(RowB->GetRelativeLocation().X) < .1;
			Run->bShook |= !bSettled;
			if (Age >= 25)
			{
				Test->TestTrue(TEXT("Headstones stagger then settle after impact"), Run->bShook && bSettled && Site->GetHealth() == 700);
			}
		}
	}
	if (bYard && Run->Recruits < 3 && Run->Phase <= 4)
	{
		const auto* March = Part(Site, TEXT("YardMarch"));
		if (March && March->IsVisible())
		{
			const bool bMatching = March->GetStaticMesh()
				&& March->GetStaticMesh()->GetName() == Types[Run->Recruits].ToString() + TEXT("_Mesh");
			Run->bStartedInside |= bMatching && March->GetRelativeLocation().Y < 20.;
			Run->bSteppedOut |= Run->bStartedInside && bMatching && March->GetRelativeLocation().Y > 210.
				&& March->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !March->CanEverAffectNavigation();
		}
	}
	if (Run->Phase == 0)
	{
		if (bYard)
		{
			const auto* Dummy = Part(Site, TEXT("YardDummy"));
			Run->bSwing |= Age > 29 && Dummy && FMath::Abs(Dummy->GetRelativeRotation().Pitch) > 3.;
			Run->bBuilt |= Age < 18 && Wall->GetRelativeScale3D().Z < .75;
		}
		const auto Lamps = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("BarracksLamp"));
		for (int32 I = 0; I < Lamps.Num(); ++I)
		{
			if (CastChecked<UStaticMeshComponent>(Lamps[I])->IsVisible() && Age > 29)
			{
				Run->Lights |= 1 << I;
			}
		}
		if (Age >= 65)
		{
			if (!bGraveyard)
			{
				Test->TestTrue(TEXT("Assembly and idle drill"), (bYard
					? Run->bBuilt && Run->bSwing && Wall->GetRelativeScale3D().Z > .99 : Run->Lights == 15)
					&& Roof->GetRelativeLocation().Z > 290. && Wall->GetRelativeRotation().IsNearlyZero());
			}
			Blocker->SetActorLocation(Exit);
			for (FName Unit : Types)
			{
				if (!Test->TestTrue(*Unit.ToString(), Lines->Queue(0, Run->Site, Unit) != 0))
				{
					return true;
				}
			}
			Next();
		}
	}
	else if (bGraveyard && Run->Phase <= 3)
	{
		if (!Test->TestTrue(TEXT("Three infantry orders remain queued behind the cart"), Jobs.Num() == 3
			&& Jobs[0].Definition == Types[0] && Jobs[0].Duration == 120 && Jobs[0].Cost == 90
			&& Jobs[1].Definition == Types[1] && Jobs[1].Duration == 200 && Jobs[1].Cost == 170
			&& Jobs[2].Definition == Types[2] && Jobs[2].Duration == 200 && Jobs[2].Cost == 160
			&& Lines->Population(0) == Run->Population))
		{
			return true;
		}
		if (Run->Phase == 1 && L > 3. && R > 3.)
		{
			Test->TestTrue(TEXT("Sign lights before both gates swing out"), Run->bTrained && Jobs[0].Steps >= 84 && Jobs[0].Steps < 120);
			Next();
		}
		else if (Run->Phase == 2 && Jobs[0].Steps == Jobs[0].Duration)
		{
			Next();
		}
		else if (Run->Phase == 3)
		{
			if (!Test->TestTrue(TEXT("Both iron gates hold open at the blocked exit"), Jobs[0].Paid == 90 && L > 84. && R > 84.
				&& Blocker->GetActorLocation().Equals(Exit, 1.)))
			{
				return true;
			}
			if (Age >= 15)
			{
				Test->AddInfo(FString::Printf(TEXT("NightGraveyard blocked %lld steps at %.1f and %.1f degrees"), Age, L, -R));
				Blocker->SetActorLocation(Center + FVector(1300.,500.,0.));
				Next();
			}
		}
	}
	else if (Run->Phase == 1 && !Jobs.IsEmpty())
	{
		Run->bTrained |= Target->GetRelativeLocation().Z > (bYard ? 109. : 210.);
		if (L > 128. && R < 82.)
		{
			Test->TestTrue(TEXT("Target raised during drill"), Run->bTrained);
			Run->PausedSteps = Jobs[0].Steps;
			Test->TestTrue(TEXT("Pause during first leaf"), Lines->SetPaused(0, Run->Site, true));
			Next();
		}
	}
	else if (Run->Phase == 2 && Age > 0)
	{
		Test->TestEqual(TEXT("Paused queue length"), Jobs.Num(), 3);
		if (Jobs.IsEmpty())
		{
			return true;
		}
		Test->TestEqual(TEXT("Training stays paused"), Jobs[0].Steps, Run->PausedSteps);
		// The post-physics rig can still be displaying the preceding step when SetPaused runs.
		const FVector Pose(L, R, Target->GetRelativeLocation().Z);
		if (!Run->PausedPose.IsSet())
		{
			Test->TestTrue(TEXT("First leaf open and second closed"), L > 128. && R < 82.);
			Run->PausedPose = Pose;
			return false;
		}
		Test->TestTrue(TEXT("Both doors and target hold while paused"), Pose.Equals(Run->PausedPose.GetValue(), .1));
		if (Age < 16)
		{
			return false;
		}
		Test->TestTrue(TEXT("Resume"), Lines->SetPaused(0, Run->Site, false));
		Next();
	}
	else if (Run->Phase == 3 && Age >= 43)
	{
		Test->TestTrue(TEXT("Both leaves open while lane blocked"), Jobs.Num() == 3 && Jobs[0].Steps == Jobs[0].Duration
			&& L > 227. && R > 227.);
		Blocker->SetActorLocation(Center + FVector(1300.,500.,0.));
		Next();
	}
	else if (Run->Phase == 4)
	{
		Run->bStaggered |= L > 128. && R < 82.;
		if (Run->Recruits < 3)
		{
			for (uint32 Id : Registry->OwnedIds(0))
			{
				auto* Recruit = Registry->Find(Id);
				if (Recruit && Recruit->GetDefinitionId() == Types[Run->Recruits] && Recruit->GetActorLocation().Equals(Exit,1.))
				{
					Test->TestTrue(TEXT("Recruit selectable at exit"), Pick(Recruit));
					if (bGraveyard)
					{
						Test->TestTrue(TEXT("Sign and both iron gates precede each recruit"), Run->bTrained && Run->bGateOpen
							&& Jobs.Num() == 2 - Run->Recruits && Lines->Population(0) == Run->Population + Run->Recruits + 1);
						Test->AddInfo(FString::Printf(TEXT("NightGraveyard release %s step %lld gate %.1f degrees at 550 cm"),
							*Types[Run->Recruits].ToString(), Step, Run->GateAngle));
						Run->bGateOpen = Run->bTrained = false;
						Run->GateAngle = 0.;
					}
					else
					{
						Test->TestTrue(TEXT("Each production opens in sequence"), !Run->Recruits || Run->bStaggered);
					}
					if (bYard)
					{
						Test->TestTrue(TEXT("Correct disciple marches from the gallery before deployment"), Run->bSteppedOut);
						Test->AddInfo(FString::Printf(TEXT("Yard release %s step %lld"), *Types[Run->Recruits].ToString(), Step));
						Run->bStartedInside = Run->bSteppedOut = false;
					}
					Run->bStaggered = false;
					Recruit->SetActorLocation(Center + FVector(550. * (Run->Recruits - 1),1050.,0.));
					++Run->Recruits;
					break;
				}
			}
		}
		if (Run->Recruits == 3 && bClosed)
		{
			if (bYard)
			{
				const auto* March = Part(Site, TEXT("YardMarch"));
				Test->TestTrue(TEXT("Clear drill after release"), March && !March->IsVisible());
			}
			Test->TestTrue(TEXT("Three recruits and pick at 45 m"), Jobs.IsEmpty() && Pick(Site)
				&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y,2250.,.1));
			Camera->SetViewWidth(100);
			Next();
		}
	}
	else if (Run->Phase == 5 && Age >= 20)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,5000.,.1));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 6 && Age >= 20)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,9000.,.1));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit"), Combat->ScheduleImpact(1, Run->Site, 400, Step + 1));
		Next();
	}
	else if (Run->Phase == 7)
	{
		if (Age >= 25)
		{
			if (!bGraveyard)
			{
				Test->TestTrue(TEXT("Damaged fence tilts"), Wall->GetRelativeRotation().Pitch < -10. && Site->GetHealth() == 700);
			}
			Test->TestTrue(TEXT("Destroy"), Combat->ScheduleImpact(1, Run->Site, 2000, Step + 1));
			Next();
		}
	}
	return false;
}

static bool StartBarracksView(FAutomationTestBase* Test, const FBarracksViewSpec& Spec)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	auto Run = MakeShared<FBarracksRun>(Spec);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(Test, FName(Spec.Faction), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveBarracks(Test, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(Test);
	return true;
}

bool FRealmNightGraveyardView::RunTest(const FString& Parameters)
{
	return StartBarracksView(this, GraveyardSpec);
}

bool FRealmYardView::RunTest(const FString& Parameters)
{
	return StartBarracksView(this, YardSpec);
}

bool FRealmBarracksView::RunTest(const FString& Parameters)
{
	return StartBarracksView(this, BarracksSpec);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRefineryView, "GardenOfRealms.Art.RefineryViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmShedView, "GardenOfRealms.Art.CrystalShedViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmKilnView, "GardenOfRealms.Art.CrystalKilnViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightFurnaceView, "GardenOfRealms.Art.NightFurnaceViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FRefineryViewSpec
{
	const TCHAR* Faction;
	const TCHAR* Frames;
	const TCHAR* Remnant;
	const TCHAR* Gate;
	const TCHAR* Hook;
	const TCHAR* Vent;
	const TCHAR* Garage;
	const TCHAR* Hopper;
};

static constexpr FRefineryViewSpec RefinerySpec = {
	TEXT("FED"), TEXT("RealmRefineryFrames="), TEXT("RefineryRemnant"), TEXT("RefineryGate"), TEXT("RefineryHook"),
	TEXT("RefineryVent"), TEXT("RefineryGarage"), TEXT("RefineryHopper")};
static constexpr FRefineryViewSpec ShedSpec = {
	TEXT("EMR"), TEXT("RealmCrystalShedFrames="), TEXT("ShedRemnant"), TEXT("ShedBeam"), TEXT("ShedPan"),
	TEXT("ShedSacks"), TEXT("ShedDoor"), TEXT("ShedLashings")};
static constexpr FRefineryViewSpec KilnSpec = {
	TEXT("TAI"), TEXT("RealmCrystalKilnFrames="), TEXT("KilnRemnant"), TEXT("KilnLid"), TEXT("KilnBucket"),
	TEXT("KilnCrystals"), TEXT("KilnDoor"), TEXT("KilnBricks")};
static constexpr FRefineryViewSpec NightFurnaceSpec = {
	TEXT("NGT"), TEXT("RealmNightFurnaceFrames="), TEXT("FurnaceRemnant"), TEXT("FurnaceLid"), TEXT("FurnaceTray"),
	TEXT("FurnaceCrystals"), TEXT("FurnaceDoor"), TEXT("FurnaceBricks")};

struct FRefineryRun
{
	explicit FRefineryRun(const FRefineryViewSpec& InSpec)
		: Spec(InSpec), Building(*(FString(Spec.Faction) + TEXT("_B02"))), WorkerType(*(FString(Spec.Faction) + TEXT("_U01")))
	{
	}

	const FRefineryViewSpec& Spec;
	const FName Building;
	const FName WorkerType;
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Worker = 0;
	uint32 Blocker = 0;
	FString Prefix;
	int64 ReceivedAt = 0;
	int64 RaisedAt = 0;
	int64 PouredAt = 0;
	double TrayHeight = 0.;
	double LidAngle = 0.;
	double TipAngle = 0.;
	double SplitAngle = 0.;
	double VentMin = DBL_MAX;
	double VentMax = -DBL_MAX;
	bool bInstalling = false;
	bool bTipped = false;
	bool bReturning = false;
	bool bRaised = false;
	bool bReceived = false;
	bool bVented = false;
	bool bOpened = false;
	bool bShook = false;
	bool bFolded = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveRefinery, FAutomationTestBase*, Test, TSharedPtr<FRefineryRun>, Run);

bool FObserveRefinery::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("Refinery timeout phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Harvest || !Lines || !Combat || Harvest->GetWorkers(0).Num() < 2)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const auto& Spec = Run->Spec;
	const bool bFurnace = &Spec == &NightFurnaceSpec;
	const bool bShed = &Spec == &ShedSpec;
	const bool bKiln = &Spec == &KilnSpec;
	if (!Run->Site)
	{
		Run->Site = Harvest->GetStation(0);
		Run->Worker = Harvest->GetWorkers(0)[0];
		Run->Blocker = Harvest->GetWorkers(0)[1];
		FParse::Value(FCommandLine::Get(), Spec.Frames, Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("%s phase %d step %lld"), bFurnace ? TEXT("NightFurnace") : TEXT("Refinery"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	auto Part = [](AActor* Target, FName Tag)
	{
		const auto Pieces = Target->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(Spec.Remnant))
			{
				++Count;
				if (bFurnace)
				{
					const auto* Left = Part(*It, TEXT("FurnaceRailL"));
					const auto* Right = Part(*It, TEXT("FurnaceRailR"));
					const auto* Glow = Part(*It, TEXT("FurnaceVent"));
					const auto* Ore = Part(*It, TEXT("FurnaceCrystals"));
					if (!Test->TestTrue(TEXT("Single unlit, nonblocking wreck"), Count == 1 && Left && Right && Glow && Ore
						&& !Glow->IsVisible() && !Ore->IsVisible() && !It->GetActorEnableCollision()
						&& !Left->CanEverAffectNavigation() && !Right->CanEverAffectNavigation()))
					{
						return true;
					}
					const double Split = FMath::Min(-Left->GetRelativeRotation().Pitch, Right->GetRelativeRotation().Pitch);
					Run->SplitAngle = FMath::Max(Run->SplitAngle, Split);
					Run->bFolded |= Split > 10.;
					continue;
				}
				if (bShed)
				{
					const auto* Beam = Part(*It, TEXT("ShedBeam"));
					const auto* Roof = Part(*It, TEXT("ShedRoof"));
					Run->bFolded |= Beam && Roof && !It->GetActorEnableCollision()
						&& Beam->GetRelativeRotation().Pitch < -26. && Roof->GetRelativeLocation().Z < 220.;
					continue;
				}
				const auto* Ramp = Part(*It, bKiln ? TEXT("KilnBricks") : TEXT("RefineryRamp"));
				const auto* Bucket = Part(*It, TEXT("KilnBucket"));
				Run->bFolded |= Ramp && !It->GetActorEnableCollision() && (bKiln
					? (Ramp->GetRelativeRotation().Roll < -45. && Bucket && Bucket->GetRelativeLocation().Z < 141.)
					: Ramp->GetRelativeRotation().Roll < -85.);
			}
		}
		if (Age >= 42)
		{
			Test->TestTrue(TEXT("Folded, deselected and cleared"), Run->bFolded && !Count && !Site
				&& !Player->GetSelectedIds().Contains(Run->Site) && Harvest->NeedsStation(0));
			Camera->SetActorTickEnabled(true);
			if (bFurnace)
			{
				Test->AddInfo(FString::Printf(TEXT("NightFurnace rail break %.1f degrees, wrecks %d"), Run->SplitAngle, Count));
			}
			Run->Timing.Report(Test, *Run->Building.ToString());
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Starting refinery"), Site))
	{
		return true;
	}
	const auto Center = Site->GetActorLocation();
	// Keep the ore field and both carts in view on approach, then frame the whole site and dock.
	const double Approach = bFurnace && Run->Phase == 1
		? FMath::SmoothStep(0., 32., double(Age)) * (1. - FMath::SmoothStep(118., 166., double(Age))) : 0.;
	Camera->FocusGround(Center + FVector(bFurnace ? 100. : 0., 240. + 460. * Approach, 0.));
	auto* Gate = Part(Site, Spec.Gate);
	auto* Hook = Part(Site, Spec.Hook);
	auto* Vent = Part(Site, Spec.Vent);
	auto* Garage = Part(Site, Spec.Garage);
	auto* Hopper = Part(Site, Spec.Hopper);
	auto* Truck = Registry->Find(Run->Worker);
	auto* Blocker = Registry->Find(Run->Blocker);
	if (!Test->TestTrue(TEXT("Working refinery and two haulers"), Site->GetDefinitionId() == Run->Building
		&& Gate && Hook && Vent && Garage && Hopper && Truck && Blocker && Truck->GetDefinitionId() == Run->WorkerType))
	{
		return true;
	}
	auto Pick = [&](ARealmEntity* Target)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Target->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Target->GetEntityId());
	};
	if (bFurnace && Run->Phase == 0)
	{
		const auto* Frame = Part(Site, TEXT("FurnaceFrame"));
		const auto* Stack = Part(Site, TEXT("FurnaceStack"));
		const auto* Left = Part(Site, TEXT("FurnaceRailL"));
		const auto* Right = Part(Site, TEXT("FurnaceRailR"));
		if (!Test->TestTrue(TEXT("Deep furnace and twin rails, no ore during assembly"), Frame && Stack && Left && Right && !Vent->IsVisible()))
		{
			return true;
		}
		const bool bReady = Frame->GetRelativeScale3D().Z > .99 && Stack->GetRelativeScale3D().Z > .99
			&& Left->IsVisible() && Right->IsVisible() && Left->GetRelativeScale3D().X > .99 && Right->GetRelativeScale3D().X > .99;
		Run->bInstalling |= !bReady;
		if (Age >= 30)
		{
			Test->TestTrue(TEXT("Masonry and rails finish rising"), Run->bInstalling && bReady);
		}
	}
	if (Run->Phase == 0 && Age >= 30)
	{
		if (!Test->TestTrue(TEXT("Train hauler"), Lines->Queue(0, Run->Site, Run->WorkerType) != 0 && Pick(Truck)))
		{
			return true;
		}
		for (TActorIterator<ARealmDeposit> It(World); It; ++It)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Truck->GetActorLocation()) < 1200.
				&& Player->Issue(ERealmOrderKind::Interact, It->GetActorLocation(), It->GetEntityId(), false) == ERealmOrderResult::Accepted)
			{
				Next();
				return false;
			}
		}
		Test->AddError(TEXT("No deposit order"));
		return true;
	}
	if (Run->Phase == 1)
	{
		const int32 Load = Harvest->Cargo(Run->Worker);
		const int32 Progress = Harvest->HaulProgress(Run->Worker);
		const bool bDocked = Load == 100 && Progress > (bFurnace ? 0 : 25)
			&& Truck->GetActorLocation().Equals(Center + FVector(0.,550.,0.), 1.);
		if (bFurnace)
		{
			const auto* Glow = Part(Site, TEXT("FurnaceVent"));
			const auto* Lift = Part(Site, TEXT("FurnaceLift"));
			const auto* Base = Part(Site, TEXT("FurnaceBase"));
			const auto* Chest = Part(Truck, TEXT("SoulCartChest"));
			const auto* Lid = Part(Truck, TEXT("SoulCartLid"));
			if (!Test->TestTrue(TEXT("Live exhaust, carriage, cart and receiving mouth"),
				Glow && Glow->IsVisible() && Lift && Base && Base->DoesSocketExist(TEXT("Mouth")) && Chest && Lid))
			{
				return true;
			}
			const FVector Shaft = Lift->GetComponentTransform().TransformPosition({0., 0., 26.});
			if (!Test->TestTrue(TEXT("Shaft stays attached beneath tray"), Shaft.Equals(Hook->GetComponentLocation(), .5)))
			{
				return true;
			}
			if (!Load && !Run->bReceived)
			{
				const double Peak = Glow->Bounds.GetBox().Max.Z;
				Run->VentMin = FMath::Min(Run->VentMin, Peak);
				Run->VentMax = FMath::Max(Run->VentMax, Peak);
			}
			if (bDocked)
			{
				Run->bTipped |= Chest->GetRelativeRotation().Pitch < -35. && Lid->GetRelativeRotation().Pitch > 55.;
				const FVector Tray = Hook->GetRelativeLocation();
				const double Opening = -Gate->GetRelativeRotation().Roll;
				const double Tip = FMath::Abs(Hook->GetRelativeRotation().Roll);
				Run->TrayHeight = FMath::Max(Run->TrayHeight, Tray.Z);
				Run->LidAngle = FMath::Max(Run->LidAngle, Opening);
				Run->TipAngle = FMath::Max(Run->TipAngle, Tip);
				if (!Run->bReceived && Vent->IsVisible() && Tray.Y > 300.)
				{
					Run->bReceived = true;
					Run->ReceivedAt = Step;
				}
				if (Run->bReceived && !Run->bRaised && Vent->IsVisible() && Tray.Z > 400. && Tray.X < -125. && Opening > 40.)
				{
					Run->bRaised = true;
					Run->RaisedAt = Step;
				}
				if (Run->bRaised && !Run->bVented && Vent->IsVisible() && Tip > 50.
					&& Vent->GetComponentLocation().Equals(Base->GetSocketLocation(TEXT("Mouth")), 120.))
				{
					Run->bVented = true;
					Run->PouredAt = Step;
				}
			}
		}
		else if (bShed)
		{
			const auto* Rope = Part(Site, TEXT("ShedRopes"));
			const auto* Weight = Part(Site, TEXT("ShedWeight"));
			const FVector Pan = Hook->GetRelativeLocation();
			if (bDocked && Rope && Weight)
			{
				const FVector End = Rope->GetComponentTransform().TransformPosition({0., 0., -254.});
				Test->TestTrue(TEXT("Suspension follows the scale"), End.Equals(Hook->GetComponentLocation(), .5)
					&& Gate->GetComponentTransform().TransformPosition({-226., 0., 0.}).Equals(Weight->GetComponentLocation(), .5));
				Run->bReceived |= Vent->IsVisible() && Pan.Y > 335.;
				Run->bRaised |= Run->bReceived && Vent->IsVisible() && Gate->GetRelativeRotation().Pitch < -9.
					&& Pan.Z < 190. && Weight->GetRelativeLocation().Z > 517.;
				Run->bVented |= Run->bRaised && Vent->IsVisible() && Vent->GetRelativeLocation().Y < 220.;
			}
		}
		else if (bKiln)
		{
			const auto* Basket = Part(Truck, TEXT("PuppetBasket"));
			const auto* Cable = Part(Site, TEXT("KilnCable"));
			const FVector Pivot = Hook->GetRelativeLocation();
			Run->bReceived |= bDocked && Basket && Vent->IsVisible() && Pivot.Y > 390.
				&& (Basket->GetComponentLocation() - Center).Y < 490.;
			Run->bRaised |= Run->bReceived && Vent->IsVisible() && Pivot.Z > 430. && Gate->GetRelativeRotation().Roll < -60.;
			Run->bVented |= Run->bRaised && Hook->GetRelativeRotation().Pitch < -55. && Vent->IsVisible()
				&& (Vent->GetComponentLocation() - Center - FVector(-174.,173.,324.)).Size() < 62.;
			if (bDocked && Cable)
			{
				const FVector End = Cable->GetComponentTransform().TransformPosition({0.,0.,-334.});
				Test->TestTrue(TEXT("Cable reaches bucket"), End.Equals(Hook->GetComponentLocation(), .5));
			}
		}
		else
		{
			Run->bReceived |= bDocked && Gate->GetRelativeLocation().Z < 210. && Hook->GetRelativeLocation().Y > 380.;
			Run->bVented |= Vent->GetRelativeLocation().Z > 518.;
		}
		if (Harvest->GetEconomy(0)->GetCollected() == 100)
		{
			Test->AddInfo(FString::Printf(TEXT("Transfer received %d raised %d poured %d"), Run->bReceived, Run->bRaised, Run->bVented));
			Test->TestTrue(TEXT("Receive cargo and complete transfer"), Run->bReceived && Run->bVented && !Load);
			if (bFurnace)
			{
				Test->AddInfo(FString::Printf(TEXT("NightFurnace receive %lld lift %lld pour %lld credit %lld vent %.2f cm tray %.1f cm lid %.1f tip %.1f"),
					Run->ReceivedAt, Run->RaisedAt, Run->PouredAt, Step, Run->VentMax - Run->VentMin,
					Run->TrayHeight, Run->LidAngle, Run->TipAngle));
				Test->TestTrue(TEXT("Pulsing exhaust and tipped cart precede one completed delivery"),
					Run->VentMax - Run->VentMin > .1 && Run->bTipped && Run->ReceivedAt > 0 && Run->ReceivedAt < Run->RaisedAt
					&& Run->RaisedAt < Run->PouredAt && Run->PouredAt < Step);
			}
			Blocker->SetActorLocation(Center + FVector(0.,550.,0.));
			Next();
		}
	}
	else if (Run->Phase == 2)
	{
		if (bShed)
		{
			Run->bReturning |= !Vent->IsVisible() && FMath::Abs(Gate->GetRelativeRotation().Pitch) < 1.
				&& FMath::Abs(Hook->GetRelativeLocation().Z - 228.) < 5.;
		}
		if (bFurnace)
		{
			Run->bReturning |= !Vent->IsVisible() && Hook->GetRelativeLocation().Equals(FVector(0.,277.,126.), 1.)
				&& Hook->GetRelativeRotation().IsNearlyZero(1.) && FMath::Abs(Gate->GetRelativeRotation().Roll) < 10.;
		}
		if (bKiln && !Vent->IsVisible())
		{
			const double Z = Hook->GetRelativeLocation().Z;
			Run->bReturning |= Z > 205. && Z < 415.;
		}
		Run->bOpened |= Garage->GetRelativeScale3D().Z < .1;
		if (Step - Run->Since > 18 && !Lines->GetJobs(Run->Site).IsEmpty())
		{
			const auto& Job = Lines->GetJobs(Run->Site)[0];
			if (Job.Steps >= Job.Duration - 1 && Age >= 40)
			{
				Next();
			}
		}
	}
	else if (Run->Phase == 3 && Age >= 14)
	{
		if (bKiln)
		{
			Test->TestTrue(TEXT("Empty bucket lowers before resting"), Run->bReturning
				&& Hook->GetRelativeLocation().Equals(FVector(0.,349.,175.), .5) && !Vent->IsVisible());
		}
		if (bShed)
		{
			Test->TestTrue(TEXT("Unloaded pan returns level"), Run->bReturning && !Vent->IsVisible());
		}
		if (bFurnace)
		{
			Test->TestTrue(TEXT("Empty tray reset and delivery still blocked"), Run->bReturning && !Vent->IsVisible()
				&& Garage->GetRelativeScale3D().Z < .1 && Harvest->GetEconomy(0)->GetCollected() == 100);
		}
		Test->TestTrue(TEXT("Occupied dock holds production"), Run->bOpened && !Lines->GetJobs(Run->Site).IsEmpty()
			&& Harvest->GetWorkers(0).Num() == 2);
		Blocker->SetActorLocation(Center + FVector(1000.,550.,0.));
		Next();
	}
	else if (Run->Phase == 4 && Age >= 22)
	{
		const auto Workers = Harvest->GetWorkers(0);
		auto* Recruit = Workers.Num() == 3 ? Registry->Find(Workers.Last()) : nullptr;
		Test->TestTrue(TEXT("One new truck at exit, garage closed"), Recruit && Recruit->GetDefinitionId() == Run->WorkerType
			&& Recruit->GetActorLocation().Equals(Center + FVector(0.,650.,0.),1.)
			&& Garage->GetRelativeScale3D().Z > .98 && Lines->GetJobs(Run->Site).IsEmpty() && Pick(Recruit));
		Test->TestTrue(TEXT("Pick at 45 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,2250.,.1));
		Camera->SetViewWidth(100);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 20)
	{
		Test->TestTrue(TEXT("Pick at 100 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,5000.,.1));
		Camera->SetViewWidth(180);
		Next();
	}
	else if (Run->Phase == 6 && Age >= 20)
	{
		Test->TestTrue(TEXT("Pick at 180 m"), Pick(Site) && FMath::IsNearlyEqual(Camera->GetViewExtent().Y,9000.,.1));
		Camera->SetViewWidth(45);
		Test->TestTrue(TEXT("Hit"), Combat->ScheduleImpact(1, Run->Site, 140, Step + 1));
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->bShook |= !Hopper->GetRelativeRotation().IsNearlyZero(1.);
		if (Age >= 25)
		{
			Test->TestTrue(TEXT("Processing structure shakes and settles"), Run->bShook && Hopper->GetRelativeRotation().IsNearlyZero()
				&& Site->GetHealth() == 1360);
			Test->TestTrue(TEXT("Destroy"), Combat->ScheduleImpact(1, Run->Site, 2000, Step + 1));
			Next();
		}
	}
	return false;
}

static bool StartRefineryView(FAutomationTestBase* Test, const FRefineryViewSpec& Spec)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	auto Run = MakeShared<FRefineryRun>(Spec);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(Test, FName(Spec.Faction), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveRefinery(Test, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(Test);
	return true;
}

bool FRealmNightFurnaceView::RunTest(const FString& Parameters)
{
	return StartRefineryView(this, NightFurnaceSpec);
}

bool FRealmKilnView::RunTest(const FString& Parameters)
{
	return StartRefineryView(this, KilnSpec);
}

bool FRealmShedView::RunTest(const FString& Parameters)
{
	return StartRefineryView(this, ShedSpec);
}

bool FRealmRefineryView::RunTest(const FString& Parameters)
{
	return StartRefineryView(this, RefinerySpec);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmStationView, "GardenOfRealms.Art.StationViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FStationRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	double Since = 0.;
	uint32 Core = 0;
	uint32 Scout = 0;
	bool bOpened = false;
	bool bSlid = false;
	bool bAlternated = false;
	double FirstYaw = 0.;
	bool bFirstLit = false;
	int32 Phase = 0;
	int32 Last = -1;
	FString Prefix;
	TWeakObjectPtr<AActor> Remnant;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveStation, FAutomationTestBase*, Test, TSharedPtr<FStationRun>, Run);

bool FObserveStation::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Station timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || !Player->GetProduction() || (!Run->Core && !Harvest->GetCore(0)))
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* State = World->GetGameState<ARealmGameState>();
	const double Now = World->GetTimeSeconds();
	const int32 Frame = FMath::FloorToInt(Now * 20.);
	if (Run->Last == Frame)
	{
		return false;
	}
	Run->Last = Frame;
	const FVector Center(-100,-11400,0);
	const int32 Widths[] = {45,100,180};
	if (!Run->Core)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Station catalog"), Data))
		{
			return true;
		}
		FParse::Value(FCommandLine::Get(), TEXT("RealmStationFrames="), Run->Prefix);
		Run->Core = Harvest->GetCore(0);
		auto* Core = Registry->Find(Run->Core);
		Core->SetActorLocation(Center);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(100.,-120.,0.));
		Run->Timing.Start();
		Run->Since = Now;
		return false;
	}
	auto* Core = Cast<ARealmBuilding>(Registry->Find(Run->Core));
	if (Run->Phase < 6 && !Test->TestNotNull(TEXT("Live station"), Core))
	{
		return true;
	}
	const double Age = Now - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Station phase %d step %d"), Run->Phase, Frame));
		++Run->Phase;
		Run->Since = Now;
	};
	auto Part = [](AActor* Site, FName Tag)
	{
		auto Pieces = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	auto Pick = [&](AActor* Subject, uint32 Id)
	{
		FVector2D Pixel = FVector2D::ZeroVector;
		if (!Subject || !Player->ProjectWorldLocationToScreen(Subject->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		const bool bPicked = Player->GetSelectedIds().Contains(Id);
		Player->SelectScreen({-100,-100}, {-100,-100}, false, false);
		return bPicked;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > .25))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06d.png"), *Run->Prefix, Run->Phase, Frame), false, false);
	}
	if (Run->Phase < 2)
	{
		auto* Arm = Part(Core, TEXT("StationArm"));
		auto* Car = Part(Core, TEXT("StationScout"));
		auto* Dish = Part(Core, TEXT("StationAntenna"));
		auto* Signal = Part(Core, TEXT("StationSignal"));
		if (!Test->TestTrue(TEXT("Launch assembly"), Arm && Car && Dish && Signal))
		{
			return true;
		}
		if (Run->Phase == 0)
		{
			if (Age < .25)
			{
				Run->FirstYaw = Dish->GetRelativeRotation().Yaw;
				Run->bFirstLit = Signal->IsVisible();
			}
			Run->bAlternated |= Signal->IsVisible() != Run->bFirstLit;
			if (Age >= 1.3)
			{
				Test->TestTrue(TEXT("Signal and dish active"), Run->bAlternated
					&& FMath::Abs(Run->FirstYaw - Dish->GetRelativeRotation().Yaw) > 1.);
				if (!Test->TestTrue(TEXT("Train scout"), Player->GetProduction()->Queue(0, Run->Core, TEXT("FED_U02")) != 0))
				{
					return true;
				}
				Next();
			}
			return false;
		}
		const bool bClear = FMath::Abs(Arm->GetRelativeRotation().Roll) > 80.;
		Run->bOpened |= bClear && Car->IsVisible();
		Run->bSlid |= bClear && Car->IsVisible() && Car->GetRelativeLocation().X > 500.;
		if (Age > 8.9)
		{
			for (uint32 Id : Registry->OwnedIds(0))
			{
				auto* Actor = Registry->Find(Id);
				if (Actor && Actor->GetDefinitionId() == TEXT("FED_U02")
					&& Actor->GetActorLocation().Equals(Center - FVector(0.,850.,0.), 1.))
				{
					Run->Scout = Id;
				}
			}
			Test->TestTrue(TEXT("Gate opens, scout slides out and gate closes"), Run->bOpened && Run->bSlid
				&& !Car->IsVisible() && Arm->GetRelativeRotation().IsNearlyZero() && Run->Scout);
			Next();
		}
	}
	else if (Run->Phase <= 4 && Age > .85)
	{
		Test->TestTrue(TEXT("Core and scout independently selectable"), Pick(Core, Run->Core)
			&& Pick(Registry->Find(Run->Scout), Run->Scout));
		Test->TestTrue(TEXT("Width"), FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			Test->TestTrue(TEXT("Damage"), Combat->ScheduleImpact(1, Run->Core, 4500, State->Step() + 1));
		}
		Next();
	}
	else if (Run->Phase == 5 && Age > 1.2)
	{
		int32 Lit = 0;
		for (auto* Light : Core->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("StationSignal")))
		{
			Lit += CastChecked<UStaticMeshComponent>(Light)->IsVisible();
		}
		Test->AddInfo(FString::Printf(TEXT("Station hp %d lamps %d"), Core->GetHealth(), Lit));
		const auto* Beacon = Part(Core, TEXT("StationBeacon"));
		Test->TestTrue(TEXT("Damaged tracks, live beacon"), Core->GetHealth() == 2000 && Lit == 1 && Beacon && Beacon->IsVisible());
		Test->TestTrue(TEXT("Destroy core"), Combat->ScheduleImpact(1, Run->Core, 2000, State->Step() + 1));
		Next();
	}
	else if (Run->Phase == 6 && !Core)
	{
		Test->TestTrue(TEXT("Eliminated"), State->Eliminated(0));
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("StationRemnant")))
			{
				Run->Remnant = *It;
			}
		}
		if (!Test->TestTrue(TEXT("Cosmetic remains"), Run->Remnant.IsValid() && !Run->Remnant->GetActorEnableCollision()))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 7 && Age > 2.)
	{
		auto* Prop = Run->Remnant.Get();
		const auto* Beacon = Prop ? Part(Prop, TEXT("StationBeacon")) : nullptr;
		const auto* Cabin = Prop ? Part(Prop, TEXT("StationCabin")) : nullptr;
		Test->TestTrue(TEXT("Dark beacon and sunken cabin"), Beacon && !Beacon->IsVisible()
			&& Cabin && Cabin->GetRelativeLocation().Z < 120.);
		Next();
	}
	else if (Run->Phase == 8 && Age > .95)
	{
		Test->TestFalse(TEXT("Cleared"), Run->Remnant.IsValid());
		Camera->SetActorTickEnabled(true);
		Run->Timing.Report(Test, TEXT("FED_B01"));
		Next();
		return true;
	}
	return false;
}

bool FRealmStationView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 3));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveStation(this, MakeShared<FStationRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCouncilView, "GardenOfRealms.Art.CouncilViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FCouncilRun
{
	double Start = FPlatformTime::Seconds();
	double Since = 0.;
	uint32 Core = 0;
	uint32 Scout = 0;
	uint32 Shop = 0;
	int32 Phase = 0;
	int32 Last = -1;
	FString Prefix;
	TWeakObjectPtr<AActor> Remnant;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveCouncil, FAutomationTestBase*, Test, TSharedPtr<FCouncilRun>, Run);

bool FObserveCouncil::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Council timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || !Harvest->GetCore(0))
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* State = World->GetGameState<ARealmGameState>();
	const double Now = World->GetTimeSeconds();
	const int32 Frame = FMath::FloorToInt(Now * 20.);
	if (Run->Last == Frame)
	{
		return false;
	}
	Run->Last = Frame;
	const FVector Center(-100,-11400,0);
	const int32 Widths[] = {180,100,45};
	if (!Run->Core)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Council catalog"), Data))
		{
			return true;
		}
		FParse::Value(FCommandLine::Get(), TEXT("RealmCouncilFrames="), Run->Prefix);
		Run->Core = Harvest->GetCore(0);
		auto* Core = Registry->Find(Run->Core);
		Core->SetActorLocation(Center);
		auto* Shop = World->SpawnActor<ARealmBuilding>(Center - FVector(0,1370,0), FRotator::ZeroRotator);
		Run->Shop = Shop->Initialize(0, TEXT("EMR_B03"));
		FRealmBlockout::Dress(Shop, Data);
		auto* Scout = World->SpawnActor<ARealmUnit>(Center + FVector(735,235,0), FRotator::ZeroRotator);
		Run->Scout = Scout->Initialize(0, TEXT("EMR_U02"));
		FRealmBlockout::Dress(Scout, Data);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(Widths[0]);
		Camera->FocusGround(Center + FVector(250,-450,0));
		Run->Since = Now;
		return false;
	}
	const double Age = Now - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Council phase %d frame %d"), Run->Phase, Frame));
		++Run->Phase;
		Run->Since = Now;
	};
	auto* Core = Cast<ARealmBuilding>(Registry->Find(Run->Core));
	if (Run->Phase < 3)
	{
		const int32 Width = Widths[Run->Phase];
		Camera->SetViewWidth(Width);
		if (Age < .8)
		{
			return false;
		}
		Test->TestTrue(TEXT("Council framing"), FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1));
		for (uint32 Id : {Run->Core, Run->Shop, Run->Scout})
		{
			auto* Target = Registry->Find(Id);
			FVector2D Pixel = FVector2D::ZeroVector;
			if (!Test->TestTrue(TEXT("Project subject"), Target && Player->ProjectWorldLocationToScreen(Target->GetActorLocation(), Pixel)))
			{
				return true;
			}
			Player->SelectScreen(Pixel, Pixel, false, false);
			Test->TestTrue(TEXT("Pick core, workshop and scout"), Player->GetSelectedIds().Contains(Id));
		}
		Player->SelectScreen({-100,-100}, {-100,-100}, false, false);
		if (!Run->Prefix.IsEmpty())
		{
			FScreenshotRequest::RequestScreenshot(Run->Prefix + FString::FromInt(Width) + TEXT(".png"), false, false);
		}
		Next();
		return false;
	}
	if (!Run->Prefix.IsEmpty() && Run->Phase <= 6)
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%sclip-%d-%06d.png"), *Run->Prefix, Run->Phase, Frame), false, false);
	}
	switch (Run->Phase)
	{
	case 3:
		if (Age > 1.)
		{
			Test->TestTrue(TEXT("Schedule damage"), Combat->ScheduleImpact(1, Run->Core, 4200, State->Step() + 1));
			Next();
		}
		break;
	case 4:
		if (Age > 2.)
		{
			if (!Test->TestTrue(TEXT("Council survives"), Core && Core->GetHealth() == 2300))
			{
				return true;
			}
			Test->TestTrue(TEXT("Schedule lethal hit"), Combat->ScheduleImpact(1, Run->Core, 10000, State->Step() + 1));
			Next();
		}
		break;
	case 5:
		if (!Core)
		{
			Test->TestTrue(TEXT("Real elimination"), State->Eliminated(0));
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->ActorHasTag(TEXT("CouncilRemnant")))
				{
					Run->Remnant = *It;
				}
			}
			if (!Test->TestTrue(TEXT("Visible remains"), Run->Remnant.IsValid()))
			{
				return true;
			}
			Next();
		}
		break;
	case 6:
		if (Age > 2.1)
		{
			auto* Prop = Run->Remnant.Get();
			if (!Test->TestNotNull(TEXT("Remains survive the animation"), Prop))
			{
				return true;
			}
			for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Prop))
			{
				if (Part->ComponentHasTag(TEXT("CouncilBeacon")))
				{
					Test->TestFalse(TEXT("Extinguished"), Part->IsVisible());
				}
				if (Part->ComponentHasTag(TEXT("CouncilSeat")))
				{
					Test->TestTrue(TEXT("Folded seat"), Part->GetRelativeScale3D().Z < .4);
				}
			}
			Next();
		}
		break;
	case 7:
		if (Age > .8)
		{
			Test->TestFalse(TEXT("Local prop cleared"), Run->Remnant.IsValid());
			return true;
		}
		break;
	}
	return false;
}

bool FRealmCouncilView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 3));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveCouncil(this, MakeShared<FCouncilRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpringView, "GardenOfRealms.Art.LifeSpringViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FLifeSpringRun
{
	double Start = FPlatformTime::Seconds();
	uint32 Site = 0;
	uint32 Patient = 0;
	uint32 Second = 0;
	int32 Phase = 0;
	int64 Since = 0;
	int64 Last = -1;
	int32 Baseline = 0;
	bool bBuilding = false;
	bool bWind = false;
	bool bShook = false;
	bool bSplit = false;
	double Radius = 0.;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveLifeSpring, FAutomationTestBase*, Test, TSharedPtr<FLifeSpringRun>, Run);

bool FObserveLifeSpring::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 65.)
	{
		Test->AddError(FString::Printf(TEXT("Spring timed out at %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid() || !Combat)
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetGameState<ARealmGameState>()->Step();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(-100.,-11400.,0.);
	auto SpawnSpring = [&](FVector Point)
	{
		TArray<FString> Errors;
		auto* Site = World->SpawnActor<ARealmBuilding>(Point, FRotator::ZeroRotator);
		Site->Initialize(0, TEXT("EMR_B04"));
		Site->SetMaxHealth(950);
		FRealmBlockout::Dress(Site, URealmCatalogAsset::LoadValidated(Errors));
		Lines->Civilization->Support.RegisterSpring(Site);
		return Site->GetEntityId();
	};
	if (!Run->Site)
	{
		FParse::Value(FCommandLine::Get(), TEXT("RealmSpringFrames="), Run->Prefix);
		Run->Site = SpawnSpring(Center);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center);
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("LifeSpring phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Parts = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase == 0 || Run->Phase >= 4))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	auto* Patient = Cast<ARealmUnit>(Registry->Find(Run->Patient));
	if (Run->Phase == 7)
	{
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("SpringRemnant")))
			{
				++Remnants;
				auto* Stone = Part(*It, TEXT("SpringCoping"));
				auto* Flow = Part(*It, TEXT("SpringSpouts"));
				Run->bSplit |= Stone && Flow && !It->GetActorEnableCollision()
					&& Stone->GetRelativeScale3D().X > 1.18 && !Flow->IsVisible();
			}
		}
		Test->TestTrue(TEXT("One falling spring at most"), Remnants <= 1);
		if (Age >= 45)
		{
			Test->TestTrue(TEXT("Spring drains, breaks and clears"), Run->bSplit && !Site && !Remnants
				&& !Player->GetSelectedIds().Contains(Run->Site));
			Test->TestTrue(TEXT("Other spring still heals"), Patient && Patient->GetHealth() > Run->Baseline);
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Spring exists"), Site))
	{
		return true;
	}
	const auto* Roots = Part(Site, TEXT("SpringRoots"));
	const auto* Flow = Part(Site, TEXT("SpringSpouts"));
	const auto* Leaves = Part(Site, TEXT("SpringLeaves"));
	const auto* Wave = Part(Site, TEXT("SpringRipple"));
	const auto* Rim = Part(Site, TEXT("SpringCoping"));
	if (!Test->TestTrue(TEXT("Spring field rig"), Roots && Flow && Leaves && Wave && Rim))
	{
		return true;
	}
	if (Run->Phase == 0)
	{
		Run->bBuilding |= Roots->GetRelativeScale3D().Z < .5 && !Flow->IsVisible();
		if (Age >= 46)
		{
			Test->TestTrue(TEXT("Basin filled after roots rise"), Run->bBuilding && Flow->IsVisible()
				&& Roots->GetRelativeScale3D().Z > .99);
			Run->Radius = Wave->GetRelativeScale3D().X;
			Next();
		}
	}
	else if (Run->Phase <= 3)
	{
		const int32 Widths[] = {180,100,45};
		const int32 Width = Widths[Run->Phase - 1];
		Camera->SetViewWidth(Width);
		Run->bWind |= FMath::Abs(Leaves->GetRelativeRotation().Roll) > .45
			&& FMath::Abs(Wave->GetRelativeScale3D().X - Run->Radius) > .05;
		if (Age >= 18)
		{
			FVector2D Pixel = FVector2D::ZeroVector;
			if (!Test->TestTrue(TEXT("Frame pool"), FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1)
				&& Player->ProjectWorldLocationToScreen(Center, Pixel)))
			{
				return true;
			}
			Player->SelectScreen(Pixel, Pixel, false, false);
			Test->TestTrue(TEXT("Pick pool"), Player->GetSelectedIds().Contains(Run->Site));
			Player->SelectScreen({-100,-100}, {-100,-100}, false, false);
			if (!Run->Prefix.IsEmpty())
			{
				FScreenshotRequest::RequestScreenshot(Run->Prefix + TEXT("view-") + FString::FromInt(Width) + TEXT(".png"), false, false);
			}
			Next();
		}
	}
	else if (Run->Phase == 4 && Age >= 12)
	{
		Test->TestTrue(TEXT("Breeze and expanding ripples"), Run->bWind);
		Run->Second = SpawnSpring(Center + FVector(0.,1500.,0.));
		TArray<FString> Errors;
		Patient = World->SpawnActor<ARealmUnit>(Center + FVector(0.,750.,0.), FRotator::ZeroRotator);
		Run->Patient = Patient->Initialize(0, TEXT("EMR_U02"));
		Patient->SetMaxHealth(160);
		Patient->ApplyDamagePoints(90);
		Run->Baseline = Patient->GetHealth();
		FRealmBlockout::Dress(Patient, URealmCatalogAsset::LoadValidated(Errors));
		Camera->FocusGround(Center + FVector(0.,750.,0.));
		Next();
	}
	else if (Run->Phase == 5 && Age >= 48)
	{
		Test->TestTrue(TEXT("Two springs give one heal per second"), Patient && Patient->GetHealth() == Run->Baseline + 12);
		Test->TestTrue(TEXT("Strike stone"), Combat->ScheduleImpact(1, Run->Site, 130, Step + 1));
		Next();
	}
	else if (Run->Phase == 6)
	{
		Run->bShook |= FMath::Abs(Rim->GetRelativeRotation().Pitch) > 1.;
		if (Age >= 26)
		{
			Test->TestTrue(TEXT("Spring recoils and settles"), Run->bShook && Site->NeedsRepair()
				&& FMath::Abs(Rim->GetRelativeRotation().Pitch) < .1);
			Run->Baseline = Patient ? Patient->GetHealth() : 0;
			Test->TestTrue(TEXT("Break basin"), Combat->ScheduleImpact(1, Run->Site, 5000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmSpringView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveLifeSpring(this, MakeShared<FLifeSpringRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCarrierView, "GardenOfRealms.Art.CarrierViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FCarrierRun
{
	double Start = FPlatformTime::Seconds();
	uint32 Beast = 0;
	uint32 Shop = 0;
	uint32 Blocker = 0;
	int64 Since = 0;
	int64 Last = -1;
	int32 Phase = 0;
	FString Prefix;
	TWeakObjectPtr<ARealmBuilding> Original;
	bool bRaised = false;
	bool bWind = false;
	bool bHit = false;
	bool bLoose = false;
	bool bFallen = false;
	double Paused = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveCarrier, FAutomationTestBase*, Test, TSharedPtr<FCarrierRun>, Run);

bool FObserveCarrier::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 90.)
	{
		Test->AddError(FString::Printf(TEXT("Carrier timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Lines || !Lines->Civilization.IsValid())
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto& Camps = Lines->Civilization->Workshops;
	const auto Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	const FVector Center(-100,-11400,0);
	const FIntPoint Target(0,-53);
	const int32 Widths[] = {180,100,45};
	if (!Run->Beast)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Carrier catalog"), Data))
		{
			return true;
		}
		FParse::Value(FCommandLine::Get(), TEXT("RealmCarrierFrames="), Run->Prefix);
		auto* Shop = World->SpawnActor<ARealmBuilding>(Center - FVector(0,800,0), FRotator::ZeroRotator);
		auto* Beast = World->SpawnActor<ARealmUnit>(Center, FRotator::ZeroRotator);
		Run->Shop = Shop->Initialize(0, TEXT("EMR_B03"));
		Shop->SetMaxHealth(1100);
		Run->Original = Shop;
		Run->Beast = Beast->Initialize(0, TEXT("EMR_U09"));
		FRealmBlockout::Dress(Shop, Data);
		FRealmBlockout::Dress(Beast, Data);
		Camera->SetActorTickEnabled(false);
		Camera->FocusGround(Center);
		Run->Since = Step;
		return false;
	}
	if (Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const auto Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Carrier phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	auto* Beast = Registry->Find(Run->Beast);
	auto* Shop = Run->Original.Get();
	auto Part = [](AActor* Target, FName Tag)
	{
		auto Pieces = Target->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase == 0 || Run->Phase >= 13))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%saction-%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 17)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("WorkshopRemnant")))
			{
				continue;
			}
			++Count;
			const auto* Frame = Part(*It, TEXT("CampFrame"));
			const auto* Tie = Part(*It, TEXT("CampTieL"));
			Run->bLoose |= Tie && FMath::Abs(Tie->GetRelativeRotation().Pitch) > 25.;
			Run->bFallen |= Frame && Frame->GetRelativeScale3D().Z < .4 && !It->GetActorEnableCollision();
		}
		Test->TestTrue(TEXT("At most one fallen workshop"), Count <= 1);
		if (Age >= 44)
		{
			Test->TestTrue(TEXT("Ties released, frame folded and cleared"), Run->bLoose && Run->bFallen
				&& !Count && !Registry->Find(Run->Shop) && !Player->GetSelectedIds().Contains(Run->Shop));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestTrue(TEXT("Subjects survive"), Beast && Shop))
	{
		return true;
	}
	auto Visible = [](ARealmEntity* Actor)
	{
		auto Parts = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("CampDeck"));
		return Parts.Num() == 1 && !Actor->IsHidden() && CastChecked<UStaticMeshComponent>(Parts[0])->IsVisible();
	};
	if (!Test->TestTrue(TEXT("Exactly one visible deck"), Visible(Shop) != Visible(Beast)))
	{
		return true;
	}
	auto* Canvas = Part(Shop, TEXT("CampCanvas"));
	auto* Frame = Part(Shop, TEXT("CampFrame"));
	auto* Curtain = Part(Shop, TEXT("CampCurtain"));
	if (!Test->TestTrue(TEXT("Active workshop pieces"), Frame && Canvas && Curtain))
	{
		return true;
	}
	if (Run->Phase == 0)
	{
		Run->bRaised |= Frame->GetRelativeScale3D().Z < .8;
		if (Age < 36)
		{
			return false;
		}
		Test->TestTrue(TEXT("Raise frame over runners"), Run->bRaised && Frame->GetRelativeScale3D().Z > .99);
	}
	if (Run->Phase < 3 || (Run->Phase >= 10 && Run->Phase <= 12))
	{
		const int32 Width = Widths[Run->Phase < 3 ? Run->Phase : Run->Phase - 10];
		Camera->SetViewWidth(Width);
		if (Age < 14)
		{
			return false;
		}
		Test->TestTrue(TEXT("Carrier framing"), FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1));
		for (auto* Subject : {Beast, static_cast<ARealmEntity*>(Shop)})
		{
			FVector2D Pixel = FVector2D::ZeroVector;
			if (!Test->TestTrue(TEXT("Project subject"), Player->ProjectWorldLocationToScreen(Subject->GetActorLocation(), Pixel)))
			{
				return true;
			}
			Player->SelectScreen(Pixel, Pixel, false, false);
			Test->TestTrue(TEXT("Pick subject"), Player->GetSelectedIds().Contains(Subject->GetEntityId()));
		}
		Player->SelectScreen({-100,-100}, {-100,-100}, false, false);
		if (!Run->Prefix.IsEmpty())
		{
			FScreenshotRequest::RequestScreenshot(Run->Prefix + (Run->Phase < 3 ? TEXT("empty-") : TEXT("deployed-"))
				+ FString::FromInt(Width) + TEXT(".png"), false, false);
		}
		Next();
		if (Run->Phase == 13)
		{
			Camera->FocusGround(Shop->GetActorLocation());
			Test->TestTrue(TEXT("Workshop training"), Lines->Queue(0, Run->Shop, TEXT("EMR_U03")) != 0);
		}
		return false;
	}
	if (!Run->Prefix.IsEmpty() && Run->Phase < 13)
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%sclip-%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	const auto* Camp = Camps.Find(Run->Beast);
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	if (Run->Phase >= 13)
	{
		Run->bWind |= FMath::Abs(Canvas->GetRelativeRotation().Roll) > .25;
		Test->TestTrue(TEXT("Roof remains stretched"), Canvas->GetRelativeScale3D().Equals(FVector::OneVector));
	}
	switch (Run->Phase)
	{
	case 13:
		if (Age >= 9)
		{
			Run->Paused = Curtain->GetRelativeScale3D().Z;
			Test->TestTrue(TEXT("Partially raised"), Run->Paused > .1 && Run->Paused < .9 && Lines->SetPaused(0, Run->Shop, true));
			Next();
		}
		break;
	case 14:
		if (Age >= 15)
		{
			Test->TestTrue(TEXT("Pause holds roller"), FMath::IsNearlyEqual(Run->Paused, Curtain->GetRelativeScale3D().Z)
				&& Lines->SetPaused(0, Run->Shop, false));
			Next();
		}
		break;
	case 15:
		if (Age >= 24)
		{
			Test->TestTrue(TEXT("Wind and full opening"), Run->bWind && Curtain->GetRelativeScale3D().Z < .15);
			Test->TestTrue(TEXT("Hit workshop"), Combat && Combat->ScheduleImpact(1, Run->Shop, 180, World->GetGameState<ARealmGameState>()->Step() + 1));
			Next();
		}
		break;
	case 16:
		Run->bHit |= FMath::Abs(Frame->GetRelativeRotation().Pitch) > 1.;
		if (Age >= 22)
		{
			Test->TestTrue(TEXT("Workshop recoils and settles"), Run->bHit && Shop->NeedsRepair()
				&& FMath::Abs(Frame->GetRelativeRotation().Pitch) < .1);
			Test->TestTrue(TEXT("Destroy workshop"), Combat && Combat->ScheduleImpact(1, Run->Shop, 5000, World->GetGameState<ARealmGameState>()->Step() + 1));
			Next();
		}
		break;
	case 3:
		if (Age >= 20)
		{
			if (!Test->TestTrue(TEXT("Pack"), Camps.Pack(Run->Beast, Run->Shop)))
			{
				return true;
			}
			Next();
		}
		break;
	case 4:
	case 6:
		if (Camp && Camp->Phase == ERealmCampPhase::Travelling)
		{
			Test->TestTrue(TEXT("Loaded after pack or failed deployment"), Visible(Beast) && Age >= 120);
			Next();
		}
		else if (Run->Phase == 6 && Age >= 94 && !Run->Blocker)
		{
			TArray<FString> Errors;
			auto* Unit = World->SpawnActor<ARealmUnit>(FRealmPlacement::Center(Target), FRotator::ZeroRotator);
			Run->Blocker = Unit->Initialize(0, TEXT("EMR_U02"));
			FRealmBlockout::Dress(Unit, URealmCatalogAsset::LoadValidated(Errors));
		}
		break;
	case 5:
	case 7:
		if (Age >= 25)
		{
			if (auto* Unit = Registry->Find(Run->Blocker))
			{
				Unit->Destroy();
			}
			if (!Test->TestTrue(TEXT("Deploy at visible site"), Camps.Deploy(Run->Beast, Target)))
			{
				return true;
			}
			Next();
		}
		break;
	case 8:
		if (!Camp)
		{
			Test->TestTrue(TEXT("Recovered workshop"), Age >= 120 && Visible(Shop) && Registry->Find(Run->Shop) == Shop
				&& Shop->GetActorLocation().Equals(FRealmPlacement::FootprintCenter(Target, {4,3})));
			Next();
		}
		break;
	case 9:
		if (Age >= 24)
		{
			Next();
		}
		break;
	}
	return false;
}

bool FRealmCarrierView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveCarrier(this, MakeShared<FCarrierRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFactoryView, "GardenOfRealms.Art.FactoryViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FFactoryRun
{
	double Start = FPlatformTime::Seconds();
	uint32 Factory = 0;
	uint32 Station = 0;
	uint32 Blocker = 0;
	uint32 Worker = 0;
	int64 Since = 0;
	int64 Last = -1;
	int32 Phase = 0;
	int32 Work = 0;
	FString Prefix;

	FFactoryRun()
	{
		FParse::Value(FCommandLine::Get(), TEXT("RealmFactoryFrames="), Prefix);
	}
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveFactory, FAutomationTestBase*, Test, TSharedPtr<FFactoryRun>, Run);

bool FObserveFactory::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 105.)
	{
		Test->AddError(FString::Printf(TEXT("Factory timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Harvest || !Lines || !Lines->Civilization.IsValid() || Harvest->GetWorkers(0).IsEmpty())
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto& Grid = Lines->Civilization->Power;
	const auto Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	const FVector Center(0,-11500,0);
	const int32 Widths[] = {180, 100, 45};
	if (!Run->Factory)
	{
		TArray<FString> Errors;
		const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Factory catalog"), Catalog))
		{
			return true;
		}
		// Stage existing pieces in clear space. Only pre-roll the age prerequisite.
		auto Site = [&](FName Type, FVector Offset)
		{
			auto* Building = World->SpawnActor<ARealmBuilding>(Center + Offset, FRotator::ZeroRotator);
			const uint32 Id = Building->Initialize(0, Type);
			FRealmBlockout::Dress(Building, Catalog);
			return Id;
		};
		Run->Factory = Site(TEXT("FED_B07"), FVector::ZeroVector);
		Run->Station = Site(TEXT("FED_B04"), {1550,1450,0});
		const uint32 Lab = Site(TEXT("FED_B06"), {-1900,1650,0});
		Lines->Queue(0, Lab, TEXT("Age2"));
		for (int32 I = 0; I < 1200; ++I)
		{
			Lines->AdvanceOneStep();
		}
		if (!Test->TestEqual(TEXT("Factory age"), Lines->Age(0), 2))
		{
			return true;
		}
		Run->Worker = Harvest->GetWorkers(0)[0];
		Registry->Find(Run->Worker)->SetActorLocation(Center + FVector(0,-1150,0));
		const auto* Definition = Catalog->GetCatalog().FindBuilding(TEXT("FED_B07"));
		const auto Exit = FRealmPlacement::ExitPoint(*Definition, Center, true);
		auto* Obstacle = World->SpawnActor<ARealmUnit>(Exit, FRotator::ZeroRotator);
		Run->Blocker = Obstacle->Initialize(0, TEXT("FED_U09"));
		FRealmBlockout::Dress(Obstacle, Catalog);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(Widths[0]);
		Camera->FocusGround(Center);
		Run->Since = Step;
		return false;
	}
	if (Run->Last == Step)
	{
		return false;
	}
	Run->Last = Step;
	const auto Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Factory phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	auto* Plant = Registry->Find(Run->Factory);
	if (!Test->TestNotNull(TEXT("Live plant"), Plant))
	{
		return true;
	}
	if (Run->Phase < 3 || (Run->Phase >= 12 && Run->Phase < 15))
	{
		if (Age < 12)
		{
			Camera->SetViewWidth(Widths[Run->Phase % 3]);
			return false;
		}
		const int32 Width = Widths[Run->Phase % 3];
		Test->TestTrue(TEXT("Requested framing"), FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width * 50., .1));
		for (uint32 Id : {Run->Worker, Run->Factory})
		{
			auto* Actor = Registry->Find(Id);
			FVector2D Pixel = FVector2D::ZeroVector;
			if (!Test->TestTrue(TEXT("Project art subjects"), Actor && Player->ProjectWorldLocationToScreen(Actor->GetActorLocation(), Pixel)))
			{
				return true;
			}
			Player->SelectScreen(Pixel, Pixel, false, false);
			Test->TestTrue(TEXT("Pick subject at this zoom"), Player->GetSelectedIds().Contains(Id));
		}
		Player->SelectScreen(FVector2D(-100,-100), FVector2D(-100,-100), false, false);
		Test->TestEqual(TEXT("Unobstructed capture"), Player->GetSelectionCount(), 0);
		if (!Run->Prefix.IsEmpty())
		{
			FScreenshotRequest::RequestScreenshot(Run->Prefix + (Run->Phase < 3 ? TEXT("standard-") : TEXT("heavy-")) + FString::FromInt(Width) + TEXT(".png"), false, false);
		}
		Next();
		return false;
	}
	const auto& Jobs = Lines->GetJobs(Run->Factory);
	const auto Part = [Plant](FName Tag)
	{
		const auto Matches = Plant->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Matches.Num() == 1 && CastChecked<UStaticMeshComponent>(Matches[0])->IsVisible();
	};
	if (!Run->Prefix.IsEmpty())
	{
		const FString Name = FString::Printf(TEXT("%sclip-%d-%06lld.png"), *Run->Prefix, Run->Phase, Step);
		FScreenshotRequest::RequestScreenshot(Name, false, false);
	}
	switch (Run->Phase)
	{
	case 3:
		if (Age >= 15)
		{
			Test->TestTrue(TEXT("Power and queue"), Grid.Assign(Run->Station, Run->Factory)
				&& Lines->Queue(0, Run->Factory, TEXT("FED_U09")));
			Next();
		}
		break;
	case 4:
		if (Age >= 20 && !Jobs.IsEmpty())
		{
			Run->Work = Jobs[0].Steps;
			Test->TestTrue(TEXT("Initial powered line"), Part(TEXT("FactoryRelay")) && Part(TEXT("FactoryLight"))
				&& Grid.Switch(Run->Factory));
			Next();
		}
		break;
	case 5:
		if (Grid.Switching(Run->Factory) > 0)
		{
			Test->TestTrue(TEXT("Switch preserves order"), !Jobs.IsEmpty() && Jobs[0].Steps == Run->Work);
		}
		else
		{
			Test->TestTrue(TEXT("Heavy line locked"), Part(TEXT("FactoryHeavy")) && !Part(TEXT("FactoryLight")));
			Next();
		}
		break;
	case 6:
		if (Age >= 25 && !Jobs.IsEmpty())
		{
			Run->Work = Jobs[0].Steps;
			if (auto* Station = Registry->Find(Run->Station))
			{
				Station->Destroy();
			}
			Next();
		}
		break;
	case 7:
		if (Age >= 22 && !Jobs.IsEmpty())
		{
			Test->TestTrue(TEXT("Unpowered production continues"), !Part(TEXT("FactoryRelay"))
				&& Jobs[0].Steps > Run->Work && !Part(TEXT("FactoryGate")));
			Next();
		}
		break;
	case 8:
		if (Part(TEXT("FactoryDrone")))
		{
			Next();
		}
		break;
	case 9:
		if (Part(TEXT("FactoryGate")))
		{
			Test->TestTrue(TEXT("Blocked after completion"), !Jobs.IsEmpty() && Jobs[0].Steps == Jobs[0].Duration);
			Next();
		}
		break;
	case 10:
		if (Age >= 32)
		{
			Test->TestTrue(TEXT("Waiting at hatch"), Part(TEXT("FactoryDrone")) && Part(TEXT("FactoryGate")));
			if (auto* Blocker = Registry->Find(Run->Blocker))
			{
				Blocker->Destroy();
			}
			Next();
		}
		break;
	case 11:
		if (Age >= 35)
		{
			int32 Drones = 0;
			for (uint32 Id : Registry->OwnedIds(0))
			{
				Drones += Registry->Find(Id)->GetDefinitionId() == TEXT("FED_U09");
			}
			Test->TestTrue(TEXT("Single deployment after clearance"), Drones == 1 && Jobs.IsEmpty()
				&& !Part(TEXT("FactoryGate")) && !Part(TEXT("FactoryDrone")));
			Next();
		}
		break;
	case 15:
		if (Age >= 15)
		{
			Test->TestTrue(TEXT("Reverse switch without boost"), !Part(TEXT("FactoryRelay"))
				&& Part(TEXT("FactoryHeavy")) && Grid.Switch(Run->Factory));
			Next();
		}
		break;
	case 16:
		if (Age >= 120)
		{
			Test->TestTrue(TEXT("Return to narrow clamps"), !Part(TEXT("FactoryHeavy"))
				&& Part(TEXT("FactoryLight")) && !Grid.Switching(Run->Factory));
			Next();
			return true;
		}
		break;
	}
	return false;
}

bool FRealmFactoryView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveFactory(this, MakeShared<FFactoryRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCollectorView, "GardenOfRealms.Art.CollectorViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAerieView, "GardenOfRealms.Art.AerieViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FAerieRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[2] = {};
	bool bMoving[2] = {};
	bool bStruck[2] = {};
	bool bStorm = false;
	bool bFlame = false;
	bool bRecoil[2] = {};
	bool bFell[2] = {};
	uint32 Air = 0;
	uint32 Ground = 0;
	uint32 Outside = 0;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveAerie, FAutomationTestBase*, Test, TSharedPtr<FAerieRun>, Run);

bool FObserveAerie::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Aerie timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,1200.);
	if (!Run->Ids[0])
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Spawn = Center + FVector(I ? 545. : -545.,-1100.,0.);
			auto* Unit = World->SpawnActor<ARealmUnit>(Spawn, FRotator::ZeroRotator);
			const FName Type = I ? TEXT("ARC_U11") : TEXT("ARC_U10");
			Run->Ids[I] = Unit->Initialize(0, Type);
			Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
			FRealmBlockout::Dress(Unit, Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmAerieFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center - FVector(0.,1100.,0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Aerie phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("AerieRemnant")))
			{
				continue;
			}
			++Count;
			Test->TestFalse(TEXT("Nonblocking remains"), It->GetActorEnableCollision());
			auto* Body = Part(*It,TEXT("AerieBody"));
			auto* Tip = Part(*It,TEXT("AerieTipR"));
			if (Body && Tip && Body->GetComponentLocation().Z < 820. && Tip->GetRelativeRotation().Roll > 75.)
			{
				Run->bFell[Part(*It,TEXT("AerieNeck")) ? 1 : 0] = true;
			}
		}
		if (Age >= 37)
		{
			Test->TestTrue(TEXT("Both curl and fall, remains clear"), Run->bFell[0] && Run->bFell[1] && !Count);
			for (uint32 Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Removed and deselected"), !Registry->Find(Id) && !Player->GetSelectedIds().Contains(Id));
			}
			Run->Timing.Report(Test,TEXT("ARC_U10-U11"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	ARealmUnit* Pair[] = {Cast<ARealmUnit>(Registry->Find(Run->Ids[0])),Cast<ARealmUnit>(Registry->Find(Run->Ids[1]))};
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Flyer = Pair[I];
		if (!Test->TestNotNull(TEXT("Live flyer"), Flyer))
		{
			return true;
		}
		auto* Wing = Part(Flyer,TEXT("AerieWingR"));
		auto* Tip = Part(Flyer,TEXT("AerieTipR"));
		auto* Body = Part(Flyer,TEXT("AerieBody"));
		if (!Test->TestTrue(TEXT("Wingtip pinned to wrist"), Wing && Tip && Body
			&& Wing->GetSocketLocation(TEXT("Wrist")).Equals(Tip->GetComponentLocation(),.2)))
		{
			return true;
		}
		if (Run->Phase == 1)
		{
			Run->bMoving[I] |= FMath::Abs(Wing->GetRelativeRotation().Roll) > 21.
				&& FMath::Abs(Tip->GetRelativeRotation().Roll) > 3.;
		}
		if (Run->Phase == 8)
		{
			Run->bRecoil[I] |= Body->GetRelativeRotation().Roll < -6.;
		}
	}
	const FVector Here = Pair[0]->GetActorLocation();
	const FVector There = Pair[1]->GetActorLocation();
	Camera->FocusGround((Here + There) * .5 + FVector(855.,0.,0.));
	auto Pick = [&](int32 I)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Pair[I]->GetActorLocation(),Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Ids[I]);
	};
	if (!Run->Phase && Age >= 30)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Goal(Center.X + (I ? 545. : -545.),Center.Y,0.);
			Test->TestTrue(TEXT("Fly"),Pick(I) && Player->Issue(ERealmOrderKind::Move,Goal,0,false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1 && Age >= 53)
	{
		Test->TestTrue(TEXT("Independent wing beats while flying"),Run->bMoving[0] && Run->bMoving[1]
			&& FMath::Abs(Here.Y - Center.Y) < 100. && FMath::Abs(There.Y - Center.Y) < 100.
			&& FMath::Abs(Here.Z - 1200.) < 1. && FMath::Abs(There.Z - 1200.) < 1.);
		Next();
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Select separately at three widths"),Pick(1) && Pick(0)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width[Run->Phase-2] * 50.,.1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 16)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Victim = [&](FVector Location, FName Type)
		{
			auto* Target = World->SpawnActor<ARealmUnit>(Location,FRotator::ZeroRotator);
			const uint32 Id = Target->Initialize(1,Type);
			Target->SetMaxHealth(5000);
			FRealmBlockout::Dress(Target,Data);
			return Id;
		};
		Run->Air = Victim(Here + FVector(-370.,840.,0.),TEXT("FED_U09"));
		const FVector Base(There.X,There.Y,0.);
		Run->Ground = Victim(Base + FVector(1000.,0.,0.),TEXT("FED_U01"));
		Run->Outside = Victim(Base + FVector(0.,1001.,0.),TEXT("FED_U01"));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Skill;
		Skill.Kind = ERealmOrderKind::Ability;
		Skill.DefinitionId = TEXT("ARC_A11");
		Skill.Sequence = Router->LastConsumed(0) + 1;
		Skill.UnitIds = {Run->Ids[1]};
		Skill.Destination = Base + FVector(540.,0.,0.);
		Test->TestTrue(TEXT("Cast east"),Router->Submit(0,Skill) == ERealmOrderResult::Accepted);
		FRealmOrder Attack;
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.Sequence = Router->LastConsumed(0) + 1;
		Attack.UnitIds = {Run->Ids[0]};
		Attack.TargetEntityId = Run->Air;
		Test->TestTrue(TEXT("Intercept"),Router->Submit(0,Attack) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 6 || Run->Phase == 7)
	{
		auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Air));
		auto* Ground = Cast<ARealmUnit>(Registry->Find(Run->Ground));
		auto* Outside = Cast<ARealmUnit>(Registry->Find(Run->Outside));
		if (!Test->TestTrue(TEXT("Targets alive"), Air && Ground && Outside))
		{
			return true;
		}
		const auto* Feet = Part(Pair[0],TEXT("AerieTalons"));
		const auto* Neck = Part(Pair[1],TEXT("AerieNeck"));
		auto Trails = [](AActor* Actor)
		{
			int32 Count = 0;
			for (auto* Trail : Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(),TEXT("AerieTrail")))
			{
				Count += CastChecked<UStaticMeshComponent>(Trail)->IsVisible() ? 1 : 0;
			}
			return Count;
		};
		Run->bStruck[0] |= Feet && Feet->GetRelativeRotation().Pitch > 30. && Trails(Pair[0]) == 2;
		Run->bStruck[1] |= Neck && Neck->GetRelativeRotation().Pitch < -25. && Trails(Pair[1]) == 5;
		Run->bStorm |= Air->AirSlowPercent() == 15 && Air->AirSlowSteps() > 0 && Air->GetHealth() < 5000;
		Run->bFlame |= Ground->GetHealth() <= 4880 && Outside->GetHealth() == 5000;
		if (Run->Phase == 6 && Age >= 26)
		{
			Test->TestTrue(TEXT("Gust and breath motions"),Run->bStruck[0] && Run->bStruck[1]);
			Test->TestTrue(TEXT("Gust slow and cone damage"),Run->bStorm && Run->bFlame);
			Test->TestTrue(TEXT("Breath clears and cooldown holds"),!Trails(Pair[1]) && !Combat->VisibleCastHeading(Run->Ids[1],0)
				&& Pair[1]->CombatSkillCooldown() > 0);
			Next();
		}
		else if (Run->Phase == 7 && Age >= 26)
		{
			Test->TestTrue(TEXT("Slow expires before next gust"),Air->AirSlowPercent() == 0 && Pair[0]->CombatSkillCooldown() > 0);
			Air->Destroy();
			Ground->Destroy();
			Outside->Destroy();
			for (auto Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Wound flyer"),Combat->ScheduleImpact(1,Id,50,Step+1));
			}
			Next();
		}
	}
	else if (Run->Phase == 8 && Age >= 22)
	{
		Test->TestTrue(TEXT("Both lose balance"),Run->bRecoil[0] && Run->bRecoil[1]);
		for (auto Id : Run->Ids)
		{
			Test->TestTrue(TEXT("Lethal hit"),Combat->ScheduleImpact(1,Id,550,Step+1));
		}
		Next();
	}
	return false;
}

bool FRealmAerieView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveAerie(this, MakeShared<FAerieRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldEliteView, "GardenOfRealms.Art.EmeraldEliteViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FEmeraldEliteRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[4] = {};
	uint32 Targets[4] = {};
	bool bMoved[4] = {};
	bool bStruck[4] = {};
	bool bHit[4] = {};
	bool bFell[4] = {};
	bool bCloaked = false;
	bool bRevealed = false;
	bool bEntangled = false;
	bool bStomped = false;
	bool bSheltered = false;
	bool bHealed = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveEmeraldElite, FAutomationTestBase*, Test, TSharedPtr<FEmeraldEliteRun>, Run);

bool FObserveEmeraldElite::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("EmeraldElite timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid() || !Player->GetProduction())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100., -11400., 0.);
	const FName Types[] = {TEXT("EMR_U12"), TEXT("EMR_U13"), TEXT("EMR_U14"), TEXT("EMR_U15")};
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Seat ? 5000 : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		if (Type == Types[0])
		{
			Player->GetProduction()->OnProduced.Broadcast(Unit);
		}
		return Id;
	};
	if (!Run->Ids[0])
	{
		for (int32 I = 0; I < 4; ++I)
		{
			Run->Ids[I] = Spawn(0, Types[I], Center + FVector((I - 1.5) * 640., -840., 0.));
		}
		Router->Civilization->AddWoodland(Center + FVector(-960., 0., 0.), FVector::ForwardVector);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmEmeraldEliteFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(56);
		Camera->FocusGround(Center + FVector(230., -840., 0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("EmeraldElite phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("EmeraldEliteRemnant")))
			{
				continue;
			}
			++Count;
			Test->TestFalse(TEXT("Nonblocking remnant"), It->GetActorEnableCollision());
			const auto* Body = Part(*It, TEXT("EliteBody"));
			for (int32 I = 0; I < 4; ++I)
			{
				if (Body && It->ActorHasTag(Types[I]) && Age >= 15 && Age <= 24)
				{
					Run->bFell[I] |= Body->GetRelativeLocation().Z < (I < 2 ? 72. : 158.)
						&& FMath::Abs(Body->GetRelativeRotation().Roll) > 12.;
				}
			}
		}
		if (Age >= 38)
		{
			Test->TestEqual(TEXT("Remnants cleared"), Count, 0);
			for (int32 I = 0; I < 4; ++I)
			{
				Test->TestTrue(Types[I].ToString() + TEXT(" death and cleanup"), Run->bFell[I]
					&& !Registry->Find(Run->Ids[I]) && !Player->GetSelectedIds().Contains(Run->Ids[I]));
			}
			Run->Timing.Report(Test, TEXT("EMR_U12-U15"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	ARealmUnit* Units[4];
	for (int32 I = 0; I < 4; ++I)
	{
		Units[I] = Cast<ARealmUnit>(Registry->Find(Run->Ids[I]));
		if (!Test->TestNotNull(Types[I].ToString(), Units[I]))
		{
			return true;
		}
		auto* Body = Part(Units[I], TEXT("EliteBody"));
		if (!Test->TestNotNull(TEXT("Articulated body"), Body))
		{
			return true;
		}
		if (Run->Phase == 1)
		{
			const auto* Foot = Part(Units[I], I < 2 ? TEXT("EliteBootL") : I == 2 ? TEXT("EliteForeFootL") : TEXT("EliteRootL"));
			Run->bMoved[I] |= Foot && Foot->Bounds.Origin.Z - Foot->Bounds.BoxExtent.Z > 9.;
		}
		const auto* Contact = World->GetSubsystem<URealmFogOfWarSubsystem>()->Contacts(0).Find(Run->Ids[I]);
		if (!I && Run->Phase == 5)
		{
			Run->bCloaked |= Contact && Contact->bConcealed && Body->GetRelativeLocation().Z < 97.;
		}
		if (Run->Phase == 6)
		{
			const auto* Target = Cast<ARealmUnit>(Registry->Find(Run->Targets[I]));
			if (!Target)
			{
				Test->AddError(TEXT("Missing elite target"));
				return true;
			}
			if (I != 2)
			{
				const auto* Payload = Part(Units[I], !I ? TEXT("EliteArrow") : I == 1 ? TEXT("ElitePod") : TEXT("EliteSeed"));
				Run->bStruck[I] |= Payload && Payload->IsVisible()
					&& FVector::Dist2D(Payload->GetComponentLocation(), Units[I]->GetActorLocation()) > 365.;
			}
			if (!I)
			{
				const auto* Cape = Part(Units[I], TEXT("EliteCapeL"));
				Run->bRevealed |= Contact && !Contact->bConcealed && Cape && FMath::Abs(Cape->GetRelativeRotation().Yaw) > 22.;
			}
			else if (I == 1)
			{
				const auto* Vine = Part(Units[I], TEXT("EliteVineL"));
				Run->bEntangled |= Vine && Vine->GetRelativeScale3D().Z > 1.3
					&& (Router->Civilization->Abilities.FieldEffects(*Target) & FRealmAbilityResolver::Vines);
			}
			else if (I == 2)
			{
				const auto* Head = Part(Units[I], TEXT("EliteHead"));
				const auto* Foot = Part(Units[I], TEXT("EliteForeFootL"));
				Run->bStruck[I] |= Head && Head->GetRelativeRotation().Pitch > 15.;
				Run->bStomped |= Foot && Foot->GetSocketLocation(TEXT("Paw")).Z > 51.
					&& Target->StunSteps() > 0 && Target->GetHealth() <= 4890;
			}
			else
			{
				const auto* Branch = Part(Units[I], TEXT("EliteBoughL"));
				Run->bSheltered |= Branch && FMath::Abs(Branch->GetRelativeRotation().Roll) > 25.
					&& Router->Civilization->Abilities.FieldSteps(Run->Ids[I]) > 0;
			}
		}
		if (Run->Phase == 7)
		{
			Run->bHit[I] |= FMath::Abs(Body->GetRelativeRotation().Roll) > 9.;
			if (I == 2 && Age > 24)
			{
				Run->bHealed |= Units[I]->GetHealth() == 1344;
			}
		}
	}
	Camera->FocusGround(FVector(Center.X + (Run->Phase == 2 ? 368. : 230.),
		Units[1]->GetActorLocation().Y + (Run->Phase == 6 ? 240. : 0.), 0.));
	auto Pick = [&](int32 I)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Units[I]->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Ids[I]);
	};
	if (Run->Phase == 0 && Age >= 20)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector Goal = Center + FVector((I - 1.5) * 640., 0., 0.);
			Test->TestTrue(TEXT("Move selected elite"), Pick(I)
				&& Player->Issue(ERealmOrderKind::Move, Goal, 0, false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1 && Age >= 62)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" running stance"), Run->bMoved[I]
				&& FMath::Abs(Units[I]->GetActorLocation().Y - Center.Y) < 105.);
		}
		Camera->SetViewWidth(45);
		Next();
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 18)
	{
		const int32 Width[] = {45, 100, 180};
		Test->TestTrue(TEXT("Separate picks at three zoom levels"), Pick(0) && Pick(1) && Pick(2) && Pick(3)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 56);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 20)
	{
		Test->TestTrue(TEXT("Still in woodland, cloak folds cape and lowers stance"), Run->bCloaked);
		const FName Skills[] = {NAME_None, TEXT("EMR_A13"), TEXT("EMR_A14"), TEXT("EMR_A15")};
		for (int32 I = 0; I < 4; ++I)
		{
			FVector Point = Units[I]->GetActorLocation();
			Point.Y += 510.;
			Run->Targets[I] = Spawn(1, TEXT("FED_U01"), Point);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		for (int32 I = 1; I < 4; ++I)
		{
			FRealmOrder Skill;
			Skill.Kind = ERealmOrderKind::Ability;
			Skill.Sequence = Router->LastConsumed(0) + 1;
			Skill.UnitIds = {Run->Ids[I]};
			Skill.DefinitionId = Skills[I];
			Test->TestTrue(Skill.DefinitionId.ToString(), Router->Submit(0, Skill) == ERealmOrderResult::Accepted);
		}
		Test->TestTrue(TEXT("Stomp witnessed"), Combat->VisibleCastHeading(Run->Ids[2], 0) != 0);
		Next();
	}
	else if (Run->Phase == 6 && Age >= 51)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			auto* Target = Cast<ARealmUnit>(Registry->Find(Run->Targets[I]));
			if (!Test->TestNotNull(TEXT("Target survives"), Target))
			{
				return true;
			}
			Test->AddInfo(FString::Printf(TEXT("Elite target %d HP %d"), I, Target->GetHealth()));
			Test->TestTrue(Types[I].ToString() + TEXT(" attack"), Run->bStruck[I]
				&& Target->GetHealth() < (I == 2 ? 4870 : 5000));
			Target->Destroy();
			Test->TestTrue(TEXT("Nonlethal hit"), Combat->ScheduleImpact(1, Run->Ids[I], 20, Step + 1));
		}
		Test->TestTrue(TEXT("Shot breaks cloak"), Run->bRevealed);
		Test->TestTrue(TEXT("Extended vines while enemy slowed"), Run->bEntangled);
		Test->TestTrue(TEXT("Raised feet during stun"), Run->bStomped);
		Test->TestTrue(TEXT("Open canopy during shelter"), Run->bSheltered);
		Next();
	}
	else if (Run->Phase == 7 && Age >= 176)
	{
		Test->TestTrue(TEXT("Mammoth healed by shelter"), Run->bHealed);
		const auto* Vine = Part(Units[1], TEXT("EliteVineL"));
		const auto* Branch = Part(Units[3], TEXT("EliteBoughL"));
		Test->TestTrue(TEXT("Vines and shelter expired"), Vine && Branch
			&& !Router->Civilization->Abilities.FieldSteps(Run->Ids[1])
			&& !Router->Civilization->Abilities.FieldSteps(Run->Ids[3])
			&& Vine->GetRelativeScale3D().Z < 1.1
			&& FMath::Abs(Branch->GetRelativeRotation().Roll) < 10.);
		for (int32 I = 0; I < 4; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" recoils"), Run->bHit[I]);
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1, Run->Ids[I], 10000, Step + 1));
		}
		Next();
	}
	return false;
}

bool FRealmEmeraldEliteView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveEmeraldElite(this, MakeShared<FEmeraldEliteRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldMountView, "GardenOfRealms.Art.EmeraldMountViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FEmeraldMountRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[3] = {};
	uint32 Targets[3] = {};
	bool bMoved[3] = {};
	bool bStruck[3] = {};
	bool bHit[3] = {};
	bool bFell[3] = {};
	bool bRushed = false;
	bool bBanked = false;
	bool bShieldHit = false;
	bool bFirstStrike = false;
	bool bLifted = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveEmeraldMount, FAutomationTestBase*, Test, TSharedPtr<FEmeraldMountRun>, Run);

bool FObserveEmeraldMount::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("EmeraldMount timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	const FName Types[] = {TEXT("EMR_U07"), TEXT("EMR_U10"), TEXT("EMR_U11")};
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Unit = World->SpawnActor<ARealmUnit>(Point,FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Seat ? 5000 : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		return Id;
	};
	if (!Run->Ids[0])
	{
		for (int32 I = 0; I < 3; ++I)
		{
			Run->Ids[I] = Spawn(0,Types[I],Center + FVector((I - 1) * 830., -840., I ? 1200. : 0.));
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmEmeraldMountFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(62);
		Camera->FocusGround(Center + FVector(415., -840., 0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("EmeraldMount phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("EmeraldMountRemnant")))
			{
				continue;
			}
			++Count;
			Test->TestFalse(TEXT("Nonblocking remnant"), It->GetActorEnableCollision());
			const auto* Body = Part(*It, TEXT("MountBody"));
			const int32 Index = It->ActorHasTag(Types[0]) ? 0 : It->ActorHasTag(Types[1]) ? 1 : 2;
			if (Body && Age >= 13 && Age <= 22)
			{
				const auto* Joint = Part(*It, Index ? TEXT("MountFanL") : TEXT("MountForeL"));
				Run->bFell[Index] |= Joint && (Index
					? Body->GetRelativeLocation().Z < -200. && Joint->GetRelativeRotation().Roll > 50.
					: Body->GetRelativeLocation().Z < 80. && Joint->GetRelativeRotation().Pitch > 60.);
			}
		}
		if (Age >= 38)
		{
			Test->TestEqual(TEXT("Remnants cleared"), Count, 0);
			for (int32 I = 0; I < 3; ++I)
			{
				Test->TestTrue(Types[I].ToString() + TEXT(" death and cleanup"), Run->bFell[I]
					&& !Registry->Find(Run->Ids[I]) && !Player->GetSelectedIds().Contains(Run->Ids[I]));
			}
			Run->Timing.Report(Test,TEXT("EMR_U07-U10-U11"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	ARealmUnit* Units[3];
	for (int32 I = 0; I < 3; ++I)
	{
		Units[I] = Cast<ARealmUnit>(Registry->Find(Run->Ids[I]));
		if (!Test->TestNotNull(Types[I].ToString(),Units[I]))
		{
			return true;
		}
		auto* Body = Part(Units[I],TEXT("MountBody"));
		if (!Test->TestNotNull(TEXT("Articulated body"), Body))
		{
			return true;
		}
		const auto* Rider = Part(Units[I], TEXT("MountRider"));
		if (Run->Phase == 1)
		{
			const auto* Foot = Part(Units[I], TEXT("MountForeLHoof"));
			const auto* Wing = Part(Units[I], TEXT("MountWingL"));
			Run->bMoved[I] |= I ? Wing && FMath::Abs(Wing->GetRelativeRotation().Roll) > 14.
				&& Body->GetRelativeRotation().Pitch < -4. : Foot && Foot->GetRelativeLocation().Z > 40.;
		}
		if (Run->Phase == 6)
		{
			const auto* Shaft = Part(Units[I], TEXT("MountSpear"));
			Run->bStruck[I] |= I == 2 ? Body->GetRelativeLocation().Z < -150. && Body->GetRelativeRotation().Pitch < -25.
				: Shaft && Shaft->IsVisible() && Shaft->GetRelativeLocation().Size() > 210.;
			if (I == 0)
			{
				Run->bRushed |= Rider && Rider->GetRelativeRotation().Pitch < -15. && Units[I]->RushSteps() > 0;
				const auto* Victim = Cast<ARealmUnit>(Registry->Find(Run->Targets[0]));
				Run->bFirstStrike |= Victim && Victim->GetHealth() == 4941 && !Units[I]->RushArmed();
			}
			if (I == 1)
			{
				Run->bBanked |= Rider && Rider->GetRelativeRotation().Roll < -10.
					&& Body->GetRelativeRotation().Roll > 18. && Units[I]->GetShield() == 100;
			}
			if (I == 2 && Age >= 20)
			{
				Run->bLifted |= Body->GetRelativeLocation().Z > 60. && Units[I]->GetActorLocation().Z == 1200.;
			}
		}
		if (Run->Phase == 7)
		{
			if (I == 1)
			{
				Run->bShieldHit |= Units[I]->GetShield() == 80 && Units[I]->GetHealth() == 331;
			}
			Run->bHit[I] |= Rider ? Rider->GetRelativeRotation().Pitch > 5. : Body->GetRelativeRotation().Roll > 10.;
		}
	}
	Camera->FocusGround(FVector(Center.X + 415., Units[1]->GetActorLocation().Y + (Run->Phase == 6 ? 240. : 0.), 0.));
	auto Pick = [&](int32 I)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Units[I]->GetActorLocation(),Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Ids[I]);
	};
	if (Run->Phase == 0 && Age >= 20)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector Goal = Center + FVector((I - 1) * 830., 0., 0.);
			Test->TestTrue(TEXT("Move selected mount"), Pick(I)
				&& Player->Issue(ERealmOrderKind::Move,Goal,0,false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1 && Age >= 52)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" running stance"), Run->bMoved[I]
				&& FMath::Abs(Units[I]->GetActorLocation().Y - Center.Y) < 105.);
		}
		Camera->SetViewWidth(45);
		Next();
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 18)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Separate picks at three zoom levels"), Pick(0) && Pick(1) && Pick(2)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 62);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 20)
	{
		const FName Skills[] = {TEXT("EMR_A07"), TEXT("EMR_A10"), TEXT("EMR_A11")};
		for (int32 I = 0; I < 3; ++I)
		{
			const FName Type(I == 1 ? TEXT("FED_U09") : TEXT("FED_U01"));
			FVector Point = Units[I]->GetActorLocation();
			Point.Y += I == 2 ? 395. : 740.;
			Point.Z = I == 1 ? 1200. : 0.;
			Run->Targets[I] = Spawn(1, Type, Point);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		for (int32 I = 0; I < 3; ++I)
		{
			FRealmOrder Skill;
			Skill.Kind = ERealmOrderKind::Ability;
			Skill.Sequence = Router->LastConsumed(0) + 1;
			Skill.UnitIds = {Run->Ids[I]};
			Skill.DefinitionId = Skills[I];
			Test->TestTrue(Skill.DefinitionId.ToString(), Router->Submit(0, Skill) == ERealmOrderResult::Accepted);
		}
		Test->TestTrue(TEXT("Visible radial dive cue"), Combat->VisibleCastHeading(Run->Ids[2], 0) != 0);
		Next();
	}
	else if (Run->Phase == 6 && Age >= 41)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			auto* Target = Cast<ARealmUnit>(Registry->Find(Run->Targets[I]));
			if (!Test->TestNotNull(TEXT("Target survives"), Target))
			{
				return true;
			}
			Test->AddInfo(FString::Printf(TEXT("Mount target %d HP %d"), I, Target->GetHealth()));
			Test->TestTrue(Types[I].ToString() + TEXT(" attack"), Run->bStruck[I]
				&& Target->GetHealth() < (I == 2 ? 4870 : 5000));
			Target->Destroy();
			Test->TestTrue(TEXT("Nonlethal hit"), Combat->ScheduleImpact(1, Run->Ids[I], 20, Step + 1));
		}
		Test->TestTrue(TEXT("First strike consumed but rush persists"), Run->bRushed && Run->bFirstStrike
			&& Units[0]->RushSteps() > 0 && !Units[0]->RushArmed());
		Test->TestTrue(TEXT("Bank against rider, then level after dive"), Run->bBanked && Run->bLifted
			&& !Combat->VisibleCastHeading(Run->Ids[2], 0));
		Next();
	}
	else if (Run->Phase == 7 && Age >= 85)
	{
		Test->TestTrue(TEXT("Shield absorbs hit then expires, rush ends"), Run->bShieldHit && !Units[1]->GetShield()
			&& !Units[1]->MobileSteps() && !Units[0]->RushSteps());
		for (int32 I = 0; I < 3; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" recoils"), Run->bHit[I]);
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1, Run->Ids[I], 800, Step + 1));
		}
		Next();
	}
	return false;
}

bool FRealmEmeraldMountView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveEmeraldMount(this, MakeShared<FEmeraldMountRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightBoneView, "GardenOfRealms.Art.NightBoneViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FNightBoneRun
{
	FArtFrameSample Timing;
	FString Prefix;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int64 AttackAt = 0;
	int64 SlamAt = 0;
	int64 BreathAt = 0;
	int32 Phase = 0;
	uint32 Ids[2] = {};
	uint32 Targets[2] = {};
	uint32 Edge = 0;
	uint32 Outside = 0;
	uint32 Tip = 0;
	double RestZ[2] = {};
	double Speed[2] = {};
	double Reach[2] = {};
	double Recoil[2] = {};
	double Drop[2] = {};
	double Fold[2] = {};
	double GapMin = 180.;
	double GapMax = -180.;
	double WingMin = 180.;
	double WingMax = -180.;
	double RibsMin = 2.;
	double RibsMax = 0.;
	double TailWave = 0.;
	double Lead = 0.;
	double Trail = 0.;
	double Throw = 0.;
	double Snap = 0.;
	double Raised = 0.;
	double Ring = 0.;
	double Left = 0.;
	double Right = 0.;
	double Gape = 0.;
	int32 Pulses = 0;
	bool bShot[2] = {};
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveNightBone, FAutomationTestBase*, Test, TSharedPtr<FNightBoneRun>, Run);

bool FObserveNightBone::Update()
{
	using R = ERealmOrderResult;
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 100.)
	{
		Test->AddError(FString::Printf(TEXT("NightBone timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto& Abilities = Router->Civilization->Abilities;
	const FName Types[] = {TEXT("NGT_U14"), TEXT("NGT_U15")};
	const FVector Center(-100., -11400., 0.);
	// Offset the two lanes to account for the projection of the dragon's 12 metre altitude.
	const FVector End[] = {Center + FVector(320., -760., 0.), Center + FVector(-320., 360., 0.)};
	const FVector Height(0., 0., 1200.);
	const FVector Approach(1120., 0., 0.);
	const FVector Framing(250., 90., 0.);
	const FVector Tip = End[1] + FVector(0., 1400., 0.);
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point, int32 HP = 0)
	{
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(HP ? HP : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		return Unit;
	};
	if (!Run->Ids[0])
	{
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		for (int32 I = 0; I < 2; ++I)
		{
			Run->Ids[I] = Spawn(0, Types[I], End[I] - Approach + Height * I)->GetEntityId();
		}
		Fog->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmNightBoneFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center - Approach + Framing);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("NightBone phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 4))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Owner, FName Tag)
	{
		const auto Matches = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Matches.Num() == 1 ? Cast<UStaticMeshComponent>(Matches[0]) : nullptr;
	};
	if (Run->Phase == 10)
	{
		int32 Counts[2] = {};
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("NightBoneRemnant")))
			{
				continue;
			}
			const int32 I = It->ActorHasTag(Types[0]) ? 0 : 1;
			const auto* Body = Part(*It, TEXT("NightBoneBody"));
			const auto* Bone = Part(*It, I ? TEXT("NightBoneWingL") : TEXT("NightBoneSpine"));
			if (!Test->TestTrue(TEXT("Unique nonblocking remains"), ++Counts[I] == 1 && It->ActorHasTag(Types[I])
				&& Body && Bone && !It->GetActorEnableCollision() && !Body->CanEverAffectNavigation()
				&& Body->GetCollisionEnabled() == ECollisionEnabled::NoCollision))
			{
				return true;
			}
			if (I)
			{
				const auto* Back = Part(*It, TEXT("NightBoneFireBack"));
				const auto* Front = Part(*It, TEXT("NightBoneFireFront"));
				if (!Test->TestTrue(TEXT("Both chest lights extinguished"), Back && Front && !Back->IsVisible() && !Front->IsVisible()))
				{
					return true;
				}
			}
			Run->Drop[I] = FMath::Max(Run->Drop[I], Run->RestZ[I] - Body->GetComponentLocation().Z);
			const FRotator Rotation = Bone->GetRelativeRotation();
			Run->Fold[I] = FMath::Max(Run->Fold[I], I ? FMath::Abs(Rotation.Yaw) : -Rotation.Pitch);
		}
		int32 Lamps[2] = {};
		for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				if (It->DeathId == Run->Ids[I])
				{
					if (!Test->TestTrue(TEXT("Only the giant leaves a grounded lamp"), I == 0 && ++Lamps[I] == 1
						&& It->GetActorLocation().Equals(End[0], .5) && !It->IsHidden() && !Nav->GetLayer(It->GetEntityId())))
					{
						return true;
					}
				}
			}
		}
		if (Age >= 45)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				Test->AddInfo(FString::Printf(TEXT("NightBone %s drop %.1f fold %.1f remnants %d lamps %d"),
					*Types[I].ToString(), Run->Drop[I], Run->Fold[I], Counts[I], Lamps[I]));
				Test->TestTrue(Types[I].ToString() + TEXT(" collapses and clears selection"),
					Run->Drop[I] > (I ? 800. : 95.) && Run->Fold[I] > 35. && !Counts[I] && Lamps[I] == 1 - I
					&& !Registry->Find(Run->Ids[I]) && !Player->GetSelectedIds().Contains(Run->Ids[I]));
			}
			Run->Timing.Report(Test, TEXT("NGT_U14-U15"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	auto Find = [&](uint32 Id) { return Cast<ARealmUnit>(Registry->Find(Id)); };
	ARealmUnit* Units[] = {Find(Run->Ids[0]), Find(Run->Ids[1])};
	const UStaticMeshComponent* Bodies[2];
	const UStaticMeshComponent* Shots[2];
	for (int32 I = 0; I < 2; ++I)
	{
		if (!Test->TestTrue(TEXT("Ground and air keep their own altitude"), Units[I]
			&& FMath::IsNearlyEqual(Units[I]->GetActorLocation().Z, Height.Z * I, .1)))
		{
			return true;
		}
		Bodies[I] = Part(Units[I], TEXT("NightBoneBody"));
		Shots[I] = Part(Units[I], TEXT("NightBoneProjectile"));
		if (!Test->TestTrue(TEXT("Rig and ordinary projectile"), Bodies[I] && Shots[I]))
		{
			return true;
		}
	}
	const auto* Shoulder = Part(Units[0], TEXT("NightBoneShoulderL"));
	const auto* BootL = Part(Units[0], TEXT("NightBoneBootL"));
	const auto* BootR = Part(Units[0], TEXT("NightBoneBootR"));
	const auto* ArmL = Part(Units[0], TEXT("NightBoneArmL"));
	const auto* ArmR = Part(Units[0], TEXT("NightBoneArmR"));
	const auto* Bracer = Part(Units[0], TEXT("NightBoneBracerR"));
	const auto* Spine = Part(Units[0], TEXT("NightBoneSpine"));
	const auto* Stake = Part(Units[0], TEXT("NightBoneStake"));
	const auto* Wing = Part(Units[1], TEXT("NightBoneWingL"));
	const auto* Rib = Part(Units[1], TEXT("NightBoneRibFront"));
	const auto* Tail = Part(Units[1], TEXT("NightBoneTail"));
	const auto* TailTip = Part(Units[1], TEXT("NightBoneTailTip"));
	const auto* Head = Part(Units[1], TEXT("NightBoneHead"));
	const auto* Jaw = Part(Units[1], TEXT("NightBoneJaw"));
	if (!Test->TestTrue(TEXT("Shoulder, boots, arms, spike, spine, wing, ribs, tail, firing sockets"),
		Shoulder && BootL && BootR && ArmL && ArmR && Bracer && Spine && Stake && Wing && Rib && Tail && TailTip
		&& Head && Jaw && Bracer->DoesSocketExist(TEXT("Fist")) && Head->DoesSocketExist(TEXT("Mouth"))))
	{
		return true;
	}
	auto Pick = [&](int32 I, bool bExtend = false)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Units[I]->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, bExtend, false);
		return Player->GetSelectionCount() == (bExtend ? 2 : 1) && Player->GetSelectedIds().Contains(Units[I]->GetEntityId());
	};
	const FVector Mid = (Units[0]->GetActorLocation() + Units[1]->GetActorLocation()) * .5;
	// Include both rims of the full 14 m cone and its air target in the 45 m view.
	const double Pan = FMath::Clamp((Step - Run->SlamAt - 25.) / 18., 0., 1.);
	Camera->FocusGround(Mid + Framing + FVector(Run->SlamAt ? -242. * Pan : 0., 200., 0.));
	auto Bearing = [&](int32 I) { return Combat->VisibleCastHeading(Run->Ids[I], 0); };
	auto Effects = [&](int32 I)
	{
		return Units[I]->GetComponentsByTag(UStaticMeshComponent::StaticClass(), I ? TEXT("NightBoneBreath") : TEXT("NightBoneSlam"));
	};
	if (Run->Phase == 0)
	{
		const double Gap = Shoulder->GetRelativeRotation().Roll;
		const double Beat = Wing->GetRelativeRotation().Roll;
		const double Rise = Rib->GetRelativeScale3D().Z;
		Run->GapMin = FMath::Min(Run->GapMin, Gap);
		Run->GapMax = FMath::Max(Run->GapMax, Gap);
		Run->WingMin = FMath::Min(Run->WingMin, Beat);
		Run->WingMax = FMath::Max(Run->WingMax, Beat);
		Run->RibsMin = FMath::Min(Run->RibsMin, Rise);
		Run->RibsMax = FMath::Max(Run->RibsMax, Rise);
		if (Age >= 54)
		{
			Test->AddInfo(FString::Printf(TEXT("NightBone shoulder %.1f..%.1f wing %.1f..%.1f ribs %.3f..%.3f"),
				Run->GapMin, Run->GapMax, Run->WingMin, Run->WingMax, Run->RibsMin, Run->RibsMax));
			Test->TestTrue(TEXT("Shoulder plates open and close as wings beat and ribs expand"), Stake->IsVisible()
				&& Run->GapMax - Run->GapMin > 10. && Run->WingMax - Run->WingMin > 30. && Run->RibsMax - Run->RibsMin > .06);
			for (int32 I = 0; I < 2; ++I)
			{
				Run->RestZ[I] = Bodies[I]->GetComponentLocation().Z;
				Test->TestTrue(Types[I].ToString() + TEXT(" approach"), Pick(I)
					&& Player->Issue(ERealmOrderKind::Move, End[I], 0, false) == R::Accepted);
			}
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		const double Lead = BootL->GetComponentLocation().X - BootR->GetComponentLocation().X;
		Run->Lead = FMath::Max(Run->Lead, Lead);
		Run->Trail = FMath::Min(Run->Trail, Lead);
		Run->TailWave = FMath::Max(Run->TailWave, FMath::Abs(Tail->GetRelativeRotation().Yaw - TailTip->GetRelativeRotation().Yaw));
		if (Age >= 6 && Age <= 30)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				Run->Speed[I] = FVector::Dist2D(Units[I]->GetActorLocation(), End[I] - Approach) * 20. / Age;
			}
		}
		if (Age >= 68)
		{
			Test->AddInfo(FString::Printf(TEXT("NightBone boots %.1f..%.1f tail %.1f speed %.1f/%.1f cm/s"),
				Run->Trail, Run->Lead, Run->TailWave, Run->Speed[0], Run->Speed[1]));
			Test->TestTrue(TEXT("Alternate strides and articulated tail on independent paths"),
				Run->Trail < -20. && Run->Lead > 20. && Run->TailWave > 5.
				&& FMath::IsNearlyEqual(Run->Speed[0], 357., .1) && FMath::IsNearlyEqual(Run->Speed[1], 536., .1)
				&& Units[0]->GetActorLocation().Equals(End[0], .25) && Units[1]->GetActorLocation().Equals(End[1] + Height, .25));
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 20)
	{
		const int32 Widths[] = {45, 100, 180};
		Test->TestTrue(TEXT("Individually selectable at all zooms"), Pick(0) && Pick(1)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			// Unarmed contacts with extra health hold the two explicit attacks throughout both casts.
			Run->Targets[0] = Spawn(1, TEXT("FED_U01"), End[0] - FVector(0., 1000., 0.), 1200)->GetEntityId();
			Run->Targets[1] = Spawn(1, TEXT("FED_U09"), End[1] + Height + FVector(490., 1030., 0.), 1200)->GetEntityId();
			Fog->RefreshCurrent();
			for (int32 I = 0; I < 2; ++I)
			{
				if (!Test->TestTrue(TEXT("Attack order"), Pick(I)
					&& Player->Issue(ERealmOrderKind::Attack, FVector::ZeroVector, Run->Targets[I], false) == R::Accepted))
				{
					return true;
				}
			}
			Run->AttackAt = Step;
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			Run->bShot[I] |= Combat->RecentShots().ContainsByPredicate([&](const auto& Shot)
			{
				return Shot.Source == Run->Ids[I] && Shot.Target == Run->Targets[I];
			});
			if (Shots[I]->IsVisible())
			{
				const FVector Origin = I ? Head->GetSocketLocation(TEXT("Mouth")) : Bracer->GetSocketLocation(TEXT("Fist"));
				Run->Reach[I] = FMath::Max(Run->Reach[I], FVector::Dist(Origin, Shots[I]->GetComponentLocation()));
			}
		}
		Run->Throw = FMath::Max(Run->Throw, ArmR->GetRelativeRotation().Pitch);
		Run->Snap = FMath::Max(Run->Snap, -Jaw->GetRelativeRotation().Pitch);
		if (Age >= 24)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				const auto* Victim = Find(Run->Targets[I]);
				Test->AddInfo(FString::Printf(TEXT("NightBone %s attack %.1f launch %.1f hp %d"), *Types[I].ToString(),
					I ? Run->Snap : Run->Throw, Run->Reach[I], Victim ? Victim->GetHealth() : 0));
				Test->TestTrue(TEXT("One confirmed ground stake or aerial fireball"), Victim && Run->bShot[I]
					&& Run->Reach[I] > 180. && Run->Throw > 35. && Run->Snap > 12.
					&& Victim->GetHealth() == (I ? 1021 : 1073));
			}
			auto* Edge = Spawn(1, TEXT("FED_U01"), End[0] - FVector(0., 300., 0.));
			Run->Edge = Edge->GetEntityId();
			Run->Outside = Spawn(1, TEXT("FED_U01"), End[0] + FVector(0., 301., 0.))->GetEntityId();
			Fog->RefreshCurrent();
			if (!Test->TestTrue(TEXT("Reject targeted slam, accept self cast, reject repeat"), Pick(0)
				&& Player->UseAbility(TEXT("NGT_A14"), Run->Edge) != R::Accepted && !Bearing(0)
				&& Player->UseAbility(TEXT("NGT_A14")) == R::Accepted && Bearing(0) == 1
				&& Units[0]->CombatSkillCooldown() == 640 && Edge->StunSteps() == 30
				&& Player->UseAbility(TEXT("NGT_A14")) != R::Accepted))
			{
				return true;
			}
			Run->SlamAt = Step;
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		const auto* Edge = Find(Run->Edge);
		const auto* Outside = Find(Run->Outside);
		if (!Test->TestTrue(TEXT("Only the truck at three metres takes 85 and misses 30 steps"),
			Edge && Outside && Edge->GetHealth() == 255 && Edge->StunSteps() == FMath::Max<int64>(0, 30 - Age)
			&& Outside->GetHealth() == 340 && !Outside->StunSteps() && Units[0]->CombatSkillCooldown() == 640 - Age))
		{
			return true;
		}
		const double Lift = FMath::Min(ArmL->GetRelativeRotation().Pitch, ArmR->GetRelativeRotation().Pitch);
		if (!Stake->IsVisible())
		{
			Run->Raised = FMath::Max(Run->Raised, Lift);
		}
		for (auto* Component : Effects(0))
		{
			const auto* Spike = CastChecked<UStaticMeshComponent>(Component);
			if (Spike->IsVisible())
			{
				Run->Ring = FMath::Max(Run->Ring, FVector::Dist2D(End[0], Spike->GetComponentLocation()));
			}
		}
		if (Age >= 43)
		{
			Test->AddInfo(FString::Printf(TEXT("NightBone slam arms %.1f radius %.1f hp %d/%d stun %d"),
				Run->Raised, Run->Ring, Edge->GetHealth(), Outside->GetHealth(), Edge->StunSteps()));
			Test->TestTrue(TEXT("Raised fists, expanding ground spikes and stun expiry"),
				Run->Raised > 45. && Run->Ring > 175. && Run->Ring <= 300. && !Bearing(0) && !Edge->StunSteps());
			Run->Tip = Spawn(1, TEXT("FED_U01"), Tip)->GetEntityId();
			Fog->RefreshCurrent();
			const auto* Drone = Find(Run->Targets[1]);
			if (!Test->TestTrue(TEXT("Reject zero bearing, cast toward positive Y, reject redirect"),
				Drone && Drone->GetHealth() == 842 && Pick(1)
				&& Player->UseAbility(TEXT("NGT_A15"), 0, false, End[1]) != R::Accepted && !Bearing(1)
				&& Player->UseAbility(TEXT("NGT_A15"), 0, false, Tip) == R::Accepted && Bearing(1) == 9001
				&& Units[1]->CombatSkillCooldown() == 900
				&& Player->UseAbility(TEXT("NGT_A15"), 0, false, End[0]) != R::Accepted && Bearing(1) == 9001))
			{
				return true;
			}
			Run->BreathAt = Step;
			Next();
		}
	}
	else if (Run->Phase == 7 || Run->Phase == 8)
	{
		const int64 Elapsed = Step - Run->BreathAt;
		const int32 Ticks = FMath::Min<int64>(5, Elapsed / 20);
		const auto* Truck = Find(Run->Tip);
		const auto* Drone = Find(Run->Targets[1]);
		// Both attack orders stay locked. Only the drone takes ordinary fire in the cone.
		const int32 ShotsFired = 1 + int32((Step - Run->AttackAt - 1) / 52);
		TArray<FRealmAreaCue> Areas;
		Abilities.AppendCues(0, Areas);
		const auto* Ash = Areas.FindByPredicate([](const auto& Area) { return Area.Ability == TEXT("NGT_A15"); });
		const bool bCue = Ticks == 5 ? !Ash : Ash && Ash->Steps == 100 - Elapsed && Ash->Pulses == 5 - Ticks
			&& Ash->Radius == 1400 && Ash->Center.Equals(End[1], .1) && Ash->Forward.Equals(FVector::RightVector, .001)
			&& Ash->Outline(12, 24).Equals(Tip, .1);
		if (Ticks != Run->Pulses || !bCue || !Truck || Truck->GetHealth() != 155 - 20 * Ticks
			|| !Drone || Drone->GetHealth() != 1015 - 179 * ShotsFired)
		{
			Test->AddInfo(FString::Printf(TEXT("NightBone ash age %lld pulse %d truck %d drone %d shots %d cue %d"),
				Elapsed, Ticks, Truck ? Truck->GetHealth() : 0, Drone ? Drone->GetHealth() : 0, ShotsFired, bCue));
		}
		if (!Test->TestTrue(TEXT("Five ground-only pulses with a fixed tip, no extra air damage"),
			bCue && Ticks - Run->Pulses <= 1 && Truck && Truck->GetHealth() == 155 - 20 * Ticks
			&& Drone && Drone->GetHealth() == 1015 - 179 * ShotsFired
			&& Units[0]->CombatSkillCooldown() == 640 - (Step - Run->SlamAt) && Units[1]->CombatSkillCooldown() == 900 - Elapsed))
		{
			return true;
		}
		Run->Pulses = Ticks;
		bool bBurning = false;
		const FVector Mouth = Head->GetSocketLocation(TEXT("Mouth"));
		for (auto* Component : Effects(1))
		{
			const auto* Flame = CastChecked<UStaticMeshComponent>(Component);
			if (!Flame->IsVisible())
			{
				continue;
			}
			bBurning = true;
			const FVector Point = 2. * Flame->GetComponentLocation() - Mouth;
			const FVector Delta = Point - End[1];
			const double Angle = FMath::FindDeltaAngleDegrees(90., Delta.Rotation().Yaw);
			if (!Test->TestTrue(TEXT("Jaw-to-ground flame stays in the original cone"),
				FMath::Abs(Point.Z) < .5 && FMath::Abs(Angle) <= 45.1 && Delta.Size2D() <= 1400.1))
			{
				return true;
			}
			Run->Left = FMath::Min(Run->Left, Angle);
			Run->Right = FMath::Max(Run->Right, Angle);
			Run->Gape = FMath::Max(Run->Gape, -Jaw->GetRelativeRotation().Pitch);
		}
		if (Run->Phase == 7 && Elapsed >= 31)
		{
			Test->AddInfo(FString::Printf(TEXT("NightBone breath sweep %.1f..%.1f jaw %.1f truck %d drone %d"),
				Run->Left, Run->Right, Run->Gape, Truck->GetHealth(), Drone->GetHealth()));
			Test->TestTrue(TEXT("Mouth sweeps both sides and closes while ash remains"), Run->Left < -20.
				&& Run->Right > 20. && Run->Gape > 20. && !bBurning && !Bearing(1) && Ash);
			Next();
		}
		else if (Run->Phase == 8 && Elapsed >= 110)
		{
			Test->TestTrue(TEXT("Ash and breath cleared after five pulses"), Run->Pulses == 5 && !bBurning && !Ash);
			for (int32 I = 0; I < 2; ++I)
			{
				Test->TestTrue(TEXT("Stop both attacks before removing contacts"), Pick(I)
					&& Player->Issue(ERealmOrderKind::Stop, FVector::ZeroVector, 0, false) == R::Accepted);
				Test->TestTrue(TEXT("Nonlethal strike"), Combat->ScheduleImpact(1, Run->Ids[I], 40, Step + 1));
			}
			for (uint32 Id : {Run->Targets[0], Run->Targets[1], Run->Edge, Run->Outside, Run->Tip})
			{
				if (auto* Contact = Find(Id))
				{
					Contact->Destroy();
				}
			}
			Next();
		}
	}
	else if (Run->Phase == 9)
	{
		Run->Recoil[0] = FMath::Max(Run->Recoil[0], Spine->GetRelativeRotation().Pitch);
		Run->Recoil[1] = FMath::Max(Run->Recoil[1], Bodies[1]->GetRelativeRotation().Roll);
		if (Age >= 25)
		{
			Test->AddInfo(FString::Printf(TEXT("NightBone recoil %.1f/%.1f HP %d/%d"), Run->Recoil[0], Run->Recoil[1],
				Units[0]->GetHealth(), Units[1]->GetHealth()));
			Test->TestTrue(TEXT("Both react to one impact"), Run->Recoil[0] > 4. && Run->Recoil[1] > 4.
				&& Units[0]->GetHealth() == 1125 && Units[1]->GetHealth() == 2599);
			Test->TestTrue(TEXT("Select both before death"), Pick(0) && Pick(1, true));
			for (int32 I = 0; I < 2; ++I)
			{
				Test->TestTrue(TEXT("Lethal strike"), Combat->ScheduleImpact(1, Run->Ids[I], Units[I]->GetHealth(), Step + 1));
			}
			Next();
		}
	}
	return false;
}

bool FRealmNightBoneView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveNightBone(this, MakeShared<FNightBoneRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightVeilView, "GardenOfRealms.Art.NightVeilViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FNightVeilRun
{
	FArtFrameSample Timing;
	FString Prefix;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int64 CastAt = 0;
	int64 AmbushAt = 0;
	int32 Phase = 0;
	uint32 Ids[2] = {};
	uint32 Rifle = 0;
	uint32 Ambusher = 0;
	uint32 Truck = 0;
	double RestZ[2] = {};
	double Lead[2] = {};
	double Trail[2] = {};
	double Recoil[2] = {};
	double Drop[2] = {};
	double LastRoll = 0.;
	double Turning = 0.;
	double Reversed = 0.;
	double Resumed = 0.;
	double Bolt = 0.;
	double Knife = 0.;
	double Lean = 0.;
	FQuat Grip = FQuat::Identity;
	bool bHidden = false;
	bool bRevealed = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveNightVeil, FAutomationTestBase*, Test, TSharedPtr<FNightVeilRun>, Run);

bool FObserveNightVeil::Update()
{
	using R = ERealmOrderResult;
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 100.)
	{
		Test->AddError(FString::Printf(TEXT("NightVeil timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto& Abilities = Router->Civilization->Abilities;
	const FName Types[] = {TEXT("NGT_U12"), TEXT("NGT_U13")};
	const FVector Center(-100., -11400., 0.);
	const FVector End[] = {Center - FVector(0., 820., 0.), Center + FVector(0., 820., 0.)};
	const FVector Approach(1200., 0., 0.);
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point, int32 HP = 0)
	{
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(HP ? HP : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		return Unit;
	};
	if (!Run->Ids[0])
	{
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		for (int32 I = 0; I < 2; ++I)
		{
			Run->Ids[I] = Spawn(0, Types[I], End[I] - Approach)->GetEntityId();
		}
		Fog->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmNightVeilFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center - Approach);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("NightVeil phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 4))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Owner, FName Tag)
	{
		const auto Matches = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Matches.Num() == 1 ? Cast<UStaticMeshComponent>(Matches[0]) : nullptr;
	};
	if (Run->Phase == 12)
	{
		int32 Counts[2] = {};
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("NightVeilRemnant")))
			{
				continue;
			}
			const int32 I = It->ActorHasTag(Types[0]) ? 0 : 1;
			const auto* Body = Part(*It, TEXT("NightVeilBody"));
			if (!Test->TestTrue(TEXT("Unique nonblocking remains"), ++Counts[I] == 1 && It->ActorHasTag(Types[I])
				&& Body && !It->GetActorEnableCollision() && !Body->CanEverAffectNavigation()
				&& Body->GetCollisionEnabled() == ECollisionEnabled::NoCollision))
			{
				return true;
			}
			Run->Drop[I] = FMath::Max(Run->Drop[I], Run->RestZ[I] - Body->GetComponentLocation().Z);
		}
		if (Age >= 44)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				int32 Lamps = 0;
				for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
				{
					if (It->DeathId == Run->Ids[I])
					{
						++Lamps;
						Test->TestTrue(TEXT("Lamp stays at the fallen unit"), It->GetActorLocation().Equals(End[I], .5)
							&& !It->IsHidden() && !Nav->GetLayer(It->GetEntityId()));
					}
				}
				Test->AddInfo(FString::Printf(TEXT("NightVeil %s drop %.1f remnants %d lamps %d"),
					*Types[I].ToString(), Run->Drop[I], Counts[I], Lamps));
				Test->TestTrue(Types[I].ToString() + TEXT(" falls, clears selection and leaves one lamp"),
					Run->Drop[I] > 22. && !Counts[I] && Lamps == 1 && !Registry->Find(Run->Ids[I])
					&& !Player->GetSelectedIds().Contains(Run->Ids[I]));
			}
			Run->Timing.Report(Test, TEXT("NGT_U12-U13"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	auto Find = [&](uint32 Id) { return Cast<ARealmUnit>(Registry->Find(Id)); };
	ARealmUnit* Units[] = {Find(Run->Ids[0]), Find(Run->Ids[1])};
	const UStaticMeshComponent* Bodies[2];
	for (int32 I = 0; I < 2; ++I)
	{
		if (!Test->TestNotNull(TEXT("Living caster"), Units[I]))
		{
			return true;
		}
		Bodies[I] = Part(Units[I], TEXT("NightVeilBody"));
		const auto* Left = Part(Units[I], TEXT("NightVeilBootL"));
		const auto* Right = Part(Units[I], TEXT("NightVeilBootR"));
		if (!Test->TestTrue(TEXT("Body, boots and cloak halves"), Bodies[I] && Left && Right
			&& Part(Units[I], TEXT("NightVeilCloakL")) && Part(Units[I], TEXT("NightVeilCloakR"))))
		{
			return true;
		}
		if (Run->Phase == 1)
		{
			const double Lead = Left->GetComponentLocation().X - Right->GetComponentLocation().X;
			Run->Lead[I] = FMath::Max(Run->Lead[I], Lead);
			Run->Trail[I] = FMath::Min(Run->Trail[I], Lead);
		}
	}
	const auto* LeftBlade = Part(Units[0], TEXT("NightVeilBladeL"));
	const auto* RightBlade = Part(Units[0], TEXT("NightVeilBladeR"));
	const auto* Staff = Part(Units[1], TEXT("NightVeilStaff"));
	const auto* Window = Part(Units[1], TEXT("NightVeilWindow"));
	const auto* Bolt = Part(Units[1], TEXT("NightVeilProjectile"));
	if (!Test->TestTrue(TEXT("Both blades, staff, tracer and attached window"), LeftBlade && RightBlade && Staff
		&& Staff->DoesSocketExist(TEXT("StaffTip")) && Window && Window->GetAttachParent() == Staff && Bolt))
	{
		return true;
	}
	const double Roll = Window->GetRelativeRotation().Roll;
	const double Turn = FMath::FindDeltaAngleDegrees(Run->LastRoll, Roll);
	Run->LastRoll = Roll;
	const int64 Elapsed = Step - Run->CastAt;
	const bool bCovered = !LeftBlade->IsVisible() && !RightBlade->IsVisible();
	const bool bArmed = LeftBlade->IsVisible() && RightBlade->IsVisible();
	auto Pick = [&](ARealmUnit* Unit, bool bExtend = false)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, bExtend, false);
		return Player->GetSelectionCount() == (bExtend ? 2 : 1) && Player->GetSelectedIds().Contains(Unit->GetEntityId());
	};
	Camera->FocusGround((Units[0]->GetActorLocation() + Units[1]->GetActorLocation()) * .5);
	if (Run->Phase >= 5)
	{
		const int32 Left = Abilities.ReconSteps(Run->Ids[0]);
		const int32 Field = Abilities.FieldSteps(Run->Ids[1]);
		if (!Test->TestTrue(TEXT("Actual concealment and wither timers, sight and cooldowns"),
			Left == FMath::Max<int64>(0, 180 - Elapsed) && Field == FMath::Max<int64>(0, 160 - Elapsed)
			&& Abilities.ReconCooldown(Run->Ids[0]) == 700 - Elapsed && Units[1]->CombatSkillCooldown() == 700 - Elapsed
			&& Fog->CanObserve(0, Run->Ids[0]) && Fog->CanObserve(1, Run->Ids[0]) == (Left == 0)))
		{
			Test->AddInfo(FString::Printf(TEXT("NightVeil age %lld conceal %d field %d sight %d cooldowns %d/%d"),
				Elapsed, Left, Field, Fog->CanObserve(1, Run->Ids[0]), Abilities.ReconCooldown(Run->Ids[0]), Units[1]->CombatSkillCooldown()));
			return true;
		}
		if (Elapsed >= 12 && Elapsed < 178)
		{
			if (!Test->TestTrue(TEXT("The first assassin keeps both blades covered"), bCovered))
			{
				return true;
			}
			Run->bHidden = true;
		}
		if (Elapsed >= 12 && Elapsed < 156)
		{
			Run->Reversed += Turn;
		}
		if (Elapsed >= 167)
		{
			Run->Resumed += Turn;
		}
		if (Bolt->IsVisible())
		{
			Run->Bolt = FMath::Max(Run->Bolt, FVector::Dist(Staff->GetSocketLocation(TEXT("StaffTip")), Bolt->GetComponentLocation()));
		}
	}
	if (Run->Phase == 0)
	{
		if (!Run->RestZ[0])
		{
			Run->Grip = RightBlade->GetComponentQuat();
			for (int32 I = 0; I < 2; ++I)
			{
				Run->RestZ[I] = Bodies[I]->GetComponentLocation().Z;
			}
		}
		else
		{
			Run->Turning += Turn;
		}
		Run->Lean = FMath::Max(Run->Lean, FMath::RadiansToDegrees(Run->Grip.AngularDistance(RightBlade->GetComponentQuat())));
		if (Age >= 45)
		{
			Test->AddInfo(FString::Printf(TEXT("NightVeil idle blade %.1f window %.1f"), Run->Lean, Run->Turning));
			Test->TestTrue(TEXT("Ready blades and rotating openwork"), bArmed && Run->Lean > 1. && Run->Turning > 45.);
			for (int32 I = 0; I < 2; ++I)
			{
				Test->TestTrue(TEXT("Approach"), Pick(Units[I])
					&& Player->Issue(ERealmOrderKind::Move, End[I], 0, false) == R::Accepted);
			}
			Next();
		}
	}
	else if (Run->Phase == 1 && Age >= 68)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			Test->AddInfo(FString::Printf(TEXT("NightVeil %s boots %.1f..%.1f"), *Types[I].ToString(), Run->Trail[I], Run->Lead[I]));
			Test->TestTrue(TEXT("Alternate feet on approach"), Run->Trail[I] < -5. && Run->Lead[I] > 5.
				&& Units[I]->GetActorLocation().Equals(End[I], .25));
		}
		Next();
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45, 100, 180};
		Test->TestTrue(TEXT("Individually selectable at all zooms"), Pick(Units[0]) && Pick(Units[1])
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			// An unarmed air observer can see both assassins without triggering their ground weapons.
			Spawn(1, TEXT("FED_U09"), End[0] + FVector(-1100., -700., 1200.));
			// Keep a single rifleman alive across five staff shots.
			auto* Enemy = Spawn(1, TEXT("FED_U03"), End[1] + FVector(0., 700., 0.), 600);
			Run->Rifle = Enemy->GetEntityId();
			Fog->RefreshCurrent();
			Test->TestTrue(TEXT("Initially visible, reject targeted casts"), Fog->CanObserve(1, Run->Ids[0])
				&& Pick(Units[0]) && Player->UseAbility(TEXT("NGT_A12"), Run->Rifle) != R::Accepted
				&& !Abilities.ReconCooldown(Run->Ids[0]) && Pick(Units[1])
				&& Player->UseAbility(TEXT("NGT_A13"), Run->Rifle) != R::Accepted && !Units[1]->CombatSkillCooldown());
			if (!Test->TestTrue(TEXT("Self casts at full duration, no repeat"), Pick(Units[0])
				&& Player->UseAbility(TEXT("NGT_A12")) == R::Accepted && !Fog->CanObserve(1, Run->Ids[0])
				&& Abilities.ReconSteps(Run->Ids[0]) == 180 && Abilities.ReconCooldown(Run->Ids[0]) == 700
				&& Player->UseAbility(TEXT("NGT_A12")) != R::Accepted && Pick(Units[1])
				&& Player->UseAbility(TEXT("NGT_A13")) == R::Accepted && Abilities.FieldSteps(Run->Ids[1]) == 160
				&& Units[1]->CombatSkillCooldown() == 700 && Player->UseAbility(TEXT("NGT_A13")) != R::Accepted
				&& (Abilities.FieldEffects(*Enemy) & FRealmAbilityResolver::Wither)
				&& !(Abilities.FieldEffects(*Units[1]) & FRealmAbilityResolver::Wither)))
			{
				return true;
			}
			Run->CastAt = Step;
		}
		Next();
	}
	else if (Run->Phase == 5 && Age >= 13)
	{
		auto* Enemy = Find(Run->Rifle);
		if (!Test->TestNotNull(TEXT("Rifleman at seven metres"), Enemy))
		{
			return true;
		}
		Test->AddInfo(FString::Printf(TEXT("NightVeil 700 cm mage %d rifle %d bolt %.1f"), Units[1]->GetHealth(), Enemy->GetHealth(), Run->Bolt));
		Test->TestTrue(TEXT("Wither reduces the first round from 14 to 11"), Units[1]->GetHealth() == 321 && Enemy->GetHealth() == 549);
		Enemy->SetActorLocation(End[1] + FVector(0., 701., 0.));
		Fog->RefreshCurrent();
		Test->TestFalse(TEXT("One centimetre outside"), (Abilities.FieldEffects(*Enemy) & FRealmAbilityResolver::Wither) != 0);
		Next();
	}
	else if (Run->Phase == 6 && Elapsed >= 30)
	{
		auto* Enemy = Find(Run->Rifle);
		if (!Test->TestNotNull(TEXT("Rifleman outside"), Enemy))
		{
			return true;
		}
		Test->AddInfo(FString::Printf(TEXT("NightVeil 701 cm mage %d rifle %d"), Units[1]->GetHealth(), Enemy->GetHealth()));
		Test->TestEqual(TEXT("Second round deals all 14"), Units[1]->GetHealth(), 307);
		Enemy->SetActorLocation(End[1] + FVector(0., 700., 0.));
		// A second attacker exercises the firing exit while the first waits the full nine seconds.
		auto* Ambusher = Spawn(0, Types[0], End[0] - FVector(740., 160., 0.));
		Run->Ambusher = Ambusher->GetEntityId();
		Fog->RefreshCurrent();
		if (!Test->TestTrue(TEXT("Reentry and second independent veil"), (Abilities.FieldEffects(*Enemy) & FRealmAbilityResolver::Wither)
			&& Fog->CanObserve(1, Run->Ambusher) && Pick(Ambusher) && Player->UseAbility(TEXT("NGT_A12")) == R::Accepted
			&& !Fog->CanObserve(1, Run->Ambusher) && Abilities.ReconSteps(Run->Ambusher) == 180))
		{
			return true;
		}
		Run->AmbushAt = Step;
		Next();
	}
	else if (Run->Phase == 7 && Age >= 26)
	{
		auto* Ambusher = Find(Run->Ambusher);
		auto* Truck = Spawn(1, TEXT("FED_U01"), End[0] - FVector(740., 1100., 0.));
		Run->Truck = Truck->GetEntityId();
		Fog->RefreshCurrent();
		if (!Test->TestTrue(TEXT("Invisible attacker orders a throw"), Ambusher && !Fog->CanObserve(1, Run->Ambusher)
			&& Abilities.ReconSteps(Run->Ambusher) > 0 && Pick(Ambusher)
			&& Player->Issue(ERealmOrderKind::Attack, FVector::ZeroVector, Run->Truck, false) == R::Accepted))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 8)
	{
		auto* Ambusher = Find(Run->Ambusher);
		auto* Truck = Find(Run->Truck);
		if (!Test->TestTrue(TEXT("Ambush pair"), Ambusher && Truck))
		{
			return true;
		}
		const auto* Knife = Part(Ambusher, TEXT("NightVeilProjectile"));
		const auto* Blade = Part(Ambusher, TEXT("NightVeilBladeL"));
		const auto* Other = Part(Ambusher, TEXT("NightVeilBladeR"));
		if (Knife && Knife->IsVisible())
		{
			Run->Knife = FMath::Max(Run->Knife, FVector::Dist(Ambusher->GetActorLocation(), Knife->GetComponentLocation()));
		}
		Run->bRevealed |= !Abilities.ReconSteps(Run->Ambusher) && Fog->CanObserve(1, Run->Ambusher)
			&& Blade && Other && Blade->IsVisible() && Other->IsVisible();
		if (Age >= 22)
		{
			Test->AddInfo(FString::Printf(TEXT("NightVeil knife %.1f truck %d revealed %d cooldown %d"),
				Run->Knife, Truck->GetHealth(), Run->bRevealed, Abilities.ReconCooldown(Run->Ambusher)));
			Test->TestTrue(TEXT("Opening throw breaks only its own concealment"), Run->bRevealed && bCovered && Run->Knife > 150.
				&& Truck->GetHealth() == 295 && Abilities.ReconCooldown(Run->Ambusher) == 700 - (Step - Run->AmbushAt));
			Test->TestTrue(TEXT("Stop before removing the ambush pair"), Pick(Ambusher)
				&& Player->Issue(ERealmOrderKind::Stop, FVector::ZeroVector, 0, false) == R::Accepted && Pick(Units[1]));
			Truck->Destroy();
			Ambusher->Destroy();
			Next();
		}
	}
	else if (Run->Phase == 9 && Elapsed >= 168)
	{
		auto* Enemy = Find(Run->Rifle);
		if (!Test->TestNotNull(TEXT("Rifleman through expiry"), Enemy))
		{
			return true;
		}
		Test->AddInfo(FString::Printf(TEXT("NightVeil expiry age %lld reverse %.1f bolt %.1f mage %d rifle %d"),
			Elapsed, Run->Reversed, Run->Bolt, Units[1]->GetHealth(), Enemy->GetHealth()));
		// Shots 1, 41, 61, 81, 101, 121, 141 deal 11. Shots 21 and 161 deal 14.
		Test->TestTrue(TEXT("Field expires at seven metres before concealment"), bCovered && Run->Reversed < -450.
			&& Run->Bolt > 100. && Units[1]->GetHealth() == 227 && Enemy->GetHealth() == 345
			&& !(Abilities.FieldEffects(*Enemy) & FRealmAbilityResolver::Wither));
		Enemy->Destroy();
		Next();
	}
	else if (Run->Phase == 10 && Elapsed >= 201)
	{
		Test->AddInfo(FString::Printf(TEXT("NightVeil natural return age %lld blades %d window %.1f"), Elapsed, bArmed, Run->Resumed));
		Test->TestTrue(TEXT("Concealment expires and both casters reset"), Run->bHidden && bArmed && Run->Resumed > 30.
			&& !Abilities.ReconSteps(Run->Ids[0]) && Fog->CanObserve(1, Run->Ids[0]) && !Bolt->IsVisible());
		for (int32 I = 0; I < 2; ++I)
		{
			Test->TestTrue(TEXT("Nonlethal strike"), Combat->ScheduleImpact(1, Run->Ids[I], 40, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 11)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const FRotator Pose = Bodies[I]->GetRelativeRotation();
			Run->Recoil[I] = FMath::Max(Run->Recoil[I], FMath::Max(FMath::Abs(Pose.Roll), FMath::Abs(Pose.Pitch)));
		}
		if (Age >= 25)
		{
			Test->AddInfo(FString::Printf(TEXT("NightVeil recoil %.1f/%.1f HP %d/%d"), Run->Recoil[0], Run->Recoil[1],
				Units[0]->GetHealth(), Units[1]->GetHealth()));
			Test->TestTrue(TEXT("Both react to impact"), Run->Recoil[0] > 5. && Run->Recoil[1] > 5.
				&& Units[0]->GetHealth() == 156 && Units[1]->GetHealth() == 187);
			Test->TestTrue(TEXT("Select both before death"), Pick(Units[0]) && Pick(Units[1], true));
			for (int32 I = 0; I < 2; ++I)
			{
				Test->TestTrue(TEXT("Lethal strike"), Combat->ScheduleImpact(1, Run->Ids[I], Units[I]->GetHealth(), Step + 1));
			}
			Next();
		}
	}
	return false;
}

bool FRealmNightVeilView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveNightVeil(this, MakeShared<FNightVeilRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightWingsView, "GardenOfRealms.Art.NightWingsViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FNightWingsRun
{
	FArtFrameSample Timing;
	FString Prefix;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int64 Boost = 0;
	int64 Cast = 0;
	int32 Phase = 0;
	uint32 Ids[2] = {};
	uint32 Targets[2] = {};
	uint32 Worker = 0;
	double Low[2] = {180., 180.};
	double High[2] = {-180., -180.};
	double Speed[2] = {};
	double Fast = 0.;
	double Tail = 0.;
	double Claw = 0.;
	FQuat Grip = FQuat::Identity;
	FVector Breath = FVector::ZeroVector;
	double Throat = 0.;
	double Sweep = 0.;
	double Spray = 0.;
	double Open = 0.;
	double Reach[2] = {};
	double Attack[2] = {};
	double Kick[2] = {};
	double Drop[2] = {};
	double Fold[2] = {};
	bool bShot[2] = {};
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveNightWings, FAutomationTestBase*, Test, TSharedPtr<FNightWingsRun>, Run);

bool FObserveNightWings::Update()
{
	using R = ERealmOrderResult;
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 90.)
	{
		Test->AddError(FString::Printf(TEXT("NightWings timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const FName Types[] = {TEXT("NGT_U10"), TEXT("NGT_U11")};
	const FVector End[] = {{-100., -11990., 0.}, {-100., -10810., 0.}};
	const FVector Back(-2200., 0., 0.);
	const FVector Across(0., 1400., 0.);
	const FVector Height(0., 0., 1200.);
	const FVector Zone = End[1] + FVector(500., 1200., 0.);
	const FVector Edge = Zone + FVector(600., 0., 0.);
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		return Unit->GetEntityId();
	};
	if (!Run->Ids[0])
	{
		// Keep unarmed contacts on their marks.
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		for (int32 I = 0; I < 2; ++I)
		{
			Run->Ids[I] = Spawn(0, Types[I], End[I] + Back + Across + Height);
		}
		Fog->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmNightWingsFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround((End[0] + End[1]) * .5 + Back + Across + FVector(915., 0., 0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("NightWings phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 4))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Owner, FName Tag)
	{
		const auto Matches = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Matches.Num() == 1 ? Cast<UStaticMeshComponent>(Matches[0]) : nullptr;
	};
	if (Run->Phase == 10)
	{
		int32 Count[2] = {};
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("NightWingsRemnant")))
			{
				continue;
			}
			const int32 I = It->ActorHasTag(Types[0]) ? 0 : 1;
			const auto* Body = Part(*It, TEXT("NightWingsBody"));
			const auto* Finger = Part(*It, TEXT("NightWingsFingerL"));
			if (!Test->TestTrue(TEXT("One nonblocking shell per fallen flyer"), ++Count[I] == 1
				&& It->ActorHasTag(Types[I]) && Body && Finger && !It->GetActorEnableCollision()
				&& !Body->CanEverAffectNavigation() && Body->GetCollisionEnabled() == ECollisionEnabled::NoCollision))
			{
				return true;
			}
			Run->Drop[I] = FMath::Max(Run->Drop[I], 1200. - Body->GetComponentLocation().Z);
			const auto Pose = Finger->GetRelativeRotation();
			Run->Fold[I] = FMath::Max(Run->Fold[I], I ? FMath::Abs(Body->GetRelativeRotation().Roll)
				: FMath::Max(FMath::Abs(Pose.Yaw), FMath::Abs(Pose.Roll)));
		}
		if (Age >= 46)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				int32 Lamps = 0;
				for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
				{
					if (It->DeathId == Run->Ids[I])
					{
						++Lamps;
						Test->TestTrue(TEXT("Lamp grounded on the same bank"), It->GetActorLocation().Equals(End[I], .1)
							&& !It->IsHidden() && !Nav->GetLayer(It->GetEntityId()));
					}
				}
				Test->AddInfo(FString::Printf(TEXT("NightWings %s drop %.1f fold/roll %.1f remnants %d lamps %d"),
					*Types[I].ToString(), Run->Drop[I], Run->Fold[I], Count[I], Lamps));
				Test->TestTrue(Types[I].ToString() + TEXT(" falls, leaves one lamp and clears selection"),
					Run->Drop[I] > 500. && Run->Fold[I] > 35. && !Count[I] && Lamps == 1
					&& !Registry->Find(Run->Ids[I]) && !Player->GetSelectedIds().Contains(Run->Ids[I]));
			}
			Run->Timing.Report(Test, TEXT("NGT_U10-U11"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	ARealmUnit* Units[2];
	const UStaticMeshComponent* Body[2];
	const UStaticMeshComponent* Projectile[2];
	for (int32 I = 0; I < 2; ++I)
	{
		Units[I] = Cast<ARealmUnit>(Registry->Find(Run->Ids[I]));
		if (!Test->TestTrue(Types[I].ToString() + TEXT(" keeps flight altitude"), Units[I]
			&& FMath::IsNearlyEqual(Units[I]->GetActorLocation().Z, 1200., .1)))
		{
			return true;
		}
		Body[I] = Part(Units[I], TEXT("NightWingsBody"));
		Projectile[I] = Part(Units[I], TEXT("NightWingsProjectile"));
		const auto* Wing = Part(Units[I], TEXT("NightWingsWingL"));
		const auto* Other = Part(Units[I], TEXT("NightWingsWingR"));
		if (!Test->TestTrue(TEXT("Paired wings and projectile"), Body[I] && Wing && Other && Projectile[I]))
		{
			return true;
		}
		if (!Run->Phase)
		{
			const double Beat = .5 * (Wing->GetRelativeRotation().Roll - Other->GetRelativeRotation().Roll);
			Run->Low[I] = FMath::Min(Run->Low[I], Beat);
			Run->High[I] = FMath::Max(Run->High[I], Beat);
		}
	}
	const auto* Claw = Part(Units[0], TEXT("NightWingsClawR"));
	const auto* Tail = Part(Units[0], TEXT("NightWingsTailTip"));
	const auto* Left = Part(Units[0], TEXT("NightWingsFingerL"));
	const auto* Right = Part(Units[0], TEXT("NightWingsFingerR"));
	const auto* TrailL = Part(Units[0], TEXT("NightWingsTrailL"));
	const auto* TrailR = Part(Units[0], TEXT("NightWingsTrailR"));
	const auto* Head = Part(Units[1], TEXT("NightWingsHead"));
	const auto* Jaw = Part(Units[1], TEXT("NightWingsJaw"));
	const auto* Throat = Part(Units[1], TEXT("NightWingsThroat"));
	const auto* LongTail = Part(Units[1], TEXT("NightWingsTailTip"));
	if (!Test->TestTrue(TEXT("Claw, fingers, tail tips, twin trails and throat"), Claw && Tail && Left && Right
		&& TrailL && TrailR && Head && Jaw && Throat && LongTail && Claw->DoesSocketExist(TEXT("Claw"))
		&& Head->DoesSocketExist(TEXT("Mouth"))))
	{
		return true;
	}
	auto Pick = [&](int32 I, bool bExtend = false)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Units[I]->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, bExtend, false);
		return Player->GetSelectionCount() == (bExtend ? 2 : 1) && Player->GetSelectedIds().Contains(Run->Ids[I]);
	};
	const FVector Mid = (Units[0]->GetActorLocation() + Units[1]->GetActorLocation()) * .5;
	Camera->FocusGround(Mid + (Run->Phase < 6 ? FVector(915., 0., 0.) : FVector(730., 150., 0.)));
	auto MovePair = [&](FVector Offset)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" move"), Pick(I)
				&& Player->Issue(ERealmOrderKind::Move, End[I] + Offset, 0, false) == R::Accepted);
		}
	};
	auto Range = [&](int32 I)
	{
		const FVector Origin = I ? Head->GetSocketLocation(TEXT("Mouth")) : Claw->GetSocketLocation(TEXT("Claw"));
		return Projectile[I]->IsVisible() ? FVector::Dist(Origin, Projectile[I]->GetComponentLocation()) : 0.;
	};
	auto Sight = [&](double Distance)
	{
		return Fog->Visible(1, Edge + FVector(Distance, 0., 0.), 0);
	};
	auto InZone = [&]() { return Router->Civilization->Abilities.InNightfall(1, Edge, 0); };
	if (Run->Phase >= 6)
	{
		const bool bActive = Step - Run->Cast < 120;
		if (!Test->TestTrue(TEXT("Enemy sight at the six metre edge follows the six second effect"),
			InZone() == bActive && Sight(770.) && Sight(771.) != bActive))
		{
			Test->AddInfo(FString::Printf(TEXT("NightWings nightfall age %lld zone %d sight %d/%d"),
				Step - Run->Cast, InZone(), Sight(770.), Sight(771.)));
			return true;
		}
	}
	if (Run->Phase == 0)
	{
		if (Run->Breath.IsZero())
		{
			Run->Grip = Claw->GetRelativeRotation().Quaternion();
			Run->Breath = Throat->GetRelativeScale3D();
		}
		Run->Claw = FMath::Max(Run->Claw, FMath::RadiansToDegrees(Run->Grip.AngularDistance(Claw->GetRelativeRotation().Quaternion())));
		Run->Throat = FMath::Max(Run->Throat, FVector::Dist(Run->Breath, Throat->GetRelativeScale3D()));
		if (Age >= 52)
		{
			Test->AddInfo(FString::Printf(TEXT("NightWings beats %.1f..%.1f and %.1f..%.1f, claw %.1f throat %.3f"),
				Run->Low[0], Run->High[0], Run->Low[1], Run->High[1], Run->Claw, Run->Throat));
			Test->TestTrue(TEXT("Idle wingbeats, moving claws, breathing and a hanging tail"),
				Run->High[0] - Run->Low[0] > 14. && Run->High[1] - Run->Low[1] > 14.
				&& Run->Claw > 2. && Run->Throat > .01 && LongTail->GetComponentLocation().Z < Body[1]->GetComponentLocation().Z
				&& !TrailL->IsVisible() && !TrailR->IsVisible());
			MovePair(Back);
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		Run->Tail = FMath::Max(Run->Tail, FMath::Abs(Tail->GetRelativeRotation().Yaw));
		if (Age >= 6 && Age <= 22)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				Run->Speed[I] = FVector::Dist2D(Units[I]->GetActorLocation(), End[I] + Back + Across) * 20. / Age;
			}
		}
		if (Age >= 44)
		{
			Test->AddInfo(FString::Printf(TEXT("NightWings cruise %.2f and %.2f cm/s, tail %.1f"),
				Run->Speed[0], Run->Speed[1], Run->Tail));
			Test->TestTrue(TEXT("Turn and cruise on two independent paths"), Run->Tail > 6.
				&& FMath::IsNearlyEqual(Run->Speed[0], 1128., .1) && FMath::IsNearlyEqual(Run->Speed[1], 846., .1)
				&& Units[0]->GetActorLocation().Equals(End[0] + Back + Height, .1)
				&& Units[1]->GetActorLocation().Equals(End[1] + Back + Height, .1));
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 18)
	{
		const int32 Width[] = {45, 100, 180};
		Test->TestTrue(TEXT("Individually selectable across all zooms"), Pick(0) && Pick(1)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Width[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			Test->TestTrue(TEXT("Reject targeted boost without activating"), Pick(0)
				&& Player->UseAbility(TEXT("NGT_A10"), Run->Ids[1]) != R::Accepted
				&& !Units[0]->MobileSteps() && !Units[0]->MobileCooldown());
			Test->TestTrue(TEXT("Five second self boost, twenty-two second cooldown"),
				Player->UseAbility(TEXT("NGT_A10")) == R::Accepted && Units[0]->MobileSteps() == 100
				&& Units[0]->MobileCooldown() == 440 && Player->UseAbility(TEXT("NGT_A10")) != R::Accepted);
			Run->Boost = Step;
			MovePair(FVector::ZeroVector);
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		if (Age >= 6 && Age <= 24)
		{
			Run->Fast = FVector::Dist2D(Units[0]->GetActorLocation(), End[0] + Back) * 20. / Age;
			if (TrailL->IsVisible() && TrailR->IsVisible())
			{
				Run->Sweep = FMath::Max(Run->Sweep, .5 * FMath::Abs(Left->GetRelativeRotation().Yaw - Right->GetRelativeRotation().Yaw));
			}
		}
		if (Age >= 60)
		{
			Test->AddInfo(FString::Printf(TEXT("NightWings boost %.2f cm/s, sweep %.1f steps %d cooldown %d"),
				Run->Fast, Run->Sweep, Units[0]->MobileSteps(), Units[0]->MobileCooldown()));
			Test->TestTrue(TEXT("Boost adds 35 percent, sweeps both fingers and shows two trails"),
				FMath::IsNearlyEqual(Run->Fast, Run->Speed[0] * 1.35, .1) && Run->Sweep > 12.
				&& Units[0]->MobileSteps() == 100 - Age && Units[0]->MobileCooldown() == 440 - Age
				&& Units[0]->GetActorLocation().Equals(End[0] + Height, .1)
				&& Units[1]->GetActorLocation().Equals(End[1] + Height, .1));
			// The observer stands at radius six, outside ordinary weapon reach. Its own sight is eleven metres.
			Run->Worker = Spawn(1, TEXT("FED_U01"), Edge);
			Fog->RefreshCurrent();
			Test->TestTrue(TEXT("Reject nightfall at 1301 cm without a cue"), Pick(1) && Sight(1100.) && !Sight(1101.)
				&& Player->UseAbility(TEXT("NGT_A11"), 0, false, End[1] + FVector(1301., 0., 0.)) != R::Accepted
				&& !Units[1]->CombatSkillCooldown() && !Combat->VisibleCastHeading(Run->Ids[1], 0) && !InZone());
			if (!Test->TestTrue(TEXT("Nightfall at exactly 1300 cm"), Player->UseAbility(TEXT("NGT_A11"), 0, false, Zone) == R::Accepted))
			{
				return true;
			}
			Run->Cast = Step;
			Test->TestTrue(TEXT("Only witness gets the heading, enemy sight falls to seventy percent"),
				Combat->VisibleCastHeading(Run->Ids[1], 0) == 6739 && !Combat->VisibleCastHeading(Run->Ids[1], 1)
				&& Units[1]->CombatSkillCooldown() == 600 && InZone() && Sight(770.) && !Sight(771.)
				&& !Router->Civilization->Abilities.InNightfall(1, Edge + FVector(1., 0., 0.), 0)
				&& !Router->Civilization->Abilities.InNightfall(0, Zone, 0)
				&& Player->UseAbility(TEXT("NGT_A11"), 0, false, Zone) != R::Accepted);
			Test->TestTrue(TEXT("Keep the caster selected"), Pick(1));
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		Run->Spray = FMath::Max(Run->Spray, Range(1));
		Run->Open = FMath::Min(Run->Open, Jaw->GetRelativeRotation().Pitch);
		if (Age >= 54)
		{
			Test->AddInfo(FString::Printf(TEXT("NightWings nightfall jaw %.1f shot %.1f edge 770/771 %d/%d"),
				Run->Open, Run->Spray, Sight(770.), Sight(771.)));
			Test->TestTrue(TEXT("Cast exhales once, all boost trails and the heading expire"),
				Run->Spray > 90. && Run->Open < -5. && !Projectile[1]->IsVisible() && !Combat->VisibleCastHeading(Run->Ids[1], 0)
				&& !Units[0]->MobileSteps() && Units[0]->MobileCooldown() == 440 - (Step - Run->Boost)
				&& !TrailL->IsVisible() && !TrailR->IsVisible());
			Run->Targets[0] = Spawn(1, TEXT("FED_U09"), End[0] + Height + FVector(400., -850., 0.));
			Run->Targets[1] = Spawn(1, TEXT("FED_U01"), End[1] + FVector(150., 790., 0.));
			Fog->RefreshCurrent();
			for (int32 I = 0; I < 2; ++I)
			{
				Test->TestTrue(Types[I].ToString() + TEXT(" attack order"), Pick(I)
					&& Player->Issue(ERealmOrderKind::Attack, FVector::ZeroVector, Run->Targets[I], false) == R::Accepted);
			}
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			Run->bShot[I] |= Combat->RecentShots().ContainsByPredicate([&](const auto& Shot)
			{
				return Shot.Source == Run->Ids[I] && Shot.Target == Run->Targets[I];
			});
			Run->Reach[I] = FMath::Max(Run->Reach[I], Range(I));
			Run->Attack[I] = FMath::Max(Run->Attack[I], I ? -Jaw->GetRelativeRotation().Pitch : FMath::Abs(Body[I]->GetRelativeRotation().Roll));
		}
		if (Age >= 22)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				auto* Target = Cast<ARealmUnit>(Registry->Find(Run->Targets[I]));
				if (!Test->TestNotNull(TEXT("First hit is survivable"), Target))
				{
					return true;
				}
				Test->AddInfo(FString::Printf(TEXT("NightWings %s attack %.1f launch %.1f target HP %d"),
					*Types[I].ToString(), Run->Attack[I], Run->Reach[I], Target->GetHealth()));
				Test->TestTrue(Types[I].ToString() + TEXT(" fires at the matching class with one confirmed hit"),
					Run->bShot[I] && Run->Reach[I] > 90. && Run->Attack[I] > 5. && Target->GetHealth() == (I ? 210 : 170));
				// A lost attack target normally sends the flyer to its last known position.
				Test->TestTrue(TEXT("Stop before removing the contact"), Pick(I)
					&& Player->Issue(ERealmOrderKind::Stop, FVector::ZeroVector, 0, false) == R::Accepted);
				Target->Destroy();
				Test->TestTrue(TEXT("Nonlethal strike"), Combat->ScheduleImpact(1, Run->Ids[I], 40, Step + 1));
			}
			Next();
		}
	}
	else if (Run->Phase == 8)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			Run->Kick[I] = FMath::Max(Run->Kick[I], FMath::Abs(Body[I]->GetRelativeRotation().Roll));
		}
		if (Age >= 28)
		{
			Test->AddInfo(FString::Printf(TEXT("NightWings recoil %.1f/%.1f HP %d/%d"),
				Run->Kick[0], Run->Kick[1], Units[0]->GetHealth(), Units[1]->GetHealth()));
			Test->TestTrue(TEXT("Both flinch without losing altitude"),
				Run->Kick[0] > 5. && Run->Kick[1] > 5. && Units[0]->GetHealth() == 247 && Units[1]->GetHealth() == 333);
			Next();
		}
	}
	else if (Run->Phase == 9 && Step - Run->Cast >= 126)
	{
		const auto* Worker = Cast<ARealmUnit>(Registry->Find(Run->Worker));
		Test->AddInfo(FString::Printf(TEXT("NightWings age %lld restored 1100/1101 %d/%d cooldown %d"),
			Step - Run->Cast, Sight(1100.), Sight(1101.), Units[1]->CombatSkillCooldown()));
		Test->TestTrue(TEXT("Nightfall expires, full sight restored, worker untouched"),
			Worker && Worker->GetHealth() == 340 && !InZone() && Sight(1100.) && !Sight(1101.)
			&& Units[1]->CombatSkillCooldown() == 600 - (Step - Run->Cast));
		Test->TestTrue(TEXT("Select both before loss"), Pick(0) && Pick(1, true));
		Camera->FocusGround(Mid + FVector(440., 0., 0.));
		for (int32 I = 0; I < 2; ++I)
		{
			Test->TestTrue(TEXT("Lethal strike"), Combat->ScheduleImpact(1, Run->Ids[I], Units[I]->GetHealth(), Step + 1));
		}
		Next();
	}
	return false;
}

bool FRealmNightWingsView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveNightWings(this, MakeShared<FNightWingsRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNameTowerView, "GardenOfRealms.Art.NameTowerViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FNameTowerRun
{
	FArtFrameSample Timing;
	FString Prefix;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Site = 0;
	uint32 Deaths[2] = {};
	uint32 Recruits[2] = {};
	uint32 Blocker = 0;
	int64 Received[2] = {};
	double Flame[2] = {};
	bool bRising = false;
	bool bBothLamps = false;
	bool bFolded = false;
	bool bInscribed = false;
	bool bJoined = false;
	bool bReleased = false;
	double IdlePage = 0.;
	double WorkPage = 0.;
	double Recoil = 0.;

	static const UStaticMeshComponent* Part(AActor* Owner, const TCHAR* Name)
	{
		const FName Tag(*(FString(TEXT("NameTower")) + Name));
		const auto Pieces = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	}
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveNameTower, FAutomationTestBase*, Test, TSharedPtr<FNameTowerRun>, Run);

bool FObserveNameTower::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 95.)
	{
		Test->AddError(FString::Printf(TEXT("NameTower timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || !Lines || !Lines->Civilization.IsValid() || Harvest->GetWorkers(0).IsEmpty())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(-100., -11400., 0.);
	const FVector Exit = Center + FVector(0., 550., 0.);
	const FVector AirExit = Exit + FVector(0., 0., 1200.);
	const FName Types[] = {TEXT("NGT_U03"), TEXT("NGT_U10")};
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	const auto& Souls = Lines->Civilization->Souls;
	if (!Run->Site)
	{
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		auto* Tower = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Run->Site = Tower->Initialize(0, TEXT("NGT_B04"));
		Tower->SetMaxHealth(Rules.GetData()->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B04")).Health);
		Rules.OnBuilt.Broadcast(Tower);
		Fog->RefreshCurrent();
		Run->Blocker = Harvest->GetWorkers(0)[0];
		FParse::Value(FCommandLine::Get(), TEXT("RealmNameTowerFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(230., 120., 0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("NameTower phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Site = Cast<ARealmBuilding>(Registry->Find(Run->Site));
	if (Run->Phase == 14)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("NameTowerRemnant")))
			{
				continue;
			}
			++Count;
			const auto* Top = Run->Part(*It, TEXT("Spire"));
			const auto* Book = Run->Part(*It, TEXT("Book"));
			const auto* Cover = Run->Part(*It, TEXT("Cover"));
			const auto* Wick = Run->Part(*It, TEXT("Wick"));
			const auto* Ink = Run->Part(*It, TEXT("Ink"));
			if (!Test->TestTrue(TEXT("One dark, nonblocking tower wreck"), Count == 1 && Top && Book && Cover && Wick && Ink
				&& !Wick->IsVisible() && !Ink->IsVisible() && !It->GetActorEnableCollision() && !Top->CanEverAffectNavigation()
				&& Top->GetCollisionEnabled() == ECollisionEnabled::NoCollision))
			{
				return true;
			}
			Run->bFolded |= Top->GetRelativeLocation().Z < 300. && Book->GetRelativeRotation().Pitch < -60.
				&& Cover->GetRelativeRotation().Pitch > 60.;
		}
		if (Age >= 46)
		{
			Test->TestTrue(TEXT("Register closes, spire falls, selection and wreck clear"),
				Run->bFolded && !Site && !Count && !Player->GetSelectedIds().Contains(Run->Site));
			Test->TestTrue(TEXT("Both releases survive with no duplicate record"), Registry->Find(Run->Recruits[0])
				&& Registry->Find(Run->Recruits[1]) && Souls.Stored(0).IsEmpty() && Lines->GetJobs(Run->Site).IsEmpty());
			Run->Timing.Report(Test, TEXT("NGT_B04"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	auto* Blocker = Registry->Find(Run->Blocker);
	if (!Test->TestTrue(TEXT("Tower and blocker remain in play"), Site && Blocker))
	{
		return true;
	}
	const auto* Base = Run->Part(Site, TEXT("Base"));
	const auto* Tower = Run->Part(Site, TEXT("Tower"));
	const auto* Spire = Run->Part(Site, TEXT("Spire"));
	const auto* Lantern = Run->Part(Site, TEXT("Lantern"));
	const auto* Wick = Run->Part(Site, TEXT("Wick"));
	const auto* Desk = Run->Part(Site, TEXT("Desk"));
	const auto* Page = Run->Part(Site, TEXT("Page"));
	const auto* Ink = Run->Part(Site, TEXT("Ink"));
	const auto* Left = Run->Part(Site, TEXT("ArmorL"));
	const auto* Right = Run->Part(Site, TEXT("ArmorR"));
	const auto* Gate = Run->Part(Site, TEXT("Gate"));
	const auto* Ring = Run->Part(Site, TEXT("AirGate"));
	if (!Test->TestTrue(TEXT("Articulated tower and fixed ground and flight exits"),
		Base && Tower && Spire && Lantern && Wick && Desk && Page && Ink && Left && Right && Gate && Ring
		&& Base->GetSocketLocation(TEXT("Exit")).Equals(Exit, .1) && Base->GetSocketLocation(TEXT("AirExit")).Equals(AirExit, .1)))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Center, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectionCount() == 1 && Player->GetSelectedIds().Contains(Run->Site);
	};
	auto Reform = [&](int32 I)
	{
		Run->bInscribed = Run->bJoined = Run->bReleased = false;
		Run->WorkPage = 0.;
		return Pick() && Player->UseAbility(TEXT("NGT_A16"), Run->Deaths[I]) == ERealmOrderResult::Accepted;
	};
	const auto& Jobs = Lines->GetJobs(Run->Site);
	const auto Stored = Souls.Stored(0);
	const double L = Left->GetRelativeLocation().X;
	const double R = Right->GetRelativeLocation().X;
	const double Ground = Gate->GetRelativeScale3D().Z;
	const double Air = Ring->GetRelativeLocation().Z;
	const bool bIdle = FMath::Abs(L + 125.) < 1. && FMath::Abs(R - 125.) < 1. && Ground > .99 && FMath::Abs(Air - 258.) < 1.;
	const double Angle = FMath::RadiansToDegrees(Page->GetRelativeRotation().Quaternion().AngularDistance(FQuat::Identity));
	const double Bright = Wick->GetRelativeScale3D().Z;
	if ((Run->Phase == 1 || Run->Phase == 2 || Run->Phase == 3 || Run->Phase == 4 || Run->Phase == 6
		|| ((Run->Phase == 5 || Run->Phase == 8) && !Jobs.IsEmpty())) && !bIdle)
	{
		Test->AddError(FString::Printf(TEXT("Premature release in phase %d step %lld: armor %.1f/%.1f gate %.2f ring %.1f"),
			Run->Phase, Step, L, R, Ground, Air));
		return true;
	}
	if (!Jobs.IsEmpty() && Jobs[0].Steps > 0 && Jobs[0].Steps < Jobs[0].Duration)
	{
		Run->bInscribed |= Ink->IsVisible();
		Run->WorkPage = FMath::Max(Run->WorkPage, Angle);
	}
	if (Run->Phase == 0)
	{
		Run->bRising |= Tower->GetRelativeScale3D().Z < .95 && Desk->GetRelativeScale3D().Z < .95;
		if (Age >= 32)
		{
			Run->IdlePage = FMath::Max(Run->IdlePage, Angle);
			if (!Test->TestTrue(TEXT("Spire, lantern and desk assembled before first collection"),
				Tower->GetRelativeScale3D().Z > .99 && Spire->GetRelativeLocation().Z > 575. && Lantern->IsVisible()
				&& Desk->GetRelativeScale3D().Z > .99 && Page->IsVisible() && !Ink->IsVisible() && bIdle && Bright < 1.3))
			{
				return true;
			}
		}
		if (Age >= 95)
		{
			Test->AddInfo(FString::Printf(TEXT("NameTower idle page %.1f"), Run->IdlePage));
			Test->TestTrue(TEXT("Tower rises and the register turns a page at rest"), Run->bRising && Run->IdlePage > 35.);
			for (int32 I = 0; I < 2; ++I)
			{
				const FVector Point = Center + (I ? FVector(0., -1050., 1200.) : FVector(0., 1050., 0.));
				auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
				Run->Deaths[I] = Unit->Initialize(0, Types[I]);
				Unit->SetMaxHealth(Rules.GetData()->GetCatalog().GetUnits().FindChecked(Types[I]).Health);
				FRealmBlockout::Dress(Unit, Rules.GetData());
			}
			Fog->RefreshCurrent();
			Next();
		}
	}
	else if (Run->Phase == 1 && Age >= 11)
	{
		for (uint32 Id : Run->Deaths)
		{
			Test->TestTrue(TEXT("Eligible casualty near the tower"), Combat->ScheduleImpact(1, Id, 1000, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 2)
	{
		int32 Lamps = 0;
		for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
		{
			Lamps += It->DeathId == Run->Deaths[0] || It->DeathId == Run->Deaths[1];
		}
		Run->bBothLamps |= Lamps == 2;
		if (Stored.IsEmpty())
		{
			Test->TestTrue(TEXT("No pickup light before a real deposit"), Bright < 1.3);
		}
		else if (Test->TestTrue(TEXT("Lamps become records in order"), Stored.Num() <= 2 && Lamps + Stored.Num() == 2
			&& Stored[0].DeathId == Run->Deaths[0] && (Stored.Num() == 1 || Stored[1].DeathId == Run->Deaths[1])))
		{
			const int32 I = Stored.Num() - 1;
			if (!Run->Received[I])
			{
				Run->Received[I] = Step;
			}
			Run->Flame[I] = FMath::Max(Run->Flame[I], Wick->IsVisible() ? Bright : 0.);
			if (I == 1 && Step - Run->Received[1] >= 23)
			{
				const int64 Gap = Run->Received[1] - Run->Received[0];
				Test->AddInfo(FString::Printf(TEXT("NameTower deposits %lld/%lld wick %.2f/%.2f"),
					Run->Received[0], Run->Received[1], Run->Flame[0], Run->Flame[1]));
				Test->TestTrue(TEXT("Separate pickups on consecutive two-second pulses"),
					Run->bBothLamps && Run->Received[0] && FMath::Abs(Gap - 40) <= 4 && Run->Flame[0] > 1.3 && Run->Flame[1] > 1.3);
				Test->TestTrue(TEXT("Select stored infantry for reform"), Reform(0));
				Next();
			}
		}
	}
	else if (Run->Phase == 3 && Age >= 46)
	{
		if (!Test->TestTrue(TEXT("Cancel the partially paid infantry, once"), Jobs.Num() == 1
			&& Jobs[0].DeathId == Run->Deaths[0] && Jobs[0].Paid > 0 && Jobs[0].Paid < 54
			&& Run->bInscribed && Player->CancelProduction() && !Player->CancelProduction()))
		{
			return true;
		}
		Next();
	}
	else if (Run->Phase == 4)
	{
		Test->TestTrue(TEXT("No second receipt on cancellation"), Bright < 1.3);
		if (Age < 25)
		{
			return false;
		}
		Test->TestTrue(TEXT("Cancellation restores the same record in place without a new pickup or assembly"),
			Jobs.IsEmpty() && Stored.Num() == 2 && Stored[0].DeathId == Run->Deaths[0] && Stored[1].DeathId == Run->Deaths[1]
			&& !Ink->IsVisible() && Bright < 1.3 && !Lines->Reserved(0));
		Blocker->SetActorLocation(Exit);
		Test->TestTrue(TEXT("Retry original record"), Reform(0));
		Next();
	}
	else if (Run->Phase == 5 || Run->Phase == 8)
	{
		const bool bAir = Run->Phase == 8;
		const int32 I = bAir ? 1 : 0;
		if (bAir && Jobs.IsEmpty())
		{
			Next();
		}
		else if (!Test->TestTrue(TEXT("One reform at 60 percent cost and 75 percent rounded time"),
			Jobs.Num() == 1 && Jobs[0].Definition == Types[I] && Jobs[0].DeathId == Run->Deaths[I]
			&& Jobs[0].Duration == (bAir ? 360 : 100) && Jobs[0].Cost == (bAir ? 312 : 54) && Stored.Num() == 1 - I))
		{
			return true;
		}
		else if (!bAir && Jobs[0].Steps == Jobs[0].Duration)
		{
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		if (!Test->TestTrue(TEXT("Paid order and closed gates held at blocked ground exit"), Jobs.Num() == 1
			&& Jobs[0].Paid == 54 && Jobs[0].Steps == 100 && Blocker->GetActorLocation().Equals(Exit, .1)))
		{
			return true;
		}
		if (Age >= 20)
		{
			Blocker->SetActorLocation(Center + FVector(0., 1650., 0.));
			Next();
		}
	}
	else if (Run->Phase == 7 || Run->Phase == 9)
	{
		const bool bAir = Run->Phase == 9;
		const int32 I = bAir ? 1 : 0;
		if (!Test->TestTrue(TEXT("Paid order clears before release"), Jobs.IsEmpty()))
		{
			return true;
		}
		if (!Run->Recruits[I])
		{
			for (uint32 Id : Registry->OwnedIds(0))
			{
				auto* Recruit = Registry->Find(Id);
				if (Recruit && Recruit->GetDefinitionId() == Types[I])
				{
					Test->TestTrue(TEXT("Exactly one fresh recruit on its own lane"), !Run->Recruits[I] && Id != Run->Deaths[I]
						&& Recruit->GetActorLocation().Equals(bAir ? AirExit : Exit, 1.));
					Run->Recruits[I] = Id;
				}
			}
			Test->AddInfo(FString::Printf(TEXT("NameTower release %s step %lld page %.1f"), *Types[I].ToString(), Step, Run->WorkPage));
			Test->TestTrue(TEXT("Engrave and turn pages, deploy once"), Run->Recruits[I] && Run->bInscribed && Run->WorkPage > 35.);
		}
		Run->bJoined |= FMath::Abs(L + 43.) < 5. && FMath::Abs(R - 43.) < 5.;
		Run->bReleased |= bAir ? Air > 350. : Ground < .1;
		Test->TestTrue(TEXT("Other lane stays closed"), bAir ? Ground > .99 : FMath::Abs(Air - 258.) < 1.);
		if (Age >= 25)
		{
			Test->TestTrue(TEXT("Armor closes, matching exit opens, all mechanisms reset"),
				Run->bJoined && Run->bReleased && bIdle && !Ink->IsVisible());
			if (!bAir)
			{
				// Leave the infantry on the ground exit to verify that it cannot obstruct the air lane.
				Test->TestTrue(TEXT("Reform the fallen gargoyle over the infantry"), Reform(1));
			}
			Next();
		}
	}
	else if (Run->Phase >= 10 && Run->Phase <= 12 && Age >= 20)
	{
		const int32 Widths[] = {45, 100, 180};
		const int32 I = Run->Phase - 10;
		Test->TestTrue(TEXT("Pick the tower at each width"), Pick() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[I] * 50., .1));
		Camera->SetViewWidth(Widths[(I + 1) % 3]);
		if (I == 2)
		{
			Test->TestTrue(TEXT("Nonlethal impact"), Combat->ScheduleImpact(1, Run->Site, 250, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 13)
	{
		Run->Recoil = FMath::Max(Run->Recoil, FMath::RadiansToDegrees(Spire->GetRelativeRotation().Quaternion().AngularDistance(FQuat::Identity)));
		if (Age >= 26)
		{
			Test->TestTrue(TEXT("Spire rocks and settles after impact"), Site->GetHealth() == 700 && Run->Recoil > 1.
				&& Spire->GetRelativeRotation().IsNearlyZero(1.));
			Test->TestTrue(TEXT("Destroy the selected tower"), Combat->ScheduleImpact(1, Run->Site, 1000, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmNameTowerView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveNameTower(this, MakeShared<FNameTowerRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNamePriestView, "GardenOfRealms.Art.NamePriestViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FNamePriestRun
{
	FArtFrameSample Timing;
	FString Prefix;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	uint32 Guard = 0;
	uint32 Lamp = 0;
	double MinPage = 180.;
	double MaxPage = -180.;
	double FootLead = 0.;
	double FootTrail = 0.;
	double Reach = 0.;
	double Closed = 0.;
	double Recoil = 0.;
	double Fallen = 0.;
	bool bLit = false;
	bool bInscribed = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveNamePriest, FAutomationTestBase*, Test, TSharedPtr<FNamePriestRun>, Run);

bool FObserveNamePriest::Update()
{
	using R = ERealmOrderResult;
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 90.)
	{
		Test->AddError(FString::Printf(TEXT("NamePriest timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	const FVector Center(-100., -11400., 0.);
	// ReturnToTower aims 450 cm west of the tower. Keep that lane clear along the bank.
	const FVector TowerAt = Center + FVector(450., 2100., 0.);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto& Souls = Router->Civilization->Souls;
	auto Spawn = [&](FName Type, FVector At)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(At, FRotator::ZeroRotator);
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		Unit->Initialize(0, Type);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		return Unit->GetEntityId();
	};
	if (!Run->Id)
	{
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		auto* Tower = World->SpawnActor<ARealmBuilding>(TowerAt, FRotator::ZeroRotator);
		Tower->Initialize(0, TEXT("NGT_B04"));
		Tower->SetMaxHealth(Rules.GetData()->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B04")).Health);
		Rules.OnBuilt.Broadcast(Tower);
		const FVector Begin = Center - FVector(0., 1400., 0.);
		Run->Id = Spawn(TEXT("NGT_U09"), Begin);
		Fog->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmNamePriestFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Begin);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("NamePriest phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 4))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Owner, FName Tag)
	{
		const auto Found = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
	};
	auto* Priest = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (Run->Phase == 12)
	{
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("NamePriestRemnant")))
			{
				continue;
			}
			++Remnants;
			const auto* Staff = Part(*It, TEXT("NamePriestStaff"));
			if (Staff && !It->GetActorEnableCollision() && !Staff->CanEverAffectNavigation()
				&& Staff->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
			{
				Run->Fallen = FMath::Min(Run->Fallen, Staff->GetRelativeRotation().Pitch);
			}
		}
		Test->TestTrue(TEXT("At most one priest remnant"), Remnants <= 1);
		if (Age >= 45)
		{
			int32 Lamps = 0;
			for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
			{
				Lamps += It->DeathId == Run->Id;
			}
			const auto Entries = Souls.Stored(0);
			Test->AddInfo(FString::Printf(TEXT("NamePriest fallen staff %.1f remnants %d lamps %d stored %d"),
				Run->Fallen, Remnants, Lamps, Entries.Num()));
			Test->TestTrue(TEXT("Staff falls flat without collision or navigation"), Run->Fallen < -70.);
			Test->TestEqual(TEXT("Priest remnant expires"), Remnants, 0);
			Test->TestTrue(TEXT("Dead priest leaves selection and registry"), !Priest && !Player->GetSelectedIds().Contains(Run->Id));
			Test->TestEqual(TEXT("One new lamp for the priest"), Lamps, 1);
			Test->TestTrue(TEXT("Guard remains in the ledger"), Entries.Num() == 1 && Entries[0].DeathId == Run->Guard);
			Run->Timing.Report(Test, TEXT("NGT_U09"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Living priest"), Priest))
	{
		return true;
	}
	const auto* Body = Part(Priest, TEXT("NamePriestBody"));
	const auto* Left = Part(Priest, TEXT("NamePriestBootL"));
	const auto* Right = Part(Priest, TEXT("NamePriestBootR"));
	const auto* Staff = Part(Priest, TEXT("NamePriestStaff"));
	const auto* Wick = Part(Priest, TEXT("NamePriestWick"));
	const auto* Book = Part(Priest, TEXT("NamePriestBook"));
	const auto* Cover = Part(Priest, TEXT("NamePriestCover"));
	const auto* Page = Part(Priest, TEXT("NamePriestPage"));
	const auto* Ink = Part(Priest, TEXT("NamePriestInk"));
	if (!Test->TestTrue(TEXT("Articulated reader, lantern and ledger"), Body && Left && Right && Staff && Wick
		&& Book && Cover && Page && Ink && Wick == Part(Priest, TEXT("NamePriestCargo"))))
	{
		return true;
	}
	const FVector Point = Priest->GetActorLocation();
	const double Pitch = Staff->GetRelativeRotation().Pitch;
	const double OpenAngle = FMath::RadiansToDegrees(Cover->GetComponentQuat().AngularDistance(Book->GetComponentQuat()));
	const bool bLit = Wick->IsVisible();
	const bool bCarrying = Souls.Carrying(Run->Id);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectionCount() == 1 && Player->GetSelectedIds().Contains(Run->Id);
	};
	Camera->FocusGround(Point);
	if (Run->Phase <= 6 && !Test->TestTrue(TEXT("No light, inscription or reach before acceptance"),
		!bLit && !bCarrying && !Ink->IsVisible() && Pitch > -24. && Souls.Stored(0).IsEmpty()))
	{
		return true;
	}
	if (Run->Phase == 0)
	{
		const double PageAngle = FMath::RadiansToDegrees(Page->GetComponentQuat().AngularDistance(Book->GetComponentQuat()));
		Run->MinPage = FMath::Min(Run->MinPage, PageAngle);
		Run->MaxPage = FMath::Max(Run->MaxPage, PageAngle);
		if (Age >= 86)
		{
			Test->AddInfo(FString::Printf(TEXT("NamePriest page %.1f to %.1f upright staff %.1f"), Run->MinPage, Run->MaxPage, Pitch));
			Test->TestTrue(TEXT("Pages turn in the open book beside an upright staff"),
				Run->MaxPage - Run->MinPage > 25. && OpenAngle < 30. && FMath::Abs(Pitch) < 15.);
			Test->TestTrue(TEXT("Walk with the book"), Pick() && Player->Issue(ERealmOrderKind::Move, Center, 0, false) == R::Accepted);
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		const double Lead = Left->GetComponentLocation().Y - Right->GetComponentLocation().Y;
		Run->FootLead = FMath::Max(Run->FootLead, Lead);
		Run->FootTrail = FMath::Min(Run->FootTrail, Lead);
		if (Age >= 78)
		{
			Test->AddInfo(FString::Printf(TEXT("NamePriest boot offsets %.1f to %.1f"), Run->FootTrail, Run->FootLead));
			Test->TestTrue(TEXT("Alternate boots and arrive with book open"), Run->FootLead > 5. && Run->FootTrail < -5.
				&& FVector::Dist2D(Point, Center) < 2. && OpenAngle < 30.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 24)
	{
		const int32 Widths[] = {45, 100, 180};
		Test->TestTrue(TEXT("Pick the priest at each width"), Pick()
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			Run->Guard = Spawn(TEXT("NGT_U04"), Point + FVector(0., 601., 0.));
			Fog->RefreshCurrent();
			Test->TestTrue(TEXT("Guard struck down"), Combat->ScheduleImpact(1, Run->Guard, 114, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 5 && Age >= 39)
	{
		for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
		{
			if (It->DeathId == Run->Guard)
			{
				Run->Lamp = It->GetEntityId();
			}
		}
		const auto* Lamp = Registry->Find(Run->Lamp);
		if (!Test->TestTrue(TEXT("Visible ground lamp beyond reach"), Lamp && !Lamp->IsHidden()
			&& FMath::IsNearlyEqual(FVector::Dist2D(Point, Lamp->GetActorLocation()), 601., .01)))
		{
			return true;
		}
		Test->TestTrue(TEXT("Reject 601 cm without consuming lamp or cooldown"),
			Player->UseAbility(TEXT("NGT_A09"), Run->Lamp) == R::InvalidTarget
			&& Registry->Find(Run->Lamp) == Lamp && !Souls.Cooldown(Run->Id) && Router->GetQueue(Run->Id).IsEmpty());
		Next();
	}
	else if (Run->Phase == 6 && Age >= 16)
	{
		const auto* Lamp = Registry->Find(Run->Lamp);
		if (!Test->TestNotNull(TEXT("Rejected lamp remains"), Lamp))
		{
			return true;
		}
		// Shift only the priest one centimetre to exercise the inclusive range boundary.
		Priest->SetActorLocation(Lamp->GetActorLocation() - FVector(0., 600., 0.));
		if (!Test->TestTrue(TEXT("Collect at exactly six metres"),
			FVector::Dist2D(Priest->GetActorLocation(), Lamp->GetActorLocation()) == 600.
			&& Player->UseAbility(TEXT("NGT_A09"), Run->Lamp) == R::Accepted))
		{
			return true;
		}
		const auto& Orders = Router->GetQueue(Run->Id);
		Test->TestTrue(TEXT("One lamp transfers into custody for the automatic trip home"),
			!Registry->Find(Run->Lamp) && Souls.Carrying(Run->Id) && Souls.Cooldown(Run->Id) == 40 && Souls.Stored(0).IsEmpty()
			&& Orders.Num() == 1 && Orders[0].Kind == ERealmOrderKind::Move
			&& Orders[0].Destination.Equals(TowerAt - FVector(450., 0., 0.), .1));
		Test->AddInfo(FString::Printf(TEXT("NamePriest rejected 601 accepted 600 cooldown %d"), Souls.Cooldown(Run->Id)));
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->Reach = FMath::Min(Run->Reach, Pitch);
		Run->bLit |= bLit && bCarrying;
		if (Age >= 19)
		{
			Test->AddInfo(FString::Printf(TEXT("NamePriest reach %.1f lit %d"), Run->Reach, Run->bLit));
			Test->TestTrue(TEXT("Reach out, light staff and keep original record in transit"),
				Run->Reach < -24. && Run->bLit && bCarrying && !Ink->IsVisible() && Souls.Stored(0).IsEmpty());
			Next();
		}
	}
	else if (Run->Phase == 8)
	{
		const double Range = FVector::Dist2D(Point, TowerAt);
		if (bCarrying)
		{
			Run->Closed = FMath::Max(Run->Closed, OpenAngle);
			if (!Test->TestTrue(TEXT("Escort with the lamp lit and no early entry"),
				bLit && !Ink->IsVisible() && Souls.Stored(0).IsEmpty() && !Registry->Find(Run->Lamp)))
			{
				return true;
			}
			if (Age > 120)
			{
				Test->AddError(FString::Printf(TEXT("Automatic return stalled %.1f cm from tower"), Range));
				return true;
			}
		}
		else
		{
			const auto Entries = Souls.Stored(0);
			Test->AddInfo(FString::Printf(TEXT("NamePriest closed %.1f delivery %.1f stored %d"), Run->Closed, Range, Entries.Num()));
			Test->TestTrue(TEXT("Book closes en route, guard enters ledger at tower"),
				Run->Closed > 145. && Range <= 500. && Entries.Num() == 1 && Entries[0].DeathId == Run->Guard
				&& Entries[0].Definition == TEXT("NGT_U04") && !Souls.Cooldown(Run->Id));
			Next();
		}
	}
	else if (Run->Phase == 9)
	{
		if (!Run->bInscribed && Ink->IsVisible() && !bLit && OpenAngle < 30.)
		{
			Run->bInscribed = true;
			Test->AddInfo(FString::Printf(TEXT("NamePriest ink visible step %lld cover %.1f"), Step, OpenAngle));
		}
		if (Age >= 40)
		{
			Test->TestTrue(TEXT("Handoff extinguishes staff, opens book and adds a line"),
				Run->bInscribed && !bLit && !bCarrying && OpenAngle < 30. && !Ink->IsVisible());
			Test->TestTrue(TEXT("Consumed lamp cannot be recovered again"),
				Player->UseAbility(TEXT("NGT_A09"), Run->Lamp) == R::InvalidTarget && !Souls.Cooldown(Run->Id));
			// The tower sweeps its fifteen-metre radius every two seconds, including after a priest dies.
			Test->TestTrue(TEXT("Leave tower collection radius"), Player->Issue(ERealmOrderKind::Move, Center, 0, false) == R::Accepted);
			Next();
		}
	}
	else if (Run->Phase == 10 && Age >= 105)
	{
		Test->TestTrue(TEXT("No phantom cargo after stale request"), !bLit && !bCarrying && !Ink->IsVisible()
			&& FVector::Dist2D(Point, Center) < 2. && Pick());
		Test->TestTrue(TEXT("Nonlethal strike"), Combat->ScheduleImpact(1, Run->Id, 80, Step + 1));
		Next();
	}
	else if (Run->Phase == 11)
	{
		Run->Recoil = FMath::Max(Run->Recoil, Body->GetRelativeRotation().Pitch);
		if (Age >= 25)
		{
			Test->AddInfo(FString::Printf(TEXT("NamePriest recoil %.1f HP %d"), Run->Recoil, Priest->GetHealth()));
			Test->TestTrue(TEXT("Priest recoils and remains selected"), Run->Recoil > 5.
				&& Priest->GetHealth() == 152 && Player->GetSelectedIds().Contains(Run->Id));
			Test->TestTrue(TEXT("Lethal strike"), Combat->ScheduleImpact(1, Run->Id, 152, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmNamePriestView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveNamePriest(this, MakeShared<FNamePriestRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightmareView, "GardenOfRealms.Art.NightmareViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FNightmareRun
{
	FArtFrameSample Timing;
	FString Prefix;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	uint32 First = 0;
	uint32 Later = 0;
	FVector Goal = FVector::ZeroVector;
	FVector Front[2] = {};
	FQuat Mane[2] = {FQuat::Identity, FQuat::Identity};
	double Paw = 0.;
	double Gallop[2] = {};
	double Raised[2] = {};
	double Lean = 0.;
	double Throw = 0.;
	double Recoil = 0.;
	bool bLeveled = false;
	bool bFallen = false;
	double MinMountZ = DBL_MAX;
	double MinRiderZ = DBL_MAX;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveNightmare, FAutomationTestBase*, Test, TSharedPtr<FNightmareRun>, Run);

bool FObserveNightmare::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 80.)
	{
		Test->AddError(FString::Printf(TEXT("Nightmare timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const FVector Center(-100., -11400., 0.);
	auto Spawn = [&](uint8 Seat, FName Type, FVector At)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Spawned = World->SpawnActor<ARealmUnit>(At, FRotator::ZeroRotator);
		const uint32 Id = Spawned->Initialize(Seat, Type);
		Spawned->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Spawned, Data);
		return Id;
	};
	if (!Run->Id)
	{
		// The stationary harvesters must stay on their two contact points.
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		const FVector Begin = Center - FVector(0., 1920., 0.);
		Run->Id = Spawn(0, TEXT("NGT_U07"), Begin);
		Fog->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmNightmareFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Begin);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Nightmare phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 4))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Owner, FName Tag)
	{
		const auto Found = Owner->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
	};
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (Run->Phase == 10)
	{
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("NightmareRemnant")))
			{
				continue;
			}
			++Remnants;
			const auto* Mount = Part(*It, TEXT("NightmareBody"));
			const auto* Fallen = Part(*It, TEXT("NightmareRider"));
			if (Mount && Fallen)
			{
				Run->MinMountZ = FMath::Min(Run->MinMountZ, Mount->GetRelativeLocation().Z);
				Run->MinRiderZ = FMath::Min(Run->MinRiderZ, Fallen->GetRelativeLocation().Z);
			}
			Run->bFallen |= Mount && Fallen && !It->GetActorEnableCollision()
				&& Mount->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Mount->CanEverAffectNavigation()
				&& Mount->GetRelativeLocation().Z < 120. && Fallen->GetRelativeLocation().Z < 160.
				&& FMath::Abs(Mount->GetRelativeRotation().Roll) > 80.;
		}
		Test->TestTrue(TEXT("At most one fallen mount"), Remnants <= 1);
		if (Age >= 45)
		{
			int32 Lamps = 0;
			for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
			{
				Lamps += It->DeathId == Run->Id;
			}
			const bool bSelected = Player->GetSelectedIds().Contains(Run->Id);
			Test->AddInfo(FString::Printf(TEXT("Nightmare fall mount %.1f rider %.1f fallen %d remnants %d live %d lamps %d selected %d"),
				Run->MinMountZ, Run->MinRiderZ, Run->bFallen, Remnants, Unit != nullptr, Lamps, bSelected));
			Test->TestTrue(TEXT("Rider and mount fall together without collision or navigation"), Run->bFallen);
			Test->TestEqual(TEXT("Remnant expires"), Remnants, 0);
			Test->TestNull(TEXT("Dead rider leaves registry"), Unit);
			Test->TestEqual(TEXT("Dead rider leaves one lamp"), Lamps, 1);
			Test->TestFalse(TEXT("Dead rider leaves selection"), bSelected);
			Run->Timing.Report(Test, TEXT("NGT_U07"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live nightmare cavalry"), Unit))
	{
		return true;
	}
	const auto* Body = Part(Unit, TEXT("NightmareBody"));
	const auto* Rider = Part(Unit, TEXT("NightmareRider"));
	const auto* Arm = Part(Unit, TEXT("NightmareArm"));
	const auto* Lance = Part(Unit, TEXT("NightmareLance"));
	const auto* Javelin = Part(Unit, TEXT("NightmareJavelin"));
	const UStaticMeshComponent* Hooves[] = {Part(Unit, TEXT("NightmareHoofFL")), Part(Unit, TEXT("NightmareHoofFR")),
		Part(Unit, TEXT("NightmareHoofBL")), Part(Unit, TEXT("NightmareHoofBR"))};
	const UStaticMeshComponent* Manes[] = {Part(Unit, TEXT("NightmareManeL")), Part(Unit, TEXT("NightmareManeR"))};
	if (!Test->TestTrue(TEXT("Articulated nightmare and throwing hand"), Body && Rider && Arm && Lance && Javelin
		&& Hooves[0] && Hooves[1] && Hooves[2] && Hooves[3] && Manes[0] && Manes[1] && Arm->DoesSocketExist(TEXT("Hand_R"))))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	const double Pitch = Lance->GetRelativeRotation().Pitch;
	const double SeatPitch = Rider->GetRelativeRotation().Pitch;
	const FVector Hand = Arm->GetSocketLocation(TEXT("Hand_R"));
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Charge = [&](FVector End, uint8 Layer)
	{
		FRealmOrder Order;
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = TEXT("NGT_A07");
		Order.UnitIds = {Run->Id};
		Order.Destination = End;
		Order.RoadLayer = Layer;
		return Router->Submit(0, Order);
	};
	if (Run->Phase <= 4 || Run->Phase == 8)
	{
		Camera->FocusGround(Point);
	}
	if (Run->Phase == 0)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Hoof = Hooves[I]->GetRelativeLocation();
			if (Run->Front[I].IsZero())
			{
				Run->Front[I] = Hoof;
				Run->Mane[I] = Manes[I]->GetRelativeRotation().Quaternion();
			}
			Run->Paw = FMath::Max(Run->Paw, FVector::Dist(Hoof, Run->Front[I]));
		}
		if (Age >= 76)
		{
			Test->AddInfo(FString::Printf(TEXT("Nightmare idle paw %.1f lance %.1f"), Run->Paw, Pitch));
			Test->TestTrue(TEXT("Paw the ground before the march"), Run->Paw > 4. && FMath::Abs(Pitch) < 8.);
			Test->TestTrue(TEXT("Ride along the bank"), Pick()
				&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
			Next();
		}
	}
	else if (Run->Phase == 1)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const double Left = Hooves[2 * I]->GetComponentLocation().Z;
			const double Right = Hooves[2 * I + 1]->GetComponentLocation().Z;
			const double Height = Left - Right;
			Test->TestTrue(TEXT("Supporting hoof stays on flat ground"), FMath::IsNearlyEqual(
				FMath::Min(Left, Right) + Hooves[2 * I]->GetStaticMesh()->GetBoundingBox().Min.Z, Point.Z, .6));
			Run->Gallop[I] = FMath::Max(Run->Gallop[I], FMath::Abs(Height));
			const double Turn = Run->Mane[I].AngularDistance(Manes[I]->GetRelativeRotation().Quaternion());
			Run->Raised[I] = FMath::Max(Run->Raised[I], FMath::RadiansToDegrees(Turn));
		}
		Run->Lean = FMath::Min(Run->Lean, SeatPitch);
		if (Age >= 74)
		{
			Test->AddInfo(FString::Printf(TEXT("Nightmare hoof deltas %.1f %.1f mane turns %.1f %.1f rider %.1f"),
				Run->Gallop[0], Run->Gallop[1], Run->Raised[0], Run->Raised[1], Run->Lean));
			Test->TestTrue(TEXT("Four-leg gait, both manes stream and rider leans low"), Run->Gallop[0] > 7.
				&& Run->Gallop[1] > 7. && Run->Raised[0] > 6. && Run->Raised[1] > 6. && Run->Lean < -9.
				&& FVector::Dist2D(Point, Center) < 110.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 24)
	{
		const int32 Widths[] = {45, 100, 180};
		Test->TestTrue(TEXT("Pick the rider at each width"), Pick()
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			Camera->FocusGround(Point + FVector(0., 445., 0.));
			Run->First = Spawn(1, TEXT("FED_U01"), Point + FVector(0., 890., 0.));
			Fog->RefreshCurrent();
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		if (Javelin->IsVisible())
		{
			Run->Throw = FMath::Max(Run->Throw, Javelin->GetComponentLocation().Y - Hand.Y);
		}
		if (Age >= 24)
		{
			auto* Cart = Cast<ARealmUnit>(Registry->Find(Run->First));
			if (!Test->TestNotNull(TEXT("Target for two javelins"), Cart))
			{
				return true;
			}
			Test->AddInfo(FString::Printf(TEXT("Nightmare throw %.1f cart HP %d"), Run->Throw, Cart->GetHealth()));
			Test->TestTrue(TEXT("Two light attacks without charge"), Run->Throw > 90. && Cart->GetHealth() == 292
				&& !Unit->CombatSkillCooldown());
			Cart->Destroy();
			Next();
		}
	}
	else if (Run->Phase == 6 && Age >= 26)
	{
		const FVector End = Point + FVector(0., 700., 0.);
		Test->TestTrue(TEXT("Javelin returned, reject 701 cm and wrong level without animation"),
			Javelin->IsVisible() && FVector::Dist(Javelin->GetComponentLocation(), Hand) < 65.
			&& Charge(End + FVector(0., 1., 0.), 0) != ERealmOrderResult::Accepted
			&& Charge(End, 1) != ERealmOrderResult::Accepted && !Unit->CombatSkillCooldown()
			&& Unit->GetActorLocation().Equals(Point, .1) && !Combat->VisibleCastHeading(Run->Id, 0));
		// Reverse spawn order. Only the first circle intersected along the path may take the fixed hit.
		Run->Later = Spawn(1, TEXT("FED_U01"), Point + FVector(170., 412., 0.));
		Run->First = Spawn(1, TEXT("FED_U01"), Point + FVector(-170., 226., 0.));
		Fog->RefreshCurrent();
		if (!Test->TestTrue(TEXT("Legal seven-metre charge"), Charge(End, 0) == ERealmOrderResult::Accepted))
		{
			return true;
		}
		Test->TestTrue(TEXT("Charge lands, publishes heading and starts nineteen seconds of cooldown"),
			Unit->GetActorLocation().Equals(End, .1) && Unit->CombatSkillCooldown() == 380
			&& Combat->VisibleCastHeading(Run->Id, 0) == 9001 && Charge(End + FVector(0., 350., 0.), 0) != ERealmOrderResult::Accepted);
		// Continue through the line. A move order keeps automatic fire out of the damage sample.
		Run->Goal = End + FVector(0., 1350., 0.);
		FRealmOrder Ride;
		Ride.Kind = ERealmOrderKind::Move;
		Ride.UnitIds = {Run->Id};
		Ride.Sequence = Router->LastConsumed(0) + 1;
		Ride.Destination = Run->Goal;
		Test->TestTrue(TEXT("Ride through without firing"), Router->Submit(0, Ride) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 7)
	{
		if (!Run->bLeveled && FMath::Abs(Pitch + 12.) < 2.5 && SeatPitch < -19.)
		{
			Run->bLeveled = true;
			Test->AddInfo(FString::Printf(TEXT("Nightmare leveled lance %.1f rider %.1f step %lld"), Pitch, SeatPitch, Step));
		}
		auto* First = Cast<ARealmUnit>(Registry->Find(Run->First));
		auto* Later = Cast<ARealmUnit>(Registry->Find(Run->Later));
		if (!Test->TestTrue(TEXT("Both harvesters remain"), First && Later))
		{
			return true;
		}
		if (Age >= 2 && !Test->TestTrue(TEXT("Only one 45-point charge hit"), First->GetHealth() == 295 && Later->GetHealth() == 340))
		{
			return true;
		}
		if (Age >= 22)
		{
			Test->AddInfo(FString::Printf(TEXT("Nightmare contacts HP %d and %d cooldown %d"),
				First->GetHealth(), Later->GetHealth(), Unit->CombatSkillCooldown()));
			Test->TestTrue(TEXT("Shoulder lance levels once, cue expires"), Run->bLeveled && !Combat->VisibleCastHeading(Run->Id, 0));
			First->Destroy();
			Later->Destroy();
			Next();
		}
	}
	else if (Run->Phase == 8 && Age >= 45)
	{
		Test->TestTrue(TEXT("Arrive and recover the lance"), FVector::Dist2D(Point, Run->Goal) < 110.
			&& FMath::Abs(Pitch) < 8. && FMath::Abs(SeatPitch) < 10. && Pick());
		Test->TestTrue(TEXT("Nonlethal strike"), Combat->ScheduleImpact(1, Run->Id, 80, Step + 1));
		Next();
	}
	else if (Run->Phase == 9)
	{
		Run->Recoil = FMath::Max(Run->Recoil, Body->GetRelativeRotation().Pitch);
		if (Age >= 26)
		{
			Test->AddInfo(FString::Printf(TEXT("Nightmare recoil %.1f HP %d"), Run->Recoil, Unit->GetHealth()));
			Test->TestTrue(TEXT("Rider recoils and remains selected"), Run->Recoil > 3. && Unit->GetHealth() == 202
				&& Player->GetSelectedIds().Contains(Run->Id));
			Test->TestTrue(TEXT("Lethal strike"), Combat->ScheduleImpact(1, Run->Id, 202, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmNightmareView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveNightmare(this, MakeShared<FNightmareRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightInfantryView, "GardenOfRealms.Art.NightInfantryViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FNightInfantryRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[3] = {};
	uint32 Flanks[2] = {};
	uint32 Targets[3] = {};
	bool bLeft[3] = {};
	bool bRight[3] = {};
	bool bHit[3] = {};
	bool bFell[3] = {};
	double Shot[3] = {};
	double CastTravel[3] = {};
	double ShieldY = 0.;
	double HookX = 0.;
	bool bDrawn = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveNightInfantry, FAutomationTestBase*, Test, TSharedPtr<FNightInfantryRun>, Run);

bool FObserveNightInfantry::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 75.)
	{
		Test->AddError(FString::Printf(TEXT("NightInfantry timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Nav->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const FVector Center(-100., -11400., 0.);
	const FName Types[] = {TEXT("NGT_U03"), TEXT("NGT_U04"), TEXT("NGT_U05")};
	const FName Sockets[] = {TEXT("Hand_R"), TEXT("Muzzle"), TEXT("Arrow")};
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Seat ? 5000 : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		return Id;
	};
	if (!Run->Ids[0])
	{
		// Keep the three unarmed targets stationary through both five-second effects.
		for (auto* Strategy : TInlineComponentArray<URealmAIStrategyComponent*>(Mode))
		{
			Nav->AfterVision.RemoveAll(Strategy);
		}
		for (int32 I = 0; I < 3; ++I)
		{
			Run->Ids[I] = Spawn(0, Types[I], Center + FVector((I - 1) * 740., -840., 0.));
		}
		Fog->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmNightInfantryFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center - FVector(0., 840., 0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("NightInfantry phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Tag)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 12)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("NightInfantryRemnant")))
			{
				continue;
			}
			++Count;
			Test->TestFalse(TEXT("Nonblocking fallen infantry"), It->GetActorEnableCollision());
			const int32 I = It->ActorHasTag(Types[0]) ? 0 : It->ActorHasTag(Types[1]) ? 1 : 2;
			const auto* Body = Part(*It, TEXT("NightBody"));
			const auto* Weapon = Part(*It, TEXT("NightWeapon"));
			const auto* Bolt = Part(*It, TEXT("NightBolt"));
			const auto* Link = Part(*It, TEXT("NightLink"));
			if (Body && Weapon && Bolt && Age >= 14 && Age <= 22)
			{
				Run->bFell[I] |= !Bolt->IsVisible() && (!Link || !Link->IsVisible())
					&& Body->GetRelativeLocation().Z < 75. && Weapon->GetRelativeLocation().Z < 85.
					&& FMath::Abs(Body->GetRelativeRotation().Pitch) > 65.
					&& Weapon->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
			}
		}
		if (Age >= 43)
		{
			Test->TestEqual(TEXT("All three remnants cleared"), Count, 0);
			for (int32 I = 0; I < 3; ++I)
			{
				int32 Lamps = 0;
				for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
				{
					Lamps += It->DeathId == Run->Ids[I];
				}
				Test->TestEqual(Types[I].ToString() + TEXT(" one surviving soul lamp"), Lamps, 1);
				Test->TestTrue(Types[I].ToString() + TEXT(" dropped gear and cleared selection"), Run->bFell[I]
					&& !Registry->Find(Run->Ids[I]) && !Player->GetSelectedIds().Contains(Run->Ids[I]));
			}
			Run->Timing.Report(Test, TEXT("NGT_U03-U05"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	ARealmUnit* Units[3];
	ARealmUnit* Targets[3] = {};
	for (int32 I = 0; I < 3; ++I)
	{
		auto* Unit = Units[I] = Cast<ARealmUnit>(Registry->Find(Run->Ids[I]));
		if (!Test->TestNotNull(Types[I].ToString(), Unit))
		{
			return true;
		}
		const auto* Body = Part(Unit, TEXT("NightBody"));
		const auto* Left = Part(Unit, TEXT("NightBootL"));
		const auto* Right = Part(Unit, TEXT("NightBootR"));
		const auto* Weapon = Part(Unit, TEXT("NightWeapon"));
		const auto* Bolt = Part(Unit, TEXT("NightBolt"));
		if (!Test->TestTrue(Types[I].ToString() + TEXT(" articulated infantry"), Body && Left && Right && Weapon
			&& Bolt && Weapon->DoesSocketExist(Sockets[I])))
		{
			return true;
		}
		if (Run->Phase == 1)
		{
			const double Stride = Left->GetComponentLocation().Y - Right->GetComponentLocation().Y;
			Run->bLeft[I] |= Stride > 15.;
			Run->bRight[I] |= Stride < -15.;
		}
		if (I == 2)
		{
			const auto* Hook = Part(Unit, TEXT("NightHook"));
			if (!Test->TestNotNull(TEXT("Bow hook"), Hook))
			{
				return true;
			}
			const double X = Weapon->GetComponentTransform().InverseTransformPosition(Hook->GetComponentLocation()).X;
			if (Run->Phase == 0)
			{
				Run->HookX = X;
			}
			else if (Run->Phase == 10 && Age < 12)
			{
				Run->bDrawn |= X < Run->HookX - 4.;
			}
		}
		if (Run->Phase >= 8 && Run->Phase <= 10)
		{
			Targets[I] = Cast<ARealmUnit>(Registry->Find(Run->Targets[I]));
			if (!Test->TestNotNull(TEXT("Live practice target"), Targets[I]))
			{
				return true;
			}
			const FVector Delta = Bolt->GetComponentLocation() - Weapon->GetSocketLocation(Sockets[I]);
			if (Bolt->IsVisible() && (I != 2 || Delta.Z > 40.))
			{
				if (Run->Phase == 8)
				{
					Run->Shot[I] = FMath::Max(Run->Shot[I], Delta.Y);
				}
				else if (Run->Phase == 8 + I && Age <= 12)
				{
					Run->CastTravel[I] = FMath::Max(Run->CastTravel[I], Delta.Y);
				}
			}
		}
		if (Run->Phase == 11)
		{
			Run->bHit[I] |= Body->GetRelativeRotation().Pitch > 3.;
		}
	}
	const auto* Shield = Part(Units[0], TEXT("NightShield"));
	const auto* Link = Part(Units[0], TEXT("NightLink"));
	if (!Test->TestTrue(TEXT("Bone shield and formation glyph"), Shield && Link))
	{
		return true;
	}
	auto Pick = [&](int32 I, bool bToggle = false)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Units[I]->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, bToggle, false);
		return Player->GetSelectedIds().Contains(Run->Ids[I]) && (bToggle || Player->GetSelectedIds().Num() == 1);
	};
	auto Use = [&](int32 I)
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.UnitIds = {Run->Ids[I]};
		Order.TargetEntityId = Run->Targets[I];
		Order.DefinitionId = I == 1 ? TEXT("NGT_A04") : TEXT("NGT_A05");
		Test->TestTrue(Order.DefinitionId.ToString() + TEXT(" accepted"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		Test->TestEqual(TEXT("Rightward skill cue"), int32(Combat->VisibleCastHeading(Run->Ids[I], 0)), 9001);
		Order.Sequence = Router->LastConsumed(0) + 1;
		Test->TestTrue(TEXT("Immediate repeat rejected"), Router->Submit(0, Order) != ERealmOrderResult::Accepted);
	};
	if (Run->Phase <= 4)
	{
		Camera->FocusGround(Units[1]->GetActorLocation());
	}
	if (Run->Phase == 0 && Age >= 26)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector Goal = Center + FVector((I - 1) * 740., 0., 0.);
			Test->TestTrue(Types[I].ToString() + TEXT(" move selected unit"), Pick(I)
				&& Player->Issue(ERealmOrderKind::Move, Goal, 0, false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1 && Age >= 54)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" alternating steps to destination"), Run->bLeft[I] && Run->bRight[I]
				&& FMath::Abs(Units[I]->GetActorLocation().Y - Center.Y) < 105.);
		}
		Next();
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 20)
	{
		const int32 Width[] = {45, 100, 180};
		Test->TestTrue(TEXT("Separate picks at all three widths"), Pick(0) && Pick(1) && Pick(2)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Width[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			const FVector Hold = Units[0]->GetActorLocation();
			Camera->FocusGround(Hold);
			Run->Flanks[0] = Spawn(0, Types[0], Hold - FVector(360., 0., 0.));
			Run->Flanks[1] = Spawn(0, Types[0], Hold - FVector(0., 361., 0.));
			Fog->RefreshCurrent();
		}
		Next();
	}
	else if (Run->Phase == 5 && Age >= 18)
	{
		Test->TestTrue(TEXT("Only one neighbor in range"), Pick(0) && !Units[0]->InShieldWall() && !Link->IsVisible());
		Run->ShieldY = Shield->GetRelativeLocation().Y;
		Registry->Find(Run->Flanks[1])->SetActorLocation(Units[0]->GetActorLocation() - FVector(0., 360., 0.));
		Test->TestTrue(TEXT("Wall impact"), Combat->ScheduleImpact(1, Run->Ids[0], 20, Step + 1));
		Next();
	}
	else if (Run->Phase == 6 && Age >= 25)
	{
		Test->AddInfo(FString::Printf(TEXT("NightInfantry wall shield %.1f to %.1f HP %d"),
			Run->ShieldY, Shield->GetRelativeLocation().Y, Units[0]->GetHealth()));
		Test->TestTrue(TEXT("Two neighbors at 360 cm close the shield and reduce damage to 18"),
			Units[0]->InShieldWall() && Link->IsVisible() && Shield->GetRelativeLocation().Y > Run->ShieldY + 8.
			&& Units[0]->GetHealth() == 105);
		Registry->Find(Run->Flanks[1])->SetActorLocation(Units[0]->GetActorLocation() - FVector(0., 361., 0.));
		Test->TestTrue(TEXT("Open impact"), Combat->ScheduleImpact(1, Run->Ids[0], 20, Step + 1));
		Next();
	}
	else if (Run->Phase == 7 && Age >= 18)
	{
		Test->TestTrue(TEXT("Moving one neighbor to 361 cm clears the link and restores full damage"),
			!Units[0]->InShieldWall() && !Link->IsVisible() && Units[0]->GetHealth() == 85
			&& FMath::IsNearlyEqual(Shield->GetRelativeLocation().Y, Run->ShieldY, .5));
		for (uint32 Id : Run->Flanks)
		{
			Registry->Find(Id)->Destroy();
		}
		const FName Victims[] = {TEXT("FED_U01"), TEXT("EMR_U09"), TEXT("FED_U09")};
		for (int32 I = 0; I < 3; ++I)
		{
			Run->Targets[I] = Spawn(1, Victims[I], Units[I]->GetActorLocation() + FVector(0., 1100., I == 2 ? 1200. : 0.));
		}
		Fog->RefreshCurrent();
		Camera->FocusGround(Center + FVector(360., 550., 0.));
		Next();
	}
	else if (Run->Phase == 8 && Age >= 17)
	{
		const int32 Expected[] = {4987, 4918, 4944};
		for (int32 I = 0; I < 3; ++I)
		{
			Test->AddInfo(FString::Printf(TEXT("NightInfantry %s first hit HP %d travel %.1f"),
				*Types[I].ToString(), Targets[I]->GetHealth(), Run->Shot[I]));
			Test->TestEqual(Types[I].ToString() + TEXT(" first unmodified hit"), Targets[I]->GetHealth(), Expected[I]);
			Test->TestTrue(Types[I].ToString() + TEXT(" visible bolt toward target"), Run->Shot[I] > 80.);
		}
		Camera->FocusGround(Units[1]->GetActorLocation() + FVector(0., 550., 0.));
		Use(1);
		Test->TestTrue(TEXT("Five second shatter"), Targets[1]->ShatterSteps() == 100 && Units[1]->CombatSkillCooldown() == 400);
		Next();
	}
	else if (Run->Phase == 9 && Age >= 33)
	{
		// Cast before the second piercing shot. The cast itself must not deal a second hit.
		Test->AddInfo(FString::Printf(TEXT("NightInfantry shatter travel %.1f HP %d steps %d"),
			Run->CastTravel[1], Targets[1]->GetHealth(), Targets[1]->ShatterSteps()));
		Test->TestTrue(TEXT("Shatter fires independently and boosts the next hit to 99"),
			Run->CastTravel[1] > 80. && Targets[1]->GetHealth() == 4819 && Targets[1]->ShatterSteps() > 0);
		Camera->FocusGround(Units[2]->GetActorLocation() + FVector(380., 550., 0.));
		Use(2);
		Test->TestTrue(TEXT("Five second wing lock"), Targets[2]->AirSlowPercent() == 25
			&& Targets[2]->AirSlowSteps() == 100 && Units[2]->CombatSkillCooldown() == 320);
		Next();
	}
	else if (Run->Phase == 10)
	{
		if (Age > 26)
		{
			Camera->FocusGround(Center + FVector(360., 550., 0.));
		}
		if (Age >= 106)
		{
			Test->AddInfo(FString::Printf(TEXT("NightInfantry lock travel %.1f hook %d height %.1f HEAVY HP %d AIR HP %d"),
				Run->CastTravel[2], int32(Run->bDrawn), Targets[2]->GetActorLocation().Z, Targets[1]->GetHealth(), Targets[2]->GetHealth()));
			Test->TestTrue(TEXT("Hook retracts and bolt rises during wing lock"),
				Run->bDrawn && Run->CastTravel[2] > 80. && FMath::IsNearlyEqual(Targets[2]->GetActorLocation().Z, 1200., 1.));
			Test->TestTrue(TEXT("Both effects expire during cooldown"), !Targets[1]->ShatterSteps() && !Targets[2]->AirSlowPercent()
				&& Units[1]->CombatSkillCooldown() > 0 && Units[2]->CombatSkillCooldown() > 0);
			Test->TestEqual(TEXT("Only the two marked strikes get the bonus"), Targets[1]->GetHealth(), 4638);
			Test->TestEqual(TEXT("Wing lock adds no damage to five air hits"), Targets[2]->GetHealth(), 4720);
			for (int32 I = 0; I < 3; ++I)
			{
				Targets[I]->Destroy();
				Test->TestTrue(TEXT("Nonlethal impact"), Combat->ScheduleImpact(1, Run->Ids[I], 20, Step + 1));
			}
			Camera->FocusGround(Center);
			Next();
		}
	}
	else if (Run->Phase == 11 && Age >= 24)
	{
		Test->TestTrue(TEXT("Select all three before the final blow"), Pick(0) && Pick(1, true) && Pick(2, true)
			&& Player->GetSelectedIds().Num() == 3);
		const int32 Expected[] = {65, 94, 85};
		for (int32 I = 0; I < 3; ++I)
		{
			const auto* Bolt = Part(Units[I], TEXT("NightBolt"));
			const auto* Weapon = Part(Units[I], TEXT("NightWeapon"));
			Test->TestTrue(Types[I].ToString() + TEXT(" recoils and reloads"), Run->bHit[I] && Units[I]->GetHealth() == Expected[I]
				&& Bolt->IsVisible() && FVector::Dist(Bolt->GetComponentLocation(), Weapon->GetSocketLocation(Sockets[I])) < 85.);
			Test->TestTrue(TEXT("Lethal impact"), Combat->ScheduleImpact(1, Run->Ids[I], 500, Step + 1));
		}
		Next();
	}
	return false;
}

bool FRealmNightInfantryView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveNightInfantry(this, MakeShared<FNightInfantryRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldInfantryView, "GardenOfRealms.Art.EmeraldInfantryViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FEmeraldInfantryRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[3] = {};
	uint32 Targets[4] = {};
	bool bMoved[3] = {};
	bool bStruck[3] = {};
	bool bHit[3] = {};
	bool bFell[3] = {};
	bool bPlanted = false;
	bool bPair = false;
	bool bPierced = false;
	FVector Anchor = FVector::ZeroVector;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveEmeraldInfantry, FAutomationTestBase*, Test, TSharedPtr<FEmeraldInfantryRun>, Run);

bool FObserveEmeraldInfantry::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("EmeraldInfantry timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	const FName Types[] = {TEXT("EMR_U03"), TEXT("EMR_U04"), TEXT("EMR_U05")};
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Unit = World->SpawnActor<ARealmUnit>(Point,FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Seat ? 5000 : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		return Id;
	};
	if (!Run->Ids[0])
	{
		for (int32 I = 0; I < 3; ++I)
		{
			Run->Ids[I] = Spawn(0,Types[I],Center + FVector((I - 1) * 740.,-840.,0.));
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmEmeraldInfantryFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center - FVector(0.,840.,0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("EmeraldInfantry phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("EmeraldInfantryRemnant")))
			{
				continue;
			}
			++Count;
			Test->TestFalse(TEXT("Nonblocking remnant"), It->GetActorEnableCollision());
			const auto* Body = Part(*It, TEXT("EmeraldBody"));
			const auto* Arrow = Part(*It, TEXT("EmeraldArrow"));
			const int32 Index = It->ActorHasTag(Types[0]) ? 0 : It->ActorHasTag(Types[1]) ? 1 : 2;
			if (Body && Arrow && Age >= 15 && Age <= 19)
			{
				const auto* Gear = Part(*It, Index == 1 ? TEXT("EmeraldShield") : TEXT("EmeraldBow"));
				if (Gear)
				{
					const double Bottom = Gear->Bounds.Origin.Z - Gear->Bounds.BoxExtent.Z - It->GetActorLocation().Z;
					Test->AddInfo(FString::Printf(TEXT("Fallen %d gear bottom %.1f"), Index, Bottom));
					Run->bFell[Index] |= !Arrow->IsVisible() && Body->GetRelativeLocation().Z < 40.
						&& Body->GetRelativeRotation().Pitch < -70. && Bottom >= -5. && Bottom < 40.;
				}
			}
		}
		if (Age >= 38)
		{
			Test->TestEqual(TEXT("Remnants cleared"), Count, 0);
			for (int32 I = 0; I < 3; ++I)
			{
				Test->TestTrue(Types[I].ToString() + TEXT(" death and cleanup"), Run->bFell[I]
					&& !Registry->Find(Run->Ids[I]) && !Player->GetSelectedIds().Contains(Run->Ids[I]));
			}
			Run->Timing.Report(Test,TEXT("EMR_U03-U05"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	ARealmUnit* Units[3];
	for (int32 I = 0; I < 3; ++I)
	{
		Units[I] = Cast<ARealmUnit>(Registry->Find(Run->Ids[I]));
		if (!Test->TestNotNull(Types[I].ToString(),Units[I]))
		{
			return true;
		}
		auto* Body = Part(Units[I],TEXT("EmeraldBody"));
		if (!Test->TestNotNull(TEXT("Articulated body"), Body))
		{
			return true;
		}
		if (Run->Phase == 1)
		{
			Run->bMoved[I] |= Body->GetRelativeRotation().Pitch < -9.;
		}
		if (Run->Phase == 6)
		{
			const auto* Shaft = Part(Units[I], TEXT("EmeraldArrow"));
			const auto* Extra = Part(Units[I], TEXT("EmeraldExtra"));
			const auto* Root = Part(Units[I], TEXT("EmeraldRootL"));
			Run->bStruck[I] |= Shaft && Shaft->IsVisible() && Shaft->GetRelativeLocation().Size() > 100.
				&& (I != 2 || Shaft->GetComponentLocation().Z > 250.);
			Run->bPair |= Extra && Extra->IsVisible() && Extra->GetRelativeLocation().Size() > 100.;
			Run->bPlanted |= Root && Root->IsVisible() && Root->GetRelativeScale3D().X > .95;
			if (I == 2)
			{
				Run->bPierced |= Units[I]->CombatSkillCooldown() > 0;
			}
		}
		if (Run->Phase == 7)
		{
			const auto* Shield = Part(Units[I], TEXT("EmeraldShield"));
			Run->bHit[I] |= Shield ? Shield->GetRelativeScale3D().X < .8 : Body->GetRelativeRotation().Roll > 10.;
		}
	}
	Camera->FocusGround(Units[1]->GetActorLocation() + FVector(0.,Run->Phase == 6 ? 240. : 0.,0.));
	auto Pick = [&](int32 I)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Units[I]->GetActorLocation(),Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Ids[I]);
	};
	if (Run->Phase == 0 && Age >= 20)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector Goal = Center + FVector((I - 1) * 740.,0.,0.);
			Test->TestTrue(TEXT("Move selected infantry"), Pick(I)
				&& Player->Issue(ERealmOrderKind::Move,Goal,0,false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1 && Age >= 52)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" running stance"), Run->bMoved[I]
				&& FMath::Abs(Units[I]->GetActorLocation().Y - Center.Y) < 105.);
		}
		Next();
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 18)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Separate picks at three zoom levels"), Pick(0) && Pick(1) && Pick(2)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 20)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const FName Type(I == 2 ? TEXT("FED_U09") : TEXT("FED_U01"));
			Run->Targets[I] = Spawn(1, Type, Units[I]->GetActorLocation() + FVector(0., 700., I == 2 ? 1200. : 0.));
		}
		Run->Targets[3] = Spawn(1, TEXT("FED_U01"), Units[0]->GetActorLocation() + FVector(-255., 700., 0.));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Run->Anchor = Units[1]->GetActorLocation();
		for (int32 I = 0; I < 2; ++I)
		{
			FRealmOrder Skill;
			Skill.Kind = ERealmOrderKind::Ability;
			Skill.Sequence = Router->LastConsumed(0) + 1;
			Skill.UnitIds = {Run->Ids[I]};
			Skill.DefinitionId = I ? TEXT("EMR_A04") : TEXT("EMR_A03");
			Skill.TargetEntityId = I ? 0 : Run->Targets[0];
			Test->TestTrue(Skill.DefinitionId.ToString(), Router->Submit(0, Skill) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 6 && Age >= 50)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			auto* Target = Cast<ARealmUnit>(Registry->Find(Run->Targets[I]));
			if (!Test->TestNotNull(TEXT("Target survives"), Target))
			{
				return true;
			}
			Test->AddInfo(FString::Printf(TEXT("Emerald target %d HP %d"), I, Target->GetHealth()));
			Test->TestTrue(TEXT("Both ground lanes, adjacent volley target and aircraft hit"),
				I == 3 ? Target->GetHealth() == 4980 : Target->GetHealth() < 5000);
			Target->Destroy();
		}
		Test->TestTrue(TEXT("Split shot and elevated follow-up"), Run->bPair && Run->bPierced);
		Test->TestTrue(TEXT("Rooted in place"), Run->bPlanted && Units[1]->GetActorLocation().Equals(Run->Anchor)
			&& Router->Civilization->RootSteps(Run->Ids[1]) > 0);
		for (int32 I = 0; I < 3; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" shooting"), Run->bStruck[I]);
			Test->TestTrue(TEXT("Nonlethal hit"), Combat->ScheduleImpact(1, Run->Ids[I], 20, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 7 && Age >= 80)
	{
		const auto* Root = Part(Units[1], TEXT("EmeraldRootL"));
		Test->TestTrue(TEXT("Claws retract after 120 steps"), Root && !Root->IsVisible() && !Router->Civilization->RootSteps(Run->Ids[1]));
		Test->TestEqual(TEXT("Planted guard takes 13 damage"), Units[1]->GetHealth(), 118);
		for (int32 I = 0; I < 3; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" recoils"), Run->bHit[I]);
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1, Run->Ids[I], 500, Step + 1));
		}
		Next();
	}
	return false;
}

bool FRealmEmeraldInfantryView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveEmeraldInfantry(this, MakeShared<FEmeraldInfantryRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuInfantryView, "GardenOfRealms.Art.TaixuInfantryViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FTaixuInfantryRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[3] = {};
	uint32 Targets[3] = {};
	bool bMoved[3] = {};
	bool bStruck[3] = {};
	bool bHit[3] = {};
	bool bFell[3] = {};
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveTaixuInfantry, FAutomationTestBase*, Test, TSharedPtr<FTaixuInfantryRun>, Run);

bool FObserveTaixuInfantry::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("TaixuInfantry timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	const FName Types[] = {TEXT("TAI_U03"), TEXT("TAI_U04"), TEXT("TAI_U05")};
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Unit = World->SpawnActor<ARealmUnit>(Point,FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Seat ? 5000 : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		return Id;
	};
	if (!Run->Ids[0])
	{
		for (int32 I = 0; I < 3; ++I)
		{
			Run->Ids[I] = Spawn(0,Types[I],Center + FVector((I - 1) * 740.,-840.,0.));
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmTaixuInfantryFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center - FVector(0.,840.,0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("TaixuInfantry phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("TaixuInfantryRemnant")))
			{
				continue;
			}
			++Count;
			Test->TestFalse(TEXT("Nonblocking remnant"), It->GetActorEnableCollision());
			const auto* Body = Part(*It, TEXT("TaixuBody"));
			const auto* Blade = Part(*It, TEXT("TaixuBlade"));
			if (Body && Age >= 6 && Age <= 18)
			{
				if (Blade)
				{
					const int32 Index = It->ActorHasTag(Types[0]) ? 0 : 1;
					Run->bFell[Index] |= FMath::Abs(Blade->GetSocketLocation(TEXT("SwordTip")).Z - It->GetActorLocation().Z) < 1.
						&& Body->GetRelativeLocation().Z < 94.;
				}
				else
				{
					const auto Seals = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TaixuSeal"));
					Run->bFell[2] |= Seals.Num() == 2 && Body->GetRelativeLocation().Z < 94.
						&& FVector::Dist(CastChecked<UStaticMeshComponent>(Seals[0])->GetComponentLocation(),
							CastChecked<UStaticMeshComponent>(Seals[1])->GetComponentLocation()) > 275.;
				}
			}
		}
		if (Age >= 38)
		{
			Test->TestEqual(TEXT("Remnants cleared"), Count, 0);
			for (int32 I = 0; I < 3; ++I)
			{
				Test->TestTrue(Types[I].ToString() + TEXT(" death and cleanup"), Run->bFell[I]
					&& !Registry->Find(Run->Ids[I]) && !Player->GetSelectedIds().Contains(Run->Ids[I]));
			}
			Run->Timing.Report(Test,TEXT("TAI_U03-U05"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	ARealmUnit* Units[3];
	for (int32 I = 0; I < 3; ++I)
	{
		Units[I] = Cast<ARealmUnit>(Registry->Find(Run->Ids[I]));
		if (!Test->TestNotNull(Types[I].ToString(),Units[I]))
		{
			return true;
		}
		auto* Body = Part(Units[I],TEXT("TaixuBody"));
		if (!Test->TestNotNull(TEXT("Articulated body"), Body))
		{
			return true;
		}
		if (Run->Phase == 1)
		{
			Run->bMoved[I] |= Body->GetRelativeRotation().Pitch < -9.;
		}
		if (Run->Phase == 6 && Age < 14)
		{
			auto* Blade = Part(Units[I],TEXT("TaixuBlade"));
			const auto Seals = Units[I]->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TaixuSeal"));
			Run->bStruck[I] |= I < 2 ? Blade && Blade->GetSocketLocation(TEXT("SwordTip")).Y > Units[I]->GetActorLocation().Y + 175.
				: Seals.Num() == 2 && FVector::Dist(CastChecked<UStaticMeshComponent>(Seals[0])->GetComponentLocation(),
					CastChecked<UStaticMeshComponent>(Seals[1])->GetComponentLocation()) < 110.;
		}
		if (Run->Phase == 7)
		{
			Run->bHit[I] |= Body->GetRelativeRotation().Roll > 10.;
		}
	}
	Camera->FocusGround(Units[1]->GetActorLocation() + FVector(0.,Run->Phase == 6 ? 240. : 0.,0.));
	auto Pick = [&](int32 I)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Units[I]->GetActorLocation(),Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Ids[I]);
	};
	if (Run->Phase == 0 && Age >= 20)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector Goal = Center + FVector((I - 1) * 740.,0.,0.);
			Test->TestTrue(TEXT("Move selected disciple"), Pick(I)
				&& Player->Issue(ERealmOrderKind::Move,Goal,0,false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1 && Age >= 52)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" running stance"), Run->bMoved[I]
				&& FMath::Abs(Units[I]->GetActorLocation().Y - Center.Y) < 105.);
		}
		Next();
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 18)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Separate picks at three zoom levels"), Pick(0) && Pick(1) && Pick(2)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 20)
	{
		const FName Victims[] = {TEXT("FED_U01"), TEXT("FED_U06"), TEXT("FED_U09")};
		const FName Skills[] = {TEXT("TAI_A03"), TEXT("TAI_A04"), TEXT("TAI_A05")};
		for (int32 I = 0; I < 3; ++I)
		{
			Run->Targets[I] = Spawn(1,Victims[I],Units[I]->GetActorLocation() + FVector(0.,700.,I == 2 ? 1200. : 0.));
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		for (int32 I = 0; I < 3; ++I)
		{
			FRealmOrder Skill;
			Skill.Kind = ERealmOrderKind::Ability;
			Skill.Sequence = Router->LastConsumed(0) + 1;
			Skill.UnitIds = {Run->Ids[I]};
			Skill.DefinitionId = Skills[I];
			if (I == 0)
			{
				Skill.Destination = Registry->Find(Run->Targets[I])->GetActorLocation();
				Skill.Destination.Z = 0.;
			}
			else
			{
				Skill.TargetEntityId = Run->Targets[I];
			}
			const auto Result = Router->Submit(0,Skill);
			Test->TestTrue(Skills[I].ToString() + TEXT(" cast"), Result == ERealmOrderResult::Accepted
				&& Combat->VisibleCastHeading(Run->Ids[I],0) == 9001);
		}
		Next();
	}
	else if (Run->Phase == 6 && Age >= 22)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			auto* Target = Cast<ARealmUnit>(Registry->Find(Run->Targets[I]));
			if (!Test->TestNotNull(TEXT("Target survives"),Target))
			{
				return true;
			}
			Test->AddInfo(FString::Printf(TEXT("Taixu %s target HP %d break %d slow %d height %.1f"),
				*Types[I].ToString(),Target->GetHealth(),Target->ArmorBreakSteps(),Target->AirSlowPercent(),Target->GetActorLocation().Z));
			Test->TestTrue(Types[I].ToString() + TEXT(" action and cooldown"), Run->bStruck[I]
				&& !Combat->VisibleCastHeading(Run->Ids[I],0) && Router->Civilization->AbilityCooldown(*Units[I]) > 0);
			Test->TestTrue(Types[I].ToString() + TEXT(" ability effect"), I == 0 ? Target->GetHealth() <= 4980
				: I == 1 ? Target->ArmorBreakSteps() > 0
				: Target->AirSlowPercent() == 40 && FMath::Abs(Target->GetActorLocation().Z - 1200.) < 1.);
			Target->Destroy();
			Test->TestTrue(TEXT("Shoulder damage"), Combat->ScheduleImpact(1,Run->Ids[I],24,Step+1));
		}
		Next();
	}
	else if (Run->Phase == 7 && Age >= 20)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" recoils"), Run->bHit[I]);
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1,Run->Ids[I],500,Step+1));
		}
		Next();
	}
	return false;
}

bool FRealmTaixuInfantryView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveTaixuInfantry(this, MakeShared<FTaixuInfantryRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordLordView, "GardenOfRealms.Art.SwordLordViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSwordLordRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	uint32 Target = 0;
	int32 Before = 0;
	TArray<int64> Hits;
	int64 Activated = 0;
	bool bRan = false;
	bool bSpread = false;
	bool bRestored = false;
	bool bThrust = false;
	bool bHit = false;
	bool bDropped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSwordLord, FAutomationTestBase*, Test, TSharedPtr<FSwordLordRun>, Run);

bool FObserveSwordLord::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("SwordLord timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100., -11400., 0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Agent = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-1020.,0.), FRotator::ZeroRotator);
		Run->Id = Agent->Initialize(0, TEXT("TAI_U14"));
		Agent->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("TAI_U14")).Health);
		FRealmBlockout::Dress(Agent, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmSwordLordFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("SwordLord phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("TaixuInfantryRemnant")) && It->ActorHasTag(TEXT("TAI_U14")))
			{
				++Count;
				const auto* Blade = Part(*It, TEXT("TaixuGreatBlade"));
				Test->TestFalse(TEXT("Nonblocking"), It->GetActorEnableCollision());
				Run->bDropped |= Blade && Blade->GetSocketLocation(TEXT("SwordTip")).Z < -5.
					&& Blade->GetUpVector().Z > .99;
			}
		}
		if (Age < 38)
		{
			return false;
		}
		Test->TestTrue(TEXT("Sword planted, selection and remains cleared"), Run->bDropped && !Count
			&& !Registry->Find(Run->Id) && !Player->GetSelectedIds().Contains(Run->Id));
		Run->Timing.Report(Test,TEXT("TAI_U14"));
		Camera->SetActorTickEnabled(true);
		Next();
		return true;
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (!Test->TestNotNull(TEXT("SwordLord survives"), Unit))
	{
		return true;
	}
	const auto* Body = Part(Unit, TEXT("TaixuBody"));
	const auto* Blade = Part(Unit, TEXT("TaixuGreatBlade"));
	const auto* Mantle = Part(Unit, TEXT("TaixuMantle"));
	const auto Wings = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TaixuWing"));
	if (!Test->TestTrue(TEXT("Assembled sword lord"), Body && Blade && Mantle && Wings.Num() == 2))
	{
		return true;
	}
	const double Span = FVector::Dist(CastChecked<UStaticMeshComponent>(Wings[0])->GetSocketLocation(TEXT("WingTip")),
		CastChecked<UStaticMeshComponent>(Wings[1])->GetSocketLocation(TEXT("WingTip")));
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 24)
	{
		Test->TestTrue(TEXT("Selected move"), Pick()
			&& Player->Issue(ERealmOrderKind::Move,Center,0,false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bRan |= Span < 115. && FMath::Abs(Mantle->GetRelativeRotation().Pitch) > 10.;
		if (Age >= 72)
		{
			Test->TestTrue(TEXT("Heavy stride"), Run->bRan && FVector::Dist2D(Unit->GetActorLocation(), Center) < 100.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 16)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Select at three zoom levels"), Pick()
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 12)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		Test->TestTrue(TEXT("Ascension"), Player->UseAbility(TEXT("TAI_A14")) == ERealmOrderResult::Accepted);
		Run->Activated = Step;
		Test->TestTrue(TEXT("Ascension timers"), Unit->MobileSteps() == 160 && Unit->MobileCooldown() == 840);
		auto* Enemy = World->SpawnActor<ARealmUnit>(Center + FVector(0.,945.,0.), FRotator::ZeroRotator);
		Run->Target = Enemy->Initialize(1, TEXT("FED_U01"));
		Enemy->SetMaxHealth(6000);
		Run->Before = Enemy->GetHealth();
		FRealmBlockout::Dress(Enemy, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Test->TestTrue(TEXT("Sustained attack"), Player->Issue(ERealmOrderKind::Attack, Enemy->GetActorLocation(),
			Run->Target, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 6)
	{
		auto* Enemy = Cast<ARealmUnit>(Registry->Find(Run->Target));
		if (!Test->TestNotNull(TEXT("Target"), Enemy))
		{
			return true;
		}
		const int64 Time = Step - Run->Activated;
		Run->bSpread |= Unit->MobileSteps() && Span > 430.;
		Run->bRestored |= Time > 167 && !Unit->MobileSteps() && Span < 112.;
		Run->bThrust |= Blade->GetSocketLocation(TEXT("SwordTip")).Y > Center.Y + 803.;
		if (Run->Before != Enemy->GetHealth())
		{
			Run->Before = Enemy->GetHealth();
			Test->AddInfo(FString::Printf(TEXT("SwordLord damage at %lld HP %d span %.1f"), Time, Run->Before, Span));
		}
		for (const auto& Shot : Combat->RecentShots())
		{
			if (Shot.Source == Run->Id && Shot.Target == Run->Target)
			{
				Run->Hits.AddUnique(Shot.Step);
			}
		}
		if (Time < 255)
		{
			return false;
		}
		Test->TestTrue(TEXT("Open, attack, recover"), Run->bSpread && Run->bRestored && Run->bThrust && Run->Before < 6000);
		Test->TestTrue(TEXT("Sustained fire"), Run->Hits.Num() >= 7);
		for (int32 I = 1; I < Run->Hits.Num(); ++I)
		{
			const int64 Interval = Run->Hits[I] - Run->Hits[I - 1];
			Test->AddInfo(FString::Printf(TEXT("SwordLord interval %lld"), Interval));
			Test->TestEqual(TEXT("Attack interval from authoritative shots"), Interval,
				int64(Run->Hits[I - 1] - Run->Activated <= 160 ? 39 : 52));
		}
		Enemy->Destroy();
		Test->TestTrue(TEXT("Hit"), Combat->ScheduleImpact(1,Run->Id,70,Step+1));
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->bHit |= Body->GetRelativeRotation().Roll > 9.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Recoil"), Run->bHit);
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1,Run->Id,2000,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmSwordLordView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSwordLord(this, MakeShared<FSwordLordRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFormationMasterView, "GardenOfRealms.Art.FormationMasterViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FFormationMasterRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	uint32 Target = 0;
	int32 Before = 0;
	bool bRan = false;
	bool bRaised = false;
	bool bRestored = false;
	bool bFlip = false;
	bool bHit = false;
	bool bDropped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveFormationMaster, FAutomationTestBase*, Test, TSharedPtr<FFormationMasterRun>, Run);

bool FObserveFormationMaster::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("FormationMaster timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100., -11400., 0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Agent = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-1020.,0.), FRotator::ZeroRotator);
		Run->Id = Agent->Initialize(0, TEXT("TAI_U13"));
		Agent->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("TAI_U13")).Health);
		FRealmBlockout::Dress(Agent, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmFormationMasterFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("FormationMaster phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("TaixuInfantryRemnant")) && It->ActorHasTag(TEXT("TAI_U13")))
			{
				++Count;
				const auto* Gem = Part(*It, TEXT("TaixuJewel"));
				Test->TestFalse(TEXT("Nonblocking"), It->GetActorEnableCollision());
				const auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TaixuPetal"));
				Run->bDropped |= Gem && Gem->GetRelativeLocation().Z < 10. && Pieces.Num() == 8
					&& CastChecked<UStaticMeshComponent>(Pieces[0])->GetRelativeLocation().Size() > 36.;
			}
		}
		if (Age < 38)
		{
			return false;
		}
		Test->TestTrue(TEXT("Agent falls, selection and remains cleared"), Run->bDropped && !Count
			&& !Registry->Find(Run->Id) && !Player->GetSelectedIds().Contains(Run->Id));
		Run->Timing.Report(Test,TEXT("TAI_U13"));
		Camera->SetActorTickEnabled(true);
		Next();
		return true;
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (!Test->TestNotNull(TEXT("FormationMaster survives"), Unit))
	{
		return true;
	}
	const auto* Body = Part(Unit, TEXT("TaixuBody"));
	const auto* Disk = Part(Unit, TEXT("TaixuJewel"));
	const auto* Cuff = Part(Unit, TEXT("TaixuCuff"));
	const auto Petals = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TaixuPetal"));
	if (!Test->TestTrue(TEXT("Complete disk"), Body && Cuff && Disk && Petals.Num() == 8))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 24)
	{
		Test->TestTrue(TEXT("Selected move"), Pick()
			&& Player->Issue(ERealmOrderKind::Move,Center,0,false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bRan |= Disk->GetUpVector().Z > .99 && FMath::Abs(Cuff->GetRelativeRotation().Pitch) > 16.;
		if (Age >= 60)
		{
			Test->TestTrue(TEXT("Steady disk"), Run->bRan && FVector::Dist2D(Unit->GetActorLocation(), Center) < 100.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 16)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Select at three zoom levels"), Pick()
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 12)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Enemy = World->SpawnActor<ARealmUnit>(Center + FVector(0.,705.,0.), FRotator::ZeroRotator);
		Run->Target = Enemy->Initialize(1, TEXT("FED_U01"));
		Enemy->SetMaxHealth(500);
		FRealmBlockout::Dress(Enemy, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Test->TestTrue(TEXT("Normal attack"), Player->Issue(ERealmOrderKind::Attack,Enemy->GetActorLocation(),
			Run->Target,false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 6)
	{
		Run->bFlip |= Disk->GetUpVector().Y > .91;
		if (Age < 25)
		{
			return false;
		}
		auto* Enemy = Cast<ARealmUnit>(Registry->Find(Run->Target));
		if (!Test->TestNotNull(TEXT("Surviving target"), Enemy))
		{
			return true;
		}
		Run->Before = Enemy->GetHealth();
		Test->TestTrue(TEXT("Flip and strike"), Run->Before < 500 && Run->bFlip);
		const auto Origin = Unit->GetActorLocation();
		auto* Site = World->SpawnActor<ARealmBuilding>(Origin - FVector(0.,790.,0.), FRotator::ZeroRotator);
		const auto Anchor = Site->Initialize(0, TEXT("TAI_B04"));
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		for (int32 I = 0; I < 3; ++I)
		{
			auto* Guard = World->SpawnActor<ARealmUnit>(Origin + FVector((I - 1) * 310.,-465.,0.), FRotator::ZeroRotator);
			Guard->Initialize(0, TEXT("TAI_U03"));
			Guard->SetMaxHealth(250);
			Guard->Stun(100);
			FRealmBlockout::Dress(Guard, Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Anchor};
		Order.DefinitionId = TEXT("TAI_A16");
		Order.Sequence = Router->LastConsumed(0) + 1;
		Test->TestTrue(TEXT("Sword formation"), Router->Submit(0,Order) == ERealmOrderResult::Accepted);
		Order.UnitIds = {Run->Id};
		Order.DefinitionId = TEXT("TAI_A13");
		++Order.Sequence;
		Test->TestTrue(TEXT("Storm"), Router->Submit(0,Order) == ERealmOrderResult::Accepted);
		Test->TestEqual(TEXT("Cooldown"), Router->Civilization->Cultivation.Cooldown(Run->Id), 1000);
		Unit->Stun(40);
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->bRaised |= Disk->GetRelativeLocation().Z > 290.;
		Run->bRestored |= Run->bRaised && Disk->GetRelativeLocation().Z < 164.;
		if (Age < 26)
		{
			return false;
		}
		auto* Enemy = Cast<ARealmUnit>(Registry->Find(Run->Target));
		if (!Test->TestNotNull(TEXT("Storm target"), Enemy))
		{
			return true;
		}
		Test->AddInfo(FString::Printf(TEXT("FormationMaster flip %d raised %d restored %d HP %d -> %d cooldown %d"),
			Run->bFlip, Run->bRaised, Run->bRestored, Run->Before, Enemy->GetHealth(), Router->Civilization->Cultivation.Cooldown(Run->Id)));
		Test->TestTrue(TEXT("Storm and recovery"), Run->bRestored && Enemy->GetHealth() == Run->Before - 210
			&& Router->Civilization->Cultivation.InSwordFormation(Run->Id));
		Enemy->Destroy();
		Test->TestTrue(TEXT("Hit"), Combat->ScheduleImpact(1,Run->Id,70,Step+1));
		Next();
	}
	else if (Run->Phase == 8)
	{
		Run->bHit |= Body->GetRelativeRotation().Roll > 9.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Recoil"), Run->bHit);
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1,Run->Id,600,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmFormationMasterView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveFormationMaster(this, MakeShared<FFormationMasterRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmShadeView, "GardenOfRealms.Art.ShadeViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FShadeRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	uint32 Target = 0;
	bool bRan = false;
	bool bHidden = false;
	bool bReveal = false;
	bool bFlight = false;
	bool bHit = false;
	bool bDropped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveShade, FAutomationTestBase*, Test, TSharedPtr<FShadeRun>, Run);

bool FObserveShade::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Shade timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100., -11400., 0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Agent = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-1020.,0.), FRotator::ZeroRotator);
		Run->Id = Agent->Initialize(0, TEXT("TAI_U12"));
		Agent->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("TAI_U12")).Health);
		FRealmBlockout::Dress(Agent, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmShadeFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Shade phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("TaixuInfantryRemnant")) && It->ActorHasTag(TEXT("TAI_U12")))
			{
				++Count;
				const auto* Torso = Part(*It, TEXT("TaixuBody"));
				Test->TestFalse(TEXT("Nonblocking"), It->GetActorEnableCollision());
				Run->bDropped |= Torso && Torso->GetRelativeLocation().Z < 70.
					&& Torso->GetRelativeRotation().Pitch < -47.;
			}
		}
		if (Age < 38)
		{
			return false;
		}
		Test->TestTrue(TEXT("Agent falls, selection and remains cleared"), Run->bDropped && !Count
			&& !Registry->Find(Run->Id) && !Player->GetSelectedIds().Contains(Run->Id));
		Run->Timing.Report(Test,TEXT("TAI_U12"));
		Camera->SetActorTickEnabled(true);
		Next();
		return true;
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (!Test->TestNotNull(TEXT("Shade survives"), Unit))
	{
		return true;
	}
	const auto* Body = Part(Unit, TEXT("TaixuBody"));
	const auto* Cape = Part(Unit, TEXT("TaixuCape"));
	const auto Swords = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TaixuBlade"));
	if (!Test->TestTrue(TEXT("Twin blades and cloak"), Body && Cape && Swords.Num() == 2))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 24)
	{
		Test->TestTrue(TEXT("Selected move"), Pick()
			&& Player->Issue(ERealmOrderKind::Move,Center,0,false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bRan |= Body->GetRelativeRotation().Pitch < -18. && FMath::Abs(Cape->GetRelativeRotation().Pitch) > 8.;
		if (Age >= 53)
		{
			Test->TestTrue(TEXT("Low approach"), Run->bRan && FVector::Dist2D(Unit->GetActorLocation(), Center) < 100.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 16)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Select at three zoom levels"), Pick()
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 12)
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Run->Id};
		Order.DefinitionId = TEXT("TAI_A12");
		Order.Sequence = Router->LastConsumed(0) + 1;
		Test->TestTrue(TEXT("Conceal"), Router->Submit(0,Order) == ERealmOrderResult::Accepted);
		Test->TestEqual(TEXT("Full concealment duration"), Router->Civilization->Abilities.ReconSteps(Run->Id), 200);
		Test->TestEqual(TEXT("Full cooldown"), Router->Civilization->Abilities.ReconCooldown(Run->Id), 760);
		Next();
	}
	else if (Run->Phase == 6)
	{
		const bool bCloak = Router->Civilization->Abilities.ReconSteps(Run->Id) > 0;
		Run->bHidden |= bCloak && !Cape->CastShadow;
		if (Age >= 25 && !Run->Target)
		{
			TArray<FString> Errors;
			const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
			auto* Enemy = World->SpawnActor<ARealmUnit>(Center + FVector(0.,805.,0.), FRotator::ZeroRotator);
			Run->Target = Enemy->Initialize(1, TEXT("FED_U01"));
			Enemy->SetMaxHealth(500);
			FRealmBlockout::Dress(Enemy, Data);
			auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
			Fog->RefreshCurrent();
			Test->TestTrue(TEXT("Hidden from enemy"), !Fog->CanObserve(1, Run->Id) && Fog->CanObserve(0, Run->Id));
			FRealmOrder Attack;
			Attack.Kind = ERealmOrderKind::Attack;
			Attack.UnitIds = {Run->Id};
			Attack.TargetEntityId = Run->Target;
			Attack.Sequence = Router->LastConsumed(0) + 1;
			Test->TestTrue(TEXT("Strike from concealment"), Router->Submit(0,Attack) == ERealmOrderResult::Accepted);
		}
		if (Run->Target)
		{
			Run->bReveal |= !bCloak && Cape->CastShadow && World->GetSubsystem<URealmFogOfWarSubsystem>()->CanObserve(1, Run->Id);
			for (const auto* Blade : Swords)
			{
				Run->bFlight |= CastChecked<UStaticMeshComponent>(Blade)->GetComponentLocation().Y > Center.Y + 280.;
			}
		}
		if (Age >= 50)
		{
			auto* Enemy = Cast<ARealmUnit>(Registry->Find(Run->Target));
			if (!Test->TestNotNull(TEXT("Wounded target"), Enemy))
			{
				return true;
			}
			Test->AddInfo(FString::Printf(TEXT("Shade hidden %d visible %d thrown %d enemy HP %d cooldown %d"),
				Run->bHidden, Run->bReveal, Run->bFlight, Enemy->GetHealth(), Router->Civilization->Abilities.ReconCooldown(Run->Id)));
			Test->TestTrue(TEXT("Release, reveal, regain both swords"), Run->bHidden && Run->bReveal && Run->bFlight
				&& Enemy->GetHealth() < 500 && Router->Civilization->Abilities.ReconCooldown(Run->Id) > 0);
			Enemy->Destroy();
			Test->TestTrue(TEXT("Hit"), Combat->ScheduleImpact(1,Run->Id,70,Step+1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bHit |= Body->GetRelativeRotation().Roll > 9.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Recoil"), Run->bHit);
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1,Run->Id,600,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmShadeView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveShade(this, MakeShared<FShadeRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSkyDragonView, "GardenOfRealms.Art.SkyDragonViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSkyDragonRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	uint32 Victim = 0;
	uint32 Flank = 0;
	bool bTurn = false;
	bool bOpen = false;
	bool bClosed = false;
	bool bShot = false;
	bool bHit = false;
	bool bCoiled = false;
	bool bDropped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSkyDragon, FAutomationTestBase*, Test, TSharedPtr<FSkyDragonRun>, Run);

bool FObserveSkyDragon::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("SkyDragon timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100., -11400., 0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Dragon = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-1100.,1200.), FRotator::ZeroRotator);
		Run->Id = Dragon->Initialize(0, TEXT("TAI_U15"));
		Dragon->SetMaxHealth(3335);
		FRealmBlockout::Dress(Dragon, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmSkyDragonFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(590.,0.,0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("SkyDragon phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("SkyDragonRemnant")) && It->ActorHasTag(TEXT("TAI_U15")))
			{
				++Count;
				const auto* Head = Part(*It, TEXT("DragonHead"));
				const auto* Tail = Part(*It, TEXT("DragonSpine8"));
				Test->TestFalse(TEXT("Nonblocking wreck"), It->GetActorEnableCollision());
				Run->bCoiled |= Tail && FMath::Abs(Tail->GetRelativeRotation().Roll) > 32.;
				Run->bDropped |= Head && Head->GetComponentLocation().Z < 770.
					&& Head->GetRelativeRotation().Pitch < -30.;
			}
		}
		if (Age < 38)
		{
			return false;
		}
		Test->TestTrue(TEXT("Dragon coils into cloud, selection and remains cleared"), Run->bCoiled && Run->bDropped && !Count
			&& !Registry->Find(Run->Id) && !Player->GetSelectedIds().Contains(Run->Id));
		Run->Timing.Report(Test,TEXT("TAI_U15"));
		Camera->SetActorTickEnabled(true);
		Next();
		return true;
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (!Test->TestNotNull(TEXT("Dragon remains"), Unit))
	{
		return true;
	}
	const auto* Head = Part(Unit, TEXT("DragonHead"));
	const auto* Tail = Part(Unit, TEXT("DragonSpine8"));
	const auto* Jaw = Part(Unit, TEXT("DragonJaw"));
	const auto Clouds = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("DragonCloud"));
	if (!Test->TestTrue(TEXT("Sky dragon rig"), Head && Tail && Jaw && Clouds.Num() == 7))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 24)
	{
		Test->TestTrue(TEXT("Selected move"), Pick()
			&& Player->Issue(ERealmOrderKind::Move,Center,0,false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bTurn |= Head->GetForwardVector().Y > .62 && FMath::Abs(Tail->GetForwardVector().Y) < .51;
		if (Age >= 53)
		{
			Test->TestTrue(TEXT("Turn, recenter and stay aloft"), Run->bTurn
				&& Tail->GetForwardVector().Y > .9
				&& FMath::Abs(Unit->GetActorLocation().Z - 1200.) < 1.
				&& FVector::Dist2D(Unit->GetActorLocation(), Center) < 100.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 16)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Select at three zoom levels"), Pick()
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 12)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		const FVector Origin(Unit->GetActorLocation().X, Unit->GetActorLocation().Y, 0.);
		auto Spawn = [&](double Offset)
		{
			auto* Target = World->SpawnActor<ARealmUnit>(Origin + FVector(Offset, 865., 0.), FRotator::ZeroRotator);
			const uint32 Id = Target->Initialize(1, TEXT("FED_U01"));
			Target->SetMaxHealth(2000);
			FRealmBlockout::Dress(Target, Data);
			return Id;
		};
		Run->Victim = Spawn(0.);
		Run->Flank = Spawn(1130.);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Test->TestTrue(TEXT("Northbound breath"), Player->UseAbility(TEXT("TAI_A15"), 0, false,
			Origin + FVector(0.,865.,0.)) == ERealmOrderResult::Accepted);
		Test->TestEqual(TEXT("Full cooldown"), Unit->CombatSkillCooldown(), 900);
		// Keep the initial cloud impact independent of the first ordinary attack.
		Unit->Stun(26);
		auto* Flank = Registry->Find(Run->Flank);
		Test->TestTrue(TEXT("Attack outside cone"), Flank && Player->Issue(ERealmOrderKind::Attack,
			Flank->GetActorLocation(), Run->Flank, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 6)
	{
		int32 Visible = 0;
		for (const auto* Piece : Clouds)
		{
			Visible += CastChecked<UStaticMeshComponent>(Piece)->IsVisible();
		}
		Run->bOpen |= Visible == 7 && Jaw->GetRelativeRotation().Pitch < -22.;
		Run->bClosed |= Run->bOpen && !Visible && Age < 26;
		Run->bShot |= Age > 26 && Visible == 1 && Head->GetRelativeRotation().Pitch < -20.;
		auto* Victim = Cast<ARealmUnit>(Registry->Find(Run->Victim));
		auto* Flank = Cast<ARealmUnit>(Registry->Find(Run->Flank));
		if (!Test->TestTrue(TEXT("Targets remain"), Victim && Flank))
		{
			return true;
		}
		if (Age > 4 && Age < 22)
		{
			Test->TestTrue(TEXT("Cone only slows and hits the forward unit"), Victim->GetHealth() == 1760
				&& Victim->CloudSteps() && !Flank->CloudSteps() && Flank->GetHealth() == 2000);
		}
		if (Age >= 104)
		{
			Test->AddInfo(FString::Printf(TEXT("SkyDragon forward %d flank %d fan %d cleared %d shot %d slow %d"),
				2000 - Victim->GetHealth(), 2000 - Flank->GetHealth(), Run->bOpen, Run->bClosed, Run->bShot, Victim->CloudSteps()));
			Test->TestTrue(TEXT("Single breath and separate regular shot"), Run->bOpen && Run->bClosed && Run->bShot
				&& Victim->GetHealth() == 1760 && !Victim->CloudSteps() && Flank->GetHealth() < 2000);
			Victim->Destroy();
			Flank->Destroy();
			Test->TestTrue(TEXT("Hit"), Combat->ScheduleImpact(1,Run->Id,70,Step+1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bHit |= Head->GetRelativeRotation().Roll > 9.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Recoil"), Run->bHit);
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1,Run->Id,5000,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmSkyDragonView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSkyDragon(this, MakeShared<FSkyDragonRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSkyJunkView, "GardenOfRealms.Art.SkyJunkViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSkyJunkRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	uint32 Victim = 0;
	uint32 Flank = 0;
	bool bTurn = false;
	bool bOpen = false;
	bool bClosed = false;
	bool bShot = false;
	bool bHit = false;
	bool bSplit = false;
	bool bDropped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSkyJunk, FAutomationTestBase*, Test, TSharedPtr<FSkyJunkRun>, Run);

bool FObserveSkyJunk::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("SkyJunk timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100., -11400., 0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Ship = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-1100.,1200.), FRotator::ZeroRotator);
		Run->Id = Ship->Initialize(0, TEXT("TAI_U11"));
		Ship->SetMaxHealth(471);
		FRealmBlockout::Dress(Ship, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmSkyJunkFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(590.,0.,0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("SkyJunk phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("SkyJunkRemnant")) && It->ActorHasTag(TEXT("TAI_U11")))
			{
				++Count;
				const auto* Hull = Part(*It, TEXT("JunkHull"));
				const auto* Top = Part(*It, TEXT("JunkTop"));
				Test->TestFalse(TEXT("Nonblocking wreck"), It->GetActorEnableCollision());
				Run->bSplit |= Top && Top->GetRelativeLocation().Y > 175.;
				Run->bDropped |= Hull && Hull->GetComponentLocation().Z < 770.
					&& FMath::Abs(Hull->GetRelativeRotation().Roll) > 39.;
			}
		}
		if (Age < 38)
		{
			return false;
		}
		Test->TestTrue(TEXT("Ship sinks, sail separates, selection and remains cleared"), Run->bSplit && Run->bDropped && !Count
			&& !Registry->Find(Run->Id) && !Player->GetSelectedIds().Contains(Run->Id));
		Run->Timing.Report(Test,TEXT("TAI_U11"));
		Camera->SetActorTickEnabled(true);
		Next();
		return true;
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (!Test->TestNotNull(TEXT("Ship remains"), Unit))
	{
		return true;
	}
	const auto* Hull = Part(Unit, TEXT("JunkHull"));
	const auto* Rudder = Part(Unit, TEXT("JunkRudder"));
	const auto Lids = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("JunkLid"));
	const auto Sides = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("JunkSide"));
	if (!Test->TestTrue(TEXT("Sky junk rig"), Hull && Rudder && Lids.Num() == 3 && Sides.Num() == 2))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 24)
	{
		Test->TestTrue(TEXT("Selected move"), Pick()
			&& Player->Issue(ERealmOrderKind::Move,Center,0,false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bTurn |= FMath::Abs(Rudder->GetRelativeRotation().Yaw) > 15.;
		if (Age >= 53)
		{
			Test->TestTrue(TEXT("Turn, recenter and stay aloft"), Run->bTurn
				&& FMath::Abs(Rudder->GetRelativeRotation().Yaw) < 4.
				&& FMath::Abs(Unit->GetActorLocation().Z - 1200.) < 1.
				&& FVector::Dist2D(Unit->GetActorLocation(), Center) < 100.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 16)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Select at three zoom levels"), Pick()
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 12)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		const FVector Origin(Unit->GetActorLocation().X, Unit->GetActorLocation().Y, 0.);
		auto Spawn = [&](double Offset)
		{
			auto* Target = World->SpawnActor<ARealmUnit>(Origin + FVector(Offset, 865., 0.), FRotator::ZeroRotator);
			const uint32 Id = Target->Initialize(1, TEXT("FED_U01"));
			Target->SetMaxHealth(2000);
			FRealmBlockout::Dress(Target, Data);
			return Id;
		};
		Run->Victim = Spawn(0.);
		Run->Flank = Spawn(460.);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Run->Id};
		Order.DefinitionId = TEXT("TAI_A11");
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.Destination = Origin + FVector(0.,865.,0.);
		Test->TestTrue(TEXT("Launch north"), Router->Submit(0,Order) == ERealmOrderResult::Accepted);
		Test->TestEqual(TEXT("Full cooldown"), Unit->CombatSkillCooldown(), 580);
		// Assign ordinary fire off the volley line to distinguish the two hits.
		FRealmOrder Attack;
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.UnitIds = {Run->Id};
		Attack.TargetEntityId = Run->Flank;
		Attack.Sequence = Router->LastConsumed(0) + 1;
		Test->TestTrue(TEXT("Broadside engages flank"), Router->Submit(0,Attack) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 6)
	{
		int32 Open = 0;
		for (const auto* Lid : Lids)
		{
			Open += CastChecked<UStaticMeshComponent>(Lid)->GetRelativeTransform().GetRotation().GetAngle() > 1.55;
		}
		Run->bOpen |= Open == 3;
		Run->bClosed |= Run->bOpen && !Open;
		for (const auto* Side : Sides)
		{
			const auto* Gun = CastChecked<UStaticMeshComponent>(Side);
			Run->bShot |= Gun->GetSocketLocation(TEXT("GunSide")).Z < Gun->GetComponentLocation().Z - 60.;
		}
		if (Age >= 32)
		{
			auto* Victim = Cast<ARealmUnit>(Registry->Find(Run->Victim));
			auto* Flank = Cast<ARealmUnit>(Registry->Find(Run->Flank));
			if (!Test->TestTrue(TEXT("Targets remain"), Victim && Flank))
			{
				return true;
			}
			Test->AddInfo(FString::Printf(TEXT("SkyJunk line %d flank %d open %d closed %d aimed %d"),
				2000 - Victim->GetHealth(), 2000 - Flank->GetHealth(), Run->bOpen, Run->bClosed, Run->bShot));
			Test->TestTrue(TEXT("Separate salvo and ordinary shot"), Run->bOpen && Run->bClosed && Run->bShot
				&& Victim->GetHealth() == 1860 && Flank->GetHealth() == 1846);
			Victim->Destroy();
			Flank->Destroy();
			Test->TestTrue(TEXT("Hit"), Combat->ScheduleImpact(1,Run->Id,70,Step+1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bHit |= Hull->GetRelativeRotation().Roll > 9.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Recoil"), Run->bHit);
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1,Run->Id,600,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmSkyJunkView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSkyJunk(this, MakeShared<FSkyJunkRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHerbalistView, "GardenOfRealms.Art.TaixuHerbalistViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FHerbalistRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	uint32 Patient = 0;
	int32 Hurt = 0;
	bool bRan = false;
	bool bOpen = false;
	bool bPour = false;
	bool bFlight = false;
	bool bHit = false;
	bool bDropped = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveHerbalist, FAutomationTestBase*, Test, TSharedPtr<FHerbalistRun>, Run);

bool FObserveHerbalist::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Herbalist timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100., -11400., 0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Spawn = [&](FName Type, double Y)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Center + FVector(0.,Y,0.), FRotator::ZeroRotator);
			const uint32 Id = Unit->Initialize(0, Type);
			Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
			FRealmBlockout::Dress(Unit, Data);
			return Id;
		};
		Run->Id = Spawn(TEXT("TAI_U09"), -940.);
		Run->Patient = Spawn(TEXT("TAI_U06"), 680.);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmHerbalistFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Herbalist phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("TaixuInfantryRemnant")) && It->ActorHasTag(TEXT("TAI_U09")))
			{
				++Count;
				const auto* Gourd = Part(*It, TEXT("TaixuGourd"));
				Test->TestFalse(TEXT("Nonblocking"), It->GetActorEnableCollision());
				Run->bDropped |= Gourd && Gourd->GetComponentLocation().Z < 43.
					&& FVector::Dist2D(Gourd->GetComponentLocation(), It->GetActorLocation()) > 125.;
			}
		}
		if (Age < 38)
		{
			return false;
		}
		Test->TestTrue(TEXT("Flask drops, selection and remains cleared"), Run->bDropped && !Count
			&& !Registry->Find(Run->Id) && !Player->GetSelectedIds().Contains(Run->Id));
		Run->Timing.Report(Test,TEXT("TAI_U09"));
		Camera->SetActorTickEnabled(true);
		Next();
		return true;
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto* Patient = Cast<ARealmUnit>(Registry->Find(Run->Patient));
	if (!Test->TestTrue(TEXT("Herbalist and patient"), Unit && Patient))
	{
		return true;
	}
	auto* Gourd = Part(Unit, TEXT("TaixuGourd"));
	auto* Cork = Part(Unit, TEXT("TaixuStopper"));
	auto* Pill = Part(Unit, TEXT("TaixuPill"));
	auto* Body = Part(Unit, TEXT("TaixuBody"));
	auto* Bag = Part(Unit, TEXT("TaixuBag"));
	if (!Test->TestTrue(TEXT("Medicine rig"), Gourd && Cork && Pill && Body && Bag))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 24)
	{
		Test->TestTrue(TEXT("Selected move"), Pick()
			&& Player->Issue(ERealmOrderKind::Move,Center,0,false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bRan |= FMath::Abs(Bag->GetRelativeRotation().Pitch) > 3.;
		if (Age >= 53)
		{
			Test->TestTrue(TEXT("Run holding satchel"), Run->bRan && FVector::Dist2D(Unit->GetActorLocation(), Center) < 100.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 16)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Select at three zoom levels"), Pick()
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 12)
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Run->Id};
		Order.TargetEntityId = Run->Patient;
		Order.DefinitionId = TEXT("TAI_A09");
		Order.Sequence = Router->LastConsumed(0) + 1;
		Test->TestTrue(TEXT("Healthy patient rejected"), Router->Submit(0,Order) == ERealmOrderResult::InvalidTarget);
		Patient->ApplyDamagePoints(200);
		Run->Hurt = Patient->GetHealth();
		Order.Sequence = Router->LastConsumed(0) + 1;
		Test->TestTrue(TEXT("Heal order accepted"), Router->Submit(0,Order) == ERealmOrderResult::Accepted);
		Test->TestEqual(TEXT("Instant medicine"), Patient->GetHealth(), Run->Hurt + 160);
		Next();
	}
	else if (Run->Phase == 6)
	{
		Run->bOpen |= FVector::Dist(Cork->GetComponentLocation(), Gourd->GetSocketLocation(TEXT("Flask"))) > 15.;
		Run->bPour |= Pill->IsVisible() && Gourd->GetUpVector().Z < 0.;
		Run->bFlight |= Pill->IsVisible() && Pill->GetComponentLocation().Y > Center.Y + 260.;
		if (Age >= 32)
		{
			Test->AddInfo(FString::Printf(TEXT("Herbalist HP %d to %d open %d pour %d fly %d"),
				Run->Hurt,Patient->GetHealth(),Run->bOpen,Run->bPour,Run->bFlight));
			Test->TestTrue(TEXT("Single dose and reseal"), Run->bOpen && Run->bPour && Run->bFlight
				&& !Pill->IsVisible() && Patient->GetHealth() == Run->Hurt + 160
				&& Cork->GetComponentLocation().Equals(Gourd->GetSocketLocation(TEXT("Flask")), .1));
			Test->TestTrue(TEXT("Hit"), Combat->ScheduleImpact(1,Run->Id,70,Step+1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bHit |= Body->GetRelativeRotation().Roll > 9.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Recoil"), Run->bHit);
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1,Run->Id,600,Step+1));
			Next();
		}
	}
	return false;
}

bool FRealmHerbalistView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveHerbalist(this, MakeShared<FHerbalistRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuRiderView, "GardenOfRealms.Art.TaixuRiderViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FTaixuRiderRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[2] = {};
	uint32 Targets[2] = {};
	bool bMoved[2] = {};
	bool bStruck[2] = {};
	bool bHit[2] = {};
	bool bFell[2] = {};
	bool bBank = false;
	bool bCharged = false;
	bool bSpent = false;
	int32 First = 0;
	int32 Second = 0;
	int32 GuardHP = 0;
	FVector Landing;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveTaixuRider, FAutomationTestBase*, Test, TSharedPtr<FTaixuRiderRun>, Run);

bool FObserveTaixuRider::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("TaixuRider timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	const FName Types[] = {TEXT("TAI_U07"), TEXT("TAI_U10")};
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Unit = World->SpawnActor<ARealmUnit>(Point,FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Seat ? 5000 : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		FRealmBlockout::Dress(Unit, Data);
		return Id;
	};
	if (!Run->Ids[0])
	{
		for (int32 I = 0; I < 2; ++I)
		{
			Run->Ids[I] = Spawn(0,Types[I],Center + FVector(I ? 450. : -450.,-1100.,I ? 1200. : 0.));
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmTaixuRiderFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center + FVector(580.,-1100.,0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("TaixuRider phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("SwordRiderRemnant")))
			{
				continue;
			}
			++Count;
			Test->TestFalse(TEXT("No remnant collision"),It->GetActorEnableCollision());
			const auto* Board = Part(*It,TEXT("RiderBoard"));
			if (Board && It->ActorHasTag(Types[0]))
			{
				Run->bFell[0] |= Board->GetRelativeRotation().Roll > 60.;
			}
			if (Board && It->ActorHasTag(Types[1]))
			{
				Run->bFell[1] |= Board->GetComponentLocation().Z < 750.;
			}
		}
		if (Age >= 38)
		{
			Test->TestEqual(TEXT("No stranded remains"),Count,0);
			for (int32 I = 0; I < 2; ++I)
			{
				Test->TestTrue(Types[I].ToString() + TEXT(" falling and cleanup"),Run->bFell[I]
					&& !Registry->Find(Run->Ids[I]) && !Player->GetSelectedIds().Contains(Run->Ids[I]));
			}
			Run->Timing.Report(Test,TEXT("TAI_U07-U10"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	ARealmUnit* Units[2];
	for (int32 I = 0; I < 2; ++I)
	{
		Units[I] = Cast<ARealmUnit>(Registry->Find(Run->Ids[I]));
		if (!Test->TestNotNull(Types[I].ToString(),Units[I]))
		{
			return true;
		}
		const auto* Body = Part(Units[I],TEXT("RiderBody"));
		const auto* Board = Part(Units[I],TEXT("RiderBoard"));
		if (!Test->TestTrue(TEXT("Rider sticks to board"),Body && Board && Body->GetAttachParent() == Board))
		{
			return true;
		}
		if (Run->Phase == 1)
		{
			Run->bMoved[I] |= I ? Board->GetRelativeRotation().Pitch < -3. : Body->GetRelativeScale3D().Z < .97;
		}
		if (Run->Phase == 6 && I)
		{
			Run->bBank |= FMath::Abs(Board->GetRelativeRotation().Roll) > 27.;
		}
		if (Run->Phase == 7)
		{
			int32 Drawn = 0;
			for (auto* Mesh : Units[I]->GetComponentsByTag(UStaticMeshComponent::StaticClass(),TEXT("RiderDagger")))
			{
				Drawn += CastChecked<UStaticMeshComponent>(Mesh)->GetRelativeLocation().X > 260.;
			}
			Run->bStruck[I] |= Drawn == I + 1;
		}
		if (Run->Phase == 8)
		{
			Run->bHit[I] |= Body->GetRelativeRotation().Roll > 9.;
		}
	}
	const FVector Here = Units[0]->GetActorLocation();
	const FVector Above = Units[1]->GetActorLocation();
	Camera->FocusGround({Center.X + 580.,(Here.Y + Above.Y) * .5,0.});
	auto Pick = [&](int32 I)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Units[I]->GetActorLocation(),Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel,Pixel,false,false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Ids[I]);
	};
	if (Run->Phase == 0 && Age >= 20)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Goal = Center + FVector(I ? 450. : -450.,0.,0.);
			Test->TestTrue(TEXT("Move selected disciple"), Pick(I)
				&& Player->Issue(ERealmOrderKind::Move,Goal,0,false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1 && Age >= 52)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" running stance"), Run->bMoved[I]
				&& FMath::Abs(Units[I]->GetActorLocation().Y - Center.Y) < 105.);
		}
		Next();
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 18)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Separate picks at three zoom levels"), Pick(0) && Pick(1)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Width[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 18)
	{
		Run->Landing = Here + FVector(0.,800.,0.);
		Run->Landing.Z = 0.;
		Run->GuardHP = Units[1]->GetHealth();
		for (int32 I = 0; I < 2; ++I)
		{
			FRealmOrder Skill;
			Skill.Kind = ERealmOrderKind::Ability;
			Skill.Sequence = Router->LastConsumed(0) + 1;
			Skill.UnitIds = {Run->Ids[I]};
			Skill.DefinitionId = I ? TEXT("TAI_A10") : TEXT("TAI_A07");
			if (I == 0)
			{
				Skill.Destination = Run->Landing;
			}
			const auto Result = Router->Submit(0,Skill);
			Test->TestTrue(Skill.DefinitionId.ToString() + TEXT(" accepted"), Result == ERealmOrderResult::Accepted);
		}
		Test->TestTrue(TEXT("Apply damage while evading"),Combat->ScheduleImpact(1,Run->Ids[1],100,Step+5));
		Next();
	}
	else if (Run->Phase == 6)
	{
		const auto* Tip = Part(Units[0],TEXT("RiderCharge"));
		Run->bCharged |= Tip && Tip->IsVisible() && Units[0]->SwordArmed();
		if (Age >= 22)
		{
			Test->TestTrue(TEXT("Eight metre landing and ready tip"),Run->bCharged && Here.Equals(Run->Landing,1.));
			Test->TestTrue(TEXT("Bank, altitude and 30 percent protection"),Run->bBank && Units[1]->MobileSteps()
				&& FMath::Abs(Above.Z - 1200.) < 1. && Units[1]->GetHealth() == Run->GuardHP - 70);
			Test->AddInfo(FString::Printf(TEXT("Rider charged %d bank %d guard HP %d steps %d"),Run->bCharged,Run->bBank,
				Units[1]->GetHealth(),Units[1]->MobileSteps()));
			Run->Targets[0] = Spawn(1,TEXT("FED_U01"),Here + FVector(0.,670.,0.));
			Run->Targets[1] = Spawn(1,TEXT("FED_U09"),Above + FVector(0.,890.,0.));
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			for (int32 I = 0; I < 2; ++I)
			{
				FRealmOrder Attack;
				Attack.Kind = ERealmOrderKind::Attack;
				Attack.Sequence = Router->LastConsumed(0) + 1;
				Attack.UnitIds = {Run->Ids[I]};
				Attack.TargetEntityId = Run->Targets[I];
				Test->TestTrue(TEXT("Attack on assigned layer"),Router->Submit(0,Attack) == ERealmOrderResult::Accepted);
			}
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		auto* Ground = Cast<ARealmUnit>(Registry->Find(Run->Targets[0]));
		auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Targets[1]));
		if (!Test->TestTrue(TEXT("Targets remain"),Ground && Air))
		{
			return true;
		}
		const int32 Damage = 5000 - Ground->GetHealth();
		if (Damage && !Run->First)
		{
			Run->First = Damage;
		}
		else if (Damage > Run->First && !Run->Second)
		{
			Run->Second = Damage - Run->First;
		}
		const auto* Tip = Part(Units[0],TEXT("RiderCharge"));
		Run->bSpent |= Damage && Tip && !Tip->IsVisible() && !Units[0]->SwordArmed();
		if (Age >= 67)
		{
			Test->AddInfo(FString::Printf(TEXT("Rider shots %d %d air hit %d gestures %d %d"),Run->First,Run->Second,
				5000 - Air->GetHealth(),Run->bStruck[0],Run->bStruck[1]));
			Test->TestTrue(TEXT("Double only on first attack"),Run->bSpent && Run->Second > 0 && FMath::Abs(Run->First - Run->Second * 2) <= 1);
			Test->TestTrue(TEXT("Single and paired blades launched"),Run->bStruck[0] && Run->bStruck[1] && Air->GetHealth() < 5000);
			Test->TestTrue(TEXT("Stance ends before cooldown"),!Units[1]->MobileSteps() && Units[1]->MobileCooldown()
				&& FMath::Abs(Part(Units[1],TEXT("RiderBoard"))->GetRelativeRotation().Roll) < 2.);
			Ground->Destroy();
			Air->Destroy();
			for (uint32 Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Hit after expiry"),Combat->ScheduleImpact(1,Id,100,Step+1));
			}
			Next();
		}
	}
	else if (Run->Phase == 8 && Age >= 16)
	{
		Test->TestTrue(TEXT("Full damage after stance"),Units[1]->GetHealth() == Run->GuardHP - 170);
		for (int32 I = 0; I < 2; ++I)
		{
			Test->TestTrue(Types[I].ToString() + TEXT(" recoil"),Run->bHit[I]);
			Test->TestTrue(TEXT("Lethal hit"),Combat->ScheduleImpact(1,Run->Ids[I],600,Step+1));
		}
		Next();
	}
	return false;
}

bool FRealmTaixuRiderView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveTaixuRider(this, MakeShared<FTaixuRiderRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmColossusView, "GardenOfRealms.Art.ColossusViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FColossusRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[2] = {};
	bool bMoving[2] = {};
	bool bSpear = false;
	bool bPush = false;
	bool bBrace = false;
	bool bExpand = false;
	bool bCracked = false;
	bool bSank = false;
	bool bStagger = false;
	uint32 Near = 0;
	uint32 Far = 0;
	uint32 Protected = 0;
	uint32 Unprotected = 0;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveColossus, FAutomationTestBase*, Test, TSharedPtr<FColossusRun>, Run);

bool FObserveColossus::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Colossus timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Ids[0])
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Spawn = Center + FVector(I ? 390. : -390.,-720.,0.);
			auto* Unit = World->SpawnActor<ARealmUnit>(Spawn, FRotator::ZeroRotator);
			const FName Type = I ? TEXT("ARC_U15") : TEXT("ARC_U14");
			Run->Ids[I] = Unit->Initialize(0, Type);
			Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
			FRealmBlockout::Dress(Unit, Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmColossusFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center - FVector(0.,720.,0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Colossus phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("ColossusRemnant")))
			{
				continue;
			}
			++Count;
			Test->TestFalse(TEXT("Nonblocking remains"), It->GetActorEnableCollision());
			if (auto* Body = Part(*It,TEXT("ColossusBody")))
			{
				const auto Lines = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ColossusFracture"));
				Run->bCracked |= Lines.Num() == 4 && CastChecked<UStaticMeshComponent>(Lines[0])->IsVisible()
					&& CastChecked<UStaticMeshComponent>(Lines[0])->GetRelativeScale3D().X > 1.;
				Run->bSank |= Part(*It,TEXT("ColossusCore")) && Body->GetRelativeLocation().Z < 140.;
			}
		}
		if (Age >= 37)
		{
			Test->TestTrue(TEXT("Shield fractures, titan sinks, remains clear"), Run->bCracked && Run->bSank && !Count);
			for (uint32 Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Removed and deselected"), !Registry->Find(Id) && !Player->GetSelectedIds().Contains(Id));
			}
			Run->Timing.Report(Test,TEXT("ARC_U14-U15"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	auto* Sentinel = Cast<ARealmUnit>(Registry->Find(Run->Ids[0]));
	auto* Titan = Cast<ARealmUnit>(Registry->Find(Run->Ids[1]));
	if (!Test->TestTrue(TEXT("Live pair"), Sentinel && Titan))
	{
		return true;
	}
	const FVector Here = Sentinel->GetActorLocation();
	const FVector There = Titan->GetActorLocation();
	Camera->FocusGround((Here + There) * .5);
	auto* Shield = Part(Sentinel,TEXT("ColossusShield"));
	auto* Spear = Part(Sentinel,TEXT("ColossusSpear"));
	auto* Arm = Part(Sentinel,TEXT("ColossusArmR"));
	auto* Star = Part(Titan,TEXT("ColossusCore"));
	auto* Waist = Part(Titan,TEXT("ColossusWaist"));
	auto* Crown = Part(Titan,TEXT("ColossusCrownA"));
	auto* Other = Part(Titan,TEXT("ColossusCrownB"));
	if (!Test->TestTrue(TEXT("Full rig and level waist"), Shield && Spear && Arm && Star && Waist && Crown && Other
		&& Waist->GetUpVector().Equals(FVector::UpVector,.001)))
	{
		return true;
	}
	auto Submit = [&](int32 I)
	{
		FRealmOrder Order;
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Run->Ids[I]};
		Order.DefinitionId = I ? TEXT("ARC_A15") : TEXT("ARC_A14");
		return Router->Submit(0,Order) == ERealmOrderResult::Accepted;
	};
	auto Pick = [&](int32 I)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(I ? There : Here, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Ids[I]);
	};
	if (!Run->Phase && Age >= 33)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Goal = Center + FVector(I ? 390. : -390.,0.,0.);
			Test->TestTrue(TEXT("March"), Pick(I) && Player->Issue(ERealmOrderKind::Move,Goal,0,false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			auto* Foot = Part(I ? Titan : Sentinel, TEXT("ColossusFootR"));
			Run->bMoving[I] |= Foot && Foot->GetRelativeLocation().Z > (I ? 219. : 185.);
		}
		if (Age >= 58)
		{
			Test->TestTrue(TEXT("Both stone bipeds lift feet"), Run->bMoving[0] && Run->bMoving[1]);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 25)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Select separately at three widths"), Pick(1) && Pick(0)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width[Run->Phase-2] * 50.,.1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 17)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto Recipient = [&](uint8 Seat, FVector At)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(At, FRotator::ZeroRotator);
			const auto Id = Unit->Initialize(Seat, Seat ? TEXT("FED_U01") : TEXT("ARC_U01"));
			Unit->SetMaxHealth(5000);
			FRealmBlockout::Dress(Unit,Data);
			return Id;
		};
		Run->Near = Recipient(1, There + FVector(0.,1000.,0.));
		Run->Far = Recipient(1, There + FVector(1001.,0.,0.));
		Run->Protected = Recipient(0, Here - FVector(800.,0.,0.));
		Run->Unprotected = Recipient(0, Here - FVector(0.,801.,0.));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Test->TestTrue(TEXT("Guard and reconstruction"), Submit(0) && Submit(1));
		Next();
	}
	else if (Run->Phase >= 6)
	{
		const auto* Civ = Router->Civilization.Get();
		auto Unit = [&](uint32 Id) { return Cast<ARealmUnit>(Registry->Find(Id)); };
		const auto* NearUnit = Unit(Run->Near);
		const auto* FarUnit = Unit(Run->Far);
		const auto* Ally = Unit(Run->Protected);
		const auto* Beyond = Unit(Run->Unprotected);
		if (!Test->TestTrue(TEXT("All field recipients alive"), NearUnit && FarUnit && Ally && Beyond))
		{
			return true;
		}
		const int32 Law = Civ->Abilities.FieldSteps(Run->Ids[0]);
		const int32 Field = Civ->Abilities.FieldSteps(Run->Ids[1]);
		const double Separation = Crown->GetRelativeLocation().Y - Other->GetRelativeLocation().Y;
		Run->bSpear |= FVector::Dist(Spear->GetComponentLocation(), Arm->GetSocketLocation(TEXT("Fist"))) > 320.;
		Run->bPush |= Star->GetRelativeLocation().X > 150.;
		Run->bBrace |= Law && FMath::Abs(Shield->GetRelativeRotation().Yaw) < 2.;
		Run->bExpand |= Field && Separation > 120.;
		Run->bStagger |= FMath::Abs(Shield->GetAttachParent()->GetRelativeRotation().Roll) > 8.
			&& FMath::Abs(Star->GetAttachParent()->GetRelativeRotation().Roll) > 8.;
		if (Run->Phase == 6 && Age >= 18)
		{
			Test->TestTrue(TEXT("Titan slows at 1000 cm only"), Field && Civ->MovementRate(*NearUnit) == .7
				&& Civ->MovementRate(*FarUnit) == 1.);
			Test->TestTrue(TEXT("Friendly protection on edge only"), Law && Civ->Abilities.FieldEffects(*Ally)
				&& !Civ->Abilities.FieldEffects(*Beyond));
			for (auto Id : {Run->Protected, Run->Unprotected, Run->Ids[0], Run->Ids[1]})
			{
				Test->TestTrue(TEXT("Wound"), Combat->ScheduleImpact(1,Id,100,Step+1));
			}
			Next();
		}
		else if (Run->Phase == 7 && Age >= 154)
		{
			Test->TestTrue(TEXT("Only boundary ally blocked 12 damage"), Ally->GetHealth() == 4912 && Beyond->GetHealth() == 4900);
			Test->TestTrue(TEXT("Eight second ward expired before ten second field"), !Law && Field
				&& !Civ->Abilities.FieldEffects(*Ally) && Civ->MovementRate(*NearUnit) == .7);
			Test->TestTrue(TEXT("Both units staggered"), Run->bStagger);
			Test->TestTrue(TEXT("Right hand releases stone spear"), Run->bSpear);
			Test->TestTrue(TEXT("Star projected"), Run->bPush);
			Test->TestTrue(TEXT("Shield turns and crowns open"), Run->bBrace && Run->bExpand);
			Next();
		}
		else if (Run->Phase == 8 && Age >= 42)
		{
			Test->TestTrue(TEXT("Field and crown spread end together"), !Field && Separation < 1.
				&& Civ->MovementRate(*NearUnit) == 1.);
			for (auto Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1,Id,5000,Step+1));
			}
			Next();
		}
	}
	return false;
}

bool FRealmColossusView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveColossus(this, MakeShared<FColossusRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArchmageView, "GardenOfRealms.Art.ArchmageViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FArchmageRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[2] = {};
	bool bGate = false;
	bool bBound = false;
	bool bSpear = false;
	bool bGather = false;
	bool bKneel = false;
	bool bHit = false;
	bool bStagger = false;
	bool bBroken = false;
	bool bMoving[2] = {};
	uint32 Near = 0;
	uint32 Far = 0;
	FVector StartPoint = FVector::ZeroVector;
	FVector Landing = FVector::ZeroVector;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveArchmage, FAutomationTestBase*, Test, TSharedPtr<FArchmageRun>, Run);

bool FObserveArchmage::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Archmage timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Ids[0])
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Spawn = Center + FVector(I ? 350. : -350.,-720.,0.);
			auto* Unit = World->SpawnActor<ARealmUnit>(Spawn, FRotator::ZeroRotator);
			const FName Type = I ? TEXT("ARC_U13") : TEXT("ARC_U12");
			Run->Ids[I] = Unit->Initialize(0, Type);
			Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
			FRealmBlockout::Dress(Unit, Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmArchmageFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center - FVector(0.,720.,0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Archmage phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("ArchmageRemnant")))
			{
				continue;
			}
			++Count;
			Test->TestFalse(TEXT("Nonblocking remains"), It->GetActorEnableCollision());
			if (auto* Orbit = Part(*It,TEXT("ScholarOrbit")))
			{
				Run->bKneel |= Orbit->GetComponentLocation().Z < 28.;
			}
			if (auto* Crown = Part(*It,TEXT("ScholarCrown")))
			{
				Run->bBroken |= Crown->GetRelativeRotation().Yaw > 75.;
			}
		}
		if (Age >= 37)
		{
			Test->TestTrue(TEXT("Rings drop, staff breaks, remains clear"), Run->bKneel && Run->bBroken && !Count);
			for (uint32 Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Removed and deselected"), !Registry->Find(Id) && !Player->GetSelectedIds().Contains(Id));
			}
			Run->Timing.Report(Test,TEXT("ARC_U12-U13"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	auto* Space = Cast<ARealmUnit>(Registry->Find(Run->Ids[0]));
	auto* Master = Cast<ARealmUnit>(Registry->Find(Run->Ids[1]));
	if (!Test->TestTrue(TEXT("Live pair"), Space && Master))
	{
		return true;
	}
	const FVector Here = Space->GetActorLocation();
	const FVector StaffAt = Master->GetActorLocation();
	Camera->FocusGround((Here + StaffAt) * .5);
	auto* Orbit = Part(Space,TEXT("ScholarOrbit"));
	auto* Focus = Part(Space,TEXT("ScholarFocus"));
	auto* Entry = Part(Space,TEXT("ScholarEntrance"));
	auto* Exit = Part(Space,TEXT("ScholarExit"));
	auto* Staff = Part(Master,TEXT("ScholarStaff"));
	auto* Crown = Part(Master,TEXT("ScholarCrown"));
	auto* Hand = Part(Master,TEXT("ScholarPalmL"));
	const auto Stones = Master->GetComponentsByTag(UStaticMeshComponent::StaticClass(),TEXT("ScholarShard"));
	if (!Test->TestTrue(TEXT("Staff joint and supporting hand remain seated"),Orbit && Focus && Entry && Exit && Staff && Crown && Hand
		&& Stones.Num() == 3 && Crown->GetComponentLocation().Equals(Staff->GetSocketLocation(TEXT("Break")),.2)
		&& Hand->GetComponentLocation().Equals(Staff->GetSocketLocation(TEXT("Support")),.2)))
	{
		return true;
	}
	auto Submit = [&](bool bBlink, FVector Goal)
	{
		FRealmOrder Order;
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Run->Ids[bBlink ? 0 : 1]};
		Order.DefinitionId = bBlink ? TEXT("ARC_A12") : TEXT("ARC_A13");
		Order.Destination = Goal;
		return Router->Submit(0,Order) == ERealmOrderResult::Accepted;
	};
	auto Pick = [&](int32 I)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(I ? StaffAt : Here, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Ids[I]);
	};
	if (!Run->Phase && Age >= 33)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Goal = Center + FVector(I ? 350. : -350.,0.,0.);
			Test->TestTrue(TEXT("March"), Pick(I) && Player->Issue(ERealmOrderKind::Move,Goal,0,false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			auto* Hem = Part(I ? Master : Space, TEXT("ScholarHem"));
			Run->bMoving[I] |= Hem && Hem->GetRelativeRotation().Pitch < -19.;
		}
		if (Age >= 54)
		{
			Test->TestTrue(TEXT("Both hems lifted"), Run->bMoving[0] && Run->bMoving[1]);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 25)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Select separately at three widths"), Pick(1) && Pick(0)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width[Run->Phase-2] * 50.,.1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 17)
	{
		Run->StartPoint = Here;
		Run->Landing = Here + FVector(0.,1200.,0.);
		Test->TestFalse(TEXT("Reject 1201 cm"),Submit(true,Here + FVector(0.,1201.,0.)));
		Test->TestFalse(TEXT("Reject occupied destination"),Submit(true,StaffAt));
		Next();
	}
	else if (Run->Phase == 6)
	{
		if (Age < 10)
		{
			Test->TestTrue(TEXT("Rejected casts keep gates dark"),!Entry->IsVisible() && !Exit->IsVisible() && Here.Equals(Run->StartPoint,.1));
		}
		else
		{
			Test->TestTrue(TEXT("Blink 1200 cm"),Submit(true,Run->Landing));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bGate |= Entry->IsVisible() && Exit->IsVisible() && Entry->GetComponentLocation().Equals(Run->StartPoint,.5)
			&& Exit->GetComponentLocation().Equals(Run->Landing,.5) && FMath::Abs(Orbit->GetRelativeRotation().Roll) < 10.;
		if (Age >= 24)
		{
			Test->TestTrue(TEXT("Only endpoints then close"),Run->bGate && Here.Equals(Run->Landing,.5)
				&& !Entry->IsVisible() && !Exit->IsVisible());
			TArray<FString> Errors;
			const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
			const FVector Aim = StaffAt + FVector(0.,840.,0.);
			auto Victim = [&](double Offset)
			{
				auto* VictimUnit = World->SpawnActor<ARealmUnit>(Aim + FVector(Offset,0.,0.),FRotator::ZeroRotator);
				const auto Id = VictimUnit->Initialize(1,TEXT("FED_U01"));
				VictimUnit->SetMaxHealth(5000);
				FRealmBlockout::Dress(VictimUnit,Data);
				return Id;
			};
			Run->Near = Victim(-600.);
			Run->Far = Victim(601.);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Test->TestTrue(TEXT("Bind"),Pick(1) && Submit(false,Aim));
			Next();
		}
	}
	else if (Run->Phase == 8)
	{
		const auto* Inside = Cast<ARealmUnit>(Registry->Find(Run->Near));
		const auto* Outside = Cast<ARealmUnit>(Registry->Find(Run->Far));
		if (!Test->TestTrue(TEXT("Both victims remain"),Inside && Outside))
		{
			return true;
		}
		Test->TestEqual(TEXT("Outside radius"),int32(Outside->BindSteps()),0);
		Run->bBound |= Inside->BindSteps() && Staff->GetRelativeRotation().Pitch < -27.;
		Run->bSpear |= FVector::Dist(Focus->GetComponentLocation(),Orbit->GetComponentLocation()) > 115.;
		const FVector Tip = Staff->GetSocketLocation(TEXT("StaffTip"));
		Run->bGather |= Stones.ContainsByPredicate([&](const UActorComponent* Stone)
		{
			return FVector::Dist(CastChecked<UStaticMeshComponent>(Stone)->GetComponentLocation(),Tip) < 35.;
		});
		Run->bStagger |= FMath::Abs(Orbit->GetAttachParent()->GetRelativeRotation().Roll) > 8.
			&& FMath::Abs(Staff->GetAttachParent()->GetRelativeRotation().Roll) > 8.;
		if (Age >= 45 && !Run->bHit)
		{
			for (auto Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Wound"),Combat->ScheduleImpact(1,Id,28,Step+1));
				Run->bHit = true;
			}
		}
		if (Age >= 68)
		{
			Test->TestTrue(TEXT("Bind at 600 cm expires"),Run->bBound && Inside->BindSteps() == 0);
			Test->TestTrue(TEXT("Stagger"),Run->bStagger);
			Test->TestTrue(TEXT("Crystal spear launched"),Run->bSpear);
			Test->TestTrue(TEXT("Shoulder stones reach staff tip"),Run->bGather);
			for (auto Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Lethal hit"),Combat->ScheduleImpact(1,Id,550,Step+1));
			}
			Next();
		}
	}
	return false;
}

bool FRealmArchmageView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveArchmage(this, MakeShared<FArchmageRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpecialistView, "GardenOfRealms.Art.SpecialistViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSpecialistRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[2] = {};
	bool bDash = false;
	bool bReach = false;
	bool bActive = false;
	bool bClosed = false;
	bool bDropped = false;
	bool bMoving[2] = {};
	int32 Wounded = 0;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSpecialist, FAutomationTestBase*, Test, TSharedPtr<FSpecialistRun>, Run);

bool FObserveSpecialist::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Specialist timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Ids[0])
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Spawn = Center + FVector(I ? 350. : -350.,-720.,0.);
			auto* Unit = World->SpawnActor<ARealmUnit>(Spawn, FRotator::ZeroRotator);
			const FName Type = I ? TEXT("ARC_U09") : TEXT("ARC_U07");
			Run->Ids[I] = Unit->Initialize(0, Type);
			Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
			FRealmBlockout::Dress(Unit, Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmSpecialistFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center - FVector(0.,720.,0.));
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Specialist phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("SpecialistRemnant")))
			{
				continue;
			}
			++Count;
			Test->TestFalse(TEXT("Nonblocking remains"), It->GetActorEnableCollision());
			if (auto* Leaf = Part(*It, TEXT("SpecialistLeafR")))
			{
				Run->bClosed |= FMath::Abs(Leaf->GetRelativeRotation().Roll) > 81.;
			}
			if (auto* Blade = Part(*It, TEXT("SpecialistBladeR")))
			{
				Run->bDropped |= Blade->GetRelativeRotation().Pitch < -50.;
			}
		}
		if (Age >= 37)
		{
			Test->TestTrue(TEXT("Blades hang, book closes, remains clear"), Run->bClosed && Run->bDropped && !Count);
			for (uint32 Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Removed and deselected"), !Registry->Find(Id) && !Player->GetSelectedIds().Contains(Id));
			}
			Run->Timing.Report(Test,TEXT("ARC_U07-U09"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	auto* Walker = Cast<ARealmUnit>(Registry->Find(Run->Ids[0]));
	auto* Medic = Cast<ARealmUnit>(Registry->Find(Run->Ids[1]));
	if (!Test->TestTrue(TEXT("Live pair"), Walker && Medic))
	{
		return true;
	}
	const FVector Here = Walker->GetActorLocation();
	const FVector BookAt = Medic->GetActorLocation();
	Camera->FocusGround((Here + BookAt) * .5);
	auto* Blade = Part(Walker, TEXT("SpecialistBladeR"));
	auto* Hand = Part(Walker, TEXT("SpecialistPalmR"));
	auto* Spine = Part(Medic, TEXT("SpecialistSpine"));
	auto* Leaf = Part(Medic, TEXT("SpecialistLeafL"));
	auto* Palm = Part(Medic, TEXT("SpecialistPalmL"));
	auto* Beam = Part(Medic, TEXT("SpecialistLink"));
	if (!Test->TestTrue(TEXT("Blade and open book stay in hands"), Blade && Hand && Leaf && Palm && Spine && Beam
		&& Blade->GetComponentLocation().Equals(Hand->GetComponentLocation(),.1)
		&& Leaf->GetComponentTransform().TransformPosition({0.,-42.,-8.}).Equals(Palm->GetComponentLocation(),.1)))
	{
		return true;
	}
	auto Submit = [&](bool bDash, FVector Goal)
	{
		FRealmOrder Order;
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Run->Ids[bDash ? 0 : 1]};
		Order.DefinitionId = bDash ? TEXT("ARC_A07") : TEXT("ARC_A09");
		Order.TargetEntityId = bDash ? 0 : Run->Ids[0];
		Order.Destination = Goal;
		return Router->Submit(0,Order) == ERealmOrderResult::Accepted;
	};
	auto Pick = [&](int32 I)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(I ? BookAt : Here, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Ids[I]);
	};
	if (!Run->Phase && Age >= 33)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Goal = Center + FVector(I ? 350. : -350.,0.,0.);
			Test->TestTrue(TEXT("March"), Pick(I) && Player->Issue(ERealmOrderKind::Move,Goal,0,false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			auto* Hem = Part(I ? Medic : Walker, TEXT("SpecialistHem"));
			Run->bMoving[I] |= Hem && Hem->GetRelativeRotation().Pitch < -19.;
		}
		if (Age >= 54)
		{
			Test->TestTrue(TEXT("Both coats swept back"), Run->bMoving[0] && Run->bMoving[1]);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 25)
	{
		const int32 Width[] = {45,100,180};
		Test->TestTrue(TEXT("Select separately at three widths"), Pick(1) && Pick(0)
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width[Run->Phase-2] * 50.,.1));
		Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 21)
	{
		Test->TestFalse(TEXT("No dash beyond six metres"), Submit(true,Here + FVector(0.,601.,0.)));
		Test->TestTrue(TEXT("Dash six metres"), Submit(true,Here + FVector(0.,600.,0.)));
		Test->TestTrue(TEXT("Wound after dash"), Combat->ScheduleImpact(1,Run->Ids[0],105,Step+1));
		Next();
	}
	else if (Run->Phase == 6)
	{
		Run->bDash |= Blade->GetRelativeLocation().X < 29. && Walker->CombatSkillCooldown() > 0;
		if (Age >= 27)
		{
			Test->TestTrue(TEXT("Retract then recover after dash"), Run->bDash && Blade->GetRelativeLocation().X > 47.);
			Walker->SetActorLocation(BookAt - FVector(901.,0.,0.));
			Test->TestFalse(TEXT("Reject heal at 901 cm"), Submit(false,FVector::ZeroVector));
			Walker->SetActorLocation(BookAt - FVector(900.,0.,0.));
			Run->Wounded = Walker->GetHealth();
			Test->TestTrue(TEXT("Begin heal at 900 cm"), Pick(1) && Submit(false,FVector::ZeroVector));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		const auto End = Beam->GetComponentTransform().TransformPosition({100.,0.,0.});
		Run->bActive |= Beam->IsVisible() && Spine->GetRelativeLocation().Z > 60.
			&& End.Equals(Here + FVector(0.,0.,105.),.5);
		if (Age >= 47)
		{
			Test->TestTrue(TEXT("One tether and two healing ticks"), Run->bActive && Walker->GetHealth() == Run->Wounded + 36);
			Walker->SetActorLocation(BookAt - FVector(901.,0.,0.));
			Test->TestTrue(TEXT("Hit book"), Combat->ScheduleImpact(1,Run->Ids[1],65,Step+1));
			Next();
		}
	}
	else if (Run->Phase == 8)
	{
		Run->bReach |= !Beam->IsVisible() && FMath::Abs(Leaf->GetRelativeRotation().Roll) > 19.;
		if (Age >= 30)
		{
			Test->TestTrue(TEXT("Out of range stops healing, pages turn and recover"), Run->bReach
				&& !Beam->IsVisible() && Walker->GetHealth() == Run->Wounded + 36 && Spine->GetRelativeLocation().Z < 34.);
			for (auto Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1,Id,550,Step+1));
			}
			Next();
		}
	}
	return false;
}

bool FRealmSpecialistView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSpecialist(this, MakeShared<FSpecialistRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmScholarView, "GardenOfRealms.Art.ScholarViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FScholarRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Ids[3] = {};
	uint32 Target = 0;
	bool Running[3] = {};
	bool Casting[3] = {};
	bool Hit[3] = {};
	bool bReleased = false;
	FString Prefix;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveScholar, FAutomationTestBase*, Test, TSharedPtr<FScholarRun>, Run);

bool FObserveScholar::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Scholar timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	auto& Elements = Router->Civilization->Elements;
	auto Spawn = [&](FName Kind, uint8 Seat, FVector Position, int32 HP)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Unit = World->SpawnActor<ARealmUnit>(Position, FRotator::ZeroRotator);
		const uint32 Id = Unit->Initialize(Seat, Kind);
		Unit->SetMaxHealth(HP);
		FRealmBlockout::Dress(Unit, Data);
		return Id;
	};
	auto Place = [&](int32 I) { return Center + FVector((I - 1) * 610.,0.,0.); };
	if (!Run->Ids[0])
	{
		auto* Tower = World->SpawnActor<ARealmBuilding>(Center + FVector(-3400.,0.,0.), FRotator::ZeroRotator);
		Tower->Initialize(0, TEXT("ARC_B04"));
		Elements.RegisterTower(Tower);
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		for (int32 I = 0; I < 900; ++I)
		{
			Nav->Step();
		}
		Test->TestTrue(TEXT("Reserve for three spells"), Elements.Energy(0) >= 15);
		for (int32 I = 0; I < 3; ++I)
		{
			Run->Ids[I] = Spawn(*FString::Printf(TEXT("ARC_U0%d"), I + 3), 0,
				Place(I) - FVector(0.,720.,0.), 122 - 9 * I);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmScholarFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Center - FVector(0.,720.,0.));
		Run->Timing.Start();
		Run->Since = Nav->SimulationStep();
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Scholar phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 3))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto Part = [](AActor* Actor, FName Name)
	{
		const auto Pieces = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	if (Run->Phase == 9)
	{
		int32 Count = 0;
		int32 Loose = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("ScholarRemnant")))
			{
				++Count;
				auto* Rod = Part(*It, TEXT("ScholarStaff"));
				auto* Hand = Part(*It, TEXT("ScholarPalmR"));
				if (Rod && Hand && !It->GetActorEnableCollision()
					&& Rod->GetComponentLocation().Z < 37. && FVector::Dist(Hand->GetComponentLocation(),Rod->GetComponentLocation()) > 30.)
				{
					++Loose;
				}
			}
		}
		Run->bReleased |= Loose == 3;
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("All three release staves and clear"), Run->bReleased && !Count);
			for (uint32 Id : Run->Ids)
			{
				Test->TestTrue(TEXT("No selection or blocking corpse"), !Registry->Find(Id) && !Player->GetSelectedIds().Contains(Id));
			}
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("ARC_U03-U05"));
			Next();
			return true;
		}
		return false;
	}
	auto* Middle = Registry->Find(Run->Ids[1]);
	if (!Middle)
	{
		Test->AddError(TEXT("Missing frost mage"));
		return true;
	}
	Camera->FocusGround(Middle->GetActorLocation());
	for (int32 I = 0; I < 3; ++I)
	{
		auto* Unit = Registry->Find(Run->Ids[I]);
		if (!Test->TestNotNull(TEXT("Live scholar"), Unit))
		{
			return true;
		}
		auto* Staff = Part(Unit, TEXT("ScholarStaff"));
		auto* Hand = Part(Unit, TEXT("ScholarPalmR"));
		auto* Support = Part(Unit, TEXT("ScholarPalmL"));
		auto* Body = Part(Unit, TEXT("ScholarBody"));
		auto* Hem = Part(Unit, TEXT("ScholarHem"));
		if (!Test->TestTrue(TEXT("Hold staff through movement, casting and damage"), Body && Staff && Hand && Support && Hem
			&& Hand->GetComponentLocation().Equals(Staff->GetSocketLocation(TEXT("Grip")), .2)
			&& (!I || Support->GetComponentLocation().Equals(Staff->GetSocketLocation(TEXT("Support")), .2))))
		{
			return true;
		}
		auto Pick = [&]()
		{
			FVector2D Pixel;
			if (!Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel))
			{
				return false;
			}
			Player->SelectScreen(Pixel, Pixel, false, false);
			return Player->GetSelectedIds().Num() == 1 && Player->GetSelectedIds().Contains(Run->Ids[I]);
		};
		if (!Run->Phase && Age >= 30)
		{
			Test->TestTrue(TEXT("March in separate lanes"), Pick()
				&& Player->Issue(ERealmOrderKind::Move, Place(I),0,false) == ERealmOrderResult::Accepted);
		}
		if (Run->Phase == 1)
		{
			Run->Running[I] |= Hem->GetRelativeRotation().Pitch < -16.;
			if (Age >= 64)
			{
				Test->TestTrue(TEXT("Robe trails and settles"), Run->Running[I] && FVector::Dist2D(Unit->GetActorLocation(), Place(I)) < 100.
					&& FMath::Abs(Hem->GetRelativeRotation().Pitch) < 1.);
			}
		}
		if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 24)
		{
			const int32 Width[] = {45,100,180};
			Test->TestTrue(TEXT("Independent selection at each width"), Pick()
				&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y,Width[Run->Phase-2] * 50.,.1));
		}
		if (Run->Phase >= 5 && Run->Phase <= 7 && I == Run->Phase - 5)
		{
			if (Age >= 9 && !Elements.Cooldown(Run->Ids[I]))
			{
				FRealmOrder Order;
				Order.Sequence = Router->LastConsumed(0) + 1;
				Order.UnitIds = {Run->Ids[I]};
				Order.Kind = ERealmOrderKind::Ability;
				Order.DefinitionId = *FString::Printf(TEXT("ARC_A0%d"), I + 3);
				if (I == 2)
				{
					Order.TargetEntityId = Run->Target;
				}
				else
				{
					Order.Destination = Center + FVector(0.,580.,0.);
				}
				if (!Test->TestTrue(TEXT("Element order accepted"), Router->Submit(0,Order) == ERealmOrderResult::Accepted))
				{
					return true;
				}
			}
			if (Elements.Cooldown(Run->Ids[I]))
			{
				Run->Casting[I] |= I == 0 ? Support->GetRelativeLocation().Z > 53. :
					I == 1 ? FMath::Abs(Staff->GetRelativeRotation().Yaw) > 15. : Staff->GetRelativeLocation().Z > 31.;
			}
			if (Age >= 38)
			{
				Test->TestTrue(TEXT("Distinct gesture after accepted spell"), Run->Casting[I]);
			}
		}
		if (Run->Phase == 8)
		{
			Run->Hit[I] |= Body->GetRelativeRotation().Roll > 10.;
			if (Age >= 25)
			{
				Test->TestTrue(TEXT("Recover from stagger before lethal hit"), Run->Hit[I]
					&& FMath::Abs(Body->GetRelativeRotation().Roll) < 1. && Combat->ScheduleImpact(1,Run->Ids[I],500,Step + 1));
			}
		}
	}
	const int32 Durations[] = {30,64,24,24,24,38,38,38,25};
	if (Age >= Durations[Run->Phase])
	{
		if (Run->Phase >= 2 && Run->Phase <= 4)
		{
			Camera->SetViewWidth(Run->Phase == 2 ? 100 : Run->Phase == 3 ? 180 : 45);
		}
		if (Run->Phase == 6)
		{
			Run->Target = Spawn(TEXT("FED_U01"),1,Center + FVector(0.,580.,0.),1500);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		}
		if (Run->Phase == 7)
		{
			for (auto Id : Run->Ids)
			{
				Test->TestTrue(TEXT("Stagger"), Combat->ScheduleImpact(1, Id, 40, Step + 1));
			}
		}
		Next();
	}
	return false;
}

bool FRealmScholarView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveScholar(this, MakeShared<FScholarRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPyromancerView, "GardenOfRealms.Art.PyromancerViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FPyromancerRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	uint32 Target = 0;
	bool bTrail = false;
	bool bLift = false;
	bool bShot = false;
	bool bFall = false;
	bool bHit = false;
	double Yaw = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObservePyromancer, FAutomationTestBase*, Test, TSharedPtr<FPyromancerRun>, Run);

bool FObservePyromancer::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Pyromancer timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Pyromancer catalog"), Data))
		{
			return true;
		}
		auto* Pyromancer = World->SpawnActor<ARealmUnit>(Center - FVector(1400.,0.,0.), FRotator::ZeroRotator);
		Run->Id = Pyromancer->Initialize(0, TEXT("ARC_U08"));
		Pyromancer->SetMaxHealth(266);
		FRealmBlockout::Dress(Pyromancer, Data);
		FParse::Value(FCommandLine::Get(), TEXT("RealmPyromancerFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Pyromancer->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Pyromancer phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 8)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("PyromancerRemnant")))
			{
				continue;
			}
			++Remnants;
			for (auto* Part : It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PyreDais")))
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
				Run->bFall |= FMath::Abs(Mesh->GetRelativeLocation().Y) > 170. && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
					&& FMath::IsNearlyEqual(Mesh->GetAttachParent()->GetRelativeRotation().Yaw, Run->Yaw, .1);
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Dais splits and clears without collision"), Run->bFall && !Remnants);
			Run->Timing.Report(Test, TEXT("ARC_U08"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live mage"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Core = Part(TEXT("PyreCore"));
	const auto* Sleeve = Part(TEXT("PyreSleeve"));
	const auto* Hem = Part(TEXT("PyreHem"));
	if (!Test->TestTrue(TEXT("Live rig"), Core && Sleeve && Hem))
	{
		return true;
	}
	const double Height = Core->GetRelativeLocation().Z;
	const auto& Elements = Router->Civilization->Elements;
	if (Run->Phase == 0 && Age >= 24)
	{
		Test->TestTrue(TEXT("Idle then glide"), Height > 380. && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bTrail |= Hem->GetRelativeRotation().Pitch < -15.;
		if (Age >= 100)
		{
			Test->TestTrue(TEXT("Robe trails and settles"), Run->bTrail && FVector::Dist2D(Point, Center) < 120.
				&& FMath::Abs(Hem->GetRelativeRotation().Pitch) < 1.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("High focus and selectable dais"), Pick() && Height > 380.
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = TEXT("ARC_A08");
			Order.Destination = Center + FVector(900.,0.,0.);
			Test->TestTrue(TEXT("Cast fire on visible ground"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bLift |= Height > 414. && Sleeve->GetRelativeRotation().Pitch > 12.;
		Run->bShot |= Height > 550. && Sleeve->GetRelativeRotation().Pitch < -12.;
		if (Age >= 32)
		{
			Test->TestTrue(TEXT("Lift, launch and recover on active fire"), Run->bLift && Run->bShot && Height < 410.
				&& FMath::IsNearlyEqual(Core->GetRelativeLocation().X, 99., .1)
				&& Elements.Cooldown(Run->Id) > 0 && Elements.Zones().ContainsByPredicate([](const auto& Zone)
				{
					return Zone.Effect == TEXT("ARC_A08") && Zone.Radius == 500.;
				}));
			TArray<FString> Errors;
			auto* Victim = World->SpawnActor<ARealmBuilding>(Center + FVector(-850.,850.,0.), FRotator::ZeroRotator);
			Run->Target = Victim->Initialize(1, TEXT("FED_B03"));
			Victim->SetMaxHealth(3000);
			FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
			Run->bShot = false;
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		Run->bShot |= Height > 550.;
		if (Age >= 44)
		{
			const auto* Victim = Cast<ARealmBuilding>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Siege salvo during cooldown"), Run->bShot && Victim && Victim->GetHealth() < 3000);
			Test->TestTrue(TEXT("Hit mage"), Combat->ScheduleImpact(1, Run->Id, 50, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bHit |= Core->GetRelativeScale3D().X < .85;
		if (Age >= 22)
		{
			Test->TestTrue(TEXT("Flame shrinks then recovers"), Run->bHit && Unit->GetHealth() == 216 && Core->GetRelativeScale3D().X > .99);
			Run->Yaw = Core->GetAttachParent()->GetRelativeRotation().Yaw;
			Test->TestTrue(TEXT("Lethal hit"), Combat->ScheduleImpact(1, Run->Id, 216, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmPyromancerView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObservePyromancer(this, MakeShared<FPyromancerRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordCannonView, "GardenOfRealms.Art.SwordCannonViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSwordCannonRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	uint32 Target = 0;
	bool bRolling = false;
	bool bRaised = false;
	bool bHit = false;
	bool bShot = false;
	uint8 Fired = 0;
	bool bFallen = false;
	double Yaw = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSwordCannon, FAutomationTestBase*, Test, TSharedPtr<FSwordCannonRun>, Run);

bool FObserveSwordCannon::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("SwordCannon timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("SwordCannon catalog"), Data))
		{
			return true;
		}
		auto* SwordCannon = World->SpawnActor<ARealmUnit>(Center - FVector(1400.,0.,0.), FRotator::ZeroRotator);
		Run->Id = SwordCannon->Initialize(0, TEXT("TAI_U08"));
		SwordCannon->SetMaxHealth(339);
		FRealmBlockout::Dress(SwordCannon, Data);
		FParse::Value(FCommandLine::Get(), TEXT("RealmSwordCannonFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(SwordCannon->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("SwordCannon phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 9)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("SwordCannonRemnant")))
			{
				continue;
			}
			++Remnants;
			for (auto* Part : It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("SwordCannonBody")))
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
				Run->bFallen |= Mesh->GetRelativeScale3D().Z < .7 && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
					&& FMath::IsNearlyEqual(Mesh->GetAttachParent()->GetRelativeRotation().Yaw, Run->Yaw, .1);
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Wreck keeps heading, collapses and clears"), Run->bFallen && !Remnants);
			Run->Timing.Report(Test, TEXT("TAI_U08"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live sword cannon"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Body = Part(TEXT("SwordCannonBody"));
	const auto* Wheel = Part(TEXT("SwordCannonWheel"));
	const auto* Rack = Part(TEXT("SwordCannonCase"));
	const auto Bundles = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("SwordCannonVolley"));
	if (!Test->TestTrue(TEXT("Wheel, carriage and three sword cases"), Body && Wheel && Rack && Bundles.Num() == 3))
	{
		return true;
	}
	int32 Flying = 0;
	int32 Loaded = 0;
	for (auto* Item : Bundles)
	{
		const auto* Bundle = CastChecked<UStaticMeshComponent>(Item);
		if (!Bundle->IsVisible())
		{
			continue;
		}
		if (Bundle->GetRelativeLocation().X > 425.)
		{
			++Flying;
			if (Run->Phase == 5)
			{
				const double Side = Bundle->GetAttachParent()->GetRelativeLocation().Y;
				Run->Fired |= Side < -1. ? 1 : Side > 1. ? 4 : 2;
			}
		}
		else
		{
			++Loaded;
		}
	}
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), Loaded == 3 && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bRolling |= FMath::Abs(Wheel->GetRelativeRotation().Pitch) > 28. && Rack->GetRelativeRotation().Pitch < 1.;
		if (Age >= 96)
		{
			Test->TestTrue(TEXT("Roll to destination with cases down"), Run->bRolling && FVector::Dist2D(Point, Center) < 120.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Three loaded cases and selectable chassis"), Pick() && Loaded == 3
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = TEXT("TAI_A08");
			Order.Destination = Center + FVector(900.,0.,0.);
			Test->TestTrue(TEXT("Cast sword rain"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bRaised |= Rack->GetRelativeRotation().Pitch > 32. && Flying == 1;
		if (Age >= 37)
		{
			Test->TestTrue(TEXT("Three separate launches and reload during cooldown"), Run->bRaised && Run->Fired == 7
				&& Loaded == 3 && Rack->GetRelativeRotation().Pitch < 7. && Unit->CombatSkillCooldown() > 0);
			TArray<FString> Errors;
			auto* Victim = World->SpawnActor<ARealmBuilding>(Center + FVector(950.,770.,0.), FRotator::ZeroRotator);
			Run->Target = Victim->Initialize(1, TEXT("FED_B03"));
			Victim->SetMaxHealth(3000);
			FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		Run->bShot |= Flying == 3;
		if (Age >= 42)
		{
			const auto* Victim = Cast<ARealmBuilding>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Simultaneous siege salvo damages target"), Run->bShot && Victim && Victim->GetHealth() < 3000);
			Test->TestTrue(TEXT("Impact"), Combat->ScheduleImpact(1, Run->Id, 90, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bHit |= FMath::Abs(Body->GetRelativeRotation().Roll) > 2.;
		if (Age >= 18)
		{
			Test->TestTrue(TEXT("Chassis rocks on hit"), Run->bHit && Unit->GetHealth() == 249);
			Next();
		}
	}
	else if (Run->Phase == 8 && Age >= 16)
	{
		Test->TestTrue(TEXT("Chassis settled"), FMath::Abs(Body->GetRelativeRotation().Roll) < .1 && Loaded == 3);
		Run->Yaw = Body->GetAttachParent()->GetRelativeRotation().Yaw;
		Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 249, Step + 1));
		Next();
	}
	return false;
}

bool FRealmSwordCannonView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSwordCannon(this, MakeShared<FSwordCannonRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCorrosionCartView, "GardenOfRealms.Art.CorrosionCartViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FCorrosionCartRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	uint32 Target = 0;
	bool bRolled = false;
	bool bLocked = true;
	bool bLamp = false;
	bool bDeflected = false;
	bool bRaised = false;
	bool bReloaded = false;
	bool bShot = false;
	bool bFallen = false;
	double Yaw = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveCorrosionCart, FAutomationTestBase*, Test, TSharedPtr<FCorrosionCartRun>, Run);

bool FObserveCorrosionCart::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("CorrosionCart timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("CorrosionCart catalog"), Data))
		{
			return true;
		}
		auto* CorrosionCart = World->SpawnActor<ARealmUnit>(Center - FVector(1400.,0.,0.), FRotator::ZeroRotator);
		Run->Id = CorrosionCart->Initialize(0, TEXT("NGT_U08"));
		CorrosionCart->SetMaxHealth(268);
		FRealmBlockout::Dress(CorrosionCart, Data);
		FParse::Value(FCommandLine::Get(), TEXT("RealmCorrosionCartFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(CorrosionCart->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("CorrosionCart phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 9)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Lamps = 0;
		for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
		{
			Lamps += It->DeathId == Run->Id;
		}
		Run->bLamp |= Lamps == 1;
		Test->TestTrue(TEXT("No duplicate soul drops"), Lamps <= 1);
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("CorrosionCartRemnant")))
			{
				continue;
			}
			++Remnants;
			for (auto* Part : It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("CorrosionCartBody")))
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
				Run->bFallen |= Mesh->GetRelativeLocation().Z < 50. && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
					&& FMath::IsNearlyEqual(Mesh->GetAttachParent()->GetRelativeRotation().Yaw, Run->Yaw, .1);
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Wreck folds, drops one lamp and clears"), Run->bFallen && !Remnants && Run->bLamp);
			Run->Timing.Report(Test, TEXT("NGT_U08"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live corrosion cart"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Arm = Part(TEXT("CorrosionCartArm"));
	const auto* Jar = Part(TEXT("CorrosionCartJar"));
	const auto* Winch = Part(TEXT("CorrosionCartWinch"));
	const auto* Body = Part(TEXT("CorrosionCartBody"));
	const auto Wheels = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("CorrosionCartWheel"));
	if (!Test->TestTrue(TEXT("Live rig"), Arm && Jar && Winch && Body && Wheels.Num() == 4))
	{
		return true;
	}
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), Jar->IsVisible() && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		const auto* Rear = CastChecked<UStaticMeshComponent>(Wheels[0]);
		Run->bRolled |= FMath::Abs(Rear->GetRelativeRotation().Pitch) > 30.;
		Run->bLocked &= Arm->GetRelativeRotation().IsNearlyZero();
		if (Age >= 100)
		{
			Test->TestTrue(TEXT("Wheels roll with arm locked to destination"), Run->bRolled && Run->bLocked && FVector::Dist2D(Point, Center) < 120.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Loaded cart selectable"), Pick() && Jar->IsVisible()
			&& Unit->GetHealth() == 268 && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 100, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bDeflected |= FMath::Abs(CastChecked<UStaticMeshComponent>(Wheels[0])->GetRelativeLocation().Y) > 151.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Axle shifts under impact"), Run->bDeflected && Unit->GetHealth() == 168);
			TArray<FString> Errors;
			auto* Victim = World->SpawnActor<ARealmBuilding>(Center + FVector(900.,800.,0.), FRotator::ZeroRotator);
			Run->Target = Victim->Initialize(1, TEXT("FED_B03"));
			Victim->SetMaxHealth(3000);
			FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		Run->bRaised |= Arm->GetRelativeRotation().Pitch < -74.;
		Run->bShot |= Run->bRaised && Jar->IsVisible() && FVector::Dist2D(Jar->GetComponentLocation(), Point) > 435.;
		Run->bReloaded |= Run->bShot && Jar->IsVisible() && Jar->GetRelativeLocation().X < -230.
			&& Winch->GetRelativeRotation().IsNearlyZero();
		if (Age >= 51)
		{
			const auto* Victim = Cast<ARealmBuilding>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Siege hit plus two corrosion ticks, cart reloaded"),
				Run->bReloaded && Victim && Victim->GetHealth() == 2651 && Unit->CombatSkillCooldown() > 0
				&& Router->Civilization->Abilities.CorrosionSteps(Run->Target) > 0);
			Next();
		}
	}
	else if (Run->Phase == 7 && Age >= 82)
	{
		const auto* Victim = Cast<ARealmBuilding>(Registry->Find(Run->Target));
		Test->TestTrue(TEXT("Second shot does not refresh six ticks"), Victim && Victim->GetHealth() == 2258
			&& !Router->Civilization->Abilities.CorrosionSteps(Run->Target));
		Next();
	}
	else if (Run->Phase == 8 && Age >= 16)
	{
		Run->Yaw = Body->GetAttachParent()->GetRelativeRotation().Yaw;
		Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 168, Step + 1));
		Next();
	}
	return false;
}

bool FRealmCorrosionCartView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveCorrosionCart(this, MakeShared<FCorrosionCartRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTimberBeastView, "GardenOfRealms.Art.TimberBeastViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FTimberBeastRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	uint32 Target = 0;
	bool bLeft = false;
	bool bRight = false;
	bool bDeflected = false;
	bool bRaised = false;
	bool bReloaded = false;
	bool bShot = false;
	bool bFallen = false;
	double Yaw = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveTimberBeast, FAutomationTestBase*, Test, TSharedPtr<FTimberBeastRun>, Run);

bool FObserveTimberBeast::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("TimberBeast timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("TimberBeast catalog"), Data))
		{
			return true;
		}
		auto* TimberBeast = World->SpawnActor<ARealmUnit>(Center - FVector(1400.,0.,0.), FRotator::ZeroRotator);
		Run->Id = TimberBeast->Initialize(0, TEXT("EMR_U08"));
		TimberBeast->SetMaxHealth(310);
		FRealmBlockout::Dress(TimberBeast, Data);
		FParse::Value(FCommandLine::Get(), TEXT("RealmTimberBeastFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(TimberBeast->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("TimberBeast phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 9)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("TimberBeastRemnant")))
			{
				continue;
			}
			++Remnants;
			for (auto* Part : It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TimberBeastBody")))
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
				Run->bFallen |= Mesh->GetRelativeLocation().Z < 98. && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
					&& FMath::IsNearlyEqual(Mesh->GetAttachParent()->GetRelativeRotation().Yaw, Run->Yaw, .1);
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Wreck keeps heading, folds and clears"), Run->bFallen && !Remnants);
			Run->Timing.Report(Test, TEXT("EMR_U08"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live beast"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Arm = Part(TEXT("TimberBeastArm"));
	const auto* Rock = Part(TEXT("TimberBeastRock"));
	const auto* Frame = Part(TEXT("TimberBeastFrame"));
	const auto* Body = Part(TEXT("TimberBeastBody"));
	const auto Feet = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TimberBeastHoof"));
	if (!Test->TestTrue(TEXT("Live rig"), Arm && Rock && Frame && Body && Feet.Num() == 4))
	{
		return true;
	}
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), Rock->IsVisible() && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		const double Delta = CastChecked<UStaticMeshComponent>(Feet[0])->GetComponentLocation().Z
			- CastChecked<UStaticMeshComponent>(Feet[1])->GetComponentLocation().Z;
		Run->bLeft |= Delta > 15. && Arm->GetRelativeRotation().IsNearlyZero();
		Run->bRight |= Delta < -15. && Arm->GetRelativeRotation().IsNearlyZero();
		if (Age >= 95)
		{
			Test->TestTrue(TEXT("Alternating stride to destination"), Run->bLeft && Run->bRight && FVector::Dist2D(Point, Center) < 120.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Loaded beast selectable"), Pick() && Rock->IsVisible()
			&& Unit->GetHealth() == 310 && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 100, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bDeflected |= Frame->GetRelativeLocation().X < -9.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Frame shifts under impact"), Run->bDeflected && Unit->GetHealth() == 210);
			TArray<FString> Errors;
			auto* Victim = World->SpawnActor<ARealmBuilding>(Center + FVector(900.,800.,0.), FRotator::ZeroRotator);
			Run->Target = Victim->Initialize(1, TEXT("FED_B03"));
			Victim->SetMaxHealth(3000);
			FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		Run->bRaised |= Arm->GetRelativeRotation().Pitch < -74.;
		Run->bShot |= Run->bRaised && Rock->IsVisible() && FVector::Dist2D(Rock->GetComponentLocation(), Point) > 435.;
		Run->bReloaded |= Run->bShot && Rock->IsVisible() && Rock->GetRelativeLocation().X < -265.;
		if (Age >= 51)
		{
			const auto* Victim = Cast<ARealmBuilding>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Splinter deals 393, arm resets and reloads"),
				Run->bReloaded && Victim && Victim->GetHealth() == 2607 && Unit->CombatSkillCooldown() > 0);
			Next();
		}
	}
	else if (Run->Phase == 7 && Age >= 66)
	{
		const auto* Victim = Cast<ARealmBuilding>(Registry->Find(Run->Target));
		Test->TestTrue(TEXT("Unboosted second shot deals 298"), Victim && Victim->GetHealth() == 2309);
		Next();
	}
	else if (Run->Phase == 8 && Age >= 16)
	{
		Run->Yaw = Body->GetAttachParent()->GetRelativeRotation().Yaw;
		Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 210, Step + 1));
		Next();
	}
	return false;
}

bool FRealmTimberBeastView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveTimberBeast(this, MakeShared<FTimberBeastRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmArmoredBearView, "GardenOfRealms.Art.ArmoredBearViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FArmoredBearRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	uint32 Target = 0;
	bool bLeft = false;
	bool bRight = false;
	bool bDeflected = false;
	bool bRaised = false;
	bool bShot = false;
	bool bFallen = false;
	double Yaw = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveArmoredBear, FAutomationTestBase*, Test, TSharedPtr<FArmoredBearRun>, Run);

bool FObserveArmoredBear::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("ArmoredBear timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("ArmoredBear catalog"), Data))
		{
			return true;
		}
		auto* ArmoredBear = World->SpawnActor<ARealmUnit>(Center - FVector(1400.,0.,0.), FRotator::ZeroRotator);
		Run->Id = ArmoredBear->Initialize(0, TEXT("EMR_U06"));
		ArmoredBear->SetMaxHealth(651);
		FRealmBlockout::Dress(ArmoredBear, Data);
		FParse::Value(FCommandLine::Get(), TEXT("RealmArmoredBearFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(ArmoredBear->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("ArmoredBear phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 9)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("ArmoredBearRemnant")))
			{
				continue;
			}
			++Remnants;
			for (auto* Part : It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ArmoredBearBody")))
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
				Run->bFallen |= Mesh->GetRelativeLocation().Z < 98. && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
					&& FMath::IsNearlyEqual(Mesh->GetAttachParent()->GetRelativeRotation().Yaw, Run->Yaw, .1);
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Wreck keeps heading, folds and clears"), Run->bFallen && !Remnants);
			Run->Timing.Report(Test, TEXT("EMR_U06"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live bear"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Head = Part(TEXT("ArmoredBearHead"));
	const auto* Jaw = Part(TEXT("ArmoredBearJaw"));
	const auto* Plate = Part(TEXT("ArmoredBearPlate"));
	const auto* Body = Part(TEXT("ArmoredBearBody"));
	const auto* Wave = Part(TEXT("ArmoredBearWave"));
	const auto Feet = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ArmoredBearPaw"));
	if (!Test->TestTrue(TEXT("Live rig"), Head && Jaw && Body && Plate && Wave && Feet.Num() == 4))
	{
		return true;
	}
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), Head->GetRelativeRotation().Pitch < 0. && !Wave->IsVisible() && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		const double Delta = CastChecked<UStaticMeshComponent>(Feet[0])->GetComponentLocation().Z
			- CastChecked<UStaticMeshComponent>(Feet[1])->GetComponentLocation().Z;
		Run->bLeft |= Delta > 15.;
		Run->bRight |= Delta < -15.;
		if (Age >= 72)
		{
			Test->TestTrue(TEXT("Alternating stride to destination"), Run->bLeft && Run->bRight && FVector::Dist2D(Point, Center) < 120.);
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = TEXT("EMR_A06");
			Test->TestTrue(TEXT("Cast Roar"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Roaring bear selectable"), Pick() && Jaw->GetRelativeRotation().Pitch < -24.
			&& Head->GetRelativeRotation().Pitch > 25. && Unit->GetHealth() == 651
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 100, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bDeflected |= FMath::Abs(Plate->GetRelativeLocation().Y) > 100.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Roar reduces damage by 15 and shoulder recoils"), Run->bDeflected && Unit->GetHealth() == 566);
			TArray<FString> Errors;
			auto* Victim = World->SpawnActor<ARealmBuilding>(Center + FVector(900.,800.,0.), FRotator::ZeroRotator);
			Run->Target = Victim->Initialize(1, TEXT("FED_B03"));
			Victim->SetMaxHealth(3000);
			FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		auto* Paw = CastChecked<UStaticMeshComponent>(Feet[0]);
		Run->bRaised |= Paw->GetRelativeLocation().Z > 104.;
		Run->bShot |= Run->bRaised && Wave->IsVisible() && Paw->GetRelativeLocation().Z < 70.;
		if (Age >= 66)
		{
			const auto* Victim = Cast<ARealmBuilding>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Paws strike, wave travels and target takes damage"),
				Run->bShot && Victim && Victim->GetHealth() < 3000);
			Test->TestTrue(TEXT("Roar expires"), Jaw->GetRelativeRotation().IsNearlyZero()
				&& Router->Civilization->Abilities.FieldSteps(Run->Id) == 0);
			Test->TestTrue(TEXT("Second impact"), Combat->ScheduleImpact(1, Run->Id, 100, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7 && Age >= 16)
	{
		Test->TestTrue(TEXT("Full damage after roar"), Unit->GetHealth() == 466);
		Next();
	}
	else if (Run->Phase == 8 && Age >= 16)
	{
		Run->Yaw = Body->GetAttachParent()->GetRelativeRotation().Yaw;
		Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 466, Step + 1));
		Next();
	}
	return false;
}

bool FRealmArmoredBearView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveArmoredBear(this, MakeShared<FArmoredBearRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBlackKnightView, "GardenOfRealms.Art.BlackKnightViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FBlackKnightRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	uint32 Target = 0;
	bool bLeft = false;
	bool bRight = false;
	bool bDeflected = false;
	bool bShattered = false;
	bool bLamp = false;
	bool bShot = false;
	bool bFallen = false;
	double Yaw = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveBlackKnight, FAutomationTestBase*, Test, TSharedPtr<FBlackKnightRun>, Run);

bool FObserveBlackKnight::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("BlackKnight timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("BlackKnight catalog"), Data))
		{
			return true;
		}
		auto* BlackKnight = World->SpawnActor<ARealmUnit>(Center - FVector(1400.,0.,0.), FRotator::ZeroRotator);
		Run->Id = BlackKnight->Initialize(0, TEXT("NGT_U06"));
		BlackKnight->SetMaxHealth(564);
		FRealmBlockout::Dress(BlackKnight, Data);
		FParse::Value(FCommandLine::Get(), TEXT("RealmBlackKnightFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(BlackKnight->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("BlackKnight phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 9)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Lamps = 0;
		for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
		{
			Lamps += It->DeathId == Run->Id;
		}
		Run->bLamp |= Lamps == 1;
		Test->TestTrue(TEXT("No duplicate soul drops"), Lamps <= 1);
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("BlackKnightRemnant")))
			{
				continue;
			}
			++Remnants;
			for (auto* Part : It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("BlackKnightThigh")))
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
				Run->bFallen |= FMath::Abs(Mesh->GetRelativeRotation().Pitch) > 63. && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
					&& FMath::IsNearlyEqual(Mesh->GetAttachParent()->GetRelativeRotation().Yaw, Run->Yaw, .1);
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Knight drops one soul lamp"), Run->bLamp);
			Test->TestTrue(TEXT("Wreck keeps heading, folds and clears"), Run->bFallen && !Remnants);
			Run->Timing.Report(Test, TEXT("NGT_U06"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live black knight"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Rib = Part(TEXT("BlackKnightRib"));
	const auto* Body = Part(TEXT("BlackKnightBody"));
	const auto* Spike = Part(TEXT("BlackKnightSpike"));
	const auto* Corner = Part(TEXT("BlackKnightCorner"));
	const auto Feet = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("BlackKnightHoof"));
	if (!Test->TestTrue(TEXT("Live rig"), Rib && Body && Spike && Corner && Feet.Num() == 4))
	{
		return true;
	}
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), Rib->GetRelativeRotation().IsNearlyZero() && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		const double Delta = CastChecked<UStaticMeshComponent>(Feet[0])->GetComponentLocation().Z
			- CastChecked<UStaticMeshComponent>(Feet[1])->GetComponentLocation().Z;
		Run->bLeft |= Delta > 15.;
		Run->bRight |= Delta < -15.;
		if (Age >= 72)
		{
			Test->TestTrue(TEXT("Alternating stride to destination"), Run->bLeft && Run->bRight && FVector::Dist2D(Point, Center) < 120.);
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = TEXT("NGT_A06");
			Test->TestTrue(TEXT("Cast Black Guard"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Shielded black knight selectable"), Pick() && Rib->GetRelativeRotation().Yaw < -35.
			&& Unit->GetShield() == 160 && Unit->GetHealth() == 564
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 80, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bDeflected |= Corner->GetRelativeRotation().Pitch < -20.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Shield absorbs 80 and corner recoils"), Run->bDeflected && Unit->GetHealth() == 564
				&& Unit->GetShield() == 80 && Rib->GetRelativeRotation().Yaw < -35.);
			TArray<FString> Errors;
			auto* Victim = World->SpawnActor<ARealmBuilding>(Center + FVector(900.,800.,0.), FRotator::ZeroRotator);
			Run->Target = Victim->Initialize(1, TEXT("FED_B03"));
			Victim->SetMaxHealth(3000);
			FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		Run->bShot |= Spike->GetRelativeLocation().X > 300. && Rib->GetRelativeRotation().Yaw < -35.;
		if (Age >= 32)
		{
			const auto* Victim = Cast<ARealmBuilding>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Hooked spike damages target while ribs close"),
				Run->bShot && Victim && Victim->GetHealth() < 3000 && Unit->GetShield() == 80);
			Test->TestTrue(TEXT("Second impact"), Combat->ScheduleImpact(1, Run->Id, 140, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bShattered |= Rib->GetRelativeRotation().Yaw > 15. && Body->GetRelativeRotation().Pitch > 4.;
		if (Age >= 16)
		{
			Test->TestTrue(TEXT("Overflow deals exactly 60 HP"), Run->bShattered && Unit->GetShield() == 0
				&& Unit->GetHealth() == 504 && !Unit->GuardSteps());
			Next();
		}
	}
	else if (Run->Phase == 8 && Age >= 16)
	{
		Run->Yaw = Body->GetAttachParent()->GetRelativeRotation().Yaw;
		Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 504, Step + 1));
		Next();
	}
	return false;
}

bool FRealmBlackKnightView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveBlackKnight(this, MakeShared<FBlackKnightRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordmasterView, "GardenOfRealms.Art.SwordmasterViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSwordmasterRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	uint32 Target = 0;
	bool bLeft = false;
	bool bRight = false;
	bool bDeflected = false;
	bool bShattered = false;
	double OrbitY = 0.;
	bool bShot = false;
	bool bFallen = false;
	double Yaw = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSwordmaster, FAutomationTestBase*, Test, TSharedPtr<FSwordmasterRun>, Run);

bool FObserveSwordmaster::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Swordmaster timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Swordmaster catalog"), Data))
		{
			return true;
		}
		auto* Swordmaster = World->SpawnActor<ARealmUnit>(Center - FVector(1400.,0.,0.), FRotator::ZeroRotator);
		Run->Id = Swordmaster->Initialize(0, TEXT("TAI_U06"));
		Swordmaster->SetMaxHealth(713);
		FRealmBlockout::Dress(Swordmaster, Data);
		FParse::Value(FCommandLine::Get(), TEXT("RealmSwordmasterFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Swordmaster->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Swordmaster phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 9)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("SwordmasterRemnant")))
			{
				continue;
			}
			++Remnants;
			for (auto* Part : It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("SwordmasterBody")))
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
				Run->bFallen |= Mesh->GetRelativeRotation().Pitch < -65. && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
					&& FMath::IsNearlyEqual(Mesh->GetAttachParent()->GetRelativeRotation().Yaw, Run->Yaw, .1);
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Wreck keeps heading, folds and clears"), Run->bFallen && !Remnants);
			Run->Timing.Report(Test, TEXT("TAI_U06"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live swordmaster"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Pearl = Part(TEXT("SwordmasterPearl"));
	const auto* Body = Part(TEXT("SwordmasterBody"));
	const auto Blades = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("SwordmasterBlade"));
	const auto Feet = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("SwordmasterBoot"));
	if (!Test->TestTrue(TEXT("Live rig"), Pearl && Body && Blades.Num() == 5 && Feet.Num() == 2))
	{
		return true;
	}
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), !Pearl->IsVisible() && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		const double Delta = CastChecked<UStaticMeshComponent>(Feet[0])->GetComponentLocation().Z
			- CastChecked<UStaticMeshComponent>(Feet[1])->GetComponentLocation().Z;
		Run->bLeft |= Delta > 15.;
		Run->bRight |= Delta < -15.;
		if (Age >= 72)
		{
			Test->TestTrue(TEXT("Alternating stride to destination"), Run->bLeft && Run->bRight && FVector::Dist2D(Point, Center) < 120.);
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = TEXT("TAI_A06");
			Test->TestTrue(TEXT("Cast Golden Core"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Shielded swordmaster selectable"), Pick() && Pearl->IsVisible()
			&& Unit->GetShield() == 180 && Unit->GetHealth() == 713
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 2)
		{
			Run->OrbitY = Pearl->GetRelativeLocation().Y;
		}
		if (Run->Phase == 4)
		{
			Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 80, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bDeflected |= Body->GetRelativeRotation().Pitch > 4.;
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("Shield absorbs 80 and torso recoils"), Run->bDeflected && Unit->GetHealth() == 713
				&& Unit->GetShield() == 100 && Pearl->IsVisible());
			TArray<FString> Errors;
			auto* Victim = World->SpawnActor<ARealmBuilding>(Center + FVector(900.,800.,0.), FRotator::ZeroRotator);
			Run->Target = Victim->Initialize(1, TEXT("FED_B03"));
			Victim->SetMaxHealth(3000);
			FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		int32 Drawn = 0;
		for (auto* PartMesh : Blades)
		{
			Drawn += CastChecked<UStaticMeshComponent>(PartMesh)->GetRelativeLocation().X > 70.;
		}
		Run->bShot |= Drawn == 1 && Pearl->IsVisible() && FMath::Abs(Pearl->GetRelativeLocation().Y - Run->OrbitY) > 12.;
		if (Age >= 32)
		{
			const auto* Victim = Cast<ARealmBuilding>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Single flying sword damages target while shield orbits"),
				Run->bShot && Victim && Victim->GetHealth() < 3000 && Unit->GetShield() == 100);
			Test->TestTrue(TEXT("Second impact"), Combat->ScheduleImpact(1, Run->Id, 140, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bShattered |= !Pearl->IsVisible() && Body->GetRelativeRotation().Pitch > 4.;
		if (Age >= 16)
		{
			Test->TestTrue(TEXT("Overflow deals exactly 40 HP"), Run->bShattered && Unit->GetShield() == 0
				&& Unit->GetHealth() == 673 && !Unit->MobileSteps());
			Next();
		}
	}
	else if (Run->Phase == 8 && Age >= 16)
	{
		Run->Yaw = Body->GetAttachParent()->GetRelativeRotation().Yaw;
		Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 673, Step + 1));
		Next();
	}
	return false;
}

bool FRealmSwordmasterView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSwordmaster(this, MakeShared<FSwordmasterRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmGolemView, "GardenOfRealms.Art.GolemViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FGolemRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	uint32 Target = 0;
	bool bLeft = false;
	bool bRight = false;
	bool bCrack = false;
	bool bShot = false;
	bool bFallen = false;
	double Yaw = 0.;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveGolem, FAutomationTestBase*, Test, TSharedPtr<FGolemRun>, Run);

bool FObserveGolem::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Golem timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Test->TestNotNull(TEXT("Golem catalog"), Data))
		{
			return true;
		}
		auto* Golem = World->SpawnActor<ARealmUnit>(Center - FVector(1400.,0.,0.), FRotator::ZeroRotator);
		Run->Id = Golem->Initialize(0, TEXT("ARC_U06"));
		Golem->SetMaxHealth(558);
		FRealmBlockout::Dress(Golem, Data);
		FParse::Value(FCommandLine::Get(), TEXT("RealmGolemFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Golem->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Golem phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 8)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("GolemRemnant")))
			{
				continue;
			}
			++Remnants;
			for (auto* Part : It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("GolemBody")))
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
				Run->bFallen |= Mesh->GetRelativeRotation().Pitch < -65. && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
					&& FMath::IsNearlyEqual(Mesh->GetAttachParent()->GetRelativeRotation().Yaw, Run->Yaw, .1);
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Wreck keeps heading, folds and clears"), Run->bFallen && !Remnants);
			Run->Timing.Report(Test, TEXT("ARC_U06"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live golem"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Seal = Part(TEXT("GolemSeal"));
	const auto* Plate = Part(TEXT("GolemPlate"));
	const auto* Crack = Part(TEXT("GolemCrack"));
	const auto* Fist = Part(TEXT("GolemFist"));
	const auto* Ring = Part(TEXT("GolemRing"));
	const auto* Wedge = Part(TEXT("GolemWedge"));
	const auto Feet = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("GolemFoot"));
	if (!Test->TestTrue(TEXT("Live rig"), Seal && Plate && Crack && Fist && Ring && Wedge && Feet.Num() == 2))
	{
		return true;
	}
	const bool bClosed = FMath::Abs(Plate->GetRelativeLocation().Y) < 60.;
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), !bClosed && !Seal->IsVisible() && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		const double Delta = CastChecked<UStaticMeshComponent>(Feet[0])->GetComponentLocation().Z
			- CastChecked<UStaticMeshComponent>(Feet[1])->GetComponentLocation().Z;
		Run->bLeft |= Delta > 15.;
		Run->bRight |= Delta < -15.;
		if (Age >= 72)
		{
			Test->TestTrue(TEXT("Alternating stride to destination"), Run->bLeft && Run->bRight && FVector::Dist2D(Point, Center) < 120.);
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = TEXT("ARC_A06");
			Test->TestTrue(TEXT("Arm runes"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Armed golem selectable"), Pick() && !bClosed && Seal->IsVisible()
			&& Unit->RunesArmed() && !Unit->RuneSteps()
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 25, Step + 1));
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bCrack |= Crack->IsVisible();
		if (Age >= 14)
		{
			Test->TestTrue(TEXT("First hit seats plates without discount"), Unit->GetHealth() == 533 && Run->bCrack
				&& bClosed && Seal->IsVisible() && !Unit->RunesArmed() && Unit->RuneSteps() > 0);
			Test->TestTrue(TEXT("Second impact"), Combat->ScheduleImpact(1, Run->Id, 25, Step + 1));
			TArray<FString> Errors;
			auto* Victim = World->SpawnActor<ARealmBuilding>(Center + FVector(900.,800.,0.), FRotator::ZeroRotator);
			Run->Target = Victim->Initialize(1, TEXT("FED_B03"));
			Victim->SetMaxHealth(3000);
			FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
			Next();
		}
	}
	else if (Run->Phase == 6)
	{
		Run->bShot |= Ring->IsVisible() && Wedge->IsVisible() && FMath::Abs(Fist->GetRelativeLocation().Y) < 75.;
		if (!Unit->RuneSteps())
		{
			const auto* Victim = Cast<ARealmBuilding>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Five second armor with 20 percent reduction"), Unit->GetHealth() == 513 && Age >= 86 && Age <= 92);
			Test->TestTrue(TEXT("Stone wedge hits target"), Run->bShot && Victim && Victim->GetHealth() < 3000);
			Next();
		}
	}
	else if (Run->Phase == 7 && Age >= 17 && !Ring->IsVisible())
	{
		Test->TestTrue(TEXT("Plates and fists reset"), !bClosed && !Seal->IsVisible() && !Wedge->IsVisible()
			&& FMath::Abs(Fist->GetRelativeLocation().Y) > 150.);
		Run->Yaw = Fist->GetAttachParent()->GetRelativeRotation().Yaw;
		Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 513, Step + 1));
		Next();
	}
	return false;
}

bool FRealmGolemView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveGolem(this, MakeShared<FGolemRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFamiliarView, "GardenOfRealms.Art.FamiliarViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FFamiliarRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	bool bHop = false;
	bool bFolded = false;
	bool bDust = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveFamiliar, FAutomationTestBase*, Test, TSharedPtr<FFamiliarRun>, Run);

bool FObserveFamiliar::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Familiar timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Scout = Registry->Find(Id);
			if (Scout && Scout->GetDefinitionId() == TEXT("ARC_U02"))
			{
				Run->Id = Id;
				Scout->SetActorLocation(Center - FVector(1400.,0.,0.));
				FParse::Value(FCommandLine::Get(), TEXT("RealmFamiliarFrames="), Run->Prefix);
				Camera->SetActorTickEnabled(false);
				Camera->SetViewWidth(45);
				Camera->FocusGround(Scout->GetActorLocation());
				Run->Timing.Start();
				Run->Since = Step;
				break;
			}
		}
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Familiar phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 8)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("FamiliarRemnant")))
			{
				continue;
			}
			++Remnants;
			int32 Stars = 0;
			for (auto* Part : It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("FamiliarStar")))
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Part);
				Stars += Mesh->GetRelativeScale3D().X > .2 && Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
			}
			Run->bDust |= Stars == 9 && !It->GetActorEnableCollision();
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Nine stars disperse then clear"), Run->bDust && !Remnants);
			Run->Timing.Report(Test, TEXT("ARC_U02"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live familiar"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Ear = Part(TEXT("FamiliarEar"));
	const auto* Body = Part(TEXT("FamiliarBody"));
	const auto* Spark = Part(TEXT("FamiliarSpark"));
	if (!Test->TestTrue(TEXT("Live rig"), Ear && Body && Spark))
	{
		return true;
	}
	const auto& Abilities = Router->Civilization->Abilities;
	const bool bOpen = FMath::Abs(Ear->GetRelativeRotation().Roll) > 40.;
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), !bOpen && !Spark->IsVisible() && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bHop |= Body->GetRelativeLocation().Z > 95.;
		if (Age >= 50)
		{
			Test->TestTrue(TEXT("Short leaps to destination"), Run->bHop && FVector::Dist2D(Point, Center) < 120.);
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = TEXT("ARC_A02");
			Test->TestTrue(TEXT("Light up"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Illuminating scout selectable"), Pick() && bOpen && Spark->IsVisible()
			&& Abilities.DetectionRadius(Run->Id) == 1200
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Next();
	}
	else if (Run->Phase == 5 && !Abilities.DetectionRadius(Run->Id))
	{
		Next();
	}
	else if (Run->Phase == 6 && Age >= 18)
	{
		Test->TestTrue(TEXT("Light fades, ears close"), !bOpen && !Spark->IsVisible());
		Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 35, Step + 1));
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->bFolded |= Ear->GetRelativeRotation().Pitch > 12.;
		if (Age >= 22)
		{
			Test->TestTrue(TEXT("Ears folded then recovered"), Run->bFolded && Unit->GetHealth() == 90
				&& FMath::Abs(Ear->GetRelativeRotation().Pitch) < 1.);
			Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 90, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmFamiliarView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveFamiliar(this, MakeShared<FFamiliarRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWraithScoutView, "GardenOfRealms.Art.WraithScoutViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FWraithScoutRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	bool bRunning = false;
	bool bFlinched = false;
	bool bFired = false;
	uint32 Target = 0;
	bool bDispersed = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveWraithScout, FAutomationTestBase*, Test, TSharedPtr<FWraithScoutRun>, Run);

bool FObserveWraithScout::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("WraithScout timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Scout = Registry->Find(Id);
			if (Scout && Scout->GetDefinitionId() == TEXT("NGT_U02"))
			{
				Run->Id = Id;
				Scout->SetActorLocation(Center - FVector(1400.,0.,0.));
				FParse::Value(FCommandLine::Get(), TEXT("RealmWraithScoutFrames="), Run->Prefix);
				Camera->SetActorTickEnabled(false);
				Camera->SetViewWidth(45);
				Camera->FocusGround(Scout->GetActorLocation());
				Run->Timing.Start();
				Run->Since = Step;
				break;
			}
		}
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("WraithScout phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 9)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("WraithScoutRemnant")))
			{
				continue;
			}
			++Remnants;
			auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("WraithScoutBody"));
			if (Pieces.Num() == 1)
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Pieces[0]);
				auto Robes = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("WraithScoutHem"));
				Run->bDispersed |= Robes.Num() == 6 && CastChecked<UStaticMeshComponent>(Robes[0])->GetRelativeLocation().Size2D() > 110.
					&& Mesh->GetRelativeScale3D().Z < .25 && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Robe spreads, spirit contracts and clears"), Run->bDispersed && !Remnants);
			Run->Timing.Report(Test, TEXT("NGT_U02"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live wraith scout"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Lantern = Part(TEXT("WraithScoutLantern"));
	const auto* Body = Part(TEXT("WraithScoutBody"));
	const auto* Bolt = Part(TEXT("WraithScoutBolt"));
	if (!Test->TestTrue(TEXT("Live rig"), Lantern && Body && Bolt))
	{
		return true;
	}
	const auto& Abilities = Router->Civilization->Abilities;
	const bool bOpen = Lantern->GetRelativeLocation().Z > 90.;
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), !bOpen && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bRunning |= Body->GetRelativeRotation().Pitch < -7. && !bOpen;
		if (Age >= 50)
		{
			Test->TestTrue(TEXT("Low glide with lowered lantern"), Run->bRunning && FVector::Dist2D(Point, Center) < 120.);
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = TEXT("NGT_A02");
			Test->TestTrue(TEXT("Scan"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Scanning wraith scout selectable"), Pick() && bOpen
			&& Abilities.DetectionRadius(Run->Id) == 1200
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Next();
	}
	else if (Run->Phase == 5 && !Abilities.DetectionRadius(Run->Id))
	{
		Next();
	}
	else if (Run->Phase == 6 && Age >= 18)
	{
		Test->TestTrue(TEXT("Lantern lowers after detection"), !bOpen && Lantern->GetRelativeLocation().Z < 12.);
		auto* Target = World->SpawnActor<ARealmUnit>(Point + FVector(650.,0.,0.), FRotator::ZeroRotator);
		Run->Target = Target->Initialize(1, TEXT("FED_U01"));
		Target->SetMaxHealth(5000);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Attack;
		Attack.Sequence = Router->LastConsumed(0) + 1;
		Attack.UnitIds = {Run->Id};
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.TargetEntityId = Run->Target;
		Test->TestTrue(TEXT("Attack order"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->bFired |= Bolt->IsVisible() && Bolt->GetRelativeLocation().X > 90.;
		if (Age >= 32)
		{
			auto* Victim = Cast<ARealmUnit>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Bolt clears palm and target takes damage"), Run->bFired && Victim && Victim->GetHealth() < 5000);
			Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 35, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 8)
	{
		Run->bFlinched |= Body->GetRelativeRotation().Roll > 12.;
		if (Age >= 22)
		{
			Test->TestTrue(TEXT("Shoulder recoils then recovers"), Run->bFlinched && Unit->GetHealth() == 90
				&& FMath::Abs(Body->GetRelativeRotation().Roll) < 1.);
			Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 90, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmWraithScoutView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveWraithScout(this, MakeShared<FWraithScoutRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmElfScoutView, "GardenOfRealms.Art.ElfScoutViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FElfScoutRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	bool bRunning = false;
	bool bFlinched = false;
	bool bFired = false;
	uint32 Target = 0;
	bool bProne = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveElfScout, FAutomationTestBase*, Test, TSharedPtr<FElfScoutRun>, Run);

bool FObserveElfScout::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("ElfScout timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Scout = Registry->Find(Id);
			if (Scout && Scout->GetDefinitionId() == TEXT("EMR_U02"))
			{
				Run->Id = Id;
				Scout->SetActorLocation(Center - FVector(1400.,0.,0.));
				FParse::Value(FCommandLine::Get(), TEXT("RealmElfScoutFrames="), Run->Prefix);
				Camera->SetActorTickEnabled(false);
				Camera->SetViewWidth(45);
				Camera->FocusGround(Scout->GetActorLocation());
				Run->Timing.Start();
				Run->Since = Step;
				break;
			}
		}
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("ElfScout phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 9)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("ElfScoutRemnant")))
			{
				continue;
			}
			++Remnants;
			auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ElfScoutBody"));
			if (Pieces.Num() == 1)
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Pieces[0]);
				auto Bows = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ElfScoutBow"));
				Run->bProne |= Bows.Num() == 1 && CastChecked<UStaticMeshComponent>(Bows[0])->GetRelativeRotation().Roll < -70.
					&& Mesh->GetRelativeRotation().Pitch < -75. && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Falls forward then clears"), Run->bProne && !Remnants);
			Run->Timing.Report(Test, TEXT("EMR_U02"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live elf scout"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Plume = Part(TEXT("ElfScoutPlume"));
	const auto* Body = Part(TEXT("ElfScoutBody"));
	const auto* Arrow = Part(TEXT("ElfScoutArrow"));
	if (!Test->TestTrue(TEXT("Live rig"), Plume && Body && Arrow))
	{
		return true;
	}
	const auto& Abilities = Router->Civilization->Abilities;
	const bool bOpen = FMath::Abs(Plume->GetRelativeRotation().Pitch) < 3.;
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), !bOpen && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bRunning |= Plume->GetRelativeRotation().Pitch > 50. && Body->GetRelativeRotation().Pitch < -10.;
		if (Age >= 50)
		{
			Test->TestTrue(TEXT("Plume trails during a low sprint"), Run->bRunning && FVector::Dist2D(Point, Center) < 120.);
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = TEXT("EMR_A02");
			Test->TestTrue(TEXT("Scan"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Scanning elf scout selectable"), Pick() && bOpen
			&& Abilities.DetectionRadius(Run->Id) == 1300
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Next();
	}
	else if (Run->Phase == 5 && !Abilities.DetectionRadius(Run->Id))
	{
		Next();
	}
	else if (Run->Phase == 6 && Age >= 18)
	{
		Test->TestTrue(TEXT("Crest folds after Eagle Eye"), !bOpen);
		auto* Target = World->SpawnActor<ARealmUnit>(Point + FVector(650.,0.,0.), FRotator::ZeroRotator);
		Run->Target = Target->Initialize(1, TEXT("FED_U01"));
		Target->SetMaxHealth(5000);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Attack;
		Attack.Sequence = Router->LastConsumed(0) + 1;
		Attack.UnitIds = {Run->Id};
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.TargetEntityId = Run->Target;
		Test->TestTrue(TEXT("Attack order"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->bFired |= Arrow->IsVisible() && Arrow->GetRelativeLocation().X > 90.;
		if (Age >= 32)
		{
			auto* Victim = Cast<ARealmUnit>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Arrow clears bow and target takes damage"), Run->bFired && Victim && Victim->GetHealth() < 5000);
			Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 35, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 8)
	{
		Run->bFlinched |= Body->GetRelativeRotation().Roll > 12.;
		if (Age >= 22)
		{
			Test->TestTrue(TEXT("Shoulder recoils then recovers"), Run->bFlinched && Unit->GetHealth() == 90
				&& FMath::Abs(Body->GetRelativeRotation().Roll) < 1.);
			Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 90, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmElfScoutView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveElfScout(this, MakeShared<FElfScoutRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDiscipleView, "GardenOfRealms.Art.DiscipleViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FDiscipleRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	bool bRunning = false;
	bool bFlinched = false;
	bool bThrew = false;
	uint32 Target = 0;
	bool bProne = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveDisciple, FAutomationTestBase*, Test, TSharedPtr<FDiscipleRun>, Run);

bool FObserveDisciple::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("Disciple timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	if (!Run->Id)
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Scout = Registry->Find(Id);
			if (Scout && Scout->GetDefinitionId() == TEXT("TAI_U02"))
			{
				Run->Id = Id;
				Scout->SetActorLocation(Center - FVector(1400.,0.,0.));
				FParse::Value(FCommandLine::Get(), TEXT("RealmDiscipleFrames="), Run->Prefix);
				Camera->SetActorTickEnabled(false);
				Camera->SetViewWidth(45);
				Camera->FocusGround(Scout->GetActorLocation());
				Run->Timing.Start();
				Run->Since = Step;
				break;
			}
		}
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Disciple phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 9)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("DiscipleRemnant")))
			{
				continue;
			}
			++Remnants;
			auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("DiscipleBody"));
			if (Pieces.Num() == 1)
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Pieces[0]);
				Run->bProne |= Mesh->GetRelativeRotation().Pitch < -75. && !It->GetActorEnableCollision()
					&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Falls forward then clears"), Run->bProne && !Remnants);
			Run->Timing.Report(Test, TEXT("TAI_U02"));
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live disciple"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Cape = Part(TEXT("DiscipleCape"));
	const auto* Body = Part(TEXT("DiscipleBody"));
	const auto* Leaf = Part(TEXT("DiscipleLeaf"));
	if (!Test->TestTrue(TEXT("Live rig"), Cape && Body && Leaf))
	{
		return true;
	}
	const auto& Abilities = Router->Civilization->Abilities;
	const bool bOpen = !Leaf->IsVisible();
	if (Run->Phase == 0 && Age >= 25)
	{
		Test->TestTrue(TEXT("Idle then move"), !bOpen && Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bRunning |= Cape->GetRelativeRotation().Pitch < -22. && Body->GetRelativeRotation().Pitch < -10.;
		if (Age >= 50)
		{
			Test->TestTrue(TEXT("Cape rises while sprinting to destination"), Run->bRunning && FVector::Dist2D(Point, Center) < 120.);
			FRealmOrder Order;
			Order.Sequence = Router->LastConsumed(0) + 1;
			Order.UnitIds = {Run->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = TEXT("TAI_A02");
			Test->TestTrue(TEXT("Scan"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 19)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Scanning disciple selectable"), Pick() && bOpen
			&& Abilities.DetectionRadius(Run->Id) == 1300
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Next();
	}
	else if (Run->Phase == 5 && !Abilities.DetectionRadius(Run->Id))
	{
		Next();
	}
	else if (Run->Phase == 6 && Age >= 18)
	{
		Test->TestTrue(TEXT("Leaf returns to hand"), !bOpen);
		auto* Target = World->SpawnActor<ARealmUnit>(Point + FVector(650.,0.,0.), FRotator::ZeroRotator);
		Run->Target = Target->Initialize(1, TEXT("FED_U01"));
		Target->SetMaxHealth(5000);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Attack;
		Attack.Sequence = Router->LastConsumed(0) + 1;
		Attack.UnitIds = {Run->Id};
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.TargetEntityId = Run->Target;
		Test->TestTrue(TEXT("Attack order"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->bThrew |= Leaf->GetRelativeScale3D().X > 1.4 && FVector::Dist2D(Leaf->GetComponentLocation(), Point) > 115.;
		if (Age >= 32)
		{
			auto* Victim = Cast<ARealmUnit>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Blade leaves hand on a damaging shot"), Run->bThrew && Victim && Victim->GetHealth() < 5000);
			Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 35, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 8)
	{
		Run->bFlinched |= Body->GetRelativeRotation().Roll > 12.;
		if (Age >= 22)
		{
			Test->TestTrue(TEXT("Shoulder recoils then recovers"), Run->bFlinched && Unit->GetHealth() == 90
				&& FMath::Abs(Body->GetRelativeRotation().Roll) < 1.);
			Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, 90, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmDiscipleView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveDisciple(this, MakeShared<FDiscipleRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRiflemanMotionView, "GardenOfRealms.Art.RiflemanMotionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmLancerView, "GardenOfRealms.Art.LancerViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTrackerView, "GardenOfRealms.Art.TrackerViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDroneMotion, "GardenOfRealms.Art.DroneMotionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FDroneFlight
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Since = 0;
	int64 Last = 0;
	uint32 Id = 0;
	uint32 Patient = 0;
	int32 Phase = 0;
	FString Prefix;
	bool bLean = false;
	bool bBrake = false;
	bool bHit = false;
	bool bFell = false;
	bool bWorked = false;
	FVector Weld = FVector::ZeroVector;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveDrone, FAutomationTestBase*, Test, TSharedPtr<FDroneFlight>, Run);

bool FObserveDrone::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 55.)
	{
		Test->AddError(FString::Printf(TEXT("Drone timeout at phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Run->Last == Step)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,1200.);
	if (!Run->Id)
	{
		auto* Drone = World->SpawnActor<ARealmUnit>(Center - FVector(1000.,0.,0.), FRotator::ZeroRotator);
		Run->Id = Drone->Initialize(0, TEXT("FED_U09"));
		Drone->SetMaxHealth(255);
		TArray<FString> Errors;
		FRealmBlockout::Dress(Drone, URealmCatalogAsset::LoadValidated(Errors));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmDroneMotionFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Drone phase %d step %lld"), Run->Phase++, Step));
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("DroneRemnant")))
			{
				++Count;
				const auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("DroneBody"));
				if (Pieces.Num() == 1)
				{
					auto* Body = CastChecked<UStaticMeshComponent>(Pieces[0]);
					Run->bFell |= Body->GetRelativeLocation().Z < -300. && Body->GetRelativeRotation().Roll > 35.
						&& !It->GetActorEnableCollision();
				}
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Spiral descent and cleanup"), Run->bFell && !Count && !Unit && !Player->GetSelectedIds().Contains(Run->Id));
			Run->Timing.Report(Test, TEXT("FED_U09"));
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live drone"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point + FVector(400.,0.,0.));
	auto Part = [Unit](FName Tag)
	{
		const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Hull = Part(TEXT("DroneBody"));
	auto* Left = Part(TEXT("DroneToolL"));
	auto* Right = Part(TEXT("DroneToolR"));
	if (!Test->TestTrue(TEXT("Two welders"), Hull && Left && Right))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 20)
	{
		Test->TestTrue(TEXT("Select airborne drone"), Pick());
		const auto Result = Player->Issue(ERealmOrderKind::Move, FVector(Center.X, Center.Y, 0.), 0, false);
		Test->TestTrue(*FString::Printf(TEXT("Flight order result %d"), static_cast<int32>(Result)), Result == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bLean |= Hull->GetRelativeRotation().Pitch < -6.;
		Run->bBrake |= Run->bLean && Hull->GetRelativeRotation().Pitch > 3. && FVector::Dist2D(Point, Center) < 100.;
		if (Age >= 65)
		{
			Test->TestTrue(TEXT("Lean forward"), Run->bLean);
			Test->TestTrue(TEXT("Counter pitch when arriving"), Run->bBrake);
			Test->TestTrue(*FString::Printf(TEXT("Fly to destination at altitude %s"), *Point.ToString()),
				FVector::Dist2D(Point, Center) < 100. && FMath::Abs(Point.Z - Center.Z) < 1.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 12)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Pick airborne unit"), Pick() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 10)
	{
		auto* Patient = World->SpawnActor<ARealmUnit>(Point + FVector(0.,430.,-Point.Z), FRotator::ZeroRotator);
		Run->Patient = Patient->Initialize(0, TEXT("FED_U07"));
		Patient->SetMaxHealth(310);
		Patient->ApplyDamagePoints(30);
		TArray<FString> Errors;
		FRealmBlockout::Dress(Patient, URealmCatalogAsset::LoadValidated(Errors));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Repair;
		Repair.Kind = ERealmOrderKind::Ability;
		Repair.DefinitionId = TEXT("FED_A09");
		Repair.Sequence = Router->LastConsumed(0) + 1;
		Repair.UnitIds = {Run->Id};
		Repair.TargetEntityId = Run->Patient;
		Test->TestTrue(TEXT("Repair accepted"), Router->Submit(0, Repair) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 6)
	{
		const FVector Tip = Left->GetSocketLocation(TEXT("Tool_L"));
		if (Age >= 8 && Age < 35)
		{
			if (Run->Weld.IsZero())
			{
				Run->Weld = Tip;
			}
			Run->bWorked |= FVector::Dist2D(Run->Weld, Tip) > 8. && Tip.Z < Point.Z - 110.
				&& Right->GetSocketLocation(TEXT("Tool_R")).Z < Point.Z - 110.;
		}
		if (Age >= 52)
		{
			auto* Patient = Cast<ARealmUnit>(Registry->Find(Run->Patient));
			Test->TestTrue(TEXT("Two welders work then fold at full health"), Run->bWorked && Patient && Patient->GetHealth() == 310
				&& Router->GetQueue(Run->Id).IsEmpty() && Left->GetRelativeRotation().Quaternion().AngularDistance(
					FRotator(-129.,0.,0.).Quaternion()) < .05);
			Test->TestTrue(TEXT("Hit scheduled"), Combat->ScheduleImpact(1, Run->Id, 35, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bHit |= Hull->GetRelativeRotation().Roll > 10.;
		if (Age >= 20)
		{
			Test->TestTrue(TEXT("Hit and recover"), Run->bHit && Unit->GetHealth() == 220 && FMath::Abs(Hull->GetRelativeRotation().Roll) < 1.);
			Test->TestTrue(TEXT("Lethal impact"), Combat->ScheduleImpact(1, Run->Id, 220, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmDroneMotion::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveDrone(this, MakeShared<FDroneFlight>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaiyueMotion, "GardenOfRealms.Art.TaiyueMotionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FTaiyueRun
{
	bool bTurning = false;
	bool bLeft = false;
	bool bRight = false;
	bool bKneeling = false;
	bool bBroken = false;
	bool bImpact = false;
	bool bRaised = false;
	bool bShot = false;
	bool bAbsorbed = false;
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Since = 0;
	int64 Last = 0;
	uint32 Id = 0;
	uint32 Target = 0;
	int32 Phase = 0;
	FString Prefix;

	bool bHit = false;
	bool bFolded = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveTaiyue, FAutomationTestBase*, Test, TSharedPtr<FTaiyueRun>, Run);

bool FObserveTaiyue::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 55.)
	{
		Test->AddError(FString::Printf(TEXT("Taiyue timeout at phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Run->Last == Step)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	const TCHAR* Key = TEXT("FED_U14");
	if (!Run->Id)
	{
		auto* Taiyue = World->SpawnActor<ARealmUnit>(Center - FVector(0.,1200.,0.), FRotator::ZeroRotator);
		Run->Id = Taiyue->Initialize(0, Key);
		Taiyue->SetMaxHealth(1280);
		TArray<FString> Errors;
		FRealmBlockout::Dress(Taiyue, URealmCatalogAsset::LoadValidated(Errors));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmTaiyueMotionFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("%s phase %d step %lld"), Key, Run->Phase++, Step));
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("TaiyueRemnant")))
			{
				++Count;
				const auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TaiyueBody"));
				if (Pieces.Num() == 1)
				{
					auto* Body = CastChecked<UStaticMeshComponent>(Pieces[0]);
					Run->bKneeling |= Body->GetRelativeLocation().Z < 123. && Body->GetRelativeRotation().Pitch > -20.;
					Run->bFolded |= Run->bKneeling && Body->GetRelativeRotation().Pitch < -60. && !It->GetActorEnableCollision();
				}
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Kneel, fall forward and clear"), Run->bFolded && !Count && !Unit && !Player->GetSelectedIds().Contains(Run->Id));
			Run->Timing.Report(Test, Key);
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live Taiyue"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Part = [Unit](FName Tag)
	{
		const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Body = Part(TEXT("TaiyueBody"));
	auto* Gun = Part(TEXT("TaiyueGunR"));
	auto* Shoulder = Part(TEXT("TaiyueShoulderR"));
	auto* Plate = Part(TEXT("TaiyuePlateR"));
	auto* Left = Part(TEXT("TaiyueFootL"));
	auto* Right = Part(TEXT("TaiyueFootR"));
	if (!Test->TestTrue(TEXT("Taiyue assembly"), Body && Gun && Shoulder && Plate && Left && Right))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 20)
	{
		Test->TestTrue(TEXT("Select Taiyue"), Pick());
		Test->TestTrue(TEXT("Barrels hang at rest"), Gun->GetRelativeRotation().Pitch < -15.);
		const auto Result = Player->Issue(ERealmOrderKind::Move, FVector(Center.X, Center.Y, 0.), 0, false);
		Test->TestTrue(*FString::Printf(TEXT("Drive order result %d"), static_cast<int32>(Result)), Result == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		const double L = Left->GetComponentLocation().Z - Point.Z;
		const double R = Right->GetComponentLocation().Z - Point.Z;
		Run->bTurning |= FMath::Abs(Body->GetRelativeRotation().Yaw) > 20.;
		Run->bLeft |= L > 55. && FMath::IsNearlyEqual(R, 34., 1.);
		Run->bRight |= R > 55. && FMath::IsNearlyEqual(L, 34., 1.);
		if (Age >= 92)
		{
			Test->TestTrue(TEXT("Hip leads, torso catches up"), Run->bTurning && FMath::Abs(Body->GetRelativeRotation().Yaw) < 1.);
			Test->TestTrue(TEXT("Alternate planted feet"), Run->bLeft && Run->bRight && FVector::Dist2D(Point, Center) < 120.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 12)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Pick Taiyue"), Pick() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 10)
	{
		auto* Victim = World->SpawnActor<ARealmUnit>(Point + FVector(260.,650.,0.), FRotator::ZeroRotator);
		Run->Target = Victim->Initialize(1, TEXT("FED_U01"));
		Victim->SetMaxHealth(5000);
		TArray<FString> Errors;
		FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Order;
		Order.UnitIds = {Run->Id};
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = TEXT("FED_A14");
		Test->TestTrue(TEXT("Raise magnetic shield"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		FRealmOrder Attack;
		Attack.UnitIds = {Run->Id};
		Attack.Sequence = Router->LastConsumed(0) + 1;
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.TargetEntityId = Run->Target;
		Test->TestTrue(TEXT("Attack nearby target"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 6)
	{
		Run->bRaised |= Plate->GetRelativeRotation().Yaw > 85. && Unit->GetShield() == 350;
		Run->bShot |= Gun->GetRelativeLocation().X < -8. && Body->GetRelativeLocation().X < -4.
			&& Shoulder->GetRelativeLocation().Y < 134.;
		if (Age >= 24 && !Run->bImpact)
		{
			Run->bImpact = Combat->ScheduleImpact(1, Run->Id, 90, Step + 1);
			Test->TestTrue(TEXT("Impact on shield"), Run->bImpact);
		}
		Run->bAbsorbed |= Unit->GetShield() == 260 && Unit->GetHealth() == 1280 && Plate->GetRelativeLocation().X < 66.;
		if (Age >= 60)
		{
			const auto* Victim = Cast<ARealmUnit>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Torso and arms recoil on hit"), Run->bShot && Victim && Victim->GetHealth() < 5000);
			Test->TestTrue(TEXT("Shield absorbs 90 damage with plate compression"), Run->bRaised && Run->bAbsorbed);
			Test->TestTrue(TEXT("Break shield with overflow"), Combat->ScheduleImpact(1, Run->Id, 295, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bBroken |= Plate->GetRelativeRotation().Yaw < -8. && Unit->GetShield() == 0;
		Run->bHit |= Plate->GetRelativeLocation().X < 66.;
		if (Age >= 24)
		{
			Test->TestTrue(TEXT("Plate compresses, swings out and resets"), Run->bHit && Run->bBroken
				&& FMath::Abs(Plate->GetRelativeRotation().Yaw) < 1.);
			Test->TestEqual(TEXT("Only overflow damages armor"), Unit->GetHealth(), 1245);
			Test->TestTrue(TEXT("Lethal impact"), Combat->ScheduleImpact(1, Run->Id, 1245, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmTaiyueMotion::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	auto Run = MakeShared<FTaiyueRun>();
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveTaiyue(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmJammerMotion, "GardenOfRealms.Art.JammerMotionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FJammerRun
{
	bool bMoving = false;
	bool bRaised = false;
	bool bShot = false;
	bool bConnected = false;
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Since = 0;
	int64 Last = 0;
	uint32 Id = 0;
	uint32 Target = 0;
	int32 Phase = 0;
	FString Prefix;

	bool bHit = false;
	bool bFolded = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveJammer, FAutomationTestBase*, Test, TSharedPtr<FJammerRun>, Run);

bool FObserveJammer::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 55.)
	{
		Test->AddError(FString::Printf(TEXT("Jammer timeout at phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Run->Last == Step)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	const TCHAR* Key = TEXT("FED_U13");
	if (!Run->Id)
	{
		auto* Jammer = World->SpawnActor<ARealmUnit>(Center - FVector(0.,1200.,0.), FRotator::ZeroRotator);
		Run->Id = Jammer->Initialize(0, Key);
		Jammer->SetMaxHealth(365);
		TArray<FString> Errors;
		FRealmBlockout::Dress(Jammer, URealmCatalogAsset::LoadValidated(Errors));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmJammerMotionFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("%s phase %d step %lld"), Key, Run->Phase++, Step));
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("JammerRemnant")))
			{
				++Count;
				const auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("JammerAntenna"));
				if (Pieces.Num() == 1)
				{
					auto* Body = CastChecked<UStaticMeshComponent>(Pieces[0]);
					Run->bFolded |= Body->GetRelativeRotation().Pitch > 78. && !It->GetActorEnableCollision();
				}
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Antenna folds down and wreck clears"), Run->bFolded && !Count && !Unit && !Player->GetSelectedIds().Contains(Run->Id));
			Run->Timing.Report(Test, Key);
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live jammer"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Part = [Unit](FName Tag)
	{
		const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Dish = Part(TEXT("JammerDish"));
	auto* Gun = Part(TEXT("JammerGun"));
	auto* Antenna = Part(TEXT("JammerAntenna"));
	if (!Test->TestTrue(TEXT("Jammer assembly"), Dish && Gun && Antenna))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 20)
	{
		Test->TestTrue(TEXT("Select jammer"), Pick());
		const auto Result = Player->Issue(ERealmOrderKind::Move, FVector(Center.X, Center.Y, 0.), 0, false);
		Test->TestTrue(*FString::Printf(TEXT("Drive order result %d"), static_cast<int32>(Result)), Result == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bMoving |= Antenna->GetRelativeRotation().Pitch > 45. && FMath::Abs(Dish->GetComponentRotation().Pitch) < 1.;
		if (Age >= 72)
		{
			Test->TestTrue(TEXT("Antenna folds while dish remains horizontal"), Run->bMoving);
			Test->TestTrue(TEXT("Antenna rises and dish scans at rest"), FVector::Dist2D(Point,Center) < 120.
				&& Antenna->GetRelativeRotation().Pitch < 1. && FMath::Abs(Dish->GetRelativeRotation().Yaw) > 1.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 12)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Pick jammer"), Pick() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 10)
	{
		auto* Victim = World->SpawnActor<ARealmUnit>(Point + FVector(260.,650.,0.), FRotator::ZeroRotator);
		Run->Target = Victim->Initialize(1, TEXT("FED_U01"));
		Victim->SetMaxHealth(5000);
		TArray<FString> Errors;
		FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Order;
		Order.UnitIds = {Run->Id};
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = TEXT("FED_A13");
		Test->TestTrue(TEXT("Start interference"), Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		FRealmOrder Attack;
		Attack.UnitIds = {Run->Id};
		Attack.Sequence = Router->LastConsumed(0) + 1;
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.TargetEntityId = Run->Target;
		Test->TestTrue(TEXT("Attack nearby target"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 6)
	{
		const auto Contacts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("JammerContact"));
		int32 Closed = 0;
		for (const auto* Contact : Contacts)
		{
			Closed += CastChecked<UStaticMeshComponent>(Contact)->GetRelativeLocation().Size2D() < 66.;
		}
		Run->bConnected |= Closed > 0 && Closed < 3;
		Run->bRaised |= Closed == 3 && Dish->GetRelativeRotation().Pitch < -75.
			&& Router->Civilization->Abilities.FieldSteps(Run->Id) > 0;
		Run->bShot |= FVector::Dist(Gun->GetRelativeLocation(), FVector(117.,92.,143.)) > 4.;
		if (Age >= 140)
		{
			const auto* Victim = Cast<ARealmUnit>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Pulse fired and hit"), Run->bShot && Victim && Victim->GetHealth() < 5000);
			Test->TestTrue(TEXT("Dish and sequential conductors"), Run->bRaised && Run->bConnected);
			Test->TestTrue(TEXT("Reset after interference"), !Closed && FMath::Abs(Dish->GetRelativeRotation().Pitch) < 1.
				&& !Router->Civilization->Abilities.FieldSteps(Run->Id));
			Test->TestTrue(TEXT("Hit scheduled"), Combat->ScheduleImpact(1, Run->Id, 35, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bHit |= FMath::Abs(Dish->GetRelativeRotation().Roll) > 3.;
		if (Age >= 22)
		{
			Test->TestTrue(TEXT("Dish shakes then settles"), Run->bHit && FMath::Abs(Dish->GetRelativeRotation().Roll) < 1.);
			Test->TestEqual(TEXT("Vehicle damaged"), Unit->GetHealth(), 330);
			Test->TestTrue(TEXT("Lethal impact"), Combat->ScheduleImpact(1, Run->Id, 330, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmJammerMotion::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	auto Run = MakeShared<FJammerRun>();
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveJammer(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSkyCarrierMotion, "GardenOfRealms.Art.SkyCarrierMotionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSkyCarrierRun
{
	bool bLaunched = false;
	bool bUpper = false;
	bool bLower = false;
	bool bRedirected = false;
	int32 Units = 0;
	uint32 Ground = 0;
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Since = 0;
	int64 Last = 0;
	uint32 Id = 0;
	uint32 Target = 0;
	int32 Phase = 0;
	FString Prefix;
	bool bBanked = false;
	bool bLevel = false;
	bool bHit = false;
	bool bFell = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSkyCarrier, FAutomationTestBase*, Test, TSharedPtr<FSkyCarrierRun>, Run);

bool FObserveSkyCarrier::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 55.)
	{
		Test->AddError(FString::Printf(TEXT("SkyCarrier timeout at phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Run->Last == Step)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,1200.);
	const int32 Health = 2900;
	const TCHAR* Key = TEXT("FED_U15");
	if (!Run->Id)
	{
		auto* SkyCarrier = World->SpawnActor<ARealmUnit>(Center - FVector(0.,1500.,0.), FRotator::ZeroRotator);
		Run->Id = SkyCarrier->Initialize(0, Key);
		SkyCarrier->SetMaxHealth(Health);
		TArray<FString> Errors;
		FRealmBlockout::Dress(SkyCarrier, URealmCatalogAsset::LoadValidated(Errors));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmSkyCarrierMotionFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("%s phase %d step %lld"), Key, Run->Phase++, Step));
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("CarrierRemnant")))
			{
				++Count;
				const auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("CarrierDeck"));
				if (Pieces.Num() == 1)
				{
					auto* Body = CastChecked<UStaticMeshComponent>(Pieces[0]);
					Run->bFell |= Body->GetAttachParent()->GetRelativeLocation().Z < -120.
						&& Body->GetAttachParent()->GetRelativeRotation().Roll > 35. && !It->GetActorEnableCollision();
				}
			}
		}
		if (Age >= 45)
		{
			Test->TestTrue(TEXT("Carrier roll and cleanup"), Run->bFell && !Count && !Unit && !Player->GetSelectedIds().Contains(Run->Id));
			Run->Timing.Report(Test, Key);
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live carrier"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point + FVector(400.,0.,0.));
	auto Part = [Unit](FName Tag)
	{
		const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Hull = Part(TEXT("CarrierDeck"));
	auto* Top = Part(TEXT("CarrierTop"));
	auto* Bottom = Part(TEXT("CarrierBottom"));
	const auto Engines = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("CarrierEngine"));
	const auto Doors = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("CarrierDoor"));
	const auto Lights = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("CarrierLight"));
	if (!Test->TestTrue(TEXT("Deck assembly"), Hull && Top && Bottom && Engines.Num() == 2 && Doors.Num() == 2 && Lights.Num() == 6))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 20)
	{
		Test->TestTrue(TEXT("Select carrier"), Pick());
		const auto Result = Player->Issue(ERealmOrderKind::Move, FVector(Center.X, Center.Y, 0.), 0, false);
		Test->TestTrue(*FString::Printf(TEXT("Flight order result %d"), static_cast<int32>(Result)), Result == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		const double Left = CastChecked<UStaticMeshComponent>(Engines[0])->GetRelativeScale3D().X;
		const double Right = CastChecked<UStaticMeshComponent>(Engines[1])->GetRelativeScale3D().X;
		const FRotator Heading = Hull->GetAttachParent()->GetRelativeRotation();
		Run->bBanked |= Left - Right > .28 && Heading.Yaw > 5. && Heading.Yaw < 75.;
		Run->bLevel |= Run->bBanked && FMath::Abs(Heading.Roll) < 1. && FMath::Abs(Left - Right) < .05
			&& FVector::Dist2D(Point, Center) < 100.;
		if (Age >= 82)
		{
			Test->TestTrue(TEXT("Differential thrust through slow turn"), Run->bBanked);
			Test->TestTrue(TEXT("Level at destination"), Run->bLevel && FMath::Abs(Point.Z - Center.Z) < 1.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 12)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Pick carrier"), Pick() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 10)
	{
		auto SpawnTarget = [&](FName Type, FVector Position)
		{
			auto* Victim = World->SpawnActor<ARealmUnit>(Position, FRotator::ZeroRotator);
			const uint32 Id = Victim->Initialize(1, Type);
			Victim->SetMaxHealth(5000);
			TArray<FString> Errors;
			FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
			return Id;
		};
		Run->Target = SpawnTarget(TEXT("FED_U09"), Point + FVector(720.,760.,0.));
		Run->Ground = SpawnTarget(TEXT("FED_U01"), Point + FVector(-720.,760.,-1200.));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		Run->Units = Registry->OwnedIds(0).Num();
		FRealmOrder Skill;
		Skill.UnitIds = {Run->Id};
		Skill.Sequence = Router->LastConsumed(0) + 1;
		Skill.Kind = ERealmOrderKind::Ability;
		Skill.DefinitionId = TEXT("FED_A15");
		Test->TestTrue(TEXT("Deploy escorts"), Router->Submit(0, Skill) == ERealmOrderResult::Accepted);
		FRealmOrder Attack;
		Attack.UnitIds = {Run->Id};
		Attack.Sequence = Router->LastConsumed(0) + 1;
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.TargetEntityId = Run->Target;
		Test->TestTrue(TEXT("Use upper turret"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 6)
	{
		int32 Visible = 0;
		for (const auto* Piece : Lights)
		{
			const auto* Light = CastChecked<UStaticMeshComponent>(Piece);
			Visible += Light->IsVisible() && FMath::Abs(Light->GetRelativeLocation().Y) > 280.;
		}
		const double Open = FMath::Abs(CastChecked<UStaticMeshComponent>(Doors[0])->GetRelativeRotation().Roll);
		Run->bLaunched |= Visible == 6 && Open > 85. && Router->Civilization->Abilities.FieldSteps(Run->Id) > 0;
		Run->bUpper |= Top->GetRelativeRotation().Yaw < -25. && Bottom->GetRelativeRotation().IsNearlyZero(1.);
		if (Age >= 35 && !Run->bRedirected)
		{
			FRealmOrder Attack;
			Attack.UnitIds = {Run->Id};
			Attack.Sequence = Router->LastConsumed(0) + 1;
			Attack.Kind = ERealmOrderKind::Attack;
			Attack.TargetEntityId = Run->Ground;
			Test->TestTrue(TEXT("Use lower turret"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
			Run->bRedirected = true;
		}
		Run->bLower |= Bottom->GetRelativeRotation().Yaw > 25. && Bottom->GetRelativeRotation().Pitch < -25.
			&& Top->GetRelativeRotation().Yaw < -25.;
		if (Age >= 228)
		{
			const auto* Air = Cast<ARealmUnit>(Registry->Find(Run->Target));
			const auto* Ground = Cast<ARealmUnit>(Registry->Find(Run->Ground));
			Test->TestTrue(TEXT("Independent air and surface fire"), Run->bUpper && Run->bLower && Air && Ground
				&& Air->GetHealth() <= 4550 && Ground->GetHealth() < 5000);
			Test->TestTrue(TEXT("Both flights launched and returned"), Run->bLaunched && Open < 10.
				&& !Lights.ContainsByPredicate([](const auto* Piece) { return CastChecked<UStaticMeshComponent>(Piece)->IsVisible(); }));
			Test->TestEqual(TEXT("No extra controllable entities"), Registry->OwnedIds(0).Num(), Run->Units);
			Test->TestTrue(TEXT("Side impact"), Combat->ScheduleImpact(1, Run->Id, 120, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		int32 Lit = 0;
		for (const auto* Piece : Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("CarrierBeacon")))
		{
			Lit += CastChecked<UStaticMeshComponent>(Piece)->IsVisible();
		}
		Run->bHit |= Lit == 4;
		if (Age >= 22)
		{
			Test->TestTrue(TEXT("One pair of lights out"), Run->bHit && Unit->GetHealth() == Health - 120);
			Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, Health - 120, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmSkyCarrierMotion::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	auto Run = MakeShared<FSkyCarrierRun>();
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSkyCarrier(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFixedWingMotion, "GardenOfRealms.Art.FalconMotionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FFixedWingFlight
{
	bool bHeavy = false;
	bool bSwept = false;
	bool bLaunched = false;
	int32 Dropped = 0;
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Since = 0;
	int64 Last = 0;
	uint32 Id = 0;
	uint32 Target = 0;
	int32 Phase = 0;
	FString Prefix;
	bool bBanked = false;
	bool bLevel = false;
	bool bHit = false;
	bool bFell = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveFixedWing, FAutomationTestBase*, Test, TSharedPtr<FFixedWingFlight>, Run);

bool FObserveFixedWing::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 55.)
	{
		Test->AddError(FString::Printf(TEXT("FixedWing timeout at phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Run->Last == Step)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,1200.);
	const bool bHeavy = Run->bHeavy;
	const int32 Health = bHeavy ? 410 : 315;
	const TCHAR* Key = bHeavy ? TEXT("FED_U11") : TEXT("FED_U10");
	if (!Run->Id)
	{
		auto* FixedWing = World->SpawnActor<ARealmUnit>(Center - FVector(0.,1500.,0.), FRotator::ZeroRotator);
		Run->Id = FixedWing->Initialize(0, Key);
		FixedWing->SetMaxHealth(Health);
		TArray<FString> Errors;
		FRealmBlockout::Dress(FixedWing, URealmCatalogAsset::LoadValidated(Errors));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), TEXT("RealmFixedWingMotionFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("%s phase %d step %lld"), Key, Run->Phase++, Step));
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	if (Run->Phase == 8)
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("WingRemnant")))
			{
				++Count;
				const auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("FlightBody"));
				if (Pieces.Num() == 1)
				{
					auto* Body = CastChecked<UStaticMeshComponent>(Pieces[0]);
					Run->bFell |= Body->GetAttachParent()->GetRelativeLocation().Z < -300. && (bHeavy
						? Body->GetAttachParent()->GetRelativeRotation().Pitch < -35.
						: Body->GetAttachParent()->GetRelativeRotation().Roll > 50.)
						&& !It->GetActorEnableCollision();
				}
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Airframe descent and cleanup"), Run->bFell && !Count && !Unit && !Player->GetSelectedIds().Contains(Run->Id));
			Run->Timing.Report(Test, Key);
			Camera->SetActorTickEnabled(true);
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live aircraft"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point + FVector(400.,0.,0.));
	auto Part = [Unit](FName Tag)
	{
		const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.Num() == 1 ? Cast<UStaticMeshComponent>(Pieces[0]) : nullptr;
	};
	auto* Hull = Part(TEXT("FlightBody"));
	auto* Left = Part(TEXT("FlightWingL"));
	auto* Right = Part(TEXT("FlightWingR"));
	if (!Test->TestTrue(TEXT("Wings attached"), Hull && Left && Right))
	{
		return true;
	}
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	if (Run->Phase == 0 && Age >= 20)
	{
		Test->TestTrue(TEXT("Select airborne aircraft"), Pick());
		const auto Result = Player->Issue(ERealmOrderKind::Move, FVector(Center.X, Center.Y, 0.), 0, false);
		Test->TestTrue(*FString::Printf(TEXT("Flight order result %d"), static_cast<int32>(Result)), Result == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 1)
	{
		Run->bBanked |= Hull->GetAttachParent()->GetRelativeRotation().Roll > (bHeavy ? 4. : 15.);
		Run->bLevel |= Run->bBanked && FMath::Abs(Hull->GetAttachParent()->GetRelativeRotation().Roll) < 1. && FVector::Dist2D(Point, Center) < 100.;
		if (Age >= 65)
		{
			Test->TestTrue(TEXT("Bank into turn"), Run->bBanked);
			Test->TestTrue(TEXT("Level at destination"), Run->bLevel);
			Test->TestTrue(*FString::Printf(TEXT("Fly to destination at altitude %s"), *Point.ToString()),
				FVector::Dist2D(Point, Center) < 100. && FMath::Abs(Point.Z - Center.Z) < 1.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 12)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Pick airborne unit"), Pick() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 10)
	{
		auto* Victim = World->SpawnActor<ARealmUnit>(bHeavy ? FVector(Point.X,Point.Y + 600.,0.) : Point + FVector(640.,850.,0.), FRotator::ZeroRotator);
		Run->Target = Victim->Initialize(1, bHeavy ? TEXT("FED_U01") : TEXT("FED_U09"));
		Victim->SetMaxHealth(5000);
		TArray<FString> Errors;
		FRealmBlockout::Dress(Victim, URealmCatalogAsset::LoadValidated(Errors));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Skill;
		Skill.Kind = ERealmOrderKind::Ability;
		Skill.DefinitionId = bHeavy ? TEXT("FED_A11") : TEXT("FED_A10");
		Skill.Sequence = Router->LastConsumed(0) + 1;
		Skill.UnitIds = {Run->Id};
		if (bHeavy)
		{
			Skill.Destination = Victim->GetActorLocation();
		}
		const auto Accepted = Router->Submit(0, Skill);
		Test->TestTrue(*FString::Printf(TEXT("Flight ability result %d"), static_cast<int32>(Accepted)), Accepted == ERealmOrderResult::Accepted);
		if (!bHeavy)
		{
			FRealmOrder Attack;
			Attack.Kind = ERealmOrderKind::Attack;
			Attack.Sequence = Router->LastConsumed(0) + 1;
			Attack.UnitIds = {Run->Id};
			Attack.TargetEntityId = Run->Target;
			Test->TestTrue(TEXT("Intercept air target"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 6)
	{
		if (bHeavy)
		{
			auto* Door = Part(TEXT("FlightDoorL"));
			const auto Bombs = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("FlightBomb"));
			for (int32 I = 0; I < Bombs.Num(); ++I)
			{
				const auto* Bomb = CastChecked<UStaticMeshComponent>(Bombs[I]);
				if (Door && FMath::Abs(Door->GetRelativeRotation().Roll) > 55. && Bomb->IsVisible()
					&& Bomb->GetRelativeLocation().Z < -55. && FMath::Abs(Hull->GetAttachParent()->GetRelativeRotation().Roll) < 1.)
				{
					Run->Dropped |= 1 << I;
				}
			}
		}
		else
		{
			Run->bSwept |= Left->GetRelativeRotation().Yaw < -16. && Right->GetRelativeRotation().Yaw > 16. && Unit->MobileSteps() > 0;
			const auto* Missile = Part(TEXT("FlightMissileL"));
			Run->bLaunched |= Missile && Missile->IsVisible() && FVector::Dist(Missile->GetComponentLocation(), Left->GetSocketLocation(TEXT("Rail_L"))) > 80.;
		}
		if (Age >= (bHeavy ? 42 : 130))
		{
			const auto* Victim = Cast<ARealmUnit>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Attack damages target"), Victim && Victim->GetHealth() < 5000);
			if (bHeavy)
			{
				Test->TestEqual(TEXT("All three stores detached"), Run->Dropped, 7);
				const auto* Door = Part(TEXT("FlightDoorL"));
				Test->TestTrue(TEXT("Bay closed after run"), Door && Door->GetRelativeRotation().IsNearlyZero(1.));
				// Keep an automatic follow-up bombing pass out of the damage-only sample.
				if (auto* Target = Registry->Find(Run->Target))
				{
					Target->Destroy();
				}
			}
			else
			{
				Test->TestTrue(TEXT("Sweep then restore"), Run->bSwept && Unit->MobileSteps() == 0 && FMath::Abs(Left->GetRelativeRotation().Yaw) < 1.);
				Test->TestTrue(TEXT("Interceptor fired"), Run->bLaunched);
			}
			Test->TestTrue(TEXT("Hit scheduled"), Combat->ScheduleImpact(1, Run->Id, 35, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		const auto* Panel = bHeavy ? Part(TEXT("FlightDoorL")) : Left;
		Run->bHit |= Panel && FMath::Abs(Panel->GetRelativeRotation().Roll) > 3.;
		if (Age >= 20)
		{
			Test->TestTrue(TEXT("Panel shook on impact"), Run->bHit);
			Test->TestEqual(TEXT("Aircraft damage"), Unit->GetHealth(), Health - 35);
			Test->TestTrue(TEXT("Panel returned to rest"), Panel && FMath::Abs(Panel->GetRelativeRotation().Roll) < 1.);
			Test->TestTrue(TEXT("Lethal impact"), Combat->ScheduleImpact(1, Run->Id, Health - 35, Step + 1));
			Next();
		}
	}
	return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBomberMotion, "GardenOfRealms.Art.BomberMotionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

static bool StartFixedWingFlight(FAutomationTestBase* Test, bool bHeavy)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	auto Run = MakeShared<FFixedWingFlight>();
	Run->bHeavy = bHeavy;
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(Test, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveFixedWing(Test, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(Test);
	return true;
}

bool FRealmFixedWingMotion::RunTest(const FString& Parameters)
{
	return StartFixedWingFlight(this, false);
}

bool FRealmBomberMotion::RunTest(const FString& Parameters)
{
	return StartFixedWingFlight(this, true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEscortMotionView, "GardenOfRealms.Art.EscortMotionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpticalMotionView, "GardenOfRealms.Art.OpticalMotionViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FRiflemanMotionRun
{
	FName Type;
	bool bOpticalFold = false;
	uint32 OtherTarget = 0;
	bool bBoltOpen = false;
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FString Prefix;
	bool bRunning = false;
	bool bFlinched = false;
	bool bFired = false;
	uint32 Target = 0;
	bool bSawExit = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveRiflemanMotion, FAutomationTestBase*, Test, TSharedPtr<FRiflemanMotionRun>, Run);

bool FObserveRiflemanMotion::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* Router = World ? World->GetSubsystem<URealmOrderRouter>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 60.)
	{
		Test->AddError(FString::Printf(TEXT("RiflemanMotion timeout in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Router || !Router->Civilization.IsValid())
	{
		return false;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const FVector Center(-100.,-11400.,0.);
	const bool bAir = Run->Type == TEXT("FED_U05");
	const bool bTube = Run->Type == TEXT("FED_U04");
	const bool bEscort = Run->Type == TEXT("FED_U07");
	const bool bMech = Run->Type == TEXT("FED_U12");
	const int32 Health = bMech ? 215 : bEscort ? 310 : bAir ? 115 : bTube ? 125 : 135;
	const FName BodyTag = bMech ? TEXT("OpticalBody") : bEscort ? TEXT("EscortBody") : TEXT("RiflemanBody");
	const FName WeaponTag = bMech ? TEXT("OpticalCannon") : bEscort ? TEXT("EscortGun")
		: bAir ? TEXT("RiflemanRack") : bTube ? TEXT("RiflemanTube") : TEXT("RiflemanRifle");
	if (!Run->Id)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Center - FVector(1000.,0.,0.), FRotator::ZeroRotator);
		Run->Id = Unit->Initialize(0, Run->Type);
		Unit->SetMaxHealth(Health);
		TArray<FString> Errors;
		FRealmBlockout::Dress(Unit, URealmCatalogAsset::LoadValidated(Errors));
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FParse::Value(FCommandLine::Get(), bMech ? TEXT("RealmOpticalMotionFrames=")
			: bEscort ? TEXT("RealmEscortMotionFrames=") : TEXT("RealmRiflemanMotionFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Unit->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("RiflemanMotion phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 8)
	{
		Test->TestTrue(TEXT("Loss removes unit and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Remnants = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(bMech ? TEXT("OpticalRemnant") : bEscort ? TEXT("EscortRemnant") : TEXT("RiflemanRemnant")))
			{
				continue;
			}
			++Remnants;
			auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), BodyTag);
			if (Pieces.Num() == 1)
			{
				auto* Mesh = CastChecked<UStaticMeshComponent>(Pieces[0]);
				const auto Guns = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), WeaponTag);
				if (Guns.Num() == 1)
				{
					auto* Weapon = CastChecked<UStaticMeshComponent>(Guns[0]);
					const double Height = Weapon->GetComponentLocation().Z - It->GetActorLocation().Z;
					const bool bPose = bMech ? Mesh->GetRelativeLocation().Z < 60. && Mesh->GetRelativeRotation().Pitch < -40.
						: bEscort ? Mesh->GetRelativeRotation().Roll > 8.
						: bAir ? FMath::Abs(Mesh->GetRelativeRotation().Roll) > 55.
						: bTube ? Height < 25. && Mesh->GetRelativeRotation().Pitch < 28.
						: Height < 20. && Mesh->GetRelativeLocation().Z < 60.;
					Run->bSawExit |= bPose && !It->GetActorEnableCollision()
						&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
				}
			}
		}
		if (Age >= 38)
		{
			Test->TestTrue(TEXT("Weapon-specific exit and cleanup"), Run->bSawExit && !Remnants);
			Run->Timing.Report(Test, *Run->Type.ToString());
			Next();
			Camera->SetActorTickEnabled(true);
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live unit"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	auto Pick = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	auto Part = [Unit](FName Tag)
	{
		auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Pieces.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Pieces[0]);
	};
	const auto* Body = Part(BodyTag);
	const auto* Gun = Part(WeaponTag);
	const auto* Support = Part(bMech ? TEXT("OpticalShoulderL") : bEscort ? TEXT("EscortArch") : TEXT("RiflemanArmR"));
	if (!Test->TestTrue(TEXT("Live assembly"), Body && Gun && Support))
	{
		return true;
	}
	if (Run->Phase == 0 && Age >= 20)
	{
		Test->TestTrue(TEXT("Select and move"), Pick()
			&& Player->Issue(ERealmOrderKind::Move, Center, 0, false) == ERealmOrderResult::Accepted);
		if (bMech)
		{
			FRealmOrder Cloak;
			Cloak.Sequence = Router->LastConsumed(0) + 1;
			Cloak.UnitIds = {Run->Id};
			Cloak.Kind = ERealmOrderKind::Ability;
			Cloak.DefinitionId = TEXT("FED_A12");
			Test->TestTrue(TEXT("Activate optical cloak"), Router->Submit(0, Cloak) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 1)
	{
		if (bMech)
		{
			const auto* Shin = Part(TEXT("OpticalGreaveR"));
			const auto* Foot = Part(TEXT("OpticalFootR"));
			Run->bOpticalFold |= Shin && FMath::Abs(Shin->GetRelativeRotation().Yaw) > 90.
				&& FMath::Abs(Support->GetRelativeRotation().Roll) < 60.;
			Run->bRunning |= Foot && Foot->GetComponentLocation().Z > Point.Z + 30. && Body->GetRelativeLocation().Z < 130.;
			if (Age >= 65)
			{
				Test->TestTrue(TEXT("Shin folds before shoulder"), Run->bOpticalFold && FMath::Abs(Support->GetRelativeRotation().Roll) > 150.);
			}
		}
		else
		{
			Run->bRunning |= bEscort ? Body->GetRelativeLocation().Z < -3. : Body->GetRelativeRotation().Pitch < -10.
				&& (!bTube || Gun->GetRelativeRotation().Pitch > 25.)
				&& (!bAir || FMath::Abs(Gun->GetRelativeLocation().Z - 76.) > 2.);
		}
		if (Age >= 65)
		{
			Test->TestTrue(TEXT("Run and settle"), Run->bRunning && FVector::Dist2D(Point, Center) < 120.
				&& FMath::Abs(Body->GetRelativeRotation().Pitch) < 1.);
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 12)
	{
		const int32 Widths[] = {45,100,180};
		Test->TestTrue(TEXT("Unit selectable at each zoom"), Pick()
			&& FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		Next();
	}
	else if (Run->Phase == 5 && Age >= 10)
	{
		auto* Target = World->SpawnActor<ARealmUnit>(Point + FVector(650., bEscort ? 470. : 0.,0.), FRotator::ZeroRotator);
		Run->Target = Target->Initialize(1, bAir ? TEXT("ARC_U10") : TEXT("FED_U01"));
		Target->SetMaxHealth(5000);
		if (bMech)
		{
			TArray<FString> Errors;
			FRealmBlockout::Dress(Target, URealmCatalogAsset::LoadValidated(Errors));
			Test->TestTrue(TEXT("Still cloaked before firing"), Router->Civilization->Abilities.ReconSteps(Run->Id) > 0);
		}
		if (bAir)
		{
			auto* Other = World->SpawnActor<ARealmUnit>(Point + FVector(800.,500.,0.), FRotator::ZeroRotator);
			Run->OtherTarget = Other->Initialize(1, TEXT("ARC_U10"));
			Other->SetMaxHealth(5000);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		FRealmOrder Attack;
		Attack.Sequence = Router->LastConsumed(0) + 1;
		Attack.UnitIds = {Run->Id};
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.TargetEntityId = Run->Target;
		Test->TestTrue(TEXT("Attack order"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
		Next();
	}
	else if (Run->Phase == 6)
	{
		if (bMech)
		{
			Run->bFired |= Gun->GetRelativeLocation().X < -5. && Gun->GetRelativeRotation().Pitch > 3.
				&& FMath::Abs(Support->GetRelativeRotation().Roll) < 1. && !Router->Civilization->Abilities.ReconSteps(Run->Id);
		}
		else if (bEscort)
		{
			const auto* Port = Part(TEXT("EscortPort"));
			const auto* Turret = Part(TEXT("EscortTurret"));
			Run->bFired |= Turret && Port && Gun->GetRelativeLocation().X < 60.
				&& Turret->GetRelativeRotation().Yaw > 30. && FMath::Abs(Port->GetRelativeRotation().Roll) > 25.;
		}
		else if (bAir)
		{
			const auto* L = Part(TEXT("RiflemanRocketL"));
			const auto* R = Part(TEXT("RiflemanRocketR"));
			Run->bFired |= L && R && !L->IsVisible() && !R->IsVisible()
				&& FMath::Abs(L->GetAttachParent()->GetRelativeRotation().Yaw
					- R->GetAttachParent()->GetRelativeRotation().Yaw) > 10.;
		}
		else
		{
			Run->bFired |= Gun->GetRelativeLocation().X < (bTube ? -6. : 1.) && Support->GetRelativeLocation().X < -3.;
			const auto* Bolt = Part(TEXT("RiflemanBolt"));
			Run->bBoltOpen |= Bolt && Bolt->GetRelativeLocation().X < -28.;
		}
		if (Age >= 32)
		{
			auto* Victim = Cast<ARealmUnit>(Registry->Find(Run->Target));
			Test->TestTrue(TEXT("Weapon reacts to damaging shot"), Run->bFired && Victim && Victim->GetHealth() < 5000);
			if (bAir)
			{
				const auto* Other = Cast<ARealmUnit>(Registry->Find(Run->OtherTarget));
				Test->TestTrue(TEXT("Secondary takes damage"), Other && Other->GetHealth() < 5000);
			}
			if (bTube)
			{
				const auto* Bolt = Part(TEXT("RiflemanBolt"));
				Test->TestTrue(TEXT("Bolt cycles"), Run->bBoltOpen && Bolt && Bolt->GetRelativeLocation().X > -17.);
			}
			Test->TestTrue(TEXT("First impact"), Combat->ScheduleImpact(1, Run->Id, 35, Step + 1));
			Next();
		}
	}
	else if (Run->Phase == 7)
	{
		Run->bFlinched |= bMech ? FMath::Abs(Support->GetRelativeLocation().X) > 5.
			: bEscort ? Support->GetRelativeLocation().Z > 131. : Body->GetRelativeRotation().Roll > 12.;
		if (Age >= 22)
		{
			Test->TestTrue(TEXT("Hit reaction recovers"), Run->bFlinched && Unit->GetHealth() == Health - 35
				&& (bMech ? FMath::Abs(Support->GetRelativeLocation().X) < .1
					: bEscort ? FMath::IsNearlyEqual(Support->GetRelativeLocation().Z, 128., .1) : FMath::Abs(Body->GetRelativeRotation().Roll) < 1.));
			Test->TestTrue(TEXT("Final impact"), Combat->ScheduleImpact(1, Run->Id, Health - 35, Step + 1));
			Next();
		}
	}
	return false;
}

static bool StartFederationMotion(FAutomationTestBase* Test, FName Type)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	auto Run = MakeShared<FRiflemanMotionRun>();
	Run->Type = Type;
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(Test, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveRiflemanMotion(Test, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(Test);
	return true;
}

bool FRealmRiflemanMotionView::RunTest(const FString& Parameters)
{
	return StartFederationMotion(this, TEXT("FED_U03"));
}

bool FRealmLancerView::RunTest(const FString& Parameters)
{
	return StartFederationMotion(this, TEXT("FED_U04"));
}

bool FRealmTrackerView::RunTest(const FString& Parameters)
{
	return StartFederationMotion(this, TEXT("FED_U05"));
}

bool FRealmOpticalMotionView::RunTest(const FString& Parameters)
{
	return StartFederationMotion(this, TEXT("FED_U12"));
}

bool FRealmEscortMotionView::RunTest(const FString& Parameters)
{
	return StartFederationMotion(this, TEXT("FED_U07"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSoulCartView, "GardenOfRealms.Art.SoulCartViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FSoulCartRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FVector Stop = FVector::ZeroVector;
	FString Prefix;
	double Idle = 0.;
	bool bRolled = false;
	bool bGathered = false;
	bool bSwing = false;
	bool bOpen = false;
	bool bFallen = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveSoulCart, FAutomationTestBase*, Test, TSharedPtr<FSoulCartRun>, Run);

bool FObserveSoulCart::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 70.)
	{
		Test->AddError(FString::Printf(TEXT("SoulCart timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || Harvest->GetWorkers(0).IsEmpty())
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	if (!Run->Id)
	{
		Run->Id = Harvest->GetWorkers(0)[0];
		FParse::Value(FCommandLine::Get(), TEXT("RealmSoulCartFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Registry->Find(Run->Id)->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("SoulCart phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 8)
	{
		Test->TestTrue(TEXT("Defeat clears soul cart and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("SoulCartRemnant")))
			{
				continue;
			}
			++Count;
			const auto Chests = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("SoulCartChest"));
			const auto Lights = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("SoulCartWick"));
			if (Chests.Num() == 1 && Lights.Num() == 1)
			{
				const auto* Chest = CastChecked<UStaticMeshComponent>(Chests[0]);
				Run->bFallen |= Chest->GetComponentLocation().Z < 16. && !It->GetActorEnableCollision()
					&& !CastChecked<UStaticMeshComponent>(Lights[0])->IsVisible()
					&& Chest->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
			}
		}
		if (Age >= 44)
		{
			Test->TestTrue(TEXT("Casket lands and lamp goes dark before cleanup"), Run->bFallen && !Count);
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("NGT_U01"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live soul cart"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	const int32 Amount = Harvest->Cargo(Run->Id);
	const int32 Progress = Harvest->HaulProgress(Run->Id);
	auto Part = [Unit](FName Tag)
	{
		const auto Parts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Parts[0]);
	};
	const auto* Wick = Part(TEXT("SoulCartWick"));
	const auto* Body = Part(TEXT("SoulCartBody"));
	const auto* Lock = Part(TEXT("SoulCartLock"));
	const auto* Chest = Part(TEXT("SoulCartChest"));
	const auto* Lid = Part(TEXT("SoulCartLid"));
	const auto* Cargo = Part(TEXT("SoulCartCargo"));
	const auto* Wheel = Part(TEXT("SoulCartWheel"));
	if (!Test->TestTrue(TEXT("Cart parts"), Wick && Body && Lock && Chest && Lid && Cargo && Wheel))
	{
		return true;
	}
	auto Select = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	if (!Run->Phase)
	{
		if (Age < 5)
		{
			Run->Idle = Wick->GetRelativeRotation().Pitch;
		}
		Run->bSwing |= FMath::Abs(Run->Idle - Wick->GetRelativeRotation().Pitch) > 1.;
		if (Age >= 27)
		{
			Test->TestTrue(TEXT("Lit wick and empty chest"), Run->bSwing && Wick->IsVisible() && !Cargo->IsVisible());
			Run->bSwing = false;
			if (!Test->TestTrue(TEXT("Select starting soul cart"), Select()))
			{
				return true;
			}
			for (TActorIterator<ARealmDeposit> It(World); It; ++It)
			{
				FVector2D Pixel;
				if (FVector::Dist2D(It->GetActorLocation(), Point) < 1200.
					&& Player->ProjectWorldLocationToScreen(It->GetActorLocation(), Pixel)
					&& Player->CommandAt(Pixel, false, false) == ERealmOrderResult::Accepted)
				{
					Next();
					return false;
				}
			}
			Test->AddError(TEXT("No nearby crystal deposit"));
			return true;
		}
	}
	else if (Run->Phase == 1)
	{
		Run->bRolled |= FMath::Abs(Wheel->GetRelativeRotation().Pitch) > 24.;
		Run->bGathered |= !Amount && Progress > 0 && Cargo->IsVisible() && Lid->GetRelativeRotation().Pitch > 55.;
		if (Amount == 100 && !Progress)
		{
			Test->TestTrue(TEXT("Roll and open to load"), Run->bRolled && Run->bGathered);
			Test->TestTrue(TEXT("Hit loaded cart"), Combat->ScheduleImpact(1, Run->Id, 100, Step + 1));
			Test->TestTrue(TEXT("Stop with crystals"), Player->Issue(ERealmOrderKind::Stop, FVector::ZeroVector, 0, false)
				== ERealmOrderResult::Accepted);
			Run->Stop = Point;
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 18)
	{
		const int32 Widths[] = {45, 100, 180};
		Test->TestTrue(TEXT("Held load and selectable at each width"), Amount == 100 && Point.Equals(Run->Stop, 1.)
			&& Body->GetRelativeLocation().Z < 78. && Cargo->IsVisible() && Lock->GetRelativeRotation().IsNearlyZero()
			&& Unit->GetHealth() == 250 && Select() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			const uint32 Station = Harvest->GetStation(0);
			Test->TestTrue(TEXT("Deliver"), Station && Player->Issue(ERealmOrderKind::Interact,
				Registry->Find(Station)->GetActorLocation(), Station, false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bOpen |= Amount && Progress >= 55 && Chest->GetRelativeRotation().Pitch < -35.
			&& Lid->GetRelativeRotation().Pitch > 60.;
		if (!Amount)
		{
			Test->TestTrue(TEXT("Tip and return upright for one 100 crystal delivery"), Run->bOpen && !Cargo->IsVisible()
				&& Chest->GetRelativeRotation().IsNearlyZero() && Harvest->GetEconomy(0)->GetCollected() == 100);
			Next();
		}
	}
	else if (Run->Phase == 6 && Age >= 16)
	{
		Test->TestTrue(TEXT("Hit soul cart"), Combat->ScheduleImpact(1, Run->Id, 100, Step + 1));
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->bSwing |= FMath::Abs(Wheel->GetRelativeLocation().Y) > 200.;
		if (Age >= 21)
		{
			Test->TestTrue(TEXT("Empty cart takes full damage, wheel recovers"), Run->bSwing && Unit->GetHealth() == 150
				&& FMath::IsNearlyEqual(FMath::Abs(Wheel->GetRelativeLocation().Y), 184.));
			Test->TestTrue(TEXT("Finish soul cart"), Combat->ScheduleImpact(1, Run->Id, 150, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmSoulCartView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("NGT")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveSoulCart(this, MakeShared<FSoulCartRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPackTrainView, "GardenOfRealms.Art.PackTrainViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FPackTrainRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FVector Stop = FVector::ZeroVector;
	FString Prefix;
	double Idle = 0.;
	int32 Raised = 0;
	bool bFirstBag = false;
	bool bSecondBag = false;
	bool bCounterSwing = false;
	bool bSwing = false;
	bool bOpen = false;
	bool bFallen = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObservePackTrain, FAutomationTestBase*, Test, TSharedPtr<FPackTrainRun>, Run);

bool FObservePackTrain::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 70.)
	{
		Test->AddError(FString::Printf(TEXT("PackTrain timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || Harvest->GetWorkers(0).IsEmpty())
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	if (!Run->Id)
	{
		Run->Id = Harvest->GetWorkers(0)[0];
		FParse::Value(FCommandLine::Get(), TEXT("RealmPackTrainFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Registry->Find(Run->Id)->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("PackTrain phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 8)
	{
		Test->TestTrue(TEXT("Defeat clears pack animal and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("PackTrainRemnant")))
			{
				continue;
			}
			++Count;
			const auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PackTrainThigh"));
			int32 Fallen = 0;
			for (auto* Part : Pieces)
			{
				auto* Leg = CastChecked<UStaticMeshComponent>(Part);
				Fallen += FMath::Abs(Leg->GetRelativeRotation().Pitch) > 50. && Leg->GetRelativeLocation().Z < 55.
					&& Leg->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
			}
			Run->bFallen |= Fallen == 4 && !It->GetActorEnableCollision();
		}
		if (Age >= 44)
		{
			Test->TestTrue(TEXT("All four legs fold before cleanup"), Run->bFallen && !Count);
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("EMR_U01"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live pack animal"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	const int32 Amount = Harvest->Cargo(Run->Id);
	const int32 Progress = Harvest->HaulProgress(Run->Id);
	auto Part = [Unit](FName Tag)
	{
		const auto Parts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Parts[0]);
	};
	const auto* Ear = Part(TEXT("PackTrainEar"));
	const auto* Body = Part(TEXT("PackTrainBody"));
	const auto* Buckle = Part(TEXT("PackTrainBuckle"));
	const auto Feet = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PackTrainHoof"));
	const auto Bags = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PackTrainBag"));
	const auto Loads = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PackTrainCargo"));
	if (!Test->TestTrue(TEXT("Pack train components"), Ear && Body && Buckle && Feet.Num() == 4 && Bags.Num() == 2 && Loads.Num() == 2))
	{
		return true;
	}
	const auto* Bag = CastChecked<UStaticMeshComponent>(Bags[0]);
	const auto* Other = CastChecked<UStaticMeshComponent>(Bags[1]);
	const int32 Loaded = Loads.FilterByPredicate([](auto* Piece) { return CastChecked<UStaticMeshComponent>(Piece)->IsVisible(); }).Num();
	auto Select = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	if (!Run->Phase)
	{
		if (Age < 5)
		{
			Run->Idle = Ear->GetRelativeRotation().Yaw;
		}
		Run->bSwing |= FMath::Abs(Run->Idle - Ear->GetRelativeRotation().Yaw) > 1.;
		if (Age >= 27)
		{
			Test->TestTrue(TEXT("Flicking ears and empty bags"), Run->bSwing && !Loaded);
			Run->bSwing = false;
			if (!Test->TestTrue(TEXT("Select starting pack animal"), Select()))
			{
				return true;
			}
			for (TActorIterator<ARealmDeposit> It(World); It; ++It)
			{
				FVector2D Pixel;
				if (FVector::Dist2D(It->GetActorLocation(), Point) < 1200.
					&& Player->ProjectWorldLocationToScreen(It->GetActorLocation(), Pixel)
					&& Player->CommandAt(Pixel, false, false) == ERealmOrderResult::Accepted)
				{
					Next();
					return false;
				}
			}
			Test->AddError(TEXT("No nearby crystal deposit"));
			return true;
		}
	}
	else if (Run->Phase == 1)
	{
		for (int32 I = 0; I < Feet.Num(); ++I)
		{
			const auto* Foot = CastChecked<UStaticMeshComponent>(Feet[I]);
			const FVector Sole = Foot->GetComponentTransform().TransformPosition({0.,0.,-64.});
			if (Sole.Z > Point.Z + 10.)
			{
				Run->Raised |= 1 << I;
			}
		}
		Run->bCounterSwing |= FMath::Abs(Bag->GetRelativeRotation().Pitch - Other->GetRelativeRotation().Pitch) > 9.;
		Run->bFirstBag |= !Amount && Progress > 0 && Loaded == 1;
		Run->bSecondBag |= Run->bFirstBag && !Amount && Progress > 50 && Loaded == 2;
		if (Amount == 100 && !Progress)
		{
			Test->TestTrue(TEXT("All four hooves lift"), Run->Raised == 15);
			Test->TestTrue(TEXT("Panniers swing in opposition"), Run->bCounterSwing);
			Test->TestTrue(TEXT("Bags fill in sequence"), Run->bSecondBag && Loaded == 2);
			Test->TestTrue(TEXT("Stop with crystals"), Player->Issue(ERealmOrderKind::Stop, FVector::ZeroVector, 0, false)
				== ERealmOrderResult::Accepted);
			Run->Stop = Point;
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 18)
	{
		const int32 Widths[] = {45, 100, 180};
		Test->TestTrue(TEXT("Held load and selectable at each width"), Amount == 100 && Point.Equals(Run->Stop, 1.)
			&& Body->GetRelativeLocation().Z < 131. && Loaded == 2 && Select() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			const uint32 Station = Harvest->GetStation(0);
			Test->TestTrue(TEXT("Deliver"), Station && Player->Issue(ERealmOrderKind::Interact,
				Registry->Find(Station)->GetActorLocation(), Station, false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bOpen |= Amount && Progress >= 55 && FMath::Abs(Bag->GetRelativeRotation().Roll) > 42.
			&& Buckle->GetRelativeRotation().Roll > 70.;
		if (!Amount)
		{
			Test->TestTrue(TEXT("Release panniers before one 100 crystal delivery"), Run->bOpen && !Loaded
				&& Buckle->GetRelativeRotation().IsNearlyZero() && Harvest->GetEconomy(0)->GetCollected() == 100);
			Next();
		}
	}
	else if (Run->Phase == 6 && Age >= 16)
	{
		Test->TestTrue(TEXT("Hit pack animal"), Combat->ScheduleImpact(1, Run->Id, 90, Step + 1));
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->bSwing |= FMath::Abs(Bag->GetRelativeRotation().Roll) > 6.;
		if (Age >= 21)
		{
			Test->TestTrue(TEXT("Panniers rock on impact then settle"), Run->bSwing && Unit->GetHealth() == 250
				&& FMath::Abs(Bag->GetRelativeRotation().Roll) < 1.);
			Test->TestTrue(TEXT("Finish pack animal"), Combat->ScheduleImpact(1, Run->Id, 250, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmPackTrainView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("EMR")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObservePackTrain(this, MakeShared<FPackTrainRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPuppetView, "GardenOfRealms.Art.PuppetViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

struct FPuppetRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FVector Stop = FVector::ZeroVector;
	FString Prefix;
	double Idle = 0.;
	bool bLeft = false;
	bool bRight = false;
	bool bRaised = false;
	bool bSwing = false;
	bool bOpen = false;
	bool bFallen = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObservePuppet, FAutomationTestBase*, Test, TSharedPtr<FPuppetRun>, Run);

bool FObservePuppet::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 70.)
	{
		Test->AddError(FString::Printf(TEXT("Puppet timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || Harvest->GetWorkers(0).IsEmpty())
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	if (!Run->Id)
	{
		Run->Id = Harvest->GetWorkers(0)[0];
		FParse::Value(FCommandLine::Get(), TEXT("RealmPuppetFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Registry->Find(Run->Id)->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Puppet phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 8)
	{
		Test->TestTrue(TEXT("Defeat clears puppet and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("PuppetRemnant")))
			{
				continue;
			}
			++Count;
			const auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PuppetThigh"));
			int32 Fallen = 0;
			for (auto* Part : Pieces)
			{
				auto* Leg = CastChecked<UStaticMeshComponent>(Part);
				Fallen += Leg->GetRelativeRotation().Pitch > 75. && Leg->GetRelativeLocation().Z < 45.
					&& Leg->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
			}
			Run->bFallen |= Fallen == 2 && !It->GetActorEnableCollision();
		}
		if (Age >= 44)
		{
			Test->TestTrue(TEXT("Both legs fold before cleanup"), Run->bFallen && !Count);
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("TAI_U01"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live puppet"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	const int32 Amount = Harvest->Cargo(Run->Id);
	const int32 Progress = Harvest->HaulProgress(Run->Id);
	auto Part = [Unit](FName Tag)
	{
		const auto Parts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Parts[0]);
	};
	const auto* Arm = Part(TEXT("PuppetArm"));
	const auto* Basket = Part(TEXT("PuppetBasket"));
	const auto* Body = Part(TEXT("PuppetBody"));
	const auto* Cargo = Part(TEXT("PuppetCargo"));
	const auto* Latch = Part(TEXT("PuppetLatch"));
	const auto Feet = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("PuppetFoot"));
	if (!Test->TestTrue(TEXT("Puppet components"), Arm && Body && Basket && Cargo && Latch && Feet.Num() == 2))
	{
		return true;
	}
	auto Select = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	if (!Run->Phase)
	{
		if (Age < 5)
		{
			Run->Idle = Latch->GetRelativeRotation().Pitch;
		}
		Run->bSwing |= FMath::Abs(Run->Idle - Latch->GetRelativeRotation().Pitch) > 1.;
		if (Age >= 27)
		{
			Test->TestTrue(TEXT("Moving latch, empty basket"), Run->bSwing && !Cargo->IsVisible());
			Run->bSwing = false;
			if (!Test->TestTrue(TEXT("Select starting puppet"), Select()))
			{
				return true;
			}
			for (TActorIterator<ARealmDeposit> It(World); It; ++It)
			{
				FVector2D Pixel;
				if (FVector::Dist2D(It->GetActorLocation(), Point) < 1200.
					&& Player->ProjectWorldLocationToScreen(It->GetActorLocation(), Pixel)
					&& Player->CommandAt(Pixel, false, false) == ERealmOrderResult::Accepted)
				{
					Next();
					return false;
				}
			}
			Test->AddError(TEXT("No nearby crystal deposit"));
			return true;
		}
	}
	else if (Run->Phase == 1)
	{
		const double Delta = CastChecked<UStaticMeshComponent>(Feet[0])->GetComponentLocation().Z
			- CastChecked<UStaticMeshComponent>(Feet[1])->GetComponentLocation().Z;
		Run->bLeft |= Delta > 12.;
		Run->bRight |= Delta < -12.;
		Run->bRaised |= !Amount && Progress > 35 && Arm->GetRelativeRotation().Pitch > 65. && Cargo->IsVisible();
		if (Amount == 100 && !Progress)
		{
			Test->TestTrue(TEXT("Alternating stride and lifted arms"), Run->bLeft && Run->bRight && Run->bRaised && Cargo->IsVisible());
			Test->TestTrue(TEXT("Stop with crystals"), Player->Issue(ERealmOrderKind::Stop, FVector::ZeroVector, 0, false)
				== ERealmOrderResult::Accepted);
			Run->Stop = Point;
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 18)
	{
		const int32 Widths[] = {45, 100, 180};
		Test->TestTrue(TEXT("Held load and selectable at each width"), Amount == 100 && Point.Equals(Run->Stop, 1.)
			&& Body->GetRelativeRotation().Pitch < -12. && Cargo->IsVisible() && Select() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			const uint32 Station = Harvest->GetStation(0);
			Test->TestTrue(TEXT("Deliver"), Station && Player->Issue(ERealmOrderKind::Interact,
				Registry->Find(Station)->GetActorLocation(), Station, false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bOpen |= Amount && Progress >= 65 && Basket->GetRelativeRotation().Pitch > 55.
			&& Latch->GetRelativeRotation().Pitch < -50.;
		if (!Amount)
		{
			Test->TestTrue(TEXT("Unlocked and tipped basket before deposit"), Run->bOpen && !Cargo->IsVisible()
				&& Basket->GetRelativeRotation().IsNearlyZero() && Harvest->GetEconomy(0)->GetCollected() == 100);
			Next();
		}
	}
	else if (Run->Phase == 6 && Age >= 16)
	{
		Test->TestTrue(TEXT("Hit puppet"), Combat->ScheduleImpact(1, Run->Id, 90, Step + 1));
		Next();
	}
	else if (Run->Phase == 7)

	{
		Run->bSwing |= FMath::Abs(Basket->GetRelativeRotation().Roll) > 6.;
		if (Age >= 21)
		{
			Test->TestTrue(TEXT("Hit opens joint then settles"), Run->bSwing && Unit->GetHealth() == 250
				&& FMath::Abs(Basket->GetRelativeRotation().Roll) < 1.);
			Test->TestTrue(TEXT("Finish puppet"), Combat->ScheduleImpact(1, Run->Id, 250, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmPuppetView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("TAI")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObservePuppet(this, MakeShared<FPuppetRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

struct FCollectorRun
{
	FArtFrameSample Timing;
	double Start = FPlatformTime::Seconds();
	int64 Last = -1;
	int64 Since = 0;
	int32 Phase = 0;
	uint32 Id = 0;
	FVector Stop = FVector::ZeroVector;
	FString Prefix;
	double DialYaw = 0.;
	bool bRaised = false;
	bool bSwing = false;
	bool bOpen = false;
	bool bFallen = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveCollector, FAutomationTestBase*, Test, TSharedPtr<FCollectorRun>, Run);

bool FObserveCollector::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 70.)
	{
		Test->AddError(FString::Printf(TEXT("Collector timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Combat || !Harvest || Harvest->GetWorkers(0).IsEmpty())
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	if (!Step || Step == Run->Last)
	{
		return false;
	}
	Run->Last = Step;
	if (!Run->Id)
	{
		Run->Id = Harvest->GetWorkers(0)[0];
		FParse::Value(FCommandLine::Get(), TEXT("RealmCollectorFrames="), Run->Prefix);
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Camera->FocusGround(Registry->Find(Run->Id)->GetActorLocation());
		Run->Timing.Start();
		Run->Since = Step;
		return false;
	}
	const int64 Age = Step - Run->Since;
	auto* Unit = Cast<ARealmUnit>(Registry->Find(Run->Id));
	auto Next = [&]()
	{
		Test->AddInfo(FString::Printf(TEXT("Collector phase %d step %lld"), Run->Phase, Step));
		++Run->Phase;
		Run->Since = Step;
	};
	if (!Run->Prefix.IsEmpty() && (Run->Phase || Age > 5))
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d-%06lld.png"), *Run->Prefix, Run->Phase, Step), false, false);
	}
	if (Run->Phase == 8)
	{
		Test->TestTrue(TEXT("Defeat clears collector and selection"), !Unit && !Player->GetSelectedIds().Contains(Run->Id));
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("CollectorRemnant")))
			{
				continue;
			}
			++Count;
			const auto Pieces = It->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("CollectorArc"));
			int32 Fallen = 0;
			for (auto* Part : Pieces)
			{
				auto* Arc = CastChecked<UStaticMeshComponent>(Part);
				const auto P = Arc->GetRelativeLocation();
				Fallen += P.Size2D() >= 60. && P.Z < 26. && Arc->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
			}
			Run->bFallen |= Fallen == 6 && !It->GetActorEnableCollision();
		}
		if (Age >= 44)
		{
			Test->TestTrue(TEXT("Six pieces fall then clear"), Run->bFallen && !Count);
			Camera->SetActorTickEnabled(true);
			Run->Timing.Report(Test, TEXT("ARC_U01"));
			Next();
			return true;
		}
		return false;
	}
	if (!Test->TestNotNull(TEXT("Live collector"), Unit))
	{
		return true;
	}
	const FVector Point = Unit->GetActorLocation();
	Camera->FocusGround(Point);
	const int32 Amount = Harvest->Cargo(Run->Id);
	const int32 Progress = Harvest->HaulProgress(Run->Id);
	auto Part = [Unit](FName Tag)
	{
		const auto Parts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Parts[0]);
	};
	const auto* Arc = Part(TEXT("CollectorArc"));
	const auto* Case = Part(TEXT("CollectorCase"));
	const auto* Dial = Part(TEXT("CollectorDial"));
	const auto* Cargo = Part(TEXT("CollectorCargo"));
	if (!Test->TestTrue(TEXT("Collector components"), Arc && Case && Dial && Cargo))
	{
		return true;
	}
	auto Select = [&]()
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Point, Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		return Player->GetSelectedIds().Contains(Run->Id);
	};
	if (!Run->Phase)
	{
		if (Age < 7)
		{
			Run->DialYaw = Dial->GetRelativeRotation().Yaw;
		}
		if (Age >= 21)
		{
			Test->TestTrue(TEXT("Dial orbits empty case"), !Cargo->IsVisible()
				&& FMath::Abs(FMath::FindDeltaAngleDegrees(Run->DialYaw, Dial->GetRelativeRotation().Yaw)) > 15.);
			if (!Test->TestTrue(TEXT("Select starting collector"), Select()))
			{
				return true;
			}
			for (TActorIterator<ARealmDeposit> It(World); It; ++It)
			{
				FVector2D Pixel;
				if (FVector::Dist2D(It->GetActorLocation(), Point) < 1200.
					&& Player->ProjectWorldLocationToScreen(It->GetActorLocation(), Pixel)
					&& Player->CommandAt(Pixel, false, false) == ERealmOrderResult::Accepted)
				{
					Next();
					return false;
				}
			}
			Test->AddError(TEXT("No nearby crystal deposit"));
			return true;
		}
	}
	else if (Run->Phase == 1)
	{
		Run->bRaised |= !Amount && Progress > 35 && Arc->GetRelativeLocation().Z > 170. && Cargo->IsVisible();
		if (Amount == 100 && !Progress)
		{
			Test->TestTrue(TEXT("Ring lifts before filling"), Run->bRaised && Cargo->IsVisible());
			Test->TestTrue(TEXT("Stop with crystals"), Player->Issue(ERealmOrderKind::Stop, FVector::ZeroVector, 0, false)
				== ERealmOrderResult::Accepted);
			Run->Stop = Point;
			Next();
		}
	}
	else if (Run->Phase >= 2 && Run->Phase <= 4 && Age >= 18)
	{
		const int32 Widths[] = {45, 100, 180};
		Test->TestTrue(TEXT("Held load and selectable at each width"), Amount == 100 && Point.Equals(Run->Stop, 1.)
			&& Cargo->IsVisible() && Select() && FMath::IsNearlyEqual(Camera->GetViewExtent().Y, Widths[Run->Phase - 2] * 50., .1));
		Camera->SetViewWidth(Widths[(Run->Phase - 1) % 3]);
		if (Run->Phase == 4)
		{
			const uint32 Station = Harvest->GetStation(0);
			Test->TestTrue(TEXT("Deliver"), Station && Player->Issue(ERealmOrderKind::Interact,
				Registry->Find(Station)->GetActorLocation(), Station, false) == ERealmOrderResult::Accepted);
		}
		Next();
	}
	else if (Run->Phase == 5)
	{
		Run->bOpen |= Amount && Progress >= 80 && Case->GetRelativeLocation().Size2D() > 28.;
		if (!Amount)
		{
			Test->TestTrue(TEXT("Three leaves opened before deposit"), Run->bOpen && !Cargo->IsVisible()
				&& Case->GetRelativeLocation().Size2D() < .1 && Harvest->GetEconomy(0)->GetCollected() == 100);
			Next();
		}
	}
	else if (Run->Phase == 6 && Age >= 16)
	{
		Test->TestTrue(TEXT("Hit collector"), Combat->ScheduleImpact(1, Run->Id, 90, Step + 1));
		Next();
	}
	else if (Run->Phase == 7)
	{
		Run->bSwing |= FMath::Abs(Arc->GetUpVector().Y) > .06;
		if (Age >= 22)
		{
			Test->AddInfo(FString::Printf(TEXT("Collector hp %d swing %d"), Unit->GetHealth(), Run->bSwing));
			Test->TestTrue(TEXT("Ring reacts and levels"), Run->bSwing && Unit->GetHealth() == 250
				&& Arc->GetUpVector().Equals(FVector::UpVector, .01));
			Test->TestTrue(TEXT("Break collector"), Combat->ScheduleImpact(1, Run->Id, 250, Step + 1));
			Next();
		}
	}
	return false;
}

bool FRealmCollectorView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("ARC")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveCollector(this, MakeShared<FCollectorRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

struct FHaulerRun
{
	FArtFrameSample Timing;
	uint32 Worker = 0;
	int32 Phase = 0;
	int64 StopStep = 0;
	int64 LastFrame = -1;
	FVector StopPoint = FVector::ZeroVector;
	FQuat StopWheel = FQuat::Identity;
	double MinPitch = 90.;
	double MaxGap = 0.;
	int32 Samples = 0;
	bool bCrossing = true;
	double Start = FPlatformTime::Seconds();
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FObserveHauler, FAutomationTestBase*, Test, TSharedPtr<FHaulerRun>, Run);

bool FObserveHauler::Update()
{
	auto* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = World ? Cast<ARealmPlayerController>(World->GetFirstPlayerController()) : nullptr;
	auto* Camera = Player ? Cast<ARealmCameraPawn>(Player->GetPawn()) : nullptr;
	auto* Mode = World ? World->GetAuthGameMode() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	if (FPlatformTime::Seconds() - Run->Start > 90.)
	{
		Test->AddError(FString::Printf(TEXT("Hauler timed out in phase %d"), Run->Phase));
		return true;
	}
	if (!Camera || !Harvest || Harvest->GetWorkers(0).IsEmpty())
	{
		return false;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto Shot = [](const TCHAR* Suffix)
	{
		FString Prefix;
		if (FParse::Value(FCommandLine::Get(), TEXT("RealmHaulerShot="), Prefix))
		{
			FScreenshotRequest::RequestScreenshot(Prefix + Suffix + TEXT(".png"), false, false);
		}
	};
	if (!Run->Worker)
	{
		const auto Workers = Harvest->GetWorkers(0);
		if (!Test->TestTrue(TEXT("Two starting haulers"), Workers.Num() >= 2))
		{
			return true;
		}
		Run->Worker = Workers[Run->bCrossing ? 1 : 0];
		if (Run->bCrossing)
		{
			Registry->Find(Run->Worker)->SetActorLocation(FVector(170,-3400,0));
		}
		Camera->SetActorTickEnabled(false);
		Camera->SetViewWidth(45);
		Run->Timing.Start();
		Camera->FocusGround(Registry->Find(Run->Worker)->GetActorLocation());
		return false;
	}
	auto* Unit = Registry->Find(Run->Worker);
	if (!Test->TestNotNull(TEXT("Live worker"), Unit))
	{
		return true;
	}
	const int64 Step = World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep();
	const FVector Point = Unit->GetActorLocation();
	if (Run->Phase == 0)
	{
		FVector2D Pixel;
		if (!Player->ProjectWorldLocationToScreen(Unit->GetActorLocation(), Pixel))
		{
			return false;
		}
		Player->SelectScreen(Pixel, Pixel, false, false);
		if (!Test->TestTrue(TEXT("Click actual hauler"), Player->GetSelectedIds().Contains(Run->Worker)))
		{
			return true;
		}
		if (Run->bCrossing)
		{
			Run->Phase = 1;
			return !Test->TestTrue(TEXT("Order empty crossing"),
				Player->Issue(ERealmOrderKind::Move, FVector(170,3400,0), 0, false, 0) == ERealmOrderResult::Accepted);
		}
		for (TActorIterator<ARealmDeposit> It(World); It; ++It)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Unit->GetActorLocation()) < 1200.)
			{
				if (Player->ProjectWorldLocationToScreen(It->GetActorLocation(), Pixel)
					&& Player->CommandAt(Pixel, false, false) == ERealmOrderResult::Accepted)
				{
					Run->Phase = 1;
					return false;
				}
			}
		}
		Test->AddError(TEXT("No nearby deposit order"));
		return true;
	}
	const int32 Load = Harvest->Cargo(Run->Worker);
	const int32 Progress = Harvest->HaulProgress(Run->Worker);
	if (Step == Run->LastFrame)
	{
		return false;
	}
	Run->LastFrame = Step;
	FString Frames;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmHaulerFrames="), Frames))
	{
		const FString Name = FString::Printf(TEXT("%s%s-%06lld.png"), *Frames, Run->bCrossing ? TEXT("bridge") : TEXT("haul"), Step);
		FScreenshotRequest::RequestScreenshot(Name, false, false);
	}
	if (Run->bCrossing)
	{
		Camera->FocusGround(Point);
		if (!Test->TestTrue(TEXT("Empty on route"), !Load && FMath::Abs(Point.Z - FRealmRoadGraph::SurfaceZ(Point.Y)) < 1.))
		{
			return true;
		}
		const auto Wheels = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("HaulerWheel"));
		if (!Test->TestEqual(TEXT("Six wheels on crossing"), Wheels.Num(), 6))
		{
			return true;
		}
		for (const auto* Wheel : Wheels)
		{
			const FVector P = CastChecked<UStaticMeshComponent>(Wheel)->GetComponentLocation();
			Run->MaxGap = FMath::Max(Run->MaxGap, HaulerContactError(P));
			++Run->Samples;
		}
		if (Point.Y > 3350.)
		{
			Test->AddInfo(FString::Printf(TEXT("Hauler crossing samples %d gap %.4f cm"), Run->Samples, Run->MaxGap));
			Test->TestTrue(TEXT("Tyres on both ramps and deck"), Run->Samples >= 300 && Run->MaxGap < .1);
			Run->bCrossing = false;
			Run->Worker = 0;
			Run->Phase = 0;
		}
		return false;
	}
	if (Run->Phase == 1 && !Load && Progress >= 30)
	{
		Shot(TEXT("empty"));
		Run->Phase = 2;
	}
	else if (Run->Phase == 2 && Load == 100)
	{
		Shot(TEXT("full"));
		Test->AddInfo(FString::Printf(TEXT("Hauler full step %lld"), Step));
		Run->StopPoint = Point;
		Run->Phase = 3;
	}
	else if (Run->Phase == 3 && FVector::Dist2D(Point, Run->StopPoint) > 300.)
	{
		Run->StopPoint = Point;
		Run->StopStep = Step;
		Test->AddInfo(FString::Printf(TEXT("Hauler brake step %lld"), Step));
		Run->Phase = 4;
		return !Test->TestTrue(TEXT("Stop during return trip"),
			Player->Issue(ERealmOrderKind::Stop, FVector::ZeroVector, 0, false) == ERealmOrderResult::Accepted);
	}
	else if (Run->Phase == 4)
	{
		auto Part = [Unit](FName Tag)
		{
			const auto Matches = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			return Matches.IsEmpty() ? nullptr : Cast<UStaticMeshComponent>(Matches.Last());
		};
		const auto* Body = Part(TEXT("HaulerChassis"));
		const auto* Wheel = Part(TEXT("HaulerWheel"));
		const auto* Cargo = Part(TEXT("HaulerCargo"));
		if (!Test->TestTrue(TEXT("Stopped with full cargo"), Body && Wheel && Cargo && Cargo->IsVisible()
			&& Load == 100 && Point.Equals(Run->StopPoint, .1) && !Harvest->GetEconomy(0)->GetCollected()))
		{
			return true;
		}
		const double Pitch = Body->GetRelativeRotation().Pitch;
		if (Run->MinPitch == 90.)
		{
			Run->StopWheel = Wheel->GetRelativeRotation().Quaternion();
		}
		Run->MinPitch = FMath::Min(Run->MinPitch, Pitch);
		Test->TestTrue(TEXT("Wheel stays still"), Run->StopWheel.Equals(Wheel->GetRelativeRotation().Quaternion(), .001));
		if (Step - Run->StopStep >= 20)
		{
			Test->AddInfo(FString::Printf(TEXT("Hauler stop load %d pitch %.3f settled %.3f"), Load, Run->MinPitch, Pitch));
			Test->TestTrue(TEXT("Loaded suspension rebounds"), Run->MinPitch < .9 && FMath::IsNearlyEqual(Pitch, 1.3, .02));
			Run->Phase = 5;
			const uint32 Station = Harvest->GetStation(0);
			return !Test->TestTrue(TEXT("Resume delivery"), Station && Player->Issue(ERealmOrderKind::Interact,
				Registry->Find(Station)->GetActorLocation(), Station, false) == ERealmOrderResult::Accepted);
		}
	}
	else if (Run->Phase == 5 && Load && Progress >= 80)
	{
		Shot(TEXT("tip"));
		Test->AddInfo(FString::Printf(TEXT("Hauler tip step %lld"), Step));
		Run->Phase = 6;
	}
	else if (Run->Phase == 6 && !Load)
	{
		Test->TestEqual(TEXT("One credited load"), Harvest->GetEconomy(0)->GetCollected(), int64(100));
		Shot(TEXT("delivered"));
		Run->Timing.Report(Test, TEXT("FED_U01"));
		return true;
	}
	return false;
}

bool FRealmHaulerView::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Boot")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FStartBattleView(this, FName(TEXT("FED")), 2));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveHauler(this, MakeShared<FHaulerRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	FinishRealmArtSession(this);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSampleViewTest, "GardenOfRealms.Art.SampleViewport",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRealmStudio, FAutomationTestBase*, Test, int32, Width);

bool FRealmStudio::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = CastChecked<ARealmPlayerController>(World->GetFirstPlayerController());
	auto* Camera = CastChecked<ARealmCameraPawn>(Player->GetPawn());
	Camera->SetActorTickEnabled(false);
	Camera->SetViewWidth(Width);
	Camera->FocusGround(FVector(280,0,0));
	if (Width != 45)
	{
		return true;
	}
	for (TActorIterator<ARealmEntity> It(World); It; ++It)
	{
		It->SetVisibleTo(0, false);
		It->SetActorHiddenInGame(true);
	}
	// Remove the range dressing from the test world only. Keep its daylight and player camera.
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		It->SetActorHiddenInGame(true);
	}
	auto* Ground = World->SpawnActor<AStaticMeshActor>(FVector(0,0,-40.), FRotator::ZeroRotator);
	auto* Floor = Ground->GetStaticMeshComponent();
	Floor->SetMobility(EComponentMobility::Movable);
	Floor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Floor->SetWorldScale3D(FVector(240,240,1));
	Floor->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/RealmPalette/MI_Realm_track.MI_Realm_track")));
	Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	auto Place = [&](const TCHAR* Folder, const TCHAR* Key, double X, double Y, double Yaw)
	{
		const FString Path = FString::Printf(TEXT("/Game/%s/%s.%s"), Folder, Key, Key);
		auto* Asset = LoadObject<UObject>(nullptr, *Path);
		if (!Test->TestNotNull(*Path, Asset))
		{
			return;
		}
		const FString Name(Key);
		const auto Type = Name.Contains(TEXT("_U")) ? ARealmUnit::StaticClass() : ARealmBuilding::StaticClass();
		auto* Entity = World->SpawnActor<ARealmEntity>(Type, FVector(X,Y,10.), FRotator(0,Yaw,0));
		Entity->Initialize(0, FName(*Name.Left(7)));
		UMeshComponent* Mesh;
		if (auto* Rig = Cast<USkeletalMesh>(Asset))
		{
			auto* Skin = NewObject<USkeletalMeshComponent>(Entity);
			Skin->SetSkeletalMeshAsset(Rig);
			Mesh = Skin;
		}
		else
		{
			auto* Shape = NewObject<UStaticMeshComponent>(Entity);
			Shape->SetStaticMesh(CastChecked<UStaticMesh>(Asset));
			Mesh = Shape;
		}
		Mesh->SetupAttachment(Entity->GetRootComponent());
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->RegisterComponent();
	};
	Place(TEXT("Civilizations/Federation"), TEXT("FED_U01_Mesh"), -610,-1830, 145);
	Place(TEXT("Civilizations/Federation"), TEXT("FED_B07_Mesh"), -620,-1020, 177);
	Place(TEXT("Civilizations/Emerald"), TEXT("EMR_U09_Mesh"), 450,-1550, 154);
	Place(TEXT("Civilizations/Emerald"), TEXT("EMR_B01_Mesh"), 340,-60, 165);
	Place(TEXT("Environment/Bay"), TEXT("BAY_BridgeSpan"), 0,1400,0);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRealmSampleCapture, FAutomationTestBase*, Test, int32, Width);

bool FRealmSampleCapture::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	auto* Player = CastChecked<ARealmPlayerController>(World->GetFirstPlayerController());
	const auto* Camera = CastChecked<ARealmCameraPawn>(Player->GetPawn());
	Test->TestTrue(TEXT("Studio camera remains centered"), Camera->GetActorLocation().Equals(FVector(280,0,0), 1.));
	if (Width == 0)
	{
		// The crown projects across the worker. Selection uses the unit's proxy, not the foliage.
		auto* Worker = World->SpawnActor<ARealmUnit>(FVector(1130,-60,10), FRotator::ZeroRotator);
		const uint32 Id = Worker->Initialize(0, TEXT("EMR_U01"));
		FVector2D Pixel;
		int32 W, H;
		Player->GetViewportSize(W, H);
		Test->TestTrue(TEXT("Visible projection"), Player->ProjectWorldLocationToScreen(Worker->GetActorLocation(), Pixel)
			&& FBox2D(FVector2D(0,0), FVector2D(W,H)).IsInside(Pixel));
		Player->SelectScreen(Pixel, Pixel, false, false);
		Test->TestTrue(TEXT("Worker behind canopy"), Player->GetSelectedIds().Contains(Id));
		UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/L_Boot"));
		return true;
	}
	FString Prefix;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmSampleShot="), Prefix))
	{
		FScreenshotRequest::RequestScreenshot(Prefix + FString::FromInt(Width) + TEXT(".png"), false, false);
	}
	return true;
}

bool FRealmSampleViewTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Maps/L_Practice")))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
	for (int32 Width : {45,100,180})
	{
		ADD_LATENT_AUTOMATION_COMMAND(FRealmStudio(this, Width));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.25f));
		ADD_LATENT_AUTOMATION_COMMAND(FRealmSampleCapture(this, Width));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FRealmSampleCapture(this, 0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSpecifiedMapToLoadCommand(TEXT("L_Boot")));
	FinishRealmArtSession(this);
	return true;
}

#endif
