#include "Art/RealmBaySaltVisual.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

namespace RealmBaySalt
{
// Only replace the six-centimetre water sheets on the two original grids.
// The projecting bed, collision and visibility-channel traces remain map-owned.
FName Variant(const AStaticMeshActor& Actor)
{
	const FVector P = Actor.GetActorLocation();
	const double Y = FMath::Abs(P.Y);
	auto Near = [](double A, double B) { return FMath::IsNearlyEqual(A, B, .5); };
	const bool bInner = Near(P.Z, 11.) && (Near(P.X, 14800.) || Near(P.X, 16900.) || Near(P.X, 19000.))
		&& Y >= 4999.5 && Y <= 11400.5 && Near(Y - 5000., FMath::GridSnap(Y - 5000., 1600.));
	const bool bOuter = Near(P.Z, 16.) && (Near(P.X, 30600.) || Near(P.X, 31900.))
		&& Y >= 3499.5 && Y <= 11900.5 && Near(Y - 3500., FMath::GridSnap(Y - 3500., 1200.));
	if (!bInner && !bOuter)
	{
		return NAME_None;
	}

	const auto* Surface = Actor.GetStaticMeshComponent();
	const UStaticMesh* Mesh = Surface->GetStaticMesh();
	const auto* Material = Surface->GetMaterial(0);
	if (!Mesh || !Material || Mesh->GetPathName() != TEXT("/Engine/BasicShapes/Cube.Cube")
		|| !Actor.GetActorScale3D().Equals(bInner ? FVector(18.,13.,.06) : FVector(10.,9.,.06), .001))
	{
		return NAME_None;
	}
	const FName Style = Material->GetFName();
	if (Style == TEXT("MI_Pond"))
	{
		return bInner ? TEXT("NearPond") : TEXT("OuterPond");
	}
	if (Style == TEXT("MI_Aqua"))
	{
		return bInner ? TEXT("NearAqua") : TEXT("OuterAqua");
	}
	if (Style == TEXT("MI_Road"))
	{
		return bInner ? TEXT("NearRoad") : TEXT("OuterRoad");
	}
	return NAME_None;
}
}

ARealmBaySaltVisual::ARealmBaySaltVisual()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SaltPans")));
	Tags.Add(TEXT("BaySalt"));
}

void ARealmBaySaltVisual::Install(UWorld* World)
{
	if (!World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer || TActorIterator<ARealmBaySaltVisual>(World))
	{
		return;
	}
	TMap<FName, TArray<UStaticMeshComponent*>> Groups;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const FName Name = RealmBaySalt::Variant(**It);
		if (!Name.IsNone())
		{
			Groups.FindOrAdd(Name).Add(It->GetStaticMeshComponent());
		}
	}
	if (Groups.IsEmpty())
	{
		return;
	}
	auto* Field = World->SpawnActor<ARealmBaySaltVisual>();
	if (!Field)
	{
		return;
	}
	for (const auto& Group : Groups)
	{
		const FString Key = TEXT("BAY_Salt_") + Group.Key.ToString();
		const FString Path = TEXT("/Game/Environment/Bay/BaySalt/") + Key + TEXT(".") + Key;
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			Field->Destroy();
			return;
		}
		auto* Batch = NewObject<UInstancedStaticMeshComponent>(Field);
		Batch->SetupAttachment(Field->GetRootComponent());
		Batch->SetStaticMesh(Asset);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetGenerateOverlapEvents(false);
		Batch->SetCanEverAffectNavigation(false);
		Batch->ComponentTags.Add(Group.Key);
		Batch->PreAllocateInstancesMemory(Group.Value.Num());
		for (const auto* Surface : Group.Value)
		{
			const FVector Base = Surface->GetComponentLocation() - FVector(0.,0.,3.);
			Batch->AddInstance(FTransform(Base));
		}
		Batch->RegisterComponent();
		if (!Batch->IsRegistered() || Batch->GetInstanceCount() != Group.Value.Num())
		{
			Field->Destroy();
			return;
		}
	}
	// Do not call RetireProxies here. Ground orders still hit the original sheets.
	for (const auto& Group : Groups)
	{
		for (auto* Surface : Group.Value)
		{
			Surface->SetVisibility(false);
			Surface->GetOwner()->SetActorHiddenInGame(true);
		}
	}
}
