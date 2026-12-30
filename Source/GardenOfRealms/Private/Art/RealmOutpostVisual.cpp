#include "Art/RealmOutpostVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmOutpostVisual::URealmOutpostVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmOutpostVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmOutpostVisual>() || Assemble(Site, Color));
}

URealmOutpostVisual* URealmOutpostVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Key : {TEXT("Base"), TEXT("Mast"), TEXT("Sensor"), TEXT("Boundary"),
		TEXT("Foot0"), TEXT("Foot1"), TEXT("Foot2"), TEXT("Foot3")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Outpost/FED_B10_%s.FED_B10_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Key, Mesh);
	}
	auto* Rig = NewObject<URealmOutpostVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("Outpost")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), 0.);
	Rig->Mast = Piece(TEXT("Mast"), 214.);
	Rig->Sensor = Piece(TEXT("Sensor"), 475.);
	Rig->Boundary = Piece(TEXT("Boundary"), 0.);
	Rig->Boundary->SetCastShadow(false);
	Rig->Boundary->SetVisibility(false);
	for (int32 I = 0; I < 4; ++I)
	{
		auto* Foot = Piece(*FString::Printf(TEXT("Foot%d"),I),0.);
		Foot->SetRelativeLocation({I & 1 ? 119. : -119., I & 2 ? 119. : -119., 0.});
		Rig->Feet.Add(Foot);
	}
	return Rig;
}

void URealmOutpostVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (bReleased)
	{
		return;
	}
	Clock += Seconds;
	if (bFalling)
	{
		const double Drop = FMath::SmoothStep(0.,.95,Clock);
		SetRelativeLocation({0.,0.,-192. * Drop});
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.,1.52,Clock)));
		Mast->SetRelativeScale3D({1.,1.,InitialLift * (1. - .94 * Drop)});
		Sensor->SetRelativeLocation(Mast->GetRelativeTransform().TransformPosition(FVector(0.,0.,261.)));
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden())
	{
		Boundary->SetVisibility(false);
		return;
	}
	const uint32 Id = Site->GetEntityId();
	const bool bOwner = Player->GetSeatId() == Site->GetOwnerSeat();
	int32 Health = Site->GetHealth();
	int32 Maximum = Site->GetMaxHealth();
	if (GetNetMode() != NM_Standalone)
	{
		const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			Boundary->SetVisibility(false);
			return;
		}
		Health = Row->Health;
		Maximum = Row->MaxHealth;
	}
	if (!bOwner)
	{
		Clock = FMath::Max(Clock,1.9);
	}
	const double Spread = .28 + .72 * FMath::SmoothStep(0.,.8,Clock);
	for (auto& Foot : Feet)
	{
		Foot->SetRelativeScale3D({Spread,Spread,1.});
	}
	const double Lift = .12 + .88 * FMath::SmoothStep(.86,1.9,Clock);
	Tilt = FMath::FInterpConstantTo(Tilt,Health < Maximum ? 16. : 0.,Seconds,42.);
	const FRotator Lean(0.,0.,Tilt);
	Mast->SetRelativeScale3D({1.,1.,Lift});
	Mast->SetRelativeRotation(Lean);
	Sensor->SetRelativeLocationAndRotation(Mast->GetRelativeLocation() + Lean.RotateVector({0.,0.,261. * Lift}),
		Lean.Quaternion() * FRotator(0.,Clock * 76.,0.).Quaternion());
	Sensor->SetVisibility(Lift > .23);
	Boundary->SetVisibility(bOwner && Player->GetSelectedIds().Contains(Id));
}

void URealmOutpostVisual::Wreck()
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
	Rig->InitialLift = Mast->GetRelativeScale3D().Z;
	Rig->Mast->SetRelativeTransform(Mast->GetRelativeTransform());
	Rig->Sensor->SetRelativeTransform(Sensor->GetRelativeTransform());
	Rig->Sensor->SetVisibility(Sensor->IsVisible());
	for (int32 I = 0; I < Feet.Num(); ++I)
	{
		Rig->Feet[I]->SetRelativeTransform(Feet[I]->GetRelativeTransform());
	}
	Shell->Tags.Add(TEXT("OutpostRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
