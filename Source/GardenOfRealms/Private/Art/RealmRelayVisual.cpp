#include "Art/RealmRelayVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmRelayVisual::URealmRelayVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmRelayVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmRelayVisual>() || Assemble(Site, Color));
}

URealmRelayVisual* URealmRelayVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Key : {TEXT("Base"), TEXT("Mast"), TEXT("Head"), TEXT("Calibration"), TEXT("Petal")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Relay/FED_B12_%s.FED_B12_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Key, Mesh);
	}
	auto* Rig = NewObject<URealmRelayVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name, double Z)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation({0.,0.,Z});
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Relay")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), 0.);
	Rig->Mast = Piece(TEXT("Mast"), 212.);
	Rig->Head = Piece(TEXT("Head"), 760.);
	Rig->Calibration = Piece(TEXT("Calibration"), 212.);
	Rig->Calibration->SetCastShadow(false);
	for (int32 I = 0; I < 6; ++I)
	{
		auto* Panel = Piece(TEXT("Petal"), 760.);
		Panel->ComponentTags.Add(*FString::Printf(TEXT("RelayPetal%d"), I));
		Rig->Panels.Add(Panel);
	}
	Rig->Pose(1., 0.);
	return Rig;
}

void URealmRelayVisual::Pose(double Height, double Angle)
{
	const double Hub = 212. + 548. * Height;
	Mast->SetRelativeScale3D({1.,1.,Height});
	Calibration->SetRelativeScale3D({1.,1.,Height});
	Head->SetRelativeLocation({0.,0.,Hub});
	for (int32 I = 0; I < Panels.Num(); ++I)
	{
		const FRotator Hinge(Angle, I * 60., 0.);
		const FVector Origin = FVector(0.,0.,Hub) + FRotator(0., I * 60., 0.).Vector() * 83.;
		Panels[I]->SetRelativeLocationAndRotation(Origin,Hinge);
	}
}

void URealmRelayVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (bReleased)
	{
		return;
	}
	Clock += Seconds;
	if (bFalling)
	{
		Pose(Lift * (1. - .89 * FMath::SmoothStep(.34,1.16,Clock)),
			FMath::Lerp(Fold, 36., FMath::SmoothStep(0.,.65,Clock)));
		SetRelativeLocation({0.,0.,-212. * FMath::SmoothStep(.65,1.36,Clock)});
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.18,1.65,Clock)));
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden())
	{
		return;
	}
	const bool bOwn = Player->GetSeatId() == Site->GetOwnerSeat();
	int32 Health = Site->GetHealth();
	int32 Maximum = Site->GetMaxHealth();
	int32 Remaining = INDEX_NONE;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = Player->GetProduction();
		if (bOwn && Lines && Lines->Civilization.IsValid())
		{
			Remaining = Lines->Civilization->AbilityCooldown(*Site);
		}
	}
	else
	{
		const auto* Row = Player->BattleView().Entities.FindByPredicate([Site](const auto& Item)
		{
			return Item.Id == Site->GetEntityId();
		});
		if (!Row || Row->bRemembered)
		{
			return;
		}
		Health = Row->Health;
		Maximum = Row->MaxHealth;
		if (bOwn)
		{
			Remaining = Row->AbilityCooldown;
		}
	}
	// Only the owner sees final alignment. A scouted relay never advertises readiness.
	if (!bOwn)
	{
		Clock = FMath::Max(Clock,2.2);
	}
	Lift = .12 + .88 * FMath::SmoothStep(0.,1.05,Clock);
	const double Target = Remaining < 0 ? 0. : 1. - FMath::SmoothStep(0.,160.,double(Remaining));
	Focus = FMath::FInterpConstantTo(Focus, Target, Seconds, 1.65);
	const double Aim = FMath::Lerp(3. * FMath::Sin(Clock * 2.4), 22., Focus);
	Fold = FMath::Lerp(36., Aim, FMath::SmoothStep(1.08,2.12,Clock));
	Pose(Lift,Fold);
	Calibration->SetVisibility(Lift > .98 && Health >= Maximum);
}

void URealmRelayVisual::Wreck()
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
	Shell->SetActorLocation(Site->GetActorLocation());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->bFalling = true;
	Rig->Lift = Lift;
	Rig->Fold = Fold;
	Rig->Pose(Lift,Fold);
	Rig->Calibration->SetVisibility(false);
	Shell->Tags.Add(TEXT("RelayRemnant"));
	Shell->SetLifeSpan(1.78f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
