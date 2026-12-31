#include "Art/RealmObservatoryVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

bool URealmObservatoryVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	if (!Site || Site->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Site->FindComponentByClass<URealmObservatoryVisual>())
	{
		return true;
	}
	const TArray<FString> Names = {TEXT("Base"), TEXT("Orbit"), TEXT("Dial"), TEXT("Fork"), TEXT("Scope"),
		TEXT("Lens0"), TEXT("Lens1"), TEXT("Lens2"), TEXT("Lens3"), TEXT("Mark")};
	TMap<FString, UStaticMesh*> Meshes;
	for (const FString& Name : Names)
	{
		const FString Key = TEXT("ARC_B12_") + Name;
		const FString Path = TEXT("/Game/Civilizations/Arcane/Observatory/") + Key + TEXT(".") + Key;
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return false;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmObservatoryVisual>(Site);
	Rig->SetupAttachment(Site->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, USceneComponent* Parent, FVector Offset, int32 Index = INDEX_NONE)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Site);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation(Offset);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		const FString Suffix = Index == INDEX_NONE ? FString() : FString::FromInt(Index);
		Part->ComponentTags.Add(FName(*(TEXT("Observatory") + Name + Suffix)));
		if (Name == TEXT("Mark"))
		{
			Part->SetVisibility(false);
		}
		else if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), Rig, FVector::ZeroVector);
	Rig->Orbit = Piece(TEXT("Orbit"), Rig, {0.,0.,130.});
	Rig->Dial = Piece(TEXT("Dial"), Rig, {0.,0.,148.});
	Rig->Fork = Piece(TEXT("Fork"), Rig, {0.,0.,163.});
	Rig->Scope = Piece(TEXT("Scope"), Rig->Fork, {0.,0.,371.});
	for (int32 I = 0; I < 4; ++I)
	{
		Rig->Lenses.Add(Piece(FString::Printf(TEXT("Lens%d"), I), Rig->Scope, {288.6,0.,384.8}));
	}
	// Six sockets accommodate the researched extra batch. Ornament on the outer orbit is independent.
	for (int32 I = 0; I < 6; ++I)
	{
		const FRotator Angle(0., 60. * I, 0.);
		auto* Mark = Piece(TEXT("Mark"), Rig->Dial, Angle.RotateVector(FVector(284.,0.,18.)), I);
		Mark->SetRelativeRotation(Angle);
		Rig->Marks.Add(Mark);
	}
	return true;
}
