#include "Art/RealmHeavenShrineVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmAbilityResolver.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmHeavenShrineVisual::URealmHeavenShrineVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmHeavenShrineVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmHeavenShrineVisual>() || Assemble(Site, Color));
}

URealmHeavenShrineVisual* URealmHeavenShrineVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TArray<FString> Names = {TEXT("Base"), TEXT("Sword"), TEXT("Dais"),
		TEXT("PillarL"), TEXT("PillarR"), TEXT("BannerL"), TEXT("BannerR"),
		TEXT("Seal0"), TEXT("Seal1"), TEXT("Seal2"), TEXT("Seal3")};
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/HeavenShrine/TAI_B12_%s.TAI_B12_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmHeavenShrineVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, FVector Pivot)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetRelativeLocation(Pivot);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Shrine")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	Rig->Dais = Piece(TEXT("Dais"), {0., 0., 58.});
	Rig->Sword = Piece(TEXT("Sword"), {0., 0., 464.});
	for (double Side : {1., -1.})
	{
		Rig->Pillars.Add(Piece(Side > 0. ? TEXT("PillarL") : TEXT("PillarR"), {65., Side * 325., 58.}));
		Rig->Banners.Add(Piece(Side > 0. ? TEXT("BannerL") : TEXT("BannerR"), {65., Side * 325., 812.}));
	}
	for (int32 I = 0; I < 4; ++I)
	{
		auto* Seal = Piece(FString::Printf(TEXT("Seal%d"), I), {-252., (1.5 - I) * 117., 74.});
		Seal->SetVisibility(false);
		Rig->Seals.Add(Seal);
	}
	return Rig;
}

void URealmHeavenShrineVisual::ShowSeals(int32 Remaining, bool bFlash)
{
	for (int32 I = 0; I < Seals.Num(); ++I)
	{
		Seals[I]->SetVisibility(I < Remaining);
	}
	const int32 Slot = Sword->GetMaterialIndex(TEXT("silk"));
	UMaterialInterface* Light = Seals[0]->GetMaterial(Seals[0]->GetMaterialIndex(TEXT("lamp")));
	UMaterialInterface* Pale = Sword->GetStaticMesh()->GetMaterial(Slot);
	if (Sword->GetMaterial(Slot) != (bFlash ? Light : Pale))
	{
		Sword->SetMaterial(Slot, bFlash ? Light : Pale);
		Sword->SetMaterialByName(TEXT("ceramic"), bFlash ? Light :
			Sword->GetStaticMesh()->GetMaterial(Sword->GetMaterialIndex(TEXT("ceramic"))));
	}
}

void URealmHeavenShrineVisual::Present(double Seconds, const FRealmAreaCue* Cue, bool bDamaged)
{
	Clock += Clock < 2. ? FMath::Min(Seconds, .12) : Seconds;
	if (Cue)
	{
		Clock = FMath::Max(Clock, 2.2);
	}
	const double Raise = FMath::SmoothStep(0., 1., Clock);
	const double Seat = FMath::SmoothStep(.5, 1.35, Clock);
	const double Mount = FMath::SmoothStep(1.35, 2.1, Clock);
	Dais->SetRelativeScale3D({1., 1., FMath::Max(.01, Seat)});
	Dais->SetVisibility(Seat > 0.);
	const double Wind = 5. + 7. * FMath::Sin(Clock * 2.7);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		Pillars[I]->SetRelativeScale3D({1., 1., FMath::Max(.01, Raise)});
		Banners[I]->SetVisibility(Raise > .52);
		Banners[I]->SetRelativeLocationAndRotation({65., Side * 325., 58. + Raise * 754.},
			FRotator(3. * FMath::Sin(Clock * 4. + I) - (bDamaged ? 24. : 0.), Wind, 0.));
	}
	Sword->SetVisibility(Mount > 0.);
	Sword->SetRelativeScale3D(FVector(FMath::Max(.01, Mount)));
	Tilt = FMath::FInterpConstantTo(Tilt, Cue ? 0. : 16., Seconds, 52.);
	Sword->SetRelativeLocationAndRotation({0., 0., 464. + (1. - Mount) * 210.},
		FRotator(0., 0., Tilt));

	// Only the public warning drives the shrine. Pulses decreases at each actual impact.
	const int32 Remaining = Cue ? Cue->Pulses : 0;
	Flash = Previous == Remaining + 1 ? .26 : FMath::Max(0., Flash - Seconds);
	Previous = Remaining;
	ShowSeals(Remaining, Flash > 0.);
}

void URealmHeavenShrineVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Lean = FMath::SmoothStep(.12, 1.15, Fall);
	const double Drop = FMath::SmoothStep(0., .98, Fall);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		Pillars[I]->SetRelativeRotation(FRotator(0., 0., -Side * 19. * Lean));
		Banners[I]->SetRelativeLocationAndRotation({65. + 126. * Drop, Side * (325. + 86. * Drop),
			FMath::Max(44., 812. - 490. * Fall * Fall)}, FRotator(-46. * Drop, Side * 73. * Drop, 85. * Drop));
	}
	Sword->SetRelativeLocationAndRotation({0., 0., 464. - 388. * Drop}, FRotator(90. * Drop, 0., Tilt * (1. - Drop)));
	Dais->SetRelativeScale3D({1., 1., 1. - .92 * Drop});
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.36, 1.92, Fall)));
}

void URealmHeavenShrineVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds,Tick,Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		Previous = 0;
		Flash = 0.;
		ShowSeals(0, false);
		return;
	}
	const auto& View = Player->BattleView();
	bool bDamaged = Site->GetHealth() <= Site->GetMaxHealth() / 2;
	if (GetNetMode() != NM_Standalone)
	{
		const auto* Row = View.Entities.FindByPredicate([Site](const auto& Item) { return Item.Id == Site->GetEntityId(); });
		if (!Row || Row->bRemembered)
		{
			Previous = 0;
			Flash = 0.;
			ShowSeals(0, false);
			return;
		}
		bDamaged = Row->Health <= Row->MaxHealth / 2;
	}
	if (Player->GetSeatId() != Site->GetOwnerSeat())
	{
		Clock = FMath::Max(Clock, 2.2);
	}
	const auto* Cue = View.Areas.FindByPredicate([](const FRealmAreaCue& Area)
	{
		return Area.Ability == TEXT("TAI_A17") && Area.Pulses > 0;
	});
	Present(Seconds, Cue, bDamaged);
}

void URealmHeavenShrineVisual::Wreck()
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
	Rig->Tilt = Tilt;
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("ShrineRemnant"));
	Shell->SetLifeSpan(1.98f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
