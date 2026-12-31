#include "Art/RealmObservatoryVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmAbilityResolver.h"
#include "Commands/RealmPlayerController.h"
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
	return Assemble(Site, Color) != nullptr;
}

URealmObservatoryVisual* URealmObservatoryVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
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
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmObservatoryVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, USceneComponent* Parent, FVector Offset, int32 Index = INDEX_NONE)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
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
	// Inherit heading and pivot movement without stretching the tube during assembly.
	Rig->Scope->SetAbsolute(false, false, true);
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
	return Rig;
}

URealmObservatoryVisual::URealmObservatoryVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void URealmObservatoryVisual::ShowBatches(int32 Remaining)
{
	Remaining = FMath::Clamp(Remaining, 0, Marks.Num());
	if (Remaining == RemainingBatches)
	{
		return;
	}
	// A late observer can join during a salvo. Never infer private research from a partial warning.
	if (Remaining > RemainingBatches)
	{
		const int32 Divisions = FMath::Max(5, Remaining);
		for (int32 I = 0; I < Divisions; ++I)
		{
			const FRotator Slot(0., 360. * I / Divisions, 0.);
			Marks[I]->SetRelativeLocationAndRotation(Slot.RotateVector(FVector(284.,0.,18.)), Slot);
		}
	}
	RemainingBatches = Remaining;
	for (int32 I = 0; I < Marks.Num(); ++I)
	{
		Marks[I]->SetVisibility(I < Remaining);
	}
}

void URealmObservatoryVisual::Present(double Seconds, const TArray<FRealmAreaCue>& Areas, bool bDamaged)
{
	Clock += Seconds;
	// One Arcane seat per battle. Read only the public area, never a caster ID or hit list.
	const auto* Stars = Areas.FindByPredicate([](const FRealmAreaCue& Area)
	{
		return Area.Ability == TEXT("ARC_A17") && Area.Pulses > 0;
	});
	if (Stars)
	{
		Clock = FMath::Max(Clock, 2.2);
	}
	const double Join = FMath::SmoothStep(0., .91, Clock);
	const double Lift = FMath::SmoothStep(.47, 1.85, Clock);
	const double Hub = 244. + 290. * Lift;
	Orbit->SetRelativeLocationAndRotation({0.,0.,130. + 117. * (1. - Join)}, FRotator(0.,65. * (1. - Join),0.));
	Dial->SetRelativeLocationAndRotation({0.,0.,148. + 58. * (1. - Join)},
		FRotator(0., Stars ? 0. : -35. * (1. - Join) + 13. * FMath::Sin(Clock * .61),0.));
	Fork->SetRelativeScale3D({1.,1.,(Hub - 163.) / 371.});
	Scope->SetWorldScale3D(FVector(.25 + .75 * Lift));
	const double Yaw = Stars ? (Stars->Center - GetOwner()->GetActorLocation()).Rotation().Yaw
		: 74. + 34. * FMath::Sin(Clock * .81);
	Bearing = FMath::FixedTurn(Bearing, Yaw, Seconds * 210.);
	const double Pitch = bDamaged ? -18. : Stars ? 4. : 6. * FMath::Sin(Clock * 1.24);
	Elevation = FMath::Lerp(-51., Pitch, Lift);
	Fork->SetRelativeRotation(FRotator(0.,Bearing,0.));
	Scope->SetRelativeRotation(FRotator(Elevation,0.,bDamaged ? 8. : 0.));
	ShowBatches(Stars ? Stars->Pulses : 0);
}

void URealmObservatoryVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, TickType, Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || bReleased || Site->IsHidden())
	{
		ShowBatches(0);
		return;
	}
	const auto& View = Player->BattleView();
	bool bDamaged = Site->GetHealth() <= Site->GetMaxHealth() / 2;
	if (GetNetMode() != NM_Standalone)
	{
		const auto* Row = View.Entities.FindByPredicate([Site](const auto& Item) { return Item.Id == Site->GetEntityId(); });
		if (!Row || Row->bRemembered)
		{
			ShowBatches(0);
			return;
		}
		bDamaged = Row->Health <= Row->MaxHealth / 2;
	}
	if (Player->GetSeatId() != Site->GetOwnerSeat())
	{
		Clock = FMath::Max(Clock, 2.2);
	}
	Present(Seconds, View.Areas, bDamaged);
}

void URealmObservatoryVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Drop = FMath::SmoothStep(.16, 1.14, Fall);
	Scope->SetRelativeRotation(FRotator(FMath::Lerp(Elevation,-78.,Drop),0.,12. * Drop));
	for (int32 I = 0; I < Lenses.Num(); ++I)
	{
		const double T = FMath::Clamp((Fall - .035 * I) / 1.08, 0., 1.);
		const double A = FMath::DegreesToRadians(Bearing - 45. - 90. * I);
		Lenses[I]->SetRelativeLocationAndRotation(LensOrigin + FVector(
			245. * T * FMath::Cos(A), 245. * T * FMath::Sin(A),
			143. * T - (LensOrigin.Z + 38.) * T * T),
			LensRotation + FRotator(T * 107., T * (76. + I * 27.), -88. * T));
	}
	const double Fade = 1. - FMath::SmoothStep(1.25, 1.72, Fall);
	SetRelativeScale3D(FVector(Fade));
	Scope->SetWorldScale3D(FVector(ScopeSize * Fade));
}

void URealmObservatoryVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || bReleased || Site->IsHidden() || !Site->IsVisibleTo(Player->GetSeatId()))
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
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("indigo"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Bearing = Bearing;
	Rig->Elevation = Elevation;
	Rig->ScopeSize = Scope->GetComponentTransform().GetScale3D().X;
	Rig->Fork->SetRelativeTransform(Fork->GetRelativeTransform());
	Rig->Scope->SetRelativeTransform(Scope->GetRelativeTransform());
	Rig->Orbit->SetRelativeTransform(Orbit->GetRelativeTransform());
	Rig->Dial->SetRelativeTransform(Dial->GetRelativeTransform());
	for (auto& Lens : Rig->Lenses)
	{
		Lens->AttachToComponent(Rig, FAttachmentTransformRules::KeepWorldTransform);
	}
	Rig->LensOrigin = Rig->Lenses[0]->GetRelativeLocation();
	Rig->LensRotation = Rig->Lenses[0]->GetRelativeRotation();
	Rig->Fall = 0.;
	Shell->Tags.Add(TEXT("ObservatoryRemnant"));
	Shell->SetLifeSpan(1.82f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
