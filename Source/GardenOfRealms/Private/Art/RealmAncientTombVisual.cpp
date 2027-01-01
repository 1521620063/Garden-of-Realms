#include "Art/RealmAncientTombVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmAncientTombVisual::URealmAncientTombVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmAncientTombVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmAncientTombVisual>() || Assemble(Site, Color));
}

URealmAncientTombVisual* URealmAncientTombVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Lower"), TEXT("Middle"), TEXT("Upper"), TEXT("Rim"),
		TEXT("GateL"), TEXT("GateR"), TEXT("DomeL"), TEXT("DomeR"), TEXT("Light")
	};
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/AncientTomb/NGT_B11_%s.NGT_B11_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (!Meshes.IsEmpty() && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name)))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmAncientTombVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Mount = [&](const TCHAR* Name)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		if (Rig->Base)
		{
			Part->SetRelativeLocation(Rig->Base->GetSocketTransform(Name, RTS_Component).GetLocation());
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("AncientTomb")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Mount(TEXT("Base"));
	Rig->Base->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Lower = Mount(TEXT("Lower"));
	Rig->Middle = Mount(TEXT("Middle"));
	Rig->Upper = Mount(TEXT("Upper"));
	Rig->Rim = Mount(TEXT("Rim"));
	Rig->GateL = Mount(TEXT("GateL"));
	Rig->GateR = Mount(TEXT("GateR"));
	Rig->DomeL = Mount(TEXT("DomeL"));
	Rig->DomeR = Mount(TEXT("DomeR"));
	Rig->Light = Mount(TEXT("Light"));
	return Rig;
}

void URealmAncientTombVisual::Pose(double Seconds, bool bOwner, int32 Health, uint8 ExitSteps, bool bAir,
	const FRealmProductionJob* Job)
{
	Age = FMath::Max(Age + Seconds, bOwner && !ExitSteps ? 0. : 2.2);
	Shake = Health < LastHealth ? .55 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	auto Raise = [this](UStaticMeshComponent* Part, double Start, double End)
	{
		Part->SetVisibility(Age >= Start);
		Part->SetRelativeScale3D({1., 1., .04 + .96 * FMath::SmoothStep(Start, End, Age)});
	};
	Raise(Lower, 0., .45);
	Raise(Middle, .45, .90);
	Raise(Upper, .90, 1.35);
	Raise(Rim, 1.35, 1.80);
	Raise(GateL, 0., .90);
	Raise(GateR, 0., .90);
	Raise(DomeL, 1.80, 2.20);
	Raise(DomeR, 1.80, 2.20);
	Lower->SetRelativeRotation(FRotator(0., 0., 7. * Shake * FMath::Sin(32. * Shake)));

	// The well pulses with paid steps only for the owner. Pauses and blocked exits hold the pulse.
	const double Pulse = Job ? 1.195 + .205 * FMath::Sin(UE_TWO_PI * Job->Steps / 36.)
		: 1. + .06 * FMath::Sin(Age * 3.);
	Light->SetVisibility(Age >= .45);
	Light->SetRelativeScale3D({Pulse, Pulse, 1.});

	// Only a witnessed deployment can move either pair of slabs, even after full payment.
	const double Elapsed = ARealmBuilding::ExitDuration - ExitSteps;
	const double Open = FMath::SmoothStep(0., 7., Elapsed) * FMath::SmoothStep(0., 11., double(ExitSteps));
	const double Gate = 96. + (bAir ? 0. : 196. * Open);
	const double Dome = 104. + (bAir ? 225. * Open : 0.);
	GateL->SetRelativeLocation({-Gate, 360., 0.});
	GateR->SetRelativeLocation({Gate, 360., 0.});
	DomeL->SetRelativeLocation({-Dome, 0., 525.});
	DomeR->SetRelativeLocation({Dome, 0., 525.});
}

void URealmAncientTombVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
	bool bAir = false;
	if (GetNetMode() == NM_Standalone)
	{
		if (const auto* Lines = bOwner ? Player->GetProduction() : nullptr)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
		}
		ExitSteps = Site->GetExitSteps(Seat);
		bAir = Site->HasAirExit(Seat);
	}
	else
	{
		const auto& View = Player->BattleView();
		const auto* Row = View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id && !Item.bRemembered; });
		if (!Row)
		{
			Pose(0., false, LastHealth, 0, false, nullptr);
			return;
		}
		Health = Row->Health;
		ExitSteps = Row->ExitSteps;
		bAir = Row->bAirExit;
		Job = bOwner && !Row->Jobs.IsEmpty() ? &Row->Jobs[0] : nullptr;
	}

	Pose(Seconds, bOwner, Health, ExitSteps, bAir, Job);
}

void URealmAncientTombVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Split = FMath::SmoothStep(0., .54, Fall);
	const double Drop = FMath::SmoothStep(.24, 1.13, Fall);
	const double Gap = 104. + 211. * Split;
	const double Height = 525. + 31. * Split - 456. * Drop;
	Light->SetVisibility(false);
	DomeL->SetRelativeLocationAndRotation({-Gap, 0., Height}, FRotator(66. * Split, 0., 0.));
	DomeR->SetRelativeLocationAndRotation({Gap, 0., Height}, FRotator(-66. * Split, 0., 0.));
	auto Sink = [this](UStaticMeshComponent* Part, double Start, double Rest)
	{
		const double Amount = FMath::SmoothStep(Start, Start + .56, Fall);
		Part->SetRelativeLocation({0., 0., Rest - (Rest - 17.) * Amount});
		Part->SetRelativeScale3D({1., 1., 1. - .96 * Amount});
	};
	Sink(Rim, .16, 414.);
	Sink(Upper, .34, 273.);
	Sink(Middle, .52, 145.);
	Sink(Lower, .70, 20.);
	GateL->SetRelativeScale3D({1., 1., 1. - .96 * Drop});
	GateR->SetRelativeScale3D(GateL->GetRelativeScale3D());
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.26, 1.76, Fall)));
}

void URealmAncientTombVisual::Wreck()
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
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("AncientTombRemnant"));
	Shell->SetLifeSpan(1.85f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
