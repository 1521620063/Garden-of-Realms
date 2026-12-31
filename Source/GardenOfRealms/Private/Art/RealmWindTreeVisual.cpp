#include "Art/RealmWindTreeVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmWindTreeVisual::URealmWindTreeVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmWindTreeVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmWindTreeVisual>() || Assemble(Site, Color));
}

URealmWindTreeVisual* URealmWindTreeVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TArray<FString> Names = {TEXT("Base"),TEXT("Trunk"),TEXT("Vane"),TEXT("Grip"),
		TEXT("Upper"),TEXT("Lower"),TEXT("Arrow"),TEXT("String")};
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/WindTree/EMR_B09_%s.EMR_B09_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmWindTreeVisual>(Owner);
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
		Part->ComponentTags.Add(Tag ? FName(Tag) : FName(*(FString(TEXT("Wind")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	Rig->Trunk = Piece(TEXT("Trunk"),{0.,0.,31.});
	Rig->Vane = Piece(TEXT("Vane"),{0.,0.,736.});
	Rig->Grip = Piece(TEXT("Grip"),{0.,0.,440.});
	Rig->Upper = Piece(TEXT("Upper"),{0.,0.,440.});
	Rig->Lower = Piece(TEXT("Lower"),{0.,0.,440.});
	Rig->Arrow = Piece(TEXT("Arrow"),{-80.,0.,440.});
	Rig->StringUpper = Piece(TEXT("String"),FVector::ZeroVector,TEXT("WindStringUpper"));
	Rig->StringLower = Piece(TEXT("String"),FVector::ZeroVector,TEXT("WindStringLower"));
	Rig->ResetAim();
	return Rig;
}

void URealmWindTreeVisual::PoseBow(const FRotator& Aim, double Draw, bool bLoaded)
{
	const FQuat Rotation = Aim.Quaternion();
	Grip->SetRelativeRotation(Rotation);
	const FVector Pivot = Grip->GetRelativeLocation();
	const FVector Nock = Pivot - Aim.Vector() * (80. + 73. * Draw);
	Arrow->SetRelativeLocationAndRotation(Nock,Rotation);
	Arrow->SetVisibility(bLoaded && Grip->IsVisible());
	// Rotate each limb about the grip, then span from the moving nock to its physical notch.
	auto Bend = [&](UStaticMeshComponent* Limb, UStaticMeshComponent* String, double Sign)
	{
		Limb->SetRelativeLocationAndRotation(Pivot,Rotation * FRotator(Sign * 16. * Draw,0.,0.).Quaternion());
		const FVector End = GetComponentTransform().InverseTransformPosition(Limb->GetSocketLocation(TEXT("Notch")));
		const FVector Span = End - Nock;
		String->SetRelativeLocationAndRotation(Nock,FQuat::FindBetweenNormals(FVector::UpVector,Span.GetSafeNormal()));
		String->SetRelativeScale3D({1.,1.,Span.Size() / 100.});
	};
	Bend(Upper,StringUpper,1.);
	Bend(Lower,StringLower,-1.);
}

void URealmWindTreeVisual::ResetAim()
{
	Follow = 0;
	PreviousShot = 0;
	SinceShot = 2.;
	PoseBow(FRotator::ZeroRotator,0.,true);
}

void URealmWindTreeVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
	const double Build = .01 + .99 * FMath::SmoothStep(0.,1.35,Age);
	Trunk->SetRelativeScale3D({1.,1.,Build});
	Grip->SetRelativeLocation({0.,0.,31. + 409. * Build});
	for (auto* Part : {Grip.Get(), Upper.Get(), Lower.Get(), StringUpper.Get(), StringLower.Get()})
	{
		Part->SetVisibility(Age > .68);
	}
	Shake = Health < LastHealth ? .42 : FMath::Max(0.,Shake - Seconds);
	LastHealth = Health;
	Vane->SetVisibility(Age > 1.12);
	Vane->SetRelativeLocationAndRotation({0.,0.,31. + 705. * Build},
		FRotator(47. * Shake * FMath::Sin(Shake * 28.),Age * 88.,0.));

	const double Pull = FMath::SmoothStep(0.,.21,SinceShot) * (1. - FMath::SmoothStep(.33,.43,SinceShot));
	const double Rebound = FMath::SmoothStep(.41,.47,SinceShot) * (1. - FMath::SmoothStep(.47,.64,SinceShot));
	FRotator Aim = FRotator::ZeroRotator;
	if (Follow && Point)
	{
		const FVector Target = Site->GetActorTransform().InverseTransformPosition(Point.GetValue());
		Aim = (Target - Grip->GetRelativeLocation()).Rotation();
	}
	PoseBow(Aim,Pull - .18 * Rebound,SinceShot < .41 || SinceShot >= .69);
}

void URealmWindTreeVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Split = FMath::SmoothStep(0.,.74,Fall);
	const double Drop = FMath::Clamp((Fall - .14) / 1.08,0.,1.);
	const double Sink = FMath::SmoothStep(.34,1.29,Fall);
	Trunk->SetRelativeScale3D({1.,1.,1. - .92 * Sink});
	Grip->SetRelativeLocation({0.,0.,440. - 380. * Sink});
	Vane->SetRelativeLocationAndRotation({123. * Drop,-98. * Drop,736. - 675. * Drop * Drop},
		FRotator(132. * Drop,213. * Drop,0.));
	Upper->SetRelativeLocationAndRotation({0.,147. * Split,440. - 391. * Sink},FRotator(0.,0.,69. * Split));
	Lower->SetRelativeLocationAndRotation({0.,-127. * Split,440. - 363. * Sink},FRotator(0.,0.,82. * Split));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.31,1.79,Fall)));
}

void URealmWindTreeVisual::Wreck()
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
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("slate"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Arrow->SetVisibility(false);
	Rig->StringUpper->SetVisibility(false);
	Rig->StringLower->SetVisibility(false);
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("WindRemnant"));
	Shell->SetLifeSpan(1.85f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
