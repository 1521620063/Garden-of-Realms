#include "Art/RealmAirbaseVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmAirbaseVisual::URealmAirbaseVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmAirbaseVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmAirbaseVisual>() || Assemble(Site, Color));
}

URealmAirbaseVisual* URealmAirbaseVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Name : {TEXT("Base"), TEXT("Deck"), TEXT("RoofL"), TEXT("RoofR"), TEXT("Deflector"), TEXT("Lights")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Airbase/FED_B08_%s.FED_B08_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmAirbaseVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name, FVector Pivot)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation(Pivot);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Airbase")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), FVector::ZeroVector);
	Rig->Deck = Piece(TEXT("Deck"), FVector::ZeroVector);
	Rig->Roofs.Add(Piece(TEXT("RoofL"), {-457.,-208.,260.}));
	Rig->Roofs.Add(Piece(TEXT("RoofR"), {457.,-208.,260.}));
	Rig->Deflector = Piece(TEXT("Deflector"), {0.,-362.,57.});
	Rig->Lights = Piece(TEXT("Lights"), {0.,0.,54.});
	return Rig;
}

bool URealmAirbaseVisual::BeginTakeoff(FVector Exit, FVector& Start)
{
	if (Open < .99 || Raised < .8 || bReleased || Fall >= 0.
		|| !Exit.Equals(GetOwner()->GetActorLocation() + FVector(0.,750.,1200.), 1.))
	{
		return false;
	}
	Start = Deck->GetSocketLocation(TEXT("AirExit"));
	Hold = 1.15;
	return true;
}

void URealmAirbaseVisual::Animate(double Seconds, int32 Health, const FRealmProductionJob* Job)
{
	Clock += Seconds;
	const double Rise = FMath::SmoothStep(.15,1.1,Clock);
	Deck->SetRelativeScale3D({1.,.06 + .94 * Rise,1.});
	Deflector->SetRelativeLocation({0.,-362.,15. + 42. * Rise});
	Lights->SetVisibility(Rise > .96 && Health > 850);
	Lights->SetRelativeLocation({0.,-181. + 472. * FMath::Fmod(Clock * .45,1.),54.});
	Hold = FMath::Max(0., Hold - Seconds);
	// Drive the hangar by paid work so pauses and blocked exits retain their pose.
	const int32 Left = Job ? Job->Duration - Job->Steps : 100;
	if (Hold > 0.)
	{
		Open = Raised = 1.;
	}
	else if (Left <= 42)
	{
		Open = FMath::SmoothStep(0.,24.,42. - Left);
		Raised = FMath::SmoothStep(0.,13.,18. - Left);
	}
	else
	{
		Raised = FMath::Max(0.,Raised - 3. * Seconds);
		Open = FMath::Max(0.,Open - 1.6 * Seconds);
	}
	for (auto& Roof : Roofs)
	{
		Roof->SetRelativeScale3D({1. - .975 * Open,1.,1.});
	}
	Deflector->SetRelativeRotation(FRotator(0.,0.,74. * Raised));
}

void URealmAirbaseVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		const double T = FMath::SmoothStep(0.,.82,Fall);
		Deflector->SetRelativeRotation(FRotator(0.,0.,74. * Raised * (1. - T)));
		Deflector->SetRelativeLocation({0.,-362.,57. - 47. * T});
		for (auto& Roof : Roofs)
		{
			Roof->SetRelativeLocation(Roof->GetRelativeLocation() * FVector(1.,1.,0.) + FVector(0.,0.,260. - 164. * T));
		}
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
	if (!bOwner)
	{
		Clock = FMath::Max(Clock, 1.1);
	}
	Animate(Seconds, Health, Job);
}

void URealmAirbaseVisual::Wreck()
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
	Rig->Lights->SetVisibility(false);
	Rig->Raised = Raised;
	Rig->Deflector->SetRelativeRotation(Deflector->GetRelativeRotation());
	for (int32 I = 0; I < Roofs.Num(); ++I)
	{
		Rig->Roofs[I]->SetRelativeScale3D(Roofs[I]->GetRelativeScale3D());
	}
	Shell->Tags.Add(TEXT("AirbaseRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
