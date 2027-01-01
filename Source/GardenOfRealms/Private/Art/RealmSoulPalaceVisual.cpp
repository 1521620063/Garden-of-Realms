#include "Art/RealmSoulPalaceVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmSoulPalaceVisual::URealmSoulPalaceVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSoulPalaceVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmSoulPalaceVisual>() || Assemble(Site, Color));
}

URealmSoulPalaceVisual* URealmSoulPalaceVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Hall"), TEXT("Frame"), TEXT("PaneL"), TEXT("PaneM"), TEXT("PaneR"),
		TEXT("LeafL"), TEXT("LeafR"), TEXT("Seal1"), TEXT("Seal2"), TEXT("Seal3"), TEXT("Seal4"), TEXT("Seal5"), TEXT("Beacon")
	};
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/SoulPalace/NGT_B12_%s.NGT_B12_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (!Meshes.IsEmpty() && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name)))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmSoulPalaceVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	// Face the fixed battle camera. The square footprint and the gameplay actor stay unchanged.
	Rig->SetRelativeRotation(FRotator(0., 90., 0.));
	Rig->RegisterComponent();
	auto Mount = [&](const TCHAR* Name)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		if (Rig->Base)
		{
			Part->SetRelativeLocation(Rig->Base->GetSocketTransform(Name, RTS_Component).GetLocation());
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("SoulPalace")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Mount(TEXT("Base"));
	Rig->Base->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Hall = Mount(TEXT("Hall"));
	Rig->Frame = Mount(TEXT("Frame"));
	Rig->LeafL = Mount(TEXT("LeafL"));
	Rig->LeafR = Mount(TEXT("LeafR"));
	Rig->Spine = Rig->LeafL->GetRelativeLocation();
	Rig->Beacon = Mount(TEXT("Beacon"));
	for (const auto* Name : {TEXT("PaneL"), TEXT("PaneM"), TEXT("PaneR")})
	{
		Rig->Panes.Add(Mount(Name));
		Rig->Panes.Last()->SetVisibility(false);
	}
	for (const auto* Name : {TEXT("Seal1"), TEXT("Seal2"), TEXT("Seal3"), TEXT("Seal4"), TEXT("Seal5")})
	{
		Rig->Seals.Add(Mount(Name));
		Rig->Seals.Last()->SetVisibility(false);
	}
	return Rig;
}

void URealmSoulPalaceVisual::Pose(double Seconds, bool bOwner, int32 Health, int32 Cooldown, const FRealmTowerCue& Cue)
{
	Age = FMath::Max(Age + Seconds, bOwner && !Cue.PalaceSteps ? 0. : 2.);
	Shake = Health < LastHealth ? .55 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	Hall->SetRelativeScale3D({1., 1., .04 + .96 * FMath::SmoothStep(0., 1., Age)});
	Hall->SetRelativeRotation(FRotator(0., 0., 7. * Shake * FMath::Sin(32. * Shake)));
	Frame->SetVisibility(Age >= 1.);
	Frame->SetRelativeScale3D({1., 1., .04 + .96 * FMath::SmoothStep(1., 2., Age)});
	LeafL->SetVisibility(Age >= 1.);
	LeafR->SetVisibility(Age >= 1.);
	Beacon->SetVisibility(Age >= 2.);

	// A visible window must never let an enemy estimate readiness.
	for (int32 I = 0; I < Panes.Num(); ++I)
	{
		Panes[I]->SetVisibility(bOwner && Age >= 2. && Cooldown <= (2 - I) * 1200);
	}
	const int32 Elapsed = FRealmSoulLedger::PalaceDuration - Cue.PalaceSteps;
	const double Open = FMath::SmoothStep(0., 8., double(Elapsed)) * FMath::SmoothStep(0., 9., double(Cue.PalaceSteps));
	const double Pitch = 26. * Open;
	LeafL->SetRelativeRotation(FRotator(Pitch, 0., 0.));
	LeafR->SetRelativeRotation(FRotator(-Pitch, 0., 0.));
	Beacon->SetRelativeScale3D(FVector(FMath::Lerp(1. + .06 * FMath::Sin(Age * 3.), 1.55, Open)));

	// Sample the simulation clock, including on a client that missed the first frame.
	for (int32 I = 0; I < Seals.Num(); ++I)
	{
		const int32 Start = 8 + I * 6;
		const bool bStamp = bOwner && I < Cue.SealCount && Elapsed >= Start && Elapsed < 40;
		Seals[I]->SetVisibility(bStamp);
		if (bStamp)
		{
			const double Height = 45. * (1. - FMath::SmoothStep(0., 4., double(Elapsed - Start)));
			Seals[I]->SetRelativeLocationAndRotation(Spine + FVector(0., 0., Height),
				I < 3 ? LeafL->GetRelativeRotation() : LeafR->GetRelativeRotation());
		}
	}
}

void URealmSoulPalaceVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Site || !Player || bReleased || Site->IsHidden())
	{
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	const uint32 Id = Site->GetEntityId();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		if (Civ)
		{
			Pose(Seconds, bOwner, Site->GetHealth(), bOwner ? Civ->Souls.Cooldown(Id) : 0, Civ->Souls.TowerCue(Id, Seat));
		}
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item)
	{
		return Item.Id == Id && !Item.bRemembered;
	});
	if (Row)
	{
		Pose(Seconds, bOwner, Row->Health, Row->AbilityCooldown, Row->TowerCue);
	}
	else
	{
		Pose(0., false, LastHealth, 0, {});
	}
}

void URealmSoulPalaceVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Split = FMath::SmoothStep(0., .60, Fall);
	const double Drop = FMath::SmoothStep(.25, 1., Fall);
	Beacon->SetVisibility(false);
	const FName Sockets[] = {TEXT("PaneL"), TEXT("PaneM"), TEXT("PaneR")};
	for (int32 I = 0; I < Panes.Num(); ++I)
	{
		auto* Pane = Panes[I].Get();
		const double Side = I - 1.;
		const FVector Origin = Base->GetSocketTransform(Sockets[I], RTS_Component).GetLocation();
		Pane->SetVisibility(Fall < 1.);
		Pane->SetRelativeLocationAndRotation(Origin + FVector(92. * Side * Split, 112. * Split, 34. * Split - 405. * Drop),
			FRotator(62. * Side * Split, 0., I == 1 ? 24. * Split : 0.));
		Pane->SetRelativeScale3D(FVector(1. - .84 * Drop));
	}
	const double Pitch = FMath::Lerp(InitialPitch, -55., FMath::SmoothStep(.12, .85, Fall));
	LeafL->SetRelativeRotation(FRotator(Pitch, 0., 0.));
	LeafR->SetRelativeRotation(FRotator(-Pitch, 0., 0.));
	Frame->SetRelativeScale3D({1., 1., 1. - .97 * FMath::SmoothStep(.55, 1.2, Fall)});
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.2, 1.78, Fall)));
}

void URealmSoulPalaceVisual::Wreck()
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
	Shell->SetActorTransform(Site->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->InitialPitch = LeafL->GetRelativeRotation().Pitch;
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("SoulPalaceRemnant"));
	Shell->SetLifeSpan(1.85f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
