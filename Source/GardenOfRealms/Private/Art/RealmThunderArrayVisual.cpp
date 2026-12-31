#include "Art/RealmThunderArrayVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmThunderArrayVisual::URealmThunderArrayVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmThunderArrayVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmThunderArrayVisual>() || Assemble(Site, Color));
}

URealmThunderArrayVisual* URealmThunderArrayVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TArray<FString> Names = {TEXT("Base"), TEXT("Pier"), TEXT("Ring"), TEXT("Spindle")};
	for (int32 I = 0; I < 6; ++I)
	{
		Names.Add(FString::Printf(TEXT("Needle%d"),I));
	}
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/ThunderArray/TAI_B09_%s.TAI_B09_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmThunderArrayVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("Thunder")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	Rig->Pier = Piece(TEXT("Pier"),{0.,0.,64.});
	Rig->Ring = Piece(TEXT("Ring"),{0.,0.,335.});
	Rig->Spindle = Piece(TEXT("Spindle"),{0.,0.,356.});
	for (int32 I = 0; I < 6; ++I)
	{
		const double Angle = FMath::DegreesToRadians(-15. - 60. * I);
		Rig->Needles.Add(Piece(FString::Printf(TEXT("Needle%d"),I),
			{131. * FMath::Cos(Angle),131. * FMath::Sin(Angle),393.}));
	}
	return Rig;
}

void URealmThunderArrayVisual::ResetAim()
{
	Follow = 0;
	PreviousShot = 0;
	SinceShot = 2.;
	Spindle->SetRelativeRotation(FQuat::Identity);
	for (auto& Needle : Needles)
	{
		Needle->SetRelativeRotation(FQuat::Identity);
	}
}

void URealmThunderArrayVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
		ResetAim();
		return;
	}
	const uint32 Id = Site->GetEntityId();
	int32 Health = Site->GetHealth();
	uint32 ShotTarget = 0;
	TOptional<FVector> Point;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const uint8 Seat = Player->GetSeatId();
		const auto* Shot = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Event)
		{
			return Event.Source == Id && Fog->CanObserve(Seat, Event.Target);
		}) : nullptr;
		ShotTarget = Shot ? Shot->Target : 0;
		const uint32 VisibleId = ShotTarget ? ShotTarget : Follow;
		if (VisibleId && Fog->CanObserve(Seat, VisibleId))
		{
			if (const auto* Target = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(VisibleId))
			{
				Point = Target->GetActorLocation();
			}
		}
	}
	else
	{
		const auto& Rows = Player->BattleView().Entities;
		const auto* Row = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			ResetAim();
			return;
		}
		Health = Row->Health;
		ShotTarget = Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0];
		const uint32 VisibleId = ShotTarget ? ShotTarget : Follow;
		if (VisibleId)
		{
			if (const auto* Target = Rows.FindByPredicate([VisibleId](const auto& Item)
				{ return Item.Id == VisibleId && !Item.bRemembered; }))
			{
				Point = Target->Location;
			}
		}
	}

	const FVector Origin = Site->GetActorLocation();
	if (!Point || Point.GetValue().Z <= Origin.Z || FVector::DistSquared2D(Origin,Point.GetValue()) > FMath::Square(2300.))
	{
		ShotTarget = 0;
		if (Follow)
		{
			ResetAim();
		}
	}
	const bool bLaunch = ShotTarget && ShotTarget != PreviousShot;
	PreviousShot = ShotTarget;
	SinceShot = bLaunch ? 0. : SinceShot + Seconds;
	if (bLaunch)
	{
		Follow = ShotTarget;
	}
	if (SinceShot > .82)
	{
		Follow = 0;
	}
	Age = FMath::Max(Age + Seconds,bLaunch || Site->GetOwnerSeat() != Player->GetSeatId() ? 1.6 : 0.);
	const double Build = FMath::SmoothStep(0.,.58,Age);
	Pier->SetRelativeScale3D({1.,1.,FMath::Max(.01,Build)});
	Ring->SetRelativeLocation({0.,0.,64. + 271. * Build});
	Spindle->SetRelativeLocation({0.,0.,85. + 271. * Build});
	Spindle->SetRelativeScale3D({1.,1.,FMath::Max(.01,FMath::SmoothStep(.54,1.23,Age))});
	const double Gather = FMath::SmoothStep(0.,.18,SinceShot) * (1. - FMath::SmoothStep(.29,.52,SinceShot));
	const double Release = FMath::SmoothStep(.31,.53,SinceShot) * (1. - FMath::SmoothStep(.53,.82,SinceShot));
	const FVector Axis = FVector::UpVector;
	const FVector Local = Follow ? Site->GetActorTransform().InverseTransformPosition(Point.GetValue()) : FVector::ZeroVector;
	const FVector Direction = (Local - FVector(0.,0.,356.)).GetSafeNormal();
	const FVector Tilt = Direction * (.53 * Gather);
	Spindle->SetRelativeRotation(FQuat::FindBetweenNormals(Axis,(Axis + Tilt).GetSafeNormal()));
	Shake = Health < LastHealth ? .38 : FMath::Max(0.,Shake - Seconds);
	LastHealth = Health;
	for (int32 I = 0; I < Needles.Num(); ++I)
	{
		auto* Needle = Needles[I].Get();
		const double Start = .59 + .086 * I;
		const double Rise = FMath::SmoothStep(Start,Start + .46,Age);
		Needle->SetVisibility(Rise > 0.);
		Needle->SetRelativeScale3D({1.,1.,FMath::Max(.01,Rise)});
		const FVector Out = Needle->GetRelativeLocation().GetSafeNormal2D();
		const double Sway = .046 * FMath::Sin(Age * 1.72 + I * UE_PI / 3.);
		const double Jolt = .41 * Shake * FMath::Sin(Shake * 35. + I);
		const double Spread = .48 * (1. - Rise) + Sway * (1. - Gather) + Jolt + .31 * Release - .19 * Gather;
		Needle->SetRelativeRotation(FQuat::FindBetweenNormals(Axis,(Axis + Tilt + Out * Spread).GetSafeNormal()));
	}
}

void URealmThunderArrayVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Sink = FMath::SmoothStep(.3,1.12,Fall);
	Spindle->SetRelativeLocation({0.,0.,356. - 240. * Sink});
	Spindle->SetRelativeScale3D({1.,1.,1. - .91 * Sink});
	Ring->SetRelativeLocation({0.,0.,335. - 240. * Sink});
	Pier->SetRelativeScale3D({1.,1.,1. - .88 * Sink});
	for (int32 I = 0; I < Needles.Num(); ++I)
	{
		auto* Needle = Needles[I].Get();
		const FVector Out = Needle->GetRelativeLocation().GetSafeNormal2D();
		const double Time = FMath::Max(0.,Fall - .045 * I);
		const double Turn = FMath::Min(2.25,Time * 3.5);
		Needle->SetRelativeLocation(Out * (131. + 110. * Time)
			+ FVector(0.,0.,FMath::Max(85.,393. + 110. * Time - 490. * Time * Time)));
		Needle->SetRelativeRotation(FQuat(FVector::CrossProduct(FVector::UpVector,Out),Turn));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.06,1.61,Fall)));
}

void URealmThunderArrayVisual::Wreck()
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
	Rig->Ring->SetMaterialByName(TEXT("lamp"),Rig->Base->GetMaterial(Rig->Base->GetMaterialIndex(TEXT("graphite"))));
	Rig->Spindle->SetRelativeRotation(Spindle->GetRelativeRotation());
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("ThunderRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
