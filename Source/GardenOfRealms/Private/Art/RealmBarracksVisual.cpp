#include "Art/RealmBarracksVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"

URealmBarracksVisual::URealmBarracksVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmBarracksVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmBarracksVisual>() || Assemble(Site, Color));
}

URealmBarracksVisual* URealmBarracksVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Name : {TEXT("Base"), TEXT("Roof"), TEXT("DoorL"), TEXT("DoorR"),
		TEXT("WallL"), TEXT("WallR"), TEXT("Target"), TEXT("Lamp")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Barracks/FED_B03_%s.FED_B03_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmBarracksVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name, FVector Pivot, USceneComponent* Parent = nullptr)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent ? Parent : Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation(Pivot);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Barracks")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), FVector::ZeroVector);
	Rig->Roof = Piece(TEXT("Roof"), {0.,-197.,292.});
	Rig->Target = Piece(TEXT("Target"), {265.,226.,173.});
	Rig->Walls.Add(Piece(TEXT("WallL"), {-342.,0.,24.}));
	Rig->Walls.Add(Piece(TEXT("WallR"), {342.,0.,24.}));
	Rig->Doors.Add(Piece(TEXT("DoorL"), {-79.,221.,24.}));
	Rig->Doors.Add(Piece(TEXT("DoorR"), {79.,221.,24.}));
	for (int32 I = 0; I < 4; ++I)
	{
		Rig->Lamps.Add(Piece(TEXT("Lamp"), {-114. + 76. * I,388.,54.}, Rig->Roof));
	}
	// Hidden enemy sites can skip their first tick. Start the drill in its idle pose.
	Rig->Target->SetRelativeLocation({265.,226.,93.});
	return Rig;
}

void URealmBarracksVisual::Animate(double Seconds, int32 Health, const FRealmProductionJob* Job)
{
	Clock += Seconds;
	const int32 Left = Job ? Job->Duration - Job->Steps : 100;
	const double Rise = FMath::SmoothStep(.4,1.28,Clock);
	const double Damage = Health < 400 ? 34. : Health < 800 ? 14. : 0.;
	Roof->SetRelativeLocation({0.,-197.,48. + 244. * Rise});
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Fold = (1. - FMath::SmoothStep(0.,.62,Clock)) * 85. + Damage * (I ? .55 : 1.);
		Walls[I]->SetRelativeRotation(FRotator(Side * Fold,0.,0.));
		const int32 Start = 36 - I * 13;
		Open[I] = Left <= Start ? FMath::SmoothStep(0.,15.,double(Start - Left)) : FMath::Max(0.,Open[I] - Seconds * 2.);
		Doors[I]->SetRelativeLocation({Side * (79. + Open[I] * 152.),221.,24.});
	}
	const double Lift = Job ? FMath::Square(FMath::Sin(Job->Steps * UE_DOUBLE_PI / 35.)) : 0.;
	Target->SetRelativeLocation({265.,226.,93. + 143. * Lift});
	for (int32 I = 0; I < Lamps.Num(); ++I)
	{
		Lamps[I]->SetVisibility(Rise > .8 && (FMath::FloorToInt(Clock * 3.) % 4 == I || Left <= 10));
	}
}

void URealmBarracksVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		const double T = FMath::SmoothStep(0.,1.2,Fall);
		for (int32 I = 0; I < 2; ++I)
		{
			const double Side = I ? 1. : -1.;
			Walls[I]->SetRelativeRotation(FRotator(Side * T * 87.,0.,0.));
			Doors[I]->SetRelativeRotation(FRotator(0.,0.,T * 74.));
		}
		Roof->SetRelativeLocationAndRotation({0.,-197.,292. - T * 152.}, FRotator(0.,0.,T * 53.));
		Target->SetRelativeLocation({265.,226.,93. - 118. * T});
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.97,1.54,Fall)));
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const bool bOwner = Site->GetOwnerSeat() == Player->GetSeatId();
	const uint32 Id = Site->GetEntityId();
	int32 Health = Site->GetHealth();
	const FRealmProductionJob* Job = nullptr;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		if (Lines && !Lines->GetJobs(Id).IsEmpty())
		{
			Job = &Lines->GetJobs(Id)[0];
		}
	}
	else
	{
		const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			return;
		}
		Health = Row->Health;
		Job = bOwner && !Row->Jobs.IsEmpty() ? &Row->Jobs[0] : nullptr;
	}
	Animate(Seconds, Health, Job);
}

void URealmBarracksVisual::Wreck()
{
	auto* Site = Cast<ARealmBuilding>(GetOwner());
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
	auto* Dark = Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite")));
	auto* Rig = Assemble(Shell, Dark);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Fall = 0.;
	for (auto& Lamp : Rig->Lamps)
	{
		Lamp->SetVisibility(false);
	}
	Shell->Tags.Add(TEXT("BarracksRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
