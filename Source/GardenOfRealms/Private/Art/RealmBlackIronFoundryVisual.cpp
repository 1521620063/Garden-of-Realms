#include "Art/RealmBlackIronFoundryVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmBlackIronFoundryVisual::URealmBlackIronFoundryVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmBlackIronFoundryVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmBlackIronFoundryVisual>() || Assemble(Site, Color));
}

URealmBlackIronFoundryVisual* URealmBlackIronFoundryVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("StackL"), TEXT("StackR"), TEXT("Bellows"), TEXT("Wheel"), TEXT("Chain"),
		TEXT("Mold"), TEXT("Stream"), TEXT("Pool"), TEXT("GateL"), TEXT("GateR"), TEXT("SpillL"), TEXT("SpillR")
	};
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/BlackIronFoundry/NGT_B07_%s.NGT_B07_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (!Meshes.IsEmpty() && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name)))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	if (!Meshes.FindChecked(TEXT("Base"))->FindSocket(TEXT("Exit")))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmBlackIronFoundryVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Mount = [&](const TCHAR* Name)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		if (Rig->Base)
		{
			const FVector Pivot = Rig->Base->GetSocketTransform(Name, RTS_Component).GetLocation();
			Part->SetRelativeLocation(Pivot);
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("BlackIronFoundry")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Mount(TEXT("Base"));
	Rig->Base->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Stacks = {Mount(TEXT("StackL")), Mount(TEXT("StackR"))};
	Rig->Gates = {Mount(TEXT("GateL")), Mount(TEXT("GateR"))};
	Rig->Spills = {Mount(TEXT("SpillL")), Mount(TEXT("SpillR"))};
	Rig->Bellows = Mount(TEXT("Bellows"));
	Rig->Wheel = Mount(TEXT("Wheel"));
	Rig->Chain = Mount(TEXT("Chain"));
	Rig->Mold = Mount(TEXT("Mold"));
	Rig->Stream = Mount(TEXT("Stream"));
	Rig->Pool = Mount(TEXT("Pool"));
	Rig->Rest = Rig->Mold->GetRelativeLocation();
	Rig->LeftGate = Rig->Gates[0]->GetRelativeLocation();
	Rig->RightGate = Rig->Gates[1]->GetRelativeLocation();
	Rig->Stream->SetVisibility(false);
	Rig->Pool->SetVisibility(false);
	for (auto& Spill : Rig->Spills)
	{
		Spill->SetVisibility(false);
	}
	return Rig;
}

void URealmBlackIronFoundryVisual::CastMetal(const FRealmProductionJob* Job)
{
	// Paid steps keep the hoist, wheel, bellows and pour together even on a stalled line.
	const double Progress = Job ? FMath::Clamp(double(Job->Steps) / FMath::Max(1, Job->Duration), 0., 1.) : 0.;
	const double Lift = 112. * (FMath::SmoothStep(.04, .30, Progress) - FMath::SmoothStep(.68, .88, Progress));
	const FVector Top = Rest + FVector::UpVector * Lift;
	Mold->SetRelativeLocation(Top);
	Pool->SetRelativeLocation(Top);
	Chain->SetRelativeScale3D({1., 1., (192. - Lift) / 192.});
	const double Stroke = Job ? Job->Steps / 17. : Age / 2.2;
	Bellows->SetRelativeScale3D({1., 1., .79 + .21 * FMath::Sin(UE_TWO_PI * Stroke)});
	Wheel->SetRelativeRotation(FRotator(0., 0., Job ? Job->Steps * 3. + Lift : Age * 21.));
	const double Flow = FMath::SmoothStep(.32, .38, Progress) - FMath::SmoothStep(.56, .60, Progress);
	Stream->SetVisibility(Flow > 0.);
	Stream->SetRelativeScale3D({1., 1., FMath::Max(.02, Flow)});
	Pool->SetVisibility(Progress >= .38 && Progress < .82);
}

void URealmBlackIronFoundryVisual::SetGate(double Fraction)
{
	const FVector Offset(231. * Fraction, 0., 0.);
	Gates[0]->SetRelativeLocation(LeftGate - Offset);
	Gates[1]->SetRelativeLocation(RightGate + Offset);
}

void URealmBlackIronFoundryVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Site || !Player || bReleased || Site->IsHidden())
	{
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	const uint32 Id = Site->GetEntityId();
	const FRealmProductionJob* Job = nullptr;
	int32 Health = Site->GetHealth();
	uint8 ExitSteps = 0;
	if (GetNetMode() == NM_Standalone)
	{
		if (const auto* Lines = bOwner ? Player->GetProduction() : nullptr)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
		}
		ExitSteps = Site->GetExitSteps(Seat);
	}
	else
	{
		const auto& View = Player->BattleView();
		const auto* Row = View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id && !Item.bRemembered; });
		if (!Row)
		{
			CastMetal(nullptr);
			SetGate(0.);
			return;
		}
		Health = Row->Health;
		ExitSteps = Row->ExitSteps;
		Job = bOwner && !Row->Jobs.IsEmpty() ? &Row->Jobs[0] : nullptr;
	}

	Age += Seconds;
	Shake = Health < LastHealth ? .55 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	for (int32 Index = 0; Index < Stacks.Num(); ++Index)
	{
		const double Rise = bOwner ? FMath::SmoothStep(0., 1.1, Age - .38 * Index) : 1.;
		const double Sway = (Index ? -1. : 1.) * 11. * Shake * FMath::Cos(33. * Shake);
		Stacks[Index]->SetRelativeScale3D({1., 1., .02 + .98 * Rise});
		Stacks[Index]->SetRelativeRotation(FRotator(0., 0., Sway));
	}
	CastMetal(Job);
	// A paid line may still be waiting for space at the exit.
	const double Elapsed = ARealmBuilding::ExitDuration - ExitSteps;
	SetGate(FMath::SmoothStep(0., 5., Elapsed) * FMath::SmoothStep(0., 10., double(ExitSteps)));
}

void URealmBlackIronFoundryVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Tilt = FMath::SmoothStep(.12, 1.05, Fall);
	const double Overflow = FMath::SmoothStep(0., .36, Fall);
	for (int32 Index = 0; Index < Stacks.Num(); ++Index)
	{
		Spills[Index]->SetVisibility(true);
		Spills[Index]->SetRelativeScale3D({.01 + .99 * Overflow, 1., 1.});
		Stacks[Index]->SetRelativeRotation(FRotator(0., 0., (Index ? -42. : 42.) * Tilt));
		Stacks[Index]->SetRelativeScale3D({1., 1., 1. - .61 * Tilt});
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.20, 1.75, Fall)));
}

void URealmBlackIronFoundryVisual::Wreck()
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
	Rig->Wheel->SetRelativeRotation(Wheel->GetRelativeRotation());
	Rig->Bellows->SetRelativeScale3D(Bellows->GetRelativeScale3D());
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("BlackIronFoundryRemnant"));
	Shell->SetLifeSpan(1.85f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
