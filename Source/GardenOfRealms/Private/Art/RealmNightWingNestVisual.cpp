#include "Art/RealmNightWingNestVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmNightWingNestVisual::URealmNightWingNestVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmNightWingNestVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmNightWingNestVisual>() || Assemble(Site, Color));
}

URealmNightWingNestVisual* URealmNightWingNestVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("FrameL"), TEXT("FrameR"), TEXT("EaveL"), TEXT("EaveR"), TEXT("RoofL"),
		TEXT("RoofR"), TEXT("ClawL"), TEXT("ClawR"), TEXT("SlabL"), TEXT("SlabR")
	};
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/NightWingNest/NGT_B08_%s.NGT_B08_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (!Meshes.IsEmpty() && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name)))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	if (!Meshes.FindChecked(TEXT("Base"))->FindSocket(TEXT("AirExit")))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmNightWingNestVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("NightWingNest")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Mount(TEXT("Base"));
	Rig->Base->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Frames = {Mount(TEXT("FrameL")), Mount(TEXT("FrameR"))};
	Rig->Eaves = {Mount(TEXT("EaveL")), Mount(TEXT("EaveR"))};
	Rig->Roofs = {Mount(TEXT("RoofL")), Mount(TEXT("RoofR"))};
	Rig->Claws = {Mount(TEXT("ClawL")), Mount(TEXT("ClawR"))};
	Rig->Slabs = {Mount(TEXT("SlabL")), Mount(TEXT("SlabR"))};
	return Rig;
}

void URealmNightWingNestVisual::Pose(double Seconds, bool bOwner, int32 Health, uint8 ExitSteps, const FRealmProductionJob* Job)
{
	Age += Seconds;
	Shake = Health < LastHealth ? .55 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	// Eaves show paid work only to the owner. A blocked or cancelled order cannot open the racks.
	const double Progress = Job ? double(Job->Steps) / FMath::Max(1, Job->Duration) : 0.;
	const double Beat = Job ? Job->Steps / 40. : Age / 3.2;
	const double Swing = (7. + 10. * Progress) * FMath::Sin(UE_TWO_PI * Beat);
	const double Elapsed = ARealmBuilding::ExitDuration - ExitSteps;
	const double Roof = FMath::SmoothStep(0., 5., Elapsed) * FMath::SmoothStep(0., 6., double(ExitSteps));
	const double Claw = FMath::SmoothStep(5., 9., Elapsed) * FMath::SmoothStep(6., 10., double(ExitSteps));
	for (int32 Index = 0; Index < Frames.Num(); ++Index)
	{
		const double Side = Index ? 1. : -1.;
		const double Rise = bOwner ? FMath::SmoothStep(0., 1.15, Age - .37 * Index) : 1.;
		const double Sway = Side * 11. * Shake * FMath::Cos(33. * Shake);
		Frames[Index]->SetRelativeScale3D({1., 1., .02 + .98 * Rise});
		Frames[Index]->SetRelativeRotation(FRotator(0., 0., Sway));
		Eaves[Index]->SetVisibility(Rise >= 1.);
		Roofs[Index]->SetVisibility(Rise >= 1.);
		Claws[Index]->SetVisibility(Rise >= 1.);
		Eaves[Index]->SetRelativeRotation(FRotator(0., 0., Side * Swing));
		Roofs[Index]->SetRelativeRotation(FRotator(0., 0., Side * 78. * Roof));
		Claws[Index]->SetRelativeRotation(FRotator(0., 0., -Side * 52. * Claw));
	}
}

void URealmNightWingNestVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
			Pose(0., false, LastHealth, 0, nullptr);
			return;
		}
		Health = Row->Health;
		ExitSteps = Row->ExitSteps;
		Job = bOwner && !Row->Jobs.IsEmpty() ? &Row->Jobs[0] : nullptr;
	}

	Pose(Seconds, bOwner, Health, ExitSteps, Job);
}

void URealmNightWingNestVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Split = FMath::SmoothStep(0., .55, Fall);
	const double Drop = FMath::SmoothStep(.12, 1.05, Fall);
	const double Close = FMath::SmoothStep(.16, .84, Fall);
	for (int32 Index = 0; Index < Frames.Num(); ++Index)
	{
		const double Side = Index ? 1. : -1.;
		const double Height = 1. - .77 * Drop;
		Frames[Index]->SetRelativeScale3D({1., 1., Height});
		Eaves[Index]->SetRelativeLocationAndRotation({0., Side * (292. + 211. * Split), 422. - 366. * Drop},
			FRotator(0., 0., Side * 96. * Split));
		Slabs[Index]->SetRelativeLocation({0., Side * (270. - 180. * Close), 112.});
		Roofs[Index]->SetRelativeLocation({0., Side * 204., 28. + 464. * Height});
		Claws[Index]->SetRelativeLocation({-126., Side * 153., 28. + 348. * Height});
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.20, 1.75, Fall)));
}

void URealmNightWingNestVisual::Wreck()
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
	Shell->Tags.Add(TEXT("NightWingNestRemnant"));
	Shell->SetLifeSpan(1.85f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
