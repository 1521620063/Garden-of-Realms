#include "Practice/RealmPracticeMode.h"

#include "Buildings/RealmBuilding.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Commands/RealmOrderRouter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Core/RealmCatalogAsset.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Practice/RealmPracticeBar.h"
#include "UI/RealmSelectionHUD.h"
#include "Units/RealmUnit.h"

namespace
{
// Simple, collision-free practice silhouettes. Gameplay identity belongs to the parent.
void Part(ARealmEntity* Entity, UStaticMesh* Shape, UMaterialInterface* Material,
	FVector Offset, FVector Scale)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Entity);
	Mesh->SetupAttachment(Entity->GetRootComponent());
	Mesh->SetStaticMesh(Shape);
	Mesh->SetMaterial(0, Material);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeLocation(Offset);
	Mesh->SetRelativeScale3D(Scale);
	Mesh->RegisterComponent();
}

void PopulateRange(UWorld* World, bool bBridge)
{
	auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	auto* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	auto* Iron = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Iron.MI_Iron"));
	auto* Tile = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Tile.MI_Tile"));
	auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/M_Model.M_Model"));
	if (!ensure(Cube && Cylinder && Cone && Iron && Tile && Base))
	{
		return;
	}
	auto* Blue = UMaterialInstanceDynamic::Create(Base, World);
	auto* Red = UMaterialInstanceDynamic::Create(Base, World);
	Blue->SetVectorParameterValue(TEXT("Tint"), FLinearColor::FromSRGBColor(FColor(87, 185, 255)));
	Red->SetVectorParameterValue(TEXT("Tint"), FLinearColor::FromSRGBColor(FColor(255, 130, 122)));
	for (int32 I = 0; I < (bBridge ? 20 : 21); ++I)
	{
		const bool bEnemy = !bBridge && I >= 19;
		const bool bScout = bBridge ? I % 2 == 1 : I >= 15 && !bEnemy;
		const FVector Point = bBridge ? FVector((I % 5 - 2) * 380., -5500 - (I / 5) * 380., 0.) :
			bEnemy ? FVector(200 * (I - 19), 2200 + (I - 19) * 360, 22) :
			FVector(-630 - 335 * (I / 7), -4140 + 335 * (I % 7), 15);
		ARealmUnit* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		const FName Vehicle = bBridge ? TEXT("FED_U06") : TEXT("FED_U02");
		Unit->Initialize(bEnemy ? 1 : 0, bEnemy ? FName(TEXT("EMR_U03")) : (bScout ? Vehicle : FName(TEXT("FED_U03"))));
		Unit->SetVisibleTo(0, true);
		Part(Unit, bEnemy ? Cube : Cylinder, Iron, {0,0,14}, {1.95,1.95,.28});
		Part(Unit, bEnemy ? Cube : Cylinder, bEnemy ? Red : Blue, {0,0,32}, {1.8,1.8,.19});
		if (bScout)
		{
			Part(Unit, Cube, Iron, {0,0,83}, {1.35,1.96,.74});
			Part(Unit, Cube, Blue, {0,0,142}, {1.12,1.45,.55});
			Part(Unit, Cube, Tile, {0,58,173}, {.8,.28,.18});
			if (bBridge)
			{
				Part(Unit, Cube, Iron, {0,109,143}, {.32,1.8,.32});
				for (int32 Side : {-1, 1})
				{
					Part(Unit, Cube, Iron, {Side * 87.,0,67}, {.37,2.3,.74});
				}
			}
		}
		else
		{
			Part(Unit, Cylinder, bEnemy ? Red : Blue, {0,0,93}, {.99,.99,1.12});
			Part(Unit, bEnemy ? Cone : Cylinder, Tile, {0,0,177}, {.94,.94,.72});
			Part(Unit, Cube, Iron, {42,bEnemy ? -53. : 53.,107}, {.28,1.42,.27});
		}
	}
	if (bBridge)
	{
		return;
	}
	auto* Barracks = World->SpawnActor<ARealmBuilding>(FVector(865,-2630,6), FRotator::ZeroRotator);
	Barracks->Initialize(0, TEXT("FED_B03"));
	Part(Barracks, Cube, Iron, {0,0,45}, {6,8,.9});
	Part(Barracks, Cube, Tile, {0,0,205}, {5.4,7.3,2.8});
	Part(Barracks, Cube, Blue, {0,0,392}, {5.8,7.7,.94});
	Part(Barracks, Cube, Iron, {-274,0,169}, {.25,3.8,2.65});
	for (int32 Side : {-1, 1})
	{
		Part(Barracks, Cube, Tile, {0,Side * 150.,455}, {4.8,.43,.32});
	}
}
}

ARealmPracticeMode::ARealmPracticeMode()
{
	DefaultPawnClass = ARealmCameraPawn::StaticClass();
	PlayerControllerClass = ARealmPlayerController::StaticClass();
	HUDClass = ARealmSelectionHUD::StaticClass();
}

void ARealmPracticeMode::StartPlay()
{
	Super::StartPlay();
	if (auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		Player->AssignSeat(0);
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			UE_LOG(LogTemp, Error, TEXT("Practice catalog unavailable %s"), *FString::Join(Errors, TEXT(", ")));
			ReturnToMenu();
			return;
		}
		const bool bBridge = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_NavTest");
		PopulateRange(GetWorld(), bBridge);
		GetWorld()->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
		GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Configure(Data, bBridge);
		if (auto* Camera = Cast<ARealmCameraPawn>(Player->GetPawn()))
		{
			Camera->SetViewWidth(bBridge ? 160.f : 100.f);
		}
		EnableInput(Player);
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ARealmPracticeMode::ReturnToMenu);
		URealmPracticeBar* Bar = CreateWidget<URealmPracticeBar>(Player);
		Bar->AddToViewport();
		Bar->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
}

void ARealmPracticeMode::ReturnToMenu()
{
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
}
