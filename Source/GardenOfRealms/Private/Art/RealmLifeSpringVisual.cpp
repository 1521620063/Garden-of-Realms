#include "Art/RealmLifeSpringVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmLifeSpringVisual::URealmLifeSpringVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmLifeSpringVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmLifeSpringVisual>() || Assemble(Site, Color));
}

URealmLifeSpringVisual* URealmLifeSpringVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Name : {TEXT("Basin"), TEXT("Coping"), TEXT("Roots"), TEXT("Water"), TEXT("Spouts"),
		TEXT("Leaves"), TEXT("Corolla"), TEXT("Ripple")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/LifeSpring/EMR_B04_%s.EMR_B04_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmLifeSpringVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name, double Height)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation({0.,0.,Height});
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Spring")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Basin = Piece(TEXT("Basin"), 0.);
	Rig->Coping = Piece(TEXT("Coping"), 16.);
	Rig->Coping->SetMaterialByName(TEXT("moss"), Color);
	Rig->Roots = Piece(TEXT("Roots"), 0.);
	Rig->Water = Piece(TEXT("Water"), 79.);
	Rig->Spouts = Piece(TEXT("Spouts"), 169.);
	Rig->Leaves = Piece(TEXT("Leaves"), 87.);
	Rig->Corolla = Piece(TEXT("Corolla"), 78.);
	Rig->Ripple = Piece(TEXT("Ripple"), 82.);
	return Rig;
}

void URealmLifeSpringVisual::ObserveHealth(int32 Health)
{
	if (Health < LastHealth)
	{
		Shake = .56;
	}
	LastHealth = Health;
}

void URealmLifeSpringVisual::Animate()
{
	const double Lay = FMath::SmoothStep(0.,.54,Age);
	const double Grow = FMath::SmoothStep(.38,1.15,Age);
	const double Fill = FMath::SmoothStep(1.12,1.69,Age);
	const double Bloom = FMath::SmoothStep(1.45,1.97,Age);
	const double Wave = .5 + .5 * FMath::Sin(4.1 * Age);
	const double Kick = 10. * Shake * FMath::Sin(34. * Shake);
	Coping->SetRelativeScale3D({1.,1.,.06 + .94 * Lay});
	Coping->SetRelativeRotation(FRotator(Kick,0.,0.));
	Roots->SetRelativeScale3D({1.,1.,.04 + .96 * Grow});
	Roots->SetRelativeRotation(FRotator(-Kick * .6,0.,0.));
	Leaves->SetVisibility(Grow > .12);
	Leaves->SetRelativeScale3D({1.,1.,FMath::Max(.01, Grow)});
	Leaves->SetRelativeRotation(FRotator(0.,0.,1.45 * FMath::Sin(2.91 * Age) + .45 * FMath::Cos(4.77 * Age)));
	Spouts->SetVisibility(Grow >= 1.);
	Spouts->SetRelativeScale3D({1.,1.,1.31 - .31 * Fill});
	Water->SetVisibility(Fill > 0.);
	Water->SetRelativeLocation({0.,0.,48. + 31. * Fill});
	Corolla->SetVisibility(Bloom > 0.);
	const double Open = .26 + .74 * Bloom;
	Corolla->SetRelativeScale3D({Open,Open,.55 + .45 * Bloom});
	Corolla->SetRelativeLocation({0.,0.,47. + 31. * Fill + 2. * Wave});
	Ripple->SetVisibility(Fill >= 1.);
	const double Radius = .72 + .41 * Wave;
	Ripple->SetRelativeScale3D({Radius,Radius,1.});
	Ripple->SetRelativeRotation(FRotator(0.,FMath::Fmod(Age * 16.,360.),0.));
}

void URealmLifeSpringVisual::Collapse()
{
	const double Crack = FMath::SmoothStep(0.,.71,Age);
	const double Drain = FMath::SmoothStep(.12,.89,Age);
	const double Bend = FMath::SmoothStep(.18,1.08,Age);
	Spouts->SetVisibility(Age < .12);
	Ripple->SetVisibility(false);
	Coping->SetRelativeScale3D({1. + .32 * Crack,1. + .24 * Crack,1. - .38 * Crack});
	Coping->SetRelativeRotation(FRotator(0.,-15. * Crack,0.));
	Water->SetRelativeLocation({0.,0.,79. - 53. * Drain});
	Water->SetVisibility(Drain < 1.);
	Corolla->SetRelativeLocation({0.,0.,78. - 33. * Drain});
	Corolla->SetRelativeScale3D(FVector(1. - .85 * Drain));
	Roots->SetRelativeScale3D({1.,1.,1. - .77 * Bend});
	Leaves->SetRelativeLocationAndRotation({0.,0.,87. - 69. * Bend}, FRotator(0.,22. * Bend,0.));
	Leaves->SetRelativeScale3D({1.,1.,1. - .77 * Bend});
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.13,1.69,Age)));
}

void URealmLifeSpringVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (bReleased || GetOwner()->IsHidden())
	{
		return;
	}
	Age += Seconds;
	if (bFalling)
	{
		Collapse();
		return;
	}
	if (GetNetMode() != NM_Client)
	{
		ObserveHealth(CastChecked<ARealmBuilding>(GetOwner())->GetHealth());
	}
	Shake = FMath::Max(0.,Shake - Seconds);
	Animate();
}

void URealmLifeSpringVisual::Wreck()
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
	auto* Remnant = Assemble(Shell, Basin->GetMaterial(Basin->GetMaterialIndex(TEXT("slate"))));
	if (!Remnant)
	{
		Shell->Destroy();
		return;
	}
	Remnant->bFalling = true;
	Shell->Tags.Add(TEXT("SpringRemnant"));
	Shell->SetLifeSpan(1.8f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
