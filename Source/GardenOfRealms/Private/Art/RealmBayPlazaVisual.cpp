#include "Art/RealmBayPlazaVisual.h"

#include "Art/RealmBayLandmark.h"
#include "Navigation/RealmNavigationSubsystem.h"

namespace RealmBayPlaza
{
constexpr double Quay = 6000.;

bool IsProxy(const AStaticMeshActor& Actor)
{
	const FVector P = Actor.GetActorLocation();
	const FVector Center(0., P.Y < 0. ? -Quay : Quay, 0.);
	const auto* Part = Actor.GetStaticMeshComponent();
	if (Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision || !Part->GetStaticMesh()
		|| FVector::DistSquared2D(P, Center) > FMath::Square(676.))
	{
		return false;
	}
	const FVector Scale = Actor.GetActorScale3D();
	if (FVector::DistSquared2D(P, Center) < .25)
	{
		// Match the five original concentric discs by diameter and height.
		const FVector Rings[] = {{40.,40.,14.}, {37.6,37.6,17.}, {22.,22.,20.}, {20.,20.,23.}, {8.4,8.4,27.}};
		for (const FVector& Ring : Rings)
		{
			if (FMath::IsNearlyEqual(P.Z, Ring.Z, .1) && Scale.Equals({Ring.X,Ring.Y,.22}, .001))
			{
				return Part->GetStaticMesh()->GetPathName() == TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
			}
		}
		return false;
	}
	// The quay, approach and lane marks are independent of the radial pattern.
	if (!Scale.Equals({3.55,.85,.15}, .001) || !FMath::IsNearlyEqual(P.Z, 32.5, .1))
	{
		return false;
	}
	const double Angle = FMath::GridSnap(Actor.GetActorRotation().Yaw, 30.);
	const FVector Spoke = Center + FRotator(0., Angle, 0.).Vector() * 675. + FVector(0.,0.,32.5);
	return P.Equals(Spoke, .1) && Part->GetStaticMesh()->GetPathName() == TEXT("/Engine/BasicShapes/Cube.Cube");
}
}

ARealmBayPlazaVisual::ARealmBayPlazaVisual()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Plaza")));
	Tags.Add(TEXT("BayPlaza"));
}

double ARealmBayPlazaVisual::PavingHeight(UWorld* World, const FVector& Point)
{
	const double Y = FMath::Abs(Point.Y) - RealmBayPlaza::Quay;
	if (FMath::Abs(Y) >= 2050. || FMath::Abs(Point.X) >= 2050.)
	{
		return 0.;
	}
	const auto* Nav = World ? World->GetSubsystem<URealmNavigationSubsystem>() : nullptr;
	if (!Nav || !Nav->HasBayPlazas())
	{
		return 0.;
	}
	// Follow the broad stone courses, smoothing the narrow joints and perimeter for suspension.
	const double R = FMath::Sqrt(FMath::Square(Point.X) + FMath::Square(Y));
	return 25. * (1. - FMath::SmoothStep(1950., 2050., R))
		+ 3. * (1. - FMath::SmoothStep(1850., 1910., R))
		+ 3. * (1. - FMath::SmoothStep(1070., 1130., R))
		+ 3. * (1. - FMath::SmoothStep(970., 1030., R))
		+ 2.2 * (1. - FMath::SmoothStep(390., 450., R))
		+ 1.6 * (1. - FMath::SmoothStep(150., 190., R));
}

bool ARealmBayPlazaVisual::Install(UWorld* World)
{
	if (!World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (TActorIterator<ARealmBayPlazaVisual>(World))
	{
		return true;
	}
	TArray<ARealmBayPlazaVisual*, TInlineAllocator<2>> Banks;
	for (double Y : {-RealmBayPlaza::Quay, RealmBayPlaza::Quay})
	{
		auto* Plaza = World->SpawnActor<ARealmBayPlazaVisual>(FVector(0.,Y,0.), FRotator::ZeroRotator);
		if (Plaza)
		{
			Banks.Add(Plaza);
			auto* Base = RealmBayLandmark::AddPart(*Plaza, TEXT("Plaza"), TEXT("Paving"), nullptr);
			if (Base && RealmBayLandmark::AddPart(*Plaza, TEXT("Plaza"), TEXT("Inlay"), Base))
			{
				continue;
			}
		}
		for (auto* Bank : Banks)
		{
			Bank->Destroy();
		}
		return false;
	}
	RealmBayLandmark::RetireProxies(World, RealmBayPlaza::IsProxy);
	return true;
}
