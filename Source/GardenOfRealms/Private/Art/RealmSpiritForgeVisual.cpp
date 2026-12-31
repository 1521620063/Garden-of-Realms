#include "Art/RealmSpiritForgeVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmSpiritForgeVisual::URealmSpiritForgeVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSpiritForgeVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmSpiritForgeVisual>() || Assemble(Site, Color));
}

URealmSpiritForgeVisual* URealmSpiritForgeVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TArray<FString> Names = {TEXT("Base"), TEXT("Frame"), TEXT("Hammer"), TEXT("Handle"),
		TEXT("Wing0"), TEXT("Wing1"), TEXT("Furnace"), TEXT("Billet"), TEXT("Door0"),
		TEXT("Door1"), TEXT("Fire"), TEXT("Anvil")};
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/SpiritForge/TAI_B07_%s.TAI_B07_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmSpiritForgeVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, FVector Pivot, const TCHAR* Tag = nullptr)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetRelativeLocation(Pivot);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(Tag ? FName(Tag) : FName(*(FString(TEXT("Forge")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	// Span the rear of the anvil, leaving the strike visible from the default camera.
	Rig->Frame = Piece(TEXT("Frame"),{159.,-36.,38.});
	Rig->Frame->SetRelativeRotation(FRotator(0.,90.,0.));
	Rig->Frame->SetRelativeScale3D({.79,.68,1.});
	Rig->Arm = Piece(TEXT("Handle"),{159.,-36.,541.},TEXT("ForgeArm"));
	Rig->Arm->SetRelativeRotation(FRotator(-90.,0.,0.));
	Rig->Arm->SetRelativeScale3D({1.,1.,159. / 191.});
	Rig->Handle = Piece(TEXT("Handle"),{0.,-36.,541.});
	Rig->Hammer = Piece(TEXT("Hammer"),{0.,-36.,304.});
	Rig->Hammer->SetRelativeRotation(FRotator(0.,90.,0.));
	Rig->Hammer->SetRelativeScale3D({.77,1.,1.});
	Rig->Furnace = Piece(TEXT("Furnace"),{0.,-233.,38.});
	Rig->Fire = Piece(TEXT("Fire"),{0.,-154.,164.});
	Rig->Billet = Piece(TEXT("Billet"),{0.,-36.,151.});
	Piece(TEXT("Anvil"),{0.,-36.,38.});
	Rig->Fire->SetVisibility(false);
	Rig->Billet->SetVisibility(false);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const FString Suffix = FString::FromInt(I);
		Rig->Wings.Add(Piece(TEXT("Wing") + Suffix,{Side * 347.,-25.,38.}));
		Rig->Doors.Add(Piece(TEXT("Door") + Suffix,{Side * 171.,184.,44.}));
	}
	return Rig;
}

void URealmSpiritForgeVisual::Pose(double Seconds, bool bOwner, bool bDamaged, const FRealmProductionJob* Job)
{
	Clock += Seconds;
	const double Age = !bOwner || Job ? 2. : Clock;
	const double Raise = FMath::SmoothStep(0.,.54,Age);
	const double Hang = FMath::SmoothStep(.54,1.,Age);
	Frame->SetRelativeScale3D({.79,.68,.06 + .94 * Raise});
	Arm->SetRelativeLocation(Frame->GetRelativeTransform().TransformPosition({0.,0.,503.}));
	Furnace->SetRelativeScale3D({1.,1.,Raise * (bDamaged ? .75 : .99) + .01});

	// Use the authoritative paid steps for the stroke so a stalled line cannot keep forging.
	const int32 Steps = Job ? Job->Steps : 0;
	const int32 Remaining = Job ? Job->Duration - Steps : 0;
	const bool bWorking = Job && Steps > 0 && Remaining > 18;
	const bool bDelivering = Job && Remaining <= 18;
	const double Feed = FMath::SmoothStep(0.,22.,double(Steps));
	const double Phase = FMath::Max(0,Steps - 22) % 24;
	const double Strike = bWorking ? FMath::SmoothStep(2.,8.,Phase) * (1. - FMath::SmoothStep(10.,21.,Phase)) : 0.;
	const double Sway = Job ? 0. : 3.4 * FMath::Sin(Clock * 1.62);
	const FRotator Swing(0.,0.,Sway);
	const FVector Pivot(0.,-36.,541.);
	const double Reach = FMath::Lerp(310.,237.,Hang) + 63. * Strike;
	Handle->SetVisibility(Age > .54);
	Hammer->SetVisibility(Age > .54);
	Handle->SetRelativeRotation(Swing);
	Handle->SetRelativeScale3D({1.,1.,(Reach - 46.) / 191.});
	Hammer->SetRelativeLocationAndRotation(Pivot + Swing.RotateVector({0.,0.,-Reach}),
		Swing.Quaternion() * FRotator(0.,90.,0.).Quaternion());
	Billet->SetVisibility(bWorking);
	Billet->SetRelativeLocation({0.,-154. + 118. * Feed,151.});
	Fire->SetVisibility(bWorking && !Job->bPaused && !Job->bNeedsFunds);
	Fire->SetRelativeScale3D({1.,1.,.77 + .23 * Strike});

	Opening = FMath::FInterpConstantTo(Opening,bDelivering ? 1. : 0.,Seconds,2.15);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Build = FMath::SmoothStep(1. + .13 * I,1.75 + .13 * I,Age);
		Wings[I]->SetRelativeScale3D({1.,1.,.015 + .985 * Build});
		Doors[I]->SetRelativeScale3D({1.,1.,.015 + .985 * Build});
		Doors[I]->SetRelativeRotation(FRotator(0.,-Side * 88. * Opening,0.));
	}
}

void URealmSpiritForgeVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Drop = FMath::Clamp(Fall / .58,0.,1.);
	const double Cave = FMath::SmoothStep(.22,.95,Fall);
	Handle->SetRelativeLocationAndRotation({121. * Drop,44. * Drop - 36.,541. - 442. * Drop * Drop},
		FRotator(94. * Drop,0.,0.));
	Hammer->SetRelativeLocationAndRotation({0.,-36.,304. - 81. * Drop * Drop},FRotator(0.,90. + 17. * Drop,0.));
	Furnace->SetRelativeScale3D({1.,1.,.76 - .68 * Cave});
	Frame->SetRelativeRotation(FRotator(0.,90.,-22. * Cave));
	Arm->SetRelativeLocationAndRotation(Frame->GetRelativeTransform().TransformPosition({0.,0.,503.}),
		FRotator(-90. + 22. * Cave,0.,0.));
	for (int32 I = 0; I < 2; ++I)
	{
		Wings[I]->SetRelativeRotation(FRotator((I ? 24. : -24.) * Cave,0.,0.));
		Doors[I]->SetRelativeRotation(FRotator(0.,(I ? -1. : 1.) * 88. * Opening,78. * Cave));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.08,1.58,Fall)));
}

void URealmSpiritForgeVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	const uint32 Id = Site->GetEntityId();
	const FRealmProductionJob* Job = nullptr;
	bool bDamaged = Site->GetHealth() < Site->GetMaxHealth();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		if (Lines)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
		}
	}
	else
	{
		const auto& Rows = Player->BattleView().Entities;
		const auto* Row = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			Fire->SetVisibility(false);
			Billet->SetVisibility(false);
			return;
		}
		bDamaged = Row->Health < Row->MaxHealth;
		if (bOwner && !Row->Jobs.IsEmpty())
		{
			Job = &Row->Jobs[0];
		}
	}
	Pose(Seconds,bOwner,bDamaged,Job);
}

void URealmSpiritForgeVisual::Wreck()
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
	Rig->Opening = Opening;
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("ForgeRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
