#include "Art/RealmBayRidgeVisual.h"

#include "Art/RealmBayLandmark.h"

namespace RealmBayRidge
{
const FVector Center(-19500., 0., 0.);

// Only the ridge kit is non-colliding. The adjacent shore rock and water stay in place.
bool IsProxy(const AStaticMeshActor& Actor)
{
	const FVector P = Actor.GetActorLocation() - Center;
	const auto* Part = Actor.GetStaticMeshComponent();
	if (FMath::Abs(P.X) > 1200.5 || FMath::Abs(P.Y) > 2600.5
		|| Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision || !Part->GetStaticMesh())
	{
		return false;
	}
	const double Y = FMath::Abs(P.Y);
	auto Near = [](double A, double B) { return FMath::IsNearlyEqual(A, B, .5); };
	const FString Shape = Part->GetStaticMesh()->GetPathName();
	if (Shape == TEXT("/Engine/BasicShapes/Cylinder.Cylinder"))
	{
		const FVector Rock(P.X, Y, P.Z);
		return Rock.Equals({-1000.,900.,45.}, .5) || Rock.Equals({-1100.,1900.,0.}, .5)
			|| Rock.Equals({1200.,1100.,-45.}, .5) || Rock.Equals({1100.,2300.,-90.}, .5);
	}
	if (Shape != TEXT("/Engine/BasicShapes/Cube.Cube"))
	{
		return false;
	}
	if (Near(P.X, 0.))
	{
		return (Near(Y, 0.) && (Near(P.Z, 100.) || Near(P.Z, 396.))) || (Near(Y, 2100.) && Near(P.Z, 190.));
	}
	return Near(FMath::Abs(P.X), 660.) && ((Near(Y, 700.) && Near(P.Z, 420.))
		|| (Near(Y, 2100.) && Near(P.Z, 220.))
		|| (Near(Y, 1200.) && (Near(P.Z, 475.) || Near(P.Z, 612.5)))
		|| (Near(Y, 2600.) && (Near(P.Z, 132.) || Near(P.Z, 269.5))));
}
}

ARealmBayRidgeVisual::ARealmBayRidgeVisual()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ridge")));
	Tags.Add(TEXT("BayRidge"));
}

void ARealmBayRidgeVisual::Install(UWorld* World)
{
	if (!World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer || TActorIterator<ARealmBayRidgeVisual>(World))
	{
		return;
	}
	auto* Ridge = World->SpawnActor<ARealmBayRidgeVisual>(RealmBayRidge::Center, FRotator::ZeroRotator);
	if (!Ridge)
	{
		return;
	}
	auto* Road = RealmBayLandmark::AddPart(*Ridge, TEXT("Ridge"), TEXT("Road"), nullptr);
	for (const TCHAR* Part : {TEXT("Rock"), TEXT("Rails"), TEXT("Beacons")})
	{
		if (!Road || !RealmBayLandmark::AddPart(*Ridge, TEXT("Ridge"), Part, Road))
		{
			Ridge->Destroy();
			return;
		}
	}
	RealmBayLandmark::RetireProxies(World, RealmBayRidge::IsProxy);
}
