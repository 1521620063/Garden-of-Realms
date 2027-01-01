#include "Art/RealmMigrationCampVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"

URealmMigrationCampVisual::URealmMigrationCampVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmMigrationCampVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmMigrationCampVisual>() || Assemble(Site, Color));
}

URealmMigrationCampVisual* URealmMigrationCampVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Key : {TEXT("Base"), TEXT("Tent"), TEXT("Roof"), TEXT("Mast"), TEXT("Watch"),
		TEXT("Flag"), TEXT("RibbonL"), TEXT("RibbonR"), TEXT("Fire")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/MigrationCamp/EMR_B10_%s.EMR_B10_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Key, Mesh);
	}
	const auto* Ground = Meshes.FindChecked(TEXT("Base"));
	for (const auto* Socket : {TEXT("Roof"), TEXT("Mast"), TEXT("Sensor"), TEXT("Flag"), TEXT("RibbonL"), TEXT("RibbonR"), TEXT("Fire")})
	{
		if (!Ground->FindSocket(Socket))
		{
			return nullptr;
		}
	}
	auto* Rig = NewObject<URealmMigrationCampVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Key, FName Socket)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Key));
		if (!Socket.IsNone())
		{
			Part->SetRelativeLocation(Ground->FindSocket(Socket)->RelativeLocation);
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("MigrationCamp")) + Key)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), NAME_None);
	Rig->Tent = Piece(TEXT("Tent"), NAME_None);
	Rig->Roof = Piece(TEXT("Roof"), TEXT("Roof"));
	Rig->Mast = Piece(TEXT("Mast"), TEXT("Mast"));
	Rig->Watch = Piece(TEXT("Watch"), TEXT("Sensor"));
	Rig->Flag = Piece(TEXT("Flag"), TEXT("Flag"));
	Rig->RibbonL = Piece(TEXT("RibbonL"), TEXT("RibbonL"));
	Rig->RibbonR = Piece(TEXT("RibbonR"), TEXT("RibbonR"));
	Rig->Fire = Piece(TEXT("Fire"), TEXT("Fire"));
	Rig->RoofPivot = Rig->Roof->GetRelativeLocation();
	Rig->WatchPivot = Rig->Watch->GetRelativeLocation();
	Rig->FlagPivot = Rig->Flag->GetRelativeLocation();
	Rig->LeftPivot = Rig->RibbonL->GetRelativeLocation();
	Rig->RightPivot = Rig->RibbonR->GetRelativeLocation();
	Rig->SetSpread(.28);
	return Rig;
}

void URealmMigrationCampVisual::SetSpread(double Scale)
{
	Spread = Scale;
	RibbonL->SetRelativeScale3D({Scale, 1., 1.});
	RibbonR->SetRelativeScale3D({Scale, 1., 1.});
}

void URealmMigrationCampVisual::Pose(double Collapse)
{
	const double Walls = (.13 + .87 * FMath::SmoothStep(0., .63, Age)) * (1. - .67 * Collapse);
	const double Canvas = (.06 + .94 * FMath::SmoothStep(.25, .96, Age)) * (1. - .92 * Collapse);
	Tent->SetRelativeScale3D({1., 1., Walls});
	Roof->SetRelativeLocation(RoofPivot * Walls);
	Roof->SetRelativeScale3D({1., 1., Canvas});

	// Move the lookout and pennant with the spar without stretching either mesh.
	const double Lift = (.05 + .95 * FMath::SmoothStep(.73, 1.82, Age)) * (1. - .91 * Collapse);
	Mast->SetRelativeScale3D({1., 1., Lift});
	const auto Spar = Mast->GetRelativeTransform();
	Watch->SetRelativeLocationAndRotation(Spar.TransformPosition(WatchPivot - Spar.GetLocation()),
		FRotator(0., Age * 57., 0.));
	Watch->SetVisibility(Lift > .65);
	Flag->SetRelativeLocationAndRotation(Spar.TransformPosition(FlagPivot - Spar.GetLocation()),
		FRotator(3. * FMath::Sin(Age * 5.), 76. + 13. * FMath::Sin(Age * 2.4), 0.));
	Flag->SetRelativeScale3D({.05 + .95 * FMath::SmoothStep(1.55, 2.12, Age), 1., 1.});
	Flag->SetVisibility(Age > 1.55 && Lift > .48);
	Fire->SetVisibility(Age > .8 && Fall < 0.);
	Fire->SetRelativeScale3D({1., 1., .94 + .12 * FMath::Sin(Age * 11.) + .07 * FMath::Sin(Age * 17.)});

	const double Slack = FMath::Max(Collapse, Damage);
	auto DressRibbon = [&](UStaticMeshComponent* Ribbon, FVector Pivot, double Side)
	{
		Pivot.Z = (Pivot.Z - 80. * Slack) * Walls;
		const double Droop = 44. * Slack + 5. * FMath::Sin(Age * 5. + Side);
		Ribbon->SetRelativeLocationAndRotation(Pivot, FRotator(-Side * Droop, Side * 46., 0.));
		Ribbon->SetVisibility(Walls > .7);
	};
	DressRibbon(RibbonL, LeftPivot, -1.);
	DressRibbon(RibbonR, RightPivot, 1.);
}

void URealmMigrationCampVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		Pose(FMath::SmoothStep(.1, 1.13, Fall));
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.14, 1.64, Fall)));
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		SetSpread(.28);
		return;
	}
	const uint32 Id = Site->GetEntityId();
	int32 Health = Site->GetHealth();
	int32 Maximum = Site->GetMaxHealth();
	if (GetNetMode() != NM_Standalone)
	{
		const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			SetSpread(.28);
			return;
		}
		Health = Row->Health;
		Maximum = Row->MaxHealth;
	}
	const bool bOwner = Player->GetSeatId() == Site->GetOwnerSeat();
	const bool bSelected = bOwner && Player->GetSelectedIds().Contains(Id);
	Age = FMath::Max(Age + Seconds, bOwner ? 0. : 2.12);
	SetSpread(bOwner ? FMath::FInterpConstantTo(Spread, bSelected ? 1. : .28, Seconds, 2.) : .28);
	Damage = FMath::FInterpConstantTo(Damage, Health < Maximum ? 1. : 0., Seconds, 2.8);
	Pose(0.);
}

void URealmMigrationCampVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Site || Site->IsHidden() || !Player || !Site->IsVisibleTo(Player->GetSeatId()))
	{
		return;
	}
	auto* Shell = GetWorld()->SpawnActor<AActor>();
	if (!Shell)
	{
		return;
	}
	auto* Root = NewObject<USceneComponent>(Shell);
	Shell->SetRootComponent(Root);
	Root->RegisterComponent();
	Shell->SetActorTransform(Site->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("slate"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Age = Age;
	Rig->Damage = Damage;
	Rig->Fall = 0.;
	Rig->Pose(0.);
	Shell->Tags.Add(TEXT("MigrationCampRemnant"));
	Shell->SetLifeSpan(1.7f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
