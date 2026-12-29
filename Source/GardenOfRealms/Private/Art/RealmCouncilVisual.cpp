#include "Art/RealmCouncilVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

URealmCouncilVisual::URealmCouncilVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
}

bool URealmCouncilVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	if (!Site || Site->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Site->FindComponentByClass<URealmCouncilVisual>())
	{
		return true;
	}
	auto* Council = Assemble(Site, Color);
	if (Council)
	{
		Council->Present(Site->GetHealth(), Site->GetMaxHealth());
	}
	return Council != nullptr;
}

URealmCouncilVisual* URealmCouncilVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	auto Load = [](const FString& Name)
	{
		const FString Key = TEXT("EMR_B01_") + Name;
		const FString Path = TEXT("/Game/Civilizations/Emerald/Council/") + Key + TEXT(".") + Key;
		return LoadObject<UStaticMesh>(nullptr, *Path);
	};
	TArray<UStaticMesh*> Meshes = {Load(TEXT("Base")), Load(TEXT("Beacon"))};
	for (int32 I = 0; I < 5; ++I)
	{
		Meshes.Add(Load(FString::Printf(TEXT("Crown%d"), I)));
	}
	for (int32 I = 0; I < 7; ++I)
	{
		Meshes.Add(Load(FString::Printf(TEXT("Seat%d"), I)));
	}
	if (Meshes.Contains(nullptr))
	{
		return nullptr;
	}
	auto* Root = NewObject<URealmCouncilVisual>(Owner);
	Root->Team = Color;
	auto* Base = Meshes[0];
	Root->Ash = Base->GetMaterial(Base->GetMaterialIndex(TEXT("earth")));
	Root->Dry = Base->GetMaterial(Base->GetMaterialIndex(TEXT("wood")));
	Root->SetupAttachment(Owner->GetRootComponent());
	// Model +X points down the steps. Cores train scouts on the -Y side.
	Root->SetRelativeRotation(FRotator(0.,-90.,0.));
	Root->RegisterComponent();
	auto Piece = [&](int32 Index, FName Tag, FVector Pivot)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Root);
		Part->SetStaticMesh(Meshes[Index]);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetRelativeLocation(Pivot);
		Part->ComponentTags.Add(Tag);
		Part->RegisterComponent();
		return Part;
	};
	Root->Platform = Piece(0, TEXT("CouncilBase"), FVector::ZeroVector);
	Root->Platform->SetMaterialByName(TEXT("gold"), Color);
	const FVector Ring(134.,0.,171.);
	Root->Beacon = Piece(1, TEXT("CouncilBeacon"), Ring);
	for (int32 I = 0; I < 5; ++I)
	{
		Root->Crowns.Add(Piece(2 + I, TEXT("CouncilCrown"), {-202.,0.,259.}));
	}
	for (int32 I = 0; I < 7; ++I)
	{
		Root->Seats.Add(Piece(7 + I, TEXT("CouncilSeat"), Ring));
	}
	return Root;
}

void URealmCouncilVisual::Present(int32 Health, int32 MaxHealth)
{
	if (MaxHealth <= 0)
	{
		return;
	}
	const double Next = 1. - FMath::Clamp(double(Health) / MaxHealth, 0., 1.);
	if (Next > Damage)
	{
		HitTime = GetWorld()->GetTimeSeconds();
	}
	Damage = Next;
	Animate(GetWorld()->GetTimeSeconds(), 0.);
}

void URealmCouncilVisual::Extinguish()
{
	if (bReleased || GetOwner()->IsHidden() || !GetWorld()->IsGameWorld())
	{
		return;
	}
	bReleased = true;
	// The simulation must retire the core immediately. Only this local prop outlives it.
	auto* Remnant = GetWorld()->SpawnActor<AActor>();
	if (!Remnant)
	{
		return;
	}
	auto* Anchor = NewObject<USceneComponent>(Remnant);
	Remnant->SetRootComponent(Anchor);
	Anchor->RegisterComponent();
	Remnant->SetActorTransform(GetOwner()->GetActorTransform());
	auto* Visual = Assemble(Remnant, Team);
	if (!Visual)
	{
		Remnant->Destroy();
		return;
	}
	Remnant->Tags.Add(TEXT("CouncilRemnant"));
	Remnant->SetLifeSpan(2.6f);
	Visual->CollapseTime = GetWorld()->GetTimeSeconds();
	Visual->HitTime = Visual->CollapseTime;
	Visual->Damage = Damage;
	Visual->Animate(Visual->CollapseTime, 0.);
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmCouncilVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);
	if (GetOwner()->IsHidden() || bReleased)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (CollapseTime >= 0.)
	{
		Animate(Now, FMath::Clamp((Now - CollapseTime) / 1.65, 0., 1.));
	}
	else if (GetNetMode() != NM_Client)
	{
		const auto* Site = CastChecked<ARealmBuilding>(GetOwner());
		Present(Site->GetHealth(), Site->GetMaxHealth());
	}
	else
	{
		Animate(Now, 0.);
	}
}

void URealmCouncilVisual::Animate(double Time, double Loss)
{
	const double Impact = FMath::Clamp((Time - HitTime) / .42, 0., 1.);
	const double Shake = FMath::Sin(Impact * UE_DOUBLE_PI) * (1. - Impact);
	const double Fall = FMath::SmoothStep(.02, .9, Loss);
	auto Shade = [](UStaticMeshComponent* Part, FName Slot, UMaterialInterface* Override)
	{
		const int32 Index = Part->GetMaterialIndex(Slot);
		if (Index >= 0)
		{
			auto* Target = Override ? Override : Part->GetStaticMesh()->GetMaterial(Index);
			if (Part->GetMaterial(Index) != Target)
			{
				Part->SetMaterial(Index, Target);
			}
		}
	};
	for (int32 I = 0; I < Crowns.Num(); ++I)
	{
		auto* Part = Crowns[I].Get();
		const double Side = I % 2 ? 1. : -1.;
		const double Wind = FMath::Sin(1.45 * Time + I * 1.24) * (1. - Fall);
		const double Wilt = FMath::SmoothStep(.12 + .09 * I, .48 + .09 * I, Damage);
		Part->SetRelativeLocationAndRotation({-202.,0.,259. - 85. * Fall - 26. * Wilt},
			FRotator(-5. * Wilt, 0., 1.4 * Wind + Side * (10. * Shake + 14. * Fall)));
		const bool bDead = Loss > .3 + I * .12;
		Shade(Part, TEXT("bud"), bDead ? Ash.Get() : Wilt > .5 ? Dry.Get() : nullptr);
		Shade(Part, TEXT("leaf"), bDead ? Ash.Get() : nullptr);
		Shade(Part, TEXT("moss"), bDead ? Ash.Get() : nullptr);
	}
	for (int32 I = 0; I < Seats.Num(); ++I)
	{
		auto* Seat = Seats[I].Get();
		const double Close = FMath::SmoothStep(.1 + .07 * I, .52 + .07 * I, Loss);
		Seat->SetRelativeScale3D({1. - .48 * Close, 1. - .48 * Close, 1. - .68 * Close});
		Shade(Seat, TEXT("amber"), Close > .6 ? Ash.Get() : nullptr);
	}
	Beacon->SetVisibility(Loss < .82);
	Shade(Platform, TEXT("amber"), Loss > .6 ? Ash.Get() : nullptr);
	Shade(Platform, TEXT("gold"), Loss > .82 ? Ash.Get() : Team.Get());
}
