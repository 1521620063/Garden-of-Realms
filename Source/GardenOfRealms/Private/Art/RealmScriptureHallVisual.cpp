#include "Art/RealmScriptureHallVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr double HallFloorZ[] = {56.,370.,643.};
	constexpr double HallHeight[] = {262.,221.,192.};
}

URealmScriptureHallVisual::URealmScriptureHallVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmScriptureHallVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmScriptureHallVisual>() || Assemble(Site, Color));
}

URealmScriptureHallVisual* URealmScriptureHallVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TArray<FString> Names = {TEXT("Base"), TEXT("Blind"), TEXT("Rod")};
	for (int32 I = 0; I < 3; ++I)
	{
		const FString Suffix = FString::FromInt(I);
		Names.Add(TEXT("Floor") + Suffix);
		Names.Add(TEXT("Roof") + Suffix);
		if (I < 2)
		{
			Names.Add(TEXT("Shelf") + Suffix);
			Names.Add(TEXT("Scroll") + Suffix);
			Names.Add(TEXT("Roll") + Suffix);
		}
	}
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/ScriptureHall/TAI_B06_%s.TAI_B06_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmScriptureHallVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	// Local +Y is the entrance. The default strategy camera looks along world +X.
	Rig->SetRelativeRotation(FRotator(0.,90.,0.));
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, FVector Pivot, USceneComponent* Parent = nullptr)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent ? Parent : Rig);
		Part->SetRelativeLocation(Pivot);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Hall")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	for (int32 I = 0; I < 3; ++I)
	{
		const FString Suffix = FString::FromInt(I);
		auto* Floor = Piece(TEXT("Floor") + Suffix,{0.,0.,HallFloorZ[I]});
		Rig->Floors.Add(Floor);
		Rig->Roofs.Add(Piece(TEXT("Roof") + Suffix,{0.,0.,HallHeight[I]},Floor));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const FString Suffix = FString::FromInt(I);
		const double Side = I ? 1. : -1.;
		Rig->Shelves.Add(Piece(TEXT("Shelf") + Suffix,{202. * Side,242.,18.},Rig->Floors[0]));
		Rig->Scrolls.Add(Piece(TEXT("Scroll") + Suffix,{152. * Side,268.,211.},Rig->Floors[1]));
		Rig->Rolls.Add(Piece(TEXT("Roll") + Suffix,{152. * Side,268.,-25.},Rig->Floors[1]));
	}
	Rig->Blind = Piece(TEXT("Blind"),{0.,284.,243.},Rig->Floors[0]);
	Rig->Rod = Piece(TEXT("Rod"),{0.,284.,29.},Rig->Floors[0]);
	return Rig;
}

void URealmScriptureHallVisual::Pose(double Seconds, int32 Health, bool bOwner, bool bWorking, bool bPaused)
{
	Clock += Seconds;
	const double Build = bOwner ? Clock : 3.;
	for (int32 I = 0; I < 3; ++I)
	{
		const double Local = Build - .68 * I;
		const double Rise = FMath::SmoothStep(0.,.42,Local);
		const double Cover = FMath::SmoothStep(.4,.68,Local);
		Floors[I]->SetVisibility(Local > 0.,true);
		Floors[I]->SetRelativeScale3D({1.,1.,.035 + .965 * Rise});
		Roofs[I]->SetRelativeScale3D(FVector(.01 + .99 * Cover));
		Roofs[I]->SetVisibility(Cover > 0.);
	}

	const double Desired = !bWorking ? 0. : bPaused ? .45 : .91;
	Lift = FMath::FInterpConstantTo(Lift,Desired,Seconds,1.65);
	Blind->SetRelativeScale3D({1.,1.,1. - Lift});
	Rod->SetRelativeLocation({0.,284.,29. + 214. * Lift});
	Rod->SetRelativeRotation(FRotator(0.,0.,-950. * Lift));
	const double Wind = FMath::SmoothStep(0.,.55,Signal) * FMath::SmoothStep(0.,.55,2.1 - Signal);
	const double Length = 1. - .91 * Wind;
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Shelves[I]->SetRelativeRotation(FRotator(Health < 1350 ? 9. * Side : 0.,0.,0.));
		const double Sway = 4.5 * FMath::Sin(Clock * 2.74 + I * .53) * Length;
		const FRotator Tilt(0.,0.,Sway);
		Scrolls[I]->SetRelativeRotation(Tilt);
		Scrolls[I]->SetRelativeScale3D({1.,1.,Length});
		// Keep the rigid roller round as it follows the moving edge of the cloth.
		const FVector End = Scrolls[I]->GetRelativeLocation() + Tilt.RotateVector({0.,0.,-236. * Length});
		Rolls[I]->SetRelativeLocationAndRotation(End,FRotator(0.,0.,Sway + 835. * Wind));
	}
}

void URealmScriptureHallVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	double Z = HallFloorZ[0];
	for (int32 I = 0; I < 3; ++I)
	{
		const double T = FMath::Clamp((Fall - .26 * (2 - I)) / .49,0.,1.);
		const double Height = 1. - .84 * T * T;
		Floors[I]->SetRelativeLocation({0.,0.,Z});
		Floors[I]->SetRelativeScale3D({1.,1.,Height});
		Roofs[I]->SetRelativeRotation(FRotator(0.,(I == 1 ? -14. : 12.) * T,0.));
		Z += (HallHeight[I] + 52.) * Height;
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const double Angle = FMath::SmoothStep(.1 + .1 * I,.72,Fall) * 64.;
		Shelves[I]->SetRelativeRotation(FRotator(I ? Angle : -Angle,0.,0.));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.1,1.58,Fall)));
}

void URealmScriptureHallVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds,Tick,Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	const uint32 Id = Site->GetEntityId();
	const FRealmProductionJob* Job = nullptr;
	int32 Health = Site->GetHealth();
	int32 Age = 0;
	bool bLearned = false;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		if (Lines)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
			Age = Lines->Age(Seat);
			bLearned = ActiveJob && Lines->HasTechnology(Seat, Study);
		}
	}
	else
	{
		const auto& View = Player->BattleView();
		const auto* Row = View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			return;
		}
		Health = Row->Health;
		if (bOwner)
		{
			Job = Row->Jobs.IsEmpty() ? nullptr : &Row->Jobs[0];
			Age = View.Age;
			bLearned = ActiveJob && View.Technologies.Contains(Study);
		}
	}
	// A cancelled job leaves the queue too. Confirm the result on the seat before winding the scrolls.
	Signal = FMath::Max(0., Signal - Seconds);
	if (ActiveJob && (!Job || ActiveJob != Job->Id))
	{
		const bool bUpgrade = Study == TEXT("Age2") || Study == TEXT("Age3");
		if (bOwner && (bUpgrade ? Age > PreviousAge : bLearned))
		{
			Signal = 2.1;
		}
	}
	ActiveJob = Job ? Job->Id : 0;
	Study = Job ? Job->Definition : NAME_None;
	PreviousAge = Age;
	Pose(Seconds,Health,bOwner,Job != nullptr,Job && Job->bPaused);
}

void URealmScriptureHallVisual::Wreck()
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
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Lift = Lift;
	Rig->Signal = Signal;
	Rig->Clock = Clock;
	Rig->Pose(0.,Site->GetHealth(),false,false,false);
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("HallRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
