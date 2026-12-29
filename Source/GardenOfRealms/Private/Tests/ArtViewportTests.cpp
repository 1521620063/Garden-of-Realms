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
#include "Tests/AutomationCommon.h"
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
	if (FPlatformTime::Seconds() - Run->Start > 40.)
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
		Run->Worker = Harvest->GetWorkers(0)[0];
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
	if (Run->Phase == 1 && !Load && Progress >= 30)
	{
		Shot(TEXT("empty"));
		Run->Phase = 2;
	}
	else if (Run->Phase == 2 && Load == 100)
	{
		Shot(TEXT("full"));
		Run->Phase = 3;
	}
	else if (Run->Phase == 3 && Load && Progress >= 80)
	{
		Shot(TEXT("tip"));
		Run->Phase = 4;
	}
	else if (Run->Phase == 4 && !Load)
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
