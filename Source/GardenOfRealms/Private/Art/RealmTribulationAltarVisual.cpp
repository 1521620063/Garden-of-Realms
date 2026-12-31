#include "Art/RealmTribulationAltarVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmTribulationAltarVisual::URealmTribulationAltarVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmTribulationAltarVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmTribulationAltarVisual>() || Assemble(Site, Color));
}

URealmTribulationAltarVisual* URealmTribulationAltarVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TArray<FString> Names = {TEXT("Base"), TEXT("Lower"), TEXT("Upper"), TEXT("Ring"),
		TEXT("Lift"), TEXT("StepsL"), TEXT("StepsR"), TEXT("GateL"), TEXT("GateR")};
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/TribulationAltar/TAI_B11_%s.TAI_B11_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmTribulationAltarVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, FVector Pivot)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetRelativeLocation(Pivot);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Altar")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	Rig->Lower = Piece(TEXT("Lower"), {0., -60., 38.});
	Rig->Upper = Piece(TEXT("Upper"), {0., -60., 138.});
	Rig->Ring = Piece(TEXT("Ring"), {0., -60., 504.});
	Rig->Disc = Piece(TEXT("Lift"), {0., -60., 248.});
	for (double Side : {-1., 1.})
	{
		Rig->Steps.Add(Piece(Side < 0. ? TEXT("StepsL") : TEXT("StepsR"), {Side * 76., 170., 240.}));
		Rig->Gates.Add(Piece(Side < 0. ? TEXT("GateL") : TEXT("GateR"), {Side * 69., 133., 248.}));
	}
	return Rig;
}

void URealmTribulationAltarVisual::Pose(double Seconds, bool bOwner, bool bDamaged, const FRealmProductionJob* Job)
{
	Clock += Clock < 2. ? FMath::Min(Seconds, .12) : Seconds;
	const double Age = bOwner && !Job ? Clock : 3.;
	auto Build = [Age](UStaticMeshComponent* Part, double Start, double End)
	{
		const double Progress = FMath::SmoothStep(Start, End, Age);
		Part->SetVisibility(Progress > 0.);
		Part->SetRelativeScale3D({1., 1., FMath::Max(.01, Progress)});
	};
	Build(Lower, 0., .5);
	Build(Upper, .5, 1.);
	Build(Disc, 1., 1.38);
	Build(Ring, 1.55, 2.18);
	Ring->SetRelativeLocation({0., -60., 504. + 13. * FMath::Sin(Clock * 2.4)
		+ 135. * (1. - FMath::SmoothStep(1.55, 2.18, Age))});
	Ring->SetRelativeRotation(FRotator(0., FMath::Fmod(Clock * 13., 360.), bDamaged ? 9. : 0.));

	// The dragon is the altar's only airborne recruit. Progress stops on pause and holds at a blocked exit.
	const bool bDragon = Job && Job->Definition == TEXT("TAI_U15");
	const double Progress = Job ? FMath::SmoothStep(0., 60., 60. + Job->Steps - Job->Duration) : 0.;
	Open = Job && !bDragon ? Progress : FMath::Max(0., Open - 1.5 * Seconds);
	Rise = bDragon ? Progress : FMath::Max(0., Rise - 1.5 * Seconds);
	Disc->SetRelativeLocation({0., -60., 248. + 388. * Rise});
	for (int32 I = 0; I < Gates.Num(); ++I)
	{
		Build(Gates[I], 1.12, 1.52);
		Steps[I]->SetVisibility(Age >= 1.);
		Steps[I]->SetRelativeScale3D({1., FMath::Max(.01, FMath::SmoothStep(1., 1.45, Age)), 1.});
		// Slide around the disc rim without cutting through it.
		const double Angle = (I ? -1. : 1.) * 61. * Open;
		const FVector Axis(0., -60., 248.);
		const FVector Offset(I ? 69. : -69., 193., 0.);
		Gates[I]->SetRelativeLocationAndRotation(Axis + Offset.RotateAngleAxis(Angle, FVector::UpVector),
			FRotator(0., Angle, 0.));
	}
}

void URealmTribulationAltarVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Sink = FMath::SmoothStep(.12, .94, Fall);
	Lower->SetRelativeScale3D({1., 1., 1. - .94 * Sink});
	Upper->SetRelativeScale3D({1., 1., 1. - .94 * Sink});
	Upper->SetRelativeLocation({0., -60., 138. - 96. * Sink});
	Disc->SetRelativeLocation({0., -60., FMath::Lerp(248. + 388. * Rise, 50., Sink)});
	for (int32 I = 0; I < Steps.Num(); ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Break = FMath::SmoothStep(.13 * I, .86 + .13 * I, Fall);
		Steps[I]->SetRelativeLocationAndRotation({Side * (76. + 168. * Break), 170., 240. - 175. * Break},
			FRotator(0., -Side * 22. * Break, -34. * Break));
		Gates[I]->SetRelativeLocationAndRotation({Side * (69. + 198. * Break), 133., 248. - 181. * Break},
			FRotator(Side * 75. * Break, 0., 0.));
	}
	const double Time = FMath::Max(0., Fall - .2);
	const double Height = FMath::Max(121., RingAtImpact.GetLocation().Z - 490. * Time * Time);
	FRotator Rotation = RingAtImpact.Rotator();
	Rotation.Yaw += 36. * FMath::Min(Time, .9);
	Rotation.Roll *= 1. - Sink;
	Ring->SetRelativeLocationAndRotation({0., -60., Height}, Rotation);
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.34, 1.92, Fall)));
}

void URealmTribulationAltarVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
	bool bDamaged = Site->GetHealth() < Site->GetMaxHealth();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		if (Lines)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
		}
	}
	else
	{
		const auto& Rows = Player->BattleView().Entities;
		const auto* Row = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			return;
		}
		bDamaged = Row->Health < Row->MaxHealth;
		if (bOwner && !Row->Jobs.IsEmpty())
		{
			Job = &Row->Jobs[0];
		}
	}
	Pose(Seconds,bOwner,bDamaged,Job);
}

void URealmTribulationAltarVisual::Wreck()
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
	Rig->Rise = Rise;
	Rig->RingAtImpact = Ring->GetRelativeTransform();
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("AltarRemnant"));
	Shell->SetLifeSpan(1.98f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
