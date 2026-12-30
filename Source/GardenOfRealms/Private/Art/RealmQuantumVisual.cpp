#include "Art/RealmQuantumVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

URealmQuantumVisual::URealmQuantumVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmQuantumVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmQuantumVisual>() || Assemble(Site, Color));
}

URealmQuantumVisual* URealmQuantumVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Name : {TEXT("Base"), TEXT("Front"), TEXT("Rear"), TEXT("RoofL"), TEXT("RoofR"),
		TEXT("WallL"), TEXT("WallR"), TEXT("GateL"), TEXT("GateR"), TEXT("ClampL"), TEXT("ClampR")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Quantum/FED_B11_%s.FED_B11_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmQuantumVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("Quantum")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), FVector::ZeroVector);
	Rig->Frames.Add(Piece(TEXT("Front"), {0.,290.,33.}));
	Rig->Frames.Add(Piece(TEXT("Rear"), {0.,-290.,33.}));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Rig->Walls.Add(Piece(I ? TEXT("WallR") : TEXT("WallL"), {402. * Side,0.,33.}));
		Rig->Clamps.Add(Piece(I ? TEXT("ClampR") : TEXT("ClampL"), {320. * Side,0.,281.}));
		Rig->Gates.Add(Piece(I ? TEXT("GateR") : TEXT("GateL"), {296. * Side,426.,28.}));
		Rig->Roofs.Add(Piece(I ? TEXT("RoofR") : TEXT("RoofL"), {301. * Side,0.,522.}));
	}
	return Rig;
}

void URealmQuantumVisual::Launch(ARealmEntity* Unit, USceneComponent* Body)
{
	if (!Body || !Unit || !Unit->GetRootComponent() || Body->GetAttachParent() != Unit->GetRootComponent())
	{
		return;
	}
	const bool bAir = Unit->GetDefinitionId() == TEXT("FED_U15");
	for (TActorIterator<ARealmBuilding> It(Unit->GetWorld()); It; ++It)
	{
		if (It->GetOwnerSeat() != Unit->GetOwnerSeat() || It->GetDefinitionId() != TEXT("FED_B11"))
		{
			continue;
		}
		auto* Plant = It->FindComponentByClass<URealmQuantumVisual>();
		const auto Exit = It->GetActorLocation() + FVector(0.,750.,bAir ? 1200. : 0.);
		if (!Plant || Plant->bReleased || Plant->Hold > 0. || Plant->Pending != Unit->GetDefinitionId()
			|| !Exit.Equals(Unit->GetActorLocation(), 1.))
		{
			continue;
		}
		// The simulation owns the unit at its legal exit throughout the visual rollout.
		auto* Mount = NewObject<URealmQuantumVisual>(Unit);
		Mount->SetupAttachment(Unit->GetRootComponent());
		Mount->RegisterComponent();
		const auto Start = Plant->Base->GetSocketLocation(bAir ? TEXT("AirExit") : TEXT("Exit"));
		Mount->LaunchOffset = Start - Exit;
		Mount->SetWorldLocation(Start);
		Body->AttachToComponent(Mount, FAttachmentTransformRules::KeepRelativeTransform);
		Plant->Hold = 1.05;
		return;
	}
}

void URealmQuantumVisual::Animate(double Seconds, int32 Health, const FRealmProductionJob* Job)
{
	Clock += Seconds;
	Hold = FMath::Max(0., Hold - Seconds);
	const int32 Left = Job ? Job->Duration - Job->Steps : 100;
	const double Lift = .08 + .92 * FMath::SmoothStep(0.,1.1,Clock);
	const double Seal = .1 + .9 * FMath::SmoothStep(.86,1.62,Clock);
	if (Hold <= 0.)
	{
		Pending = Job && Left <= 10 ? Job->Definition : NAME_None;
	}
	const bool bAir = (Hold > 0. ? Pending : Job ? Job->Definition : NAME_None) == TEXT("FED_U15");
	const double Open = Hold > 0. ? 1. : FMath::SmoothStep(0.,30.,42. - Left);
	const double Pulse = Job ? .5 - .5 * FMath::Cos(Job->Steps * .18)
		: FMath::Max(0., FMath::Sin(Clock * 2.)) * .22;
	const double Stroke = Pulse * FMath::SmoothStep(42.,72.,double(Left)) * (Hold > 0. ? 0. : 1.);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Frames[I]->SetRelativeScale3D({1.,1.,Lift});
		Walls[I]->SetRelativeScale3D({1.,1.,Seal});
		const double Shift = Health < 2300 && I ? 32. : 0.;
		Clamps[I]->SetRelativeLocation({Side * (320. - Stroke * (Shift > 0. ? 27. : 74.)),0.,33. + (248. - Shift) * Lift});
		Clamps[I]->SetRelativeScale3D({1.,1.,Lift});
		Roofs[I]->SetRelativeLocation({Side * 301.,0.,33. + 489. * Lift});
		Roofs[I]->SetRelativeScale3D({bAir ? 1. - .975 * Open : 1.,1.,Lift});
		Gates[I]->SetRelativeScale3D({bAir ? 1. : 1. - .975 * Open,1.,Seal});
	}
}

void URealmQuantumVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (!Base)
	{
		Clock += Seconds;
		const auto Root = GetOwner()->GetRootComponent()->GetComponentTransform();
		SetRelativeLocation(Root.InverseTransformVector(LaunchOffset * (1. - FMath::SmoothStep(0.,.95,Clock))));
		if (Clock >= .95)
		{
			SetComponentTickEnabled(false);
		}
		return;
	}
	if (Fall >= 0.)
	{
		Fall += Seconds;
		const double T = FMath::SmoothStep(0.,.96,Fall);
		for (int32 I = 0; I < 2; ++I)
		{
			Frames[I]->SetRelativeLocation({0.,(I ? -1. : 1.) * (290. - T * 210.),33. - 390. * T});
			Clamps[I]->SetRelativeLocation({I ? 320. : -320.,0.,281. - 395. * T});
			Roofs[I]->SetRelativeLocation({I ? 301. : -301.,0.,522. - T * 506.});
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
		Clock = FMath::Max(Clock, 1.62);
	}
	Animate(Seconds, Health, Job);
}

void URealmQuantumVisual::Wreck()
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
	for (int32 I = 0; I < 2; ++I)
	{
		Rig->Gates[I]->SetRelativeTransform(Gates[I]->GetRelativeTransform());
		Rig->Roofs[I]->SetRelativeTransform(Roofs[I]->GetRelativeTransform());
		Rig->Frames[I]->SetRelativeTransform(Frames[I]->GetRelativeTransform());
		Rig->Walls[I]->SetRelativeTransform(Walls[I]->GetRelativeTransform());
		Rig->Clamps[I]->SetRelativeTransform(Clamps[I]->GetRelativeTransform());
	}
	Shell->Tags.Add(TEXT("QuantumRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
