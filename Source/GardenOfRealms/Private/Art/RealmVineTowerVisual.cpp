#include "Art/RealmVineTowerVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmVineTowerVisual::URealmVineTowerVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmVineTowerVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmVineTowerVisual>() || Assemble(Site, Color));
}

URealmVineTowerVisual* URealmVineTowerVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TArray<FString> Names = {TEXT("Base"), TEXT("Platform"), TEXT("Vines"), TEXT("Stock"),
		TEXT("Limbs"), TEXT("String"), TEXT("Spool"), TEXT("Bolt")};
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/VineTower/EMR_B05_%s.EMR_B05_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmVineTowerVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, FVector Pivot, USceneComponent* Parent = nullptr)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent ? Parent : Rig);
		Part->SetRelativeLocation(Pivot);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Vine")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Platform = Piece(TEXT("Platform"),{0.,0.,17.});
	Rig->Platform->SetMaterialByName(TEXT("lamp"),Color);
	Rig->Vines = Piece(TEXT("Vines"),{0.,0.,17.});
	Rig->Stock = Piece(TEXT("Stock"),{0.,0.,120.});
	Rig->Limbs = Piece(TEXT("Limbs"),{87.,0.,34.},Rig->Stock);
	Rig->String = Piece(TEXT("String"),{24.,0.,39.},Rig->Stock);
	Rig->Spool = Piece(TEXT("Spool"),{-104.,0.,19.},Rig->Stock);
	Rig->Bolt = Piece(TEXT("Bolt"),{-78.,0.,39.},Rig->Stock);
	return Rig;
}

void URealmVineTowerVisual::Dock()
{
	Follow = 0;
	PreviousShot = 0;
	SinceShot = 2.;
	Bolt->SetRelativeLocation({-78.,0.,39.});
	Bolt->SetVisibility(true);
	Stock->SetRelativeRotation(FRotator::ZeroRotator);
	String->SetRelativeLocation({24.,0.,39.});
	String->SetRelativeScale3D(FVector::OneVector);
	Limbs->SetRelativeScale3D(FVector::OneVector);
	Spool->SetRelativeRotation(FRotator::ZeroRotator);
}

void URealmVineTowerVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
		Dock();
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
			Dock();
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

	Age += Seconds;
	Shake = Health < LastHealth ? .53 : FMath::Max(0.,Shake - Seconds);
	LastHealth = Health;
	const bool bObserved = ShotTarget && Point.IsSet();
	if (Site->GetOwnerSeat() != Player->GetSeatId() || bObserved)
	{
		Age = FMath::Max(1.2, Age);
	}
	SinceShot = bObserved && ShotTarget != PreviousShot ? 0. : SinceShot + Seconds;
	PreviousShot = bObserved ? ShotTarget : 0;
	if (bObserved)
	{
		Follow = ShotTarget;
	}
	if (!Point.IsSet() || SinceShot > 1.08 || FVector::DistSquared2D(Point.GetValue(), Site->GetActorLocation()) > FMath::Square(1700.))
	{
		Follow = 0;
		SinceShot = 2.;
	}

	const double Rise = FMath::SmoothStep(0.,.78,Age);
	const double Bind = FMath::SmoothStep(.27,1.13,Age);
	const double Kick = 9. * Shake * FMath::Sin(Shake * 34.);
	Platform->SetRelativeScale3D({1.,1.,.08 + .92 * Rise});
	Platform->SetRelativeRotation(FRotator(0.,0.,Kick));
	Vines->SetRelativeScale3D({1.,1.,.05 + .95 * Bind});
	Vines->SetRelativeRotation(Platform->GetRelativeRotation());
	const FVector Aim = Follow ? Site->GetActorTransform().InverseTransformPosition(Point.GetValue()) : FVector::ZeroVector;
	const double Heading = Follow ? Aim.Rotation().Yaw : 46. * FMath::Sin(1.49 * Age);
	Stock->SetRelativeLocationAndRotation({0.,0.,25. + 95. * Rise}, FRotator(0.,Heading,Kick));

	// The release pushes the limb tips forward. Keep both string ends on their nocks.
	const double Loose = FMath::SmoothStep(0.,.068,SinceShot) - FMath::SmoothStep(.27,.70,SinceShot);
	const double Flex = 1. - .32 * Loose;
	const double Nock = 87. - 63. * Flex;
	const double Draw = 1. - .964 * Loose;
	Limbs->SetRelativeScale3D({Flex,1.,1.});
	String->SetRelativeLocation({Nock,0.,39.});
	String->SetRelativeScale3D({Draw,1.,1.});
	Spool->SetRelativeRotation(FRotator(-360. * FMath::SmoothStep(.27,.70,SinceShot),0.,0.));

	// Only the presentation moves. Combat resolves the actual hit on its simulation step.
	const double Travel = FMath::Max(0.,Aim.Size2D() - 185.);
	const double Flight = FMath::Clamp((SinceShot - .068) / .23,0.,1.);
	const double Launch = FMath::Min(Travel, 63. * .32 + 102. * .964);
	const double Slide = SinceShot < .068 ? FMath::Min(Travel, Nock - 102. * Draw + 78.)
		: SinceShot < .39 ? FMath::Lerp(Launch,Travel,Flight) : 0.;
	Bolt->SetRelativeLocation({-78. + Slide,0.,39.});
	Bolt->SetVisibility(SinceShot < .39 || SinceShot >= .70);
}

void URealmVineTowerVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Snap = FMath::SmoothStep(0.,.19,Fall);
	const double Drop = FMath::SmoothStep(.14,1.02,Fall);
	Bolt->SetVisibility(false);
	String->SetVisibility(Snap < 1.);
	String->SetRelativeScale3D({1. - .93 * Snap,1. - .91 * Snap,1.});
	Limbs->SetRelativeScale3D({1. - .37 * Snap,1.,1.});
	Spool->SetRelativeRotation(FRotator(480. * Drop,0.,0.));
	Platform->SetRelativeLocationAndRotation({0.,62. * Drop,17. + 63. * Drop},FRotator(0.,-13. * Drop,73. * Drop));
	Vines->SetRelativeLocationAndRotation({0.,-53. * Drop,17.},FRotator(0.,31. * Drop,0.));
	Vines->SetRelativeScale3D({1. + .31 * Drop,1. + .31 * Drop,1. - .67 * Drop});
	Stock->SetRelativeLocation({-48. * Drop,108. * Drop,120. - 96. * Drop});
	Limbs->SetRelativeRotation(FRotator(0.,37. * Drop,0.));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.04,1.58,Fall)));
}

void URealmVineTowerVisual::Wreck()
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
	Rig->Stock->SetRelativeRotation(Stock->GetRelativeRotation());
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("VineRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
