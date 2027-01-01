#include "Art/RealmBayCausewayVisual.h"

#include "Art/RealmBayLandmark.h"

namespace RealmBayCauseway
{
const FVector Center(12500., 0., 10.);

bool IsProxy(const AStaticMeshActor& Actor)
{
	const FVector P = Actor.GetActorLocation() - Center;
	const double X = FMath::Abs(P.X);
	const double Y = FMath::Abs(P.Y);
	auto Near = [](double A, double B) { return FMath::IsNearlyEqual(A, B, .5); };
	// Preserve the road, its approach markings and the stone piers under the new edges.
	const bool bGauge = Near(X, 750.) && (Near(Y, 400.) || Near(Y, 1600.) || Near(Y, 2700.))
		&& (Near(P.Z, 50.) || Near(P.Z, 212.5));
	const bool bEdge = Near(X, 770.) && Near(Y, 0.) && Near(P.Z, 20.);
	const bool bStripe = Near(X, 0.) && Y <= 2400.5 && Near(Y, FMath::GridSnap(Y, 400.)) && Near(P.Z, 5.);
	if (!bGauge && !bEdge && !bStripe)
	{
		return false;
	}
	const UStaticMesh* Mesh = Actor.GetStaticMeshComponent()->GetStaticMesh();
	return Mesh && Mesh->GetPathName() == (bGauge ? TEXT("/Engine/BasicShapes/Cylinder.Cylinder")
		: TEXT("/Engine/BasicShapes/Cube.Cube"));
}
}

ARealmBayCausewayVisual::ARealmBayCausewayVisual()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Causeway")));
	Tags.Add(TEXT("BayCauseway"));
}

void ARealmBayCausewayVisual::Install(UWorld* World)
{
	if (!World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer || TActorIterator<ARealmBayCausewayVisual>(World))
	{
		return;
	}
	auto* Crossing = World->SpawnActor<ARealmBayCausewayVisual>(RealmBayCauseway::Center, FRotator::ZeroRotator);
	if (!Crossing)
	{
		return;
	}
	auto* Paving = RealmBayLandmark::AddPart(*Crossing, TEXT("Causeway"), TEXT("Paving"), nullptr);
	for (const TCHAR* Part : {TEXT("Edges"), TEXT("NorthMarkers"), TEXT("SouthMarkers")})
	{
		if (!Paving || !RealmBayLandmark::AddPart(*Crossing, TEXT("Causeway"), Part, Paving))
		{
			Crossing->Destroy();
			return;
		}
	}
	RealmBayLandmark::RetireProxies(World, RealmBayCauseway::IsProxy);
}
