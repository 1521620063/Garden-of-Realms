#include "Art/RealmSwordWardVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
	double WardLane(int32 Index)
	{
		return Index == 0 ? 0. : Index == 1 ? 86. : -86.;
	}
}

URealmSwordWardVisual::URealmSwordWardVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSwordWardVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmSwordWardVisual>() || Assemble(Site, Color));
}

URealmSwordWardVisual* URealmSwordWardVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TArray<FString> Names = {TEXT("Base"), TEXT("Patrol0"), TEXT("Patrol1")};
	for (int32 I = 0; I < 3; ++I)
	{
		for (const TCHAR* Prefix : {TEXT("Rack"), TEXT("Blade")})
		{
			Names.Add(FString::Printf(TEXT("%s%d"), Prefix, I));
		}
	}
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/SwordWard/TAI_B05_%s.TAI_B05_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmSwordWardVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("Ward")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	for (int32 I = 0; I < 3; ++I)
	{
		const FString Suffix = FString::FromInt(I);
		auto* Rack = Piece(TEXT("Rack") + Suffix,{0.,WardLane(I),58.},Rig->Base);
		Rig->Racks.Add(Rack);
		Rig->Blades.Add(Piece(TEXT("Blade") + Suffix,{0.,0.,I ? 61. : 96.},Rack));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		Rig->Patrol.Add(Piece(TEXT("Patrol") + FString::FromInt(I),{0.,0.,82.}));
	}
	return Rig;
}

void URealmSwordWardVisual::Dock()
{
	Follow = 0;
	SinceShot = 2.;
	for (int32 I = 0; I < 3; ++I)
	{
		Blades[I]->SetRelativeLocationAndRotation({0.,0.,I ? 61. : 96.},FRotator::ZeroRotator);
	}
}

void URealmSwordWardVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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

	const FVector Origin = Site->GetActorLocation();
	if (!Point || FVector::DistSquared2D(Origin,Point.GetValue()) > FMath::Square(1700.))
	{
		ShotTarget = 0;
		if (Follow)
		{
			Dock();
		}
	}
	// A shot persists across several view updates. Launch once on its leading edge.
	const bool bLaunch = ShotTarget && ShotTarget != PreviousShot;
	PreviousShot = ShotTarget;
	SinceShot = bLaunch ? 0. : SinceShot + Seconds;
	if (bLaunch)
	{
		Follow = ShotTarget;
	}
	if (SinceShot > 1.08)
	{
		Follow = 0;
	}
	Age = FMath::Max(Age + Seconds,bLaunch || Site->GetOwnerSeat() != Player->GetSeatId() ? 1. : 0.);
	const double Open = FMath::SmoothStep(.06,.9,Age);
	const FVector Aim = Follow ? Site->GetActorTransform().InverseTransformPosition(Point.GetValue()) : FVector::ZeroVector;
	const double Yaw = Follow ? Aim.Rotation().Yaw : FMath::FixedTurn(Base->GetRelativeRotation().Yaw,0.,150. * Seconds);
	Base->SetRelativeRotation(FRotator(0.,Yaw,0.));
	Shake = Health < LastHealth ? .42 : FMath::Max(0.,Shake - Seconds);
	LastHealth = Health;
	for (int32 I = 0; I < 3; ++I)
	{
		const double Lane = WardLane(I);
		const double Roll = 19. * Shake * FMath::Sin(Shake * 40. + I);
		Racks[I]->SetRelativeLocationAndRotation({0.,Lane * Open,58.},FRotator(0.,0.,Roll));
		Racks[I]->SetRelativeScale3D({1.,.24 + .76 * Open,.1 + .9 * Open});
		const double T = SinceShot - .036 * I;
		const double Flight = FMath::SmoothStep(0.,.21,T) * (1. - FMath::SmoothStep(.31,.70,T));
		const double Tip = I ? 143. : 181.;
		const double Travel = FMath::Max(0.,Aim.Size2D() - Tip);
		// Angle the flanks inward so only the points meet and the hilts stay apart.
		const double Inward = Lane * Flight * Flight;
		const double Angle = FMath::Atan2(-Inward,Tip);
		const double Forward = Tip * FMath::Cos(Angle);
		Blades[I]->SetRelativeLocationAndRotation({Flight * Travel + Tip - Forward,-Inward * (1. - Forward / Tip),I ? 61. : 96.},
			FRotator(0.,FMath::RadiansToDegrees(Angle),0.));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		Patrol[I]->SetRelativeRotation(FRotator(0.,-72. * Age,0.));
	}
}

void URealmSwordWardVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	for (int32 I = 0; I < 3; ++I)
	{
		const double T = FMath::Clamp((Fall - I * .105) / .71,0.,1.);
		const double Side = I == 2 ? -1. : 1.;
		const double Drop = T * T;
		Racks[I]->SetRelativeLocationAndRotation({-43. * T,WardLane(I) * (1. + .71 * T),58. - 32. * Drop},
			FRotator(0.,Side * (I ? 42. : -31.) * T,Side * 74. * Drop));
		Blades[I]->SetRelativeLocationAndRotation({(102. - 72. * I) * T,Side * 37. * T,
			FMath::Lerp(I ? 61. : 96.,24.,Drop)},FRotator(-10. * T,Side * 22. * T,-Side * 52. * Drop));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const double T = FMath::SmoothStep(.09 * I,.78,Fall);
		Patrol[I]->SetRelativeLocation({0.,I ? -52. * T : 52. * T,82. - 68. * T});
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.,1.54,Fall)));
}

void URealmSwordWardVisual::Wreck()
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
	Rig->Base->SetRelativeRotation(Base->GetRelativeRotation());
	for (int32 I = 0; I < 2; ++I)
	{
		Rig->Patrol[I]->SetRelativeRotation(Patrol[I]->GetRelativeRotation());
	}
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("WardRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
