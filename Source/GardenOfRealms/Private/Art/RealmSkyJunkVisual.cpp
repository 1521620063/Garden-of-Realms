#include "Art/RealmSkyJunkVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

URealmSkyJunkVisual::URealmSkyJunkVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSkyJunkVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	return Unit && Unit->GetNetMode() != NM_DedicatedServer
		&& (Unit->FindComponentByClass<URealmSkyJunkVisual>() || Assemble(Unit, Color));
}

URealmSkyJunkVisual* URealmSkyJunkVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Whole = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Taixu/TAI_U11_Mesh.TAI_U11_Mesh"));
	if (!Whole)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Hull"), TEXT("Sail"), TEXT("Top"), TEXT("Pennant"),
		TEXT("Rudder"), TEXT("Bow"), TEXT("Side"), TEXT("Lid")})
	{
		const FString Key = FString(TEXT("TAI_U11_")) + Name;
		auto* Mesh = LoadObject<UStaticMesh>(nullptr,
			*FString::Printf(TEXT("/Game/Civilizations/Taixu/SkyJunk/%s.%s"), *Key, *Key));
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	const auto* Bow = Whole->FindSocket(TEXT("GunBow"));
	const auto* Side = Whole->FindSocket(TEXT("GunSide"));
	const auto* BowTip = Assets.FindChecked(TEXT("Bow"))->FindSocket(TEXT("GunBow"));
	const auto* SideTip = Assets.FindChecked(TEXT("Side"))->FindSocket(TEXT("GunSide"));
	if (!Bow || !Side || !BowTip || !SideTip)
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmSkyJunkVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Team = Color;
	Rig->Previous = Owner->GetActorLocation();
	Rig->RegisterComponent();
	auto Piece = [&](USceneComponent* Parent, const TCHAR* Name, FVector Point)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Assets.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Junk")) + Name)));
		Part->SetRelativeLocation(Point);
		Part->RegisterComponent();
		return Part;
	};
	const FVector Pivot(0.,0.,92.);
	Rig->Hull = Piece(Rig, TEXT("Hull"), Pivot);
	Rig->Sail = Piece(Rig->Hull, TEXT("Sail"), {-72.,0.,68.});
	Rig->Top = Piece(Rig->Sail, TEXT("Top"), {0.,0.,189.});
	Rig->Pennant = Piece(Rig->Hull, TEXT("Pennant"), {-72.,0.,472.});
	Rig->Rudder = Piece(Rig->Hull, TEXT("Rudder"), {-344.,0.,15.});
	Rig->Hull->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Top->SetMaterialByName(TEXT("lamp"), Color);
	Rig->BowPivot = Bow->RelativeLocation - BowTip->RelativeLocation - Pivot;
	for (int32 I = -1; I <= 1; ++I)
	{
		const FVector Gun = Rig->BowPivot + FVector(0.,47. * I,0.);
		Rig->Bows.Add(Piece(Rig->Hull, TEXT("Bow"), Gun));
		Rig->Lids.Add(Piece(Rig->Hull, TEXT("Lid"), Gun + FVector(105.,0.,20.)));
	}
	for (double Sign : {1.,-1.})
	{
		const FVector Mirror(1.,Sign,1.);
		auto* Gun = Piece(Rig->Hull, TEXT("Side"), (Side->RelativeLocation - SideTip->RelativeLocation - Pivot) * Mirror);
		Gun->SetRelativeScale3D(Mirror);
		Rig->Sides.Add(Gun);
	}
	return Rig;
}

void URealmSkyJunkVisual::Present(float Seconds, int32 Health, uint32 Target, uint16 CastHeading)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	const bool bMove = Travel.SizeSquared2D() > .01 && Travel.SizeSquared2D() < 90000.;
	Speed = bMove ? 1. : FMath::Max(0., Speed - Seconds * 4.);
	Phase = FMath::Fmod(Phase + Seconds * (2.8 + Speed), UE_DOUBLE_TWO_PI);
	ShotAge = FMath::Min(1., ShotAge + Seconds);
	SalvoAge = FMath::Min(2., SalvoAge + Seconds);
	const double OldHeading = Heading;
	if (CastHeading && !LastCast)
	{
		Heading = (CastHeading - 1) * .01;
		SalvoAge = 0.;
	}
	else if (bMove && SalvoAge > .8)
	{
		Heading = Travel.Rotation().Yaw;
	}
	LastCast = CastHeading;
	if (Target && Target != LastTarget)
	{
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Aim = Victim->GetActorLocation() + FVector(0.,0.,64.);
			ShotAge = 0.;
		}
	}
	LastTarget = Target;
	Recoil = Health > 0 && Health < PreviousHealth ? 1. : FMath::Max(0., Recoil - Seconds * 3.);
	PreviousHealth = Health;
	const double Turn = FMath::FindDeltaAngleDegrees(OldHeading, Heading);
	RudderAngle = FMath::Abs(Turn) > 2. ? FMath::Clamp(-Turn, -34., 34.) : RudderAngle * FMath::Exp(-Seconds * 5.);
	const double Wave = FMath::Sin(Phase);
	SetRelativeRotation(FRotator(0.,Heading,0.));
	Hull->SetRelativeLocationAndRotation({0.,0.,92. + 8. * Wave},
		FRotator(2. * Wave - 4. * Speed, 0., 15. * Recoil - .37 * RudderAngle));
	Rudder->SetRelativeRotation(FRotator(0., RudderAngle + 2. * Wave, 0.));
	Sail->SetRelativeRotation(FRotator(0., 7. * Wave + .42 * RudderAngle - 9. * Speed, 0.));
	Pennant->SetRelativeRotation(FRotator(3. * Wave, 16. * FMath::Sin(Phase * 2.) + RudderAngle, 0.));
	for (int32 I = 0; I < 3; ++I)
	{
		const double T = SalvoAge - I * .105;
		const double Open = FMath::SmoothStep(0., .14, T) * (1. - FMath::SmoothStep(.45, .66, T));
		const double Kick = FMath::SmoothStep(.16, .22, T) * (1. - FMath::SmoothStep(.25, .4, T));
		Lids[I]->SetRelativeRotation(FRotator(106. * Open, 0., 0.));
		Bows[I]->SetRelativeLocation(BowPivot + FVector(-21. * Kick, 47. * (I - 1), 0.));
	}
	const double PointGun = FMath::SmoothStep(0., .13, ShotAge) * (1. - FMath::SmoothStep(.34, .63, ShotAge));
	const bool bRight = FVector::DotProduct(Aim - Point, GetRightVector()) >= 0.;
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Gun = Sides[I].Get();
		const FVector Axis = I ? -FVector::RightVector : FVector::RightVector;
		const FVector Local = Hull->GetComponentQuat().UnrotateVector(Aim - Gun->GetComponentLocation());
		if (PointGun > 0. && (I == 0) == bRight && !Local.IsNearlyZero())
		{
			const FQuat AimAt = FQuat::FindBetweenNormals(Axis, Local.GetSafeNormal());
			Gun->SetRelativeRotation(FQuat::Slerp(FQuat::Identity, AimAt, PointGun));
		}
		else
		{
			Gun->SetRelativeRotation(FQuat::Identity);
		}
	}
}

void URealmSkyJunkVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(Seconds, TickType, Tick);
	if (Fall >= 0.)
	{
		Collapse(Fall + Seconds);
		return;
	}
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Player || GetOwner()->IsHidden())
	{
		return;
	}
	const auto* Unit = CastChecked<ARealmUnit>(GetOwner());
	const uint32 Id = Unit->GetEntityId();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto* Shot = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Event)
		{
			return Event.Source == Id && Fog->CanObserve(Player->GetSeatId(), Event.Target);
		}) : nullptr;
		Present(Seconds, Unit->GetHealth(), Shot ? Shot->Target : 0,
			Combat ? Combat->VisibleCastHeading(Id, Player->GetSeatId()) : 0);
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->Health, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->CastHeading);
	}
}

void URealmSkyJunkVisual::Wreck()
{
	const auto* Unit = Cast<ARealmEntity>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Unit || bReleased || Unit->IsHidden() || !GetWorld()->IsGameWorld() || GetNetMode() == NM_DedicatedServer
		|| (Player && !Unit->IsVisibleTo(Player->GetSeatId()))
		|| ARealmBridgeVisual::OnOtherLevel(*Unit, ARealmBridgeVisual::WantsLower(GetWorld())))
	{
		return;
	}
	auto* Shell = GetWorld()->SpawnActor<AActor>();
	if (!Shell)
	{
		return;
	}
	auto* Anchor = NewObject<USceneComponent>(Shell);
	Shell->SetRootComponent(Anchor);
	Anchor->RegisterComponent();
	Shell->SetActorTransform(Unit->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Team);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("SkyJunkRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Shell->Tags.Add(Unit->GetDefinitionId());
	Rig->Released = Hull->GetRelativeTransform();
	Rig->Sail->SetRelativeTransform(Sail->GetRelativeTransform());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmSkyJunkVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double T = FMath::Clamp(Seconds / 1.32, 0., 1.);
	const double Rip = FMath::SmoothStep(0., .68, Seconds);
	const FVector Point = Released.GetLocation() + FVector(218. * T, 57. * T, -1030. * T * T);
	Hull->SetRelativeLocationAndRotation(Point,
		Released.GetRotation() * FRotator(-48. * T, 29. * T, 69. * T).Quaternion());
	Top->SetRelativeLocationAndRotation({-148. * Rip, 237. * Rip, 189. - 196. * Rip},
		FRotator(47. * Rip, 69. * Rip, -116. * Rip));
	Pennant->SetRelativeRotation(FRotator(49. * Rip, 28. * Rip, 0.));
	Rudder->SetRelativeRotation(FRotator(0., 66. * Rip, 0.));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1., 1.44, Seconds)));
}
