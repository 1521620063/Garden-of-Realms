#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "GameFramework/GameModeBase.h"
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
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmRoadGraph.h"
#include "Tests/AutomationCommon.h"
#include "Tests/HaulerContact.h"
#include "Units/RealmUnit.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHaulerView, "GardenOfRealms.Art.HaulerViewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
	| EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FStartHaulerView, FAutomationTestBase*, Test);

bool FStartHaulerView::Update()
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
	Test->TestTrue(TEXT("Launch Federation"), Setup && Setup->SelectBattle(TEXT("BAY"), 2, TEXT("FED"), 0)
		&& Setup->LaunchSelected());
	return true;
}

struct FHaulerRun
{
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
	ADD_LATENT_AUTOMATION_COMMAND(FStartHaulerView(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.85f));
	ADD_LATENT_AUTOMATION_COMMAND(FObserveHauler(this, MakeShared<FHaulerRun>()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.35f));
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
	return true;
}

#endif
