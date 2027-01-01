#include "Art/RealmBayForestVisual.h"

#include "Commands/RealmPlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmNavigationSubsystem.h"

namespace RealmBayForest
{
struct FProxy
{
	UStaticMeshComponent* Base = nullptr;
	UStaticMeshComponent* Crown = nullptr;
	bool bStation = false;
};

// Match the two old tree kits by footprint, profile and material. Actor labels
// do not survive cooking. The seven seedlings inside the hall belong to it.
void Collect(AStaticMeshActor& Actor, TMap<FVector2D, FProxy>& Pairs)
{
	const FVector P = Actor.GetActorLocation();
	const FVector S = Actor.GetActorScale3D();
	const double Y = FMath::Abs(P.Y);
	auto* Part = Actor.GetStaticMeshComponent();
	const UStaticMesh* Mesh = Part->GetStaticMesh();
	const auto* Paint = Part->GetMaterial(0);
	if (!Mesh || !Paint || !FMath::IsNearlyEqual(S.X, S.Y, .001) || !Actor.GetActorRotation().IsNearlyZero()
		|| !Mesh->GetPathName().StartsWith(TEXT("/Engine/BasicShapes/")))
	{
		return;
	}
	const FName Shape = Mesh->GetFName();
	const FName Color = Paint->GetFName();
	const bool bCone = Shape == TEXT("Cone");
	auto Near = [](double A, double B) { return FMath::IsNearlyEqual(A, B, .1); };
	if (Part->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics
		&& bCone && Y >= 5500. && Y < 17800. && P.X >= -18900. && P.X <= 9750.)
	{
		// The second tier starts 38% of the way up the full tree.
		if (Color == TEXT("MI_Pine") && S.Z >= 3.48 && S.Z <= 8.7 && Near(P.Z, 50. * S.Z)
			&& Near(S.X * 87., S.Z * 62.))
		{
			Pairs.FindOrAdd(FVector2D(P)).Base = Part;
		}
		else if ((Color == TEXT("MI_Fern") || Color == TEXT("MI_Pine") || Color == TEXT("MI_Jade"))
			&& Near(P.Z, S.Z * 6900. / 62.) && Near(S.X * 62., S.Z * 53.))
		{
			Pairs.FindOrAdd(FVector2D(P)).Crown = Part;
		}
	}
	else if (Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision
		&& Y >= 3900. && Y <= 5100. && P.X >= -12600. && P.X <= -8400.)
	{
		const double Height = S.Z * (bCone ? 100. / .82 : 200.);
		if (!Near(Height, 480.) && !Near(Height, 600.) && !Near(Height, 720.))
		{
			return;
		}
		if (Shape == TEXT("Cylinder") && Color == TEXT("MI_Clay") && Near(S.X * 100., 75.) && Near(P.Z, .25 * Height))
		{
			auto& Pair = Pairs.FindOrAdd(FVector2D(P));
			Pair.bStation = true;
			Pair.Base = Part;
		}
		else if (bCone && (Color == TEXT("MI_Moss") || Color == TEXT("MI_Pine"))
			&& Near(S.X * 100., 380.) && Near(P.Z, .59 * Height))
		{
			Pairs.FindOrAdd(FVector2D(P)).Crown = Part;
		}
	}
}
}

ARealmBayForestVisual::ARealmBayForestVisual()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Forest")));
	Tags.Add(TEXT("BayForest"));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

ARealmBayForestVisual* ARealmBayForestVisual::Install(UWorld* World)
{
	if (!World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	for (TActorIterator<ARealmBayForestVisual> It(World); It; ++It)
	{
		return *It;
	}
	auto* Forest = World->SpawnActor<ARealmBayForestVisual>();
	if (Forest && !Forest->Build())
	{
		Forest->Destroy();
		return nullptr;
	}
	return Forest;
}

bool ARealmBayForestVisual::Build()
{
	for (const TCHAR* Part : {TEXT("Fir"), TEXT("Pine"), TEXT("Sign"), TEXT("Trail"), TEXT("Glade")})
	{
		const FString Key = FString(TEXT("BAY_Forest_")) + Part;
		const FString Path = TEXT("/Game/Environment/Bay/BayForest/") + Key + TEXT(".") + Key;
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return false;
		}
		auto* Batch = NewObject<UInstancedStaticMeshComponent>(this);
		Batch->SetupAttachment(GetRootComponent());
		Batch->SetStaticMesh(Mesh);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetGenerateOverlapEvents(false);
		Batch->SetCanEverAffectNavigation(false);
		Batch->ComponentTags.Add(FName(Part));
		Batch->RegisterComponent();
		if (!Batch->IsRegistered())
		{
			return false;
		}
		Parts.Add(FName(Part), Batch);
	}

	TMap<FVector2D, RealmBayForest::FProxy> Pairs;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		RealmBayForest::Collect(**It, Pairs);
	}
	for (const auto& Entry : Pairs)
	{
		const auto& Pair = Entry.Value;
		if (!Pair.Base || !Pair.Crown)
		{
			continue;
		}
		const double Height = Pair.Base->GetComponentScale().Z * (Pair.bStation ? 200. : 100. / .87);
		if (!FMath::IsNearlyEqual(Pair.Crown->GetComponentScale().Z * 100., Height * (Pair.bStation ? .82 : .62), .2))
		{
			continue;
		}
		Plant(FVector(Entry.Key, 0.), Height, Pair.Crown->GetMaterial(0)->GetFName() != TEXT("MI_Pine"));
		// Keep the original collision and traces, including non-colliding station trees.
		for (auto* Old : {Pair.Base, Pair.Crown})
		{
			Old->SetVisibility(false);
			Old->GetOwner()->SetActorHiddenInGame(true);
		}
	}
	MapTrees = Trees.Num();
	for (double Side : {-1., 1.})
	{
		Parts[TEXT("Sign")]->AddInstance(FTransform(FRotator(0., -Side * 90., 0.), FVector(-11100., Side * 3470., 0.)));
	}
	return true;
}

void ARealmBayForestVisual::Plant(FVector Base, double Height, bool bFir)
{
	auto* Batch = Parts[bFir ? TEXT("Fir") : TEXT("Pine")].Get();
	const double Angle = FMath::Fmod(Base.X * .7 + Base.Y, 360.);
	const FTransform Pose(FRotator(0.,Angle,0.), Base, FVector(Height / 600.));
	const int32 Index = Batch->AddInstance(Pose);
	Trees.Add(FTree{Batch, Index, Pose});
}

bool ARealmBayForestVisual::AddWoodland(UWorld* World, FVector Center, FVector Direction)
{
	if (World->GetNetMode() == NM_DedicatedServer)
	{
		return true;
	}
	auto* Forest = Install(World);
	if (!Forest)
	{
		return false;
	}
	if (!Forest->Trails.ContainsByPredicate([Center](const FTransform& T)
	{
		return FVector::DistSquared2D(T.GetLocation(), Center) < .01;
	}))
	{
		Forest->DressTrail(Center, Direction);
	}
	return true;
}

void ARealmBayForestVisual::DressTrail(FVector Center, FVector Direction)
{
	const FRotator Facing = Direction.Rotation();
	// BAY_3 crosses the inner salt pans and BAY_5 reaches the outer grid.
	// Clear the inner sluices (22.6 cm) and the moss island on the outer grid (35 cm).
	const double Y = FMath::Abs(Center.Y);
	const bool bInner = Center.X >= 13800. && Center.X <= 20000. && Y >= 4250. && Y <= 12150.;
	const bool bOuter = Center.X >= 30000. && Center.X <= 34500. && Y >= 2950. && Y <= 12450.;
	const double Lift = bOuter ? 37. : bInner ? 24. : 0.;
	Trails.Emplace(Facing, Center + FVector(0.,0.,Lift));
	Parts[TEXT("Glade")]->AddInstance(Trails.Last());
	Parts[TEXT("Trail")]->AddInstance(FTransform(Facing, Center + FVector(0.,0.,Lift + 3.)));

	// Replant only the visual instances that would cover a path in this layout.
	for (int32 I = 0; I < MapTrees; ++I)
	{
		auto& Tree = Trees[I];
		FVector Offset = Facing.UnrotateVector(Tree.Pose.GetLocation() - Center);
		const double Radius = Tree.Pose.GetScale3D().X * 182.;
		const double Margin = (FMath::Abs(Offset.X) < 750. + Radius ? 750. : 400.) + Radius;
		if (FMath::Abs(Offset.X) < 2000. + Radius && FMath::Abs(Offset.Y) < Margin)
		{
			Offset.Y = (Offset.Y < 0. ? -1. : 1.) * (Margin + 380.);
			Tree.Pose.SetLocation(Center + Facing.RotateVector(Offset));
			Tree.Batch->UpdateInstanceTransform(Tree.Index, Tree.Pose, false, true, true);
		}
	}
	for (double Side : {-1., 1.})
	{
		for (int32 I = -4; I <= 4; ++I)
		{
			const bool bFir = (I % 2 == 0) == (Side > 0.);
			const double Setback = I == 0 ? 900. : FMath::Abs(I) == 1 ? 810. : 555.;
			const FVector Offset(475. * I, Side * Setback, 0.);
			Plant(Center + Facing.RotateVector(Offset), bFir ? 420. : 320., bFir);
		}
	}
}

double ARealmBayForestVisual::SurfaceHeight(const FVector& Point) const
{
	for (const FTransform& Trail : Trails)
	{
		if (FVector::DistSquared2D(Point, Trail.GetLocation()) > FMath::Square(2200.))
		{
			continue;
		}
		// Blend off the strip onto the clearing, then onto the shore.
		// Small stones sit above the running surface and do not move the chassis.
		const FVector P = Trail.InverseTransformPosition(Point);
		const double Strip = FMath::Max(FMath::Abs(P.X) - 2000., FMath::Abs(P.Y) - 400.);
		const double Ground = Trail.GetLocation().Z;
		const double Path = (Ground + 5.) * (1. - FMath::SmoothStep(-50., 50., Strip));
		const double Glade = (Ground + 2.) * (1. - FMath::SmoothStep(700., 800., P.Size2D()));
		return FMath::Max(Path, Glade);
	}
	return 0.;
}

void ARealmBayForestVisual::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const uint8 Seat = Player && Player->IsLocalController() ? Player->GetSeatId() : MAX_uint8;
	// Only current local contacts can affect foliage, even on the listen server.
	TArray<FVector, TInlineAllocator<80>> Units;
	for (const auto& Pair : Fog->Contacts(Seat))
	{
		const auto& Contact = Pair.Value;
		if (!Contact.bRemembered && !Contact.bBuilding && Contact.Owner != MAX_uint8
			&& Contact.Layer == 0 && !Nav->IsAir(Pair.Key))
		{
			Units.Add(Contact.Position);
		}
	}
	for (auto& Tree : Trees)
	{
		// A 55-degree orthographic view projects the crown towards +X.
		const FVector Base = Tree.Pose.GetLocation();
		const double Scale = Tree.Pose.GetScale3D().X;
		const double Width = 182. * Scale + 100.;
		const bool bCovered = Units.ContainsByPredicate([&](const FVector& Unit)
		{
			return FMath::Abs(Unit.Y - Base.Y) < Width && Unit.X > Base.X - Width
				&& Unit.X < Base.X + Scale * 420. + 120.;
		});
		if (bCovered != Tree.bCut)
		{
			Tree.bCut = bCovered;
			FTransform Pose = Tree.Pose;
			if (bCovered)
			{
				Pose.SetScale3D(FVector::ZeroVector);
			}
			Tree.Batch->UpdateInstanceTransform(Tree.Index, Pose, false, true, true);
		}
	}
}
