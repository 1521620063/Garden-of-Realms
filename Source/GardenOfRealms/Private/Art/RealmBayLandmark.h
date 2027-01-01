#pragma once

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"

namespace RealmBayLandmark
{
// The first piece owns the sockets. Defer retiring any map geometry until the whole kit is registered.
inline UStaticMeshComponent* AddPart(AActor& Owner, const TCHAR* Kit, const TCHAR* Part, UStaticMeshComponent* Base)
{
	const FString Path = FString::Printf(TEXT("/Game/Environment/Bay/Bay%s/BAY_%s_%s.BAY_%s_%s"), Kit, Kit, Part, Kit, Part);
	auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
	const FName Name(Part);
	if (!Asset || (Base && !Base->DoesSocketExist(Name)))
	{
		return nullptr;
	}
	auto* Piece = NewObject<UStaticMeshComponent>(&Owner);
	if (Base)
	{
		Piece->SetupAttachment(Base, Name);
	}
	else
	{
		Piece->SetupAttachment(Owner.GetRootComponent());
	}
	Piece->SetStaticMesh(Asset);
	Piece->ComponentTags.Add(Name);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetGenerateOverlapEvents(false);
	Piece->SetCanEverAffectNavigation(false);
	Piece->RegisterComponent();
	return Piece->IsRegistered() ? Piece : nullptr;
}

inline void RetireProxies(UWorld* World, bool (*Matches)(const AStaticMeshActor&))
{
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		if (Matches(**It))
		{
			It->SetActorHiddenInGame(true);
			It->GetStaticMeshComponent()->SetVisibility(false);
			It->SetActorEnableCollision(false);
		}
	}
}
}
