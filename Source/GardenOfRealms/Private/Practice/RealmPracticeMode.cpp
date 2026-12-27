#include "Practice/RealmPracticeMode.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmGameState.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "UI/RealmBuildPreview.h"
#include "UI/RealmProductionBar.h"
#include "UObject/ConstructorHelpers.h"
#include "Camera/RealmCameraPawn.h"
#include "Commands/RealmPlayerController.h"
#include "Commands/RealmOrderRouter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmPlayerState.h"
#include "Economy/RealmHarvestComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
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

void PopulateCombatRange(UWorld* World, URealmHarvestComponent* Harvest)
{
	auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	auto* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	auto* Iron = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Iron.MI_Iron"));
	auto* Tile = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Tile.MI_Tile"));
	auto* Gold = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Gold.MI_Gold"));
	auto* Aqua = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Aqua.MI_Aqua"));
	auto* Clay = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Clay.MI_Clay"));
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	for (uint8 Index = 0; Index < 2; ++Index)
	{
		FRealmSeat Seat;
		Seat.SeatId = Index;
		Seat.CivilizationId = Index ? TEXT("EMR") : TEXT("FED");
		Seat.ControllerKind = Index ? ERealmControllerKind::AI : ERealmControllerKind::Human;
		if (!Harvest->OpenSeat(Seat, FVector(0., Index ? 2000. : -3300., 0.)))
		{
			return;
		}
		auto* Tint = Index ? Clay : Aqua;
		for (uint32 Id : Registry->VisibleIds(Index))
		{
			auto* Entity = Registry->Find(Id);
			if (Entity->GetOwnerSeat() != Index)
			{
				continue;
			}
			if (Entity->IsA<ARealmBuilding>())
			{
				const bool bCore = Id == Harvest->GetCore(Index);
				const double Side = bCore ? 11. : 7.;
				Part(Entity, Index ? Cylinder : Cube, Iron, {0,0,70}, {Side,Side,1.4});
				Part(Entity, Index ? Cylinder : Cube, Tile, {0,0,200}, {Side-.55,Side-.55,1.2});
				Part(Entity, Index ? Cylinder : Cube, Tint, {0,0,285}, {Side,Side,.58});
				if (bCore)
				{
					Part(Entity, Cylinder, Iron, {0,0,448}, {4.,4.,2.7});
					Part(Entity, Cone, Gold, {0,0,685}, {Index ? 8. : 4.,Index ? 8. : 4.,2.1});
				}
				continue;
			}
			const bool bWorker = URealmHarvestComponent::CanHarvest(Entity->GetDefinitionId());
			Part(Entity, Cube, Iron, {0,0,51}, {2.3,2.65,1.02});
			Part(Entity, Cube, Tint, {0,0,124}, {2.18,2.54,.52});
			Part(Entity, Cylinder, bWorker ? Gold : Tile, {0,0,175}, {1.42,1.42,.5});
			if (!bWorker)
			{
				Part(Entity, Cone, Tint, {0,0,253}, {1.14,1.14,1.05});
			}
		}
	}
	for (int32 I = 0; I < 4; ++I)
	{
		auto* Gun = World->SpawnActor<ARealmUnit>(FVector((I - 1.5) * 520., -950., 0.), FRotator::ZeroRotator);
		Gun->Initialize(0, TEXT("FED_U08"));
		Part(Gun, Cube, Iron, {0,0,59}, {2.7,3.18,1.18});
		Part(Gun, Cube, Aqua, {0,0,130}, {2.55,2.84,.4});
		Part(Gun, Cylinder, Tile, {0,0,183}, {1.97,1.97,.76});
		Part(Gun, Cube, Iron, {0,130,193}, {.49,2.77,.44});
	}
}

void PopulateRange(UWorld* World, bool bBridge, URealmHarvestComponent* Quarry, URealmFogOfWarSubsystem* Recon)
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
	if (Recon)
	{
		auto* Scout = World->SpawnActor<ARealmUnit>(FVector(0,-3400,0), FRotator::ZeroRotator);
		Scout->Initialize(0, TEXT("FED_U02"));
		Part(Scout, Cube, Iron, {0,0,68}, {2.25,2.68,1.36});
		Part(Scout, Cube, Blue, {0,0,151}, {2.15,2.5,.48});
		Part(Scout, Cylinder, Tile, {0,0,199}, {1.42,1.42,.48});
		for (int32 I = 0; I < 2; ++I)
		{
			auto* Opponent = World->SpawnActor<ARealmUnit>(FVector(I == 0 ? -450. : 0., I == 0 ? 0. : 800., 0.), FRotator::ZeroRotator);
			Opponent->Initialize(1, I == 0 ? TEXT("EMR_U03") : TEXT("EMR_U12"));
			Recon->SetConcealed(Opponent->GetEntityId(), I == 1);
			Part(Opponent, Cube, Iron, {0,0,36}, {2.,2.,.72});
			Part(Opponent, Cylinder, Red, {0,0,109}, {1.74,1.74,1.24});
			Part(Opponent, Cone, I == 0 ? Tile : Iron, {0,0,221}, {1.9,1.9,1.3});
		}
		auto* Post = World->SpawnActor<ARealmBuilding>(FVector(600,2600,0), FRotator::ZeroRotator);
		Post->Initialize(1, TEXT("EMR_B03"));
		Part(Post, Cube, Iron, {0,0,70}, {7.,7.,1.4});
		Part(Post, Cylinder, Tile, {0,0,237}, {6.,6.,2.4});
		Part(Post, Cone, Red, {0,0,473}, {7.5,7.5,2.6});
		return;
	}
	if (Quarry)
	{
		FRealmSeat Seat;
		Seat.CivilizationId = TEXT("FED");
		Seat.ControllerKind = ERealmControllerKind::Human;
		if (!Quarry->OpenSeat(Seat, FVector(0., -3300., 0.)))
		{
			return;
		}
		Quarry->AddDeposit({0,500,0}, 12000, 0);
		Quarry->AddDeposit({1100,3100,0}, 9000, 0);
		const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		auto* Jade = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Jade.MI_Jade"));
		auto* Gold = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Gold.MI_Gold"));
		auto* Aqua = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Aqua.MI_Aqua"));
		for (uint32 Id : Registry->VisibleIds(0))
		{
			auto* Actor = Registry->Find(Id);
			if (Actor->IsA<ARealmDeposit>())
			{
				Part(Actor, Cylinder, Jade, {0,0,21}, {7,7,.4});
				for (int32 I = -1; I <= 1; ++I)
				{
					const double Height = I == 0 ? 395. : 235.;
					Part(Actor, Cylinder, Aqua, {I * 95.,I * 170.,Height * .5}, {1.95,1.95,Height / 100.});
					Part(Actor, Cone, Tile, {I * 95.,I * 170.,Height + 55.}, {1.95,1.95,1.1});
				}
			}
			else if (Actor->IsA<ARealmBuilding>())
			{
				const bool bCore = Id == Quarry->GetCore(0);
				const double Side = bCore ? 11. : 7.5;
				Part(Actor, Cube, Iron, {0,0,95}, {Side,Side,1.9});
				Part(Actor, Cube, Blue, {0,0,206}, {Side,Side,.45});
				Part(Actor, Cube, Tile, {0,0,292}, {Side - 1.,Side - 1.,1.3});
				Part(Actor, Cylinder, Iron, {0,0,390}, {4,4,.86});
				if (bCore)
				{
					Part(Actor, Cylinder, Gold, {0,0,560}, {2,2,3});
					Part(Actor, Cone, Aqua, {0,0,785}, {2,2,1.5});
				}
				else
				{
					Part(Actor, Cylinder, Jade, {0,0,434}, {3.2,3.2,.2});
					Part(Actor, Cube, Gold, {0,396,34}, {4.3,1.6,.65});
				}
			}
			else
			{
				const bool bCollector = URealmHarvestComponent::CanHarvest(Actor->GetDefinitionId());
				Part(Actor, Cube, Iron, {0,0,55}, {2.28,2.55,1.1});
				Part(Actor, Cube, Blue, {0,0,125}, {2.16,2.48,.55});
				Part(Actor, Cube, bCollector ? Gold : Tile, {0,0,176}, {1.6,1.8,.55});
			}
		}
		return;
	}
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
	static ConstructorHelpers::FClassFinder<URealmBuildPreview> Preview(TEXT("/Game/UI/WBP_BuildPreview"));
	PreviewClass = Preview.Class;
	static ConstructorHelpers::FClassFinder<URealmProductionBar> Bar(TEXT("/Game/UI/WBP_ProductionBar"));
	ProductionClass = Bar.Class;
	Harvest = CreateDefaultSubobject<URealmHarvestComponent>(TEXT("Harvest"));
	Production = CreateDefaultSubobject<URealmProductionComponent>(TEXT("Production"));
	Combat = CreateDefaultSubobject<URealmCombatComponent>(TEXT("Combat"));
	GameStateClass = ARealmGameState::StaticClass();
	Civilization = CreateDefaultSubobject<URealmCivilizationComponent>(TEXT("Civilization"));
	PlayerStateClass = ARealmPlayerState::StaticClass();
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
		const bool bBuild = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_BuildTest");
		const bool bCombat = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_CombatTest");
		const bool bQuarry = bBuild || UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_HarvestTest");
		auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const bool bRecon = UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_ScoutTest");
		if (bRecon || bBuild || bCombat)
		{
			Fog->Configure(Data, 2);
		}
		if (bCombat)
		{
			PopulateCombatRange(GetWorld(), Harvest);
		}
		else
		{
			PopulateRange(GetWorld(), bBridge, bQuarry ? Harvest.Get() : nullptr, bRecon ? Fog : nullptr);
		}
		Fog->Advance();
		GetWorld()->GetSubsystem<URealmOrderRouter>()->Start(2, 26000.);
		GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Configure(Data, bBridge);
		if (auto* Camera = Cast<ARealmCameraPawn>(Player->GetPawn()))
		{
			Camera->SetViewWidth(bBridge ? 160.f : 100.f);
		}
		if (bCombat)
		{
			GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Start(Data, Harvest, 26000.);
			Production->Configure(Data, Harvest);
			Civilization->Configure(Harvest, Production);
			Combat->Configure(Data, Harvest, Production, GetGameState<ARealmGameState>());
			GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->CombatPhase.AddWeakLambda(this, [this](int64 Step)
			{
				Combat->ResolveStep(Step);
				if (GetGameState<ARealmGameState>()->IsFinished())
				{
					if (auto* Local = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController()))
					{
						Local->ShowResult();
					}
				}
			});
		}
		if (bBuild)
		{
			auto* Construction = GetWorld()->GetSubsystem<URealmConstructionSubsystem>();
			Construction->Start(Data, Harvest, 26000.);
			for (int32 Y = -15; Y <= 6; ++Y)
			{
				for (int32 X = -2; X <= 2; ++X)
				{
					Construction->Rules.ProtectRoad({X, Y});
				}
			}
			for (int32 X = -3; X <= 3; ++X)
			{
				Construction->Rules.ProtectExit({X, -7});
			}
			Construction->Rules.OnBuilt.AddWeakLambda(this, [Data](ARealmBuilding* Building)
			{
				const auto& Spec = Data->GetCatalog().GetBuildings().FindChecked(Building->GetDefinitionId());
				auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
				auto* Iron = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Iron.MI_Iron"));
				auto* Tile = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Tile.MI_Tile"));
				auto* Aqua = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Aqua.MI_Aqua"));
				const double X = Spec.Grid.X * 2. - .4;
				const double Y = Spec.Grid.Y * 2. - .4;
				Part(Building, Cube, Iron, {0,0,60}, {X,Y,1.2});
				Part(Building, Cube, Tile, {0,0,193}, {X - .4,Y - .4,1.46});
				Part(Building, Cube, Aqua, {0,0,292}, {X,Y,.52});
				Part(Building, Cube, Iron, {0,0,357}, {X * .5,Y * .5,.78});
			});
			Production->Configure(Data, Harvest);
			Civilization->Configure(Harvest, Production);
			Production->OnProduced.AddWeakLambda(this, [Data](ARealmUnit* Unit)
			{
				auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
				auto* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
				auto* Iron = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Iron.MI_Iron"));
				auto* Tile = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Tile.MI_Tile"));
				auto* Aqua = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Aqua.MI_Aqua"));
				auto* Gold = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Gold.MI_Gold"));
				const auto& Spec = Data->GetCatalog().GetUnits().FindChecked(Unit->GetDefinitionId());
				if (Spec.Armor == TEXT("步兵"))
				{
					Part(Unit, Cylinder, Iron, {0,0,32}, {1.35,1.35,.64});
					Part(Unit, Cylinder, Aqua, {0,0,105}, {1.08,1.08,.9});
					Part(Unit, Cylinder, Tile, {0,0,177}, {.94,.94,.66});
					Part(Unit, Cube, Iron, {42,65,117}, {.28,1.55,.3});
				}
				else
				{
					Part(Unit, Cube, Iron, {0,0,55}, {2.28,2.55,1.1});
					Part(Unit, Cube, Aqua, {0,0,125}, {2.16,2.48,.55});
					Part(Unit, Cube, URealmHarvestComponent::CanHarvest(Spec.Id) ? Gold : Tile, {0,0,176}, {1.6,1.8,.55});
				}
			});
			if (ProductionClass)
			{
				CreateWidget<URealmProductionBar>(Player, ProductionClass)->Open(Data, Production);
			}
			if (PreviewClass)
			{
				CreateWidget<URealmBuildPreview>(Player, PreviewClass)->Open(Data);
			}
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
