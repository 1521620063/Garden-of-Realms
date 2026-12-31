#include "Art/RealmSkyDragonVisual.h"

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

URealmSkyDragonVisual::URealmSkyDragonVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSkyDragonVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	return Unit && Unit->GetNetMode() != NM_DedicatedServer
		&& (Unit->FindComponentByClass<URealmSkyDragonVisual>() || Assemble(Unit, Color));
}

URealmSkyDragonVisual* URealmSkyDragonVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Whole = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Taixu/TAI_U15_Mesh.TAI_U15_Mesh"));
	if (!Whole)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	TArray<FString> Names = {TEXT("Head"), TEXT("Jaw"), TEXT("Whisker"), TEXT("Horn"), TEXT("Cloud")};
	for (int32 I = 0; I < 9; ++I)
	{
		Names.Add(FString::Printf(TEXT("Spine%d"), I));
	}
	FVector Offsets[9];
	for (int32 I = 0; I < Names.Num(); ++I)
	{
		const FString Key = TEXT("TAI_U15_") + Names[I];
		auto* Mesh = LoadObject<UStaticMesh>(nullptr,
			*FString::Printf(TEXT("/Game/Civilizations/Taixu/SkyDragon/%s.%s"), *Key, *Key));
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(FName(*Names[I]), Mesh);
		if (I >= 5)
		{
			const auto* Socket = Mesh->FindSocket(FName(*FString::Printf(TEXT("Next%d"), I - 5)));
			if (!Socket)
			{
				return nullptr;
			}
			Offsets[I - 5] = Socket->RelativeLocation;
		}
	}
	const auto* Face = Assets.FindChecked(TEXT("Head"));
	const auto* Mouth = Whole->FindSocket(TEXT("Mouth"));
	const auto* Muzzle = Face->FindSocket(TEXT("Mouth"));
	const auto* Hinge = Face->FindSocket(TEXT("Jaw"));
	const auto* Antler = Face->FindSocket(TEXT("Horn"));
	const auto* Beard = Face->FindSocket(TEXT("Whisker"));
	if (!Mouth || !Muzzle || !Hinge || !Antler || !Beard)
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmSkyDragonVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Team = Color;
	Rig->Previous = Owner->GetActorLocation();
	Rig->Neck = Mouth->RelativeLocation - Muzzle->RelativeLocation;
	Rig->RegisterComponent();
	auto Piece = [&](USceneComponent* Parent, const TCHAR* Name, FVector Point)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Assets.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Dragon")) + Name)));
		Part->SetRelativeLocation(Point);
		Part->RegisterComponent();
		return Part;
	};
	Rig->Head = Piece(Rig, TEXT("Head"), Rig->Neck);
	Rig->Head->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Jaw = Piece(Rig->Head, TEXT("Jaw"), Hinge->RelativeLocation);
	for (double Side : {1., -1.})
	{
		const FVector Mirror(1., Side, 1.);
		auto* Horn = Piece(Rig->Head, TEXT("Horn"), Antler->RelativeLocation * Mirror);
		auto* Whisker = Piece(Rig->Head, TEXT("Whisker"), Beard->RelativeLocation * Mirror);
		Horn->SetRelativeScale3D(Mirror);
		Whisker->SetRelativeScale3D(Mirror);
		Rig->Horns.Add(Horn);
		Rig->Whiskers.Add(Whisker);
	}
	FVector Point = Rig->Neck;
	for (int32 I = 0; I < 9; ++I)
	{
		auto* Link = Piece(Rig, *Names[5 + I], Point);
		Link->ComponentTags.Add(TEXT("DragonSpine"));
		Rig->Spine.Add(Link);
		Rig->Links[I] = Offsets[I];
		Point += Offsets[I];
	}
	for (int32 I = 0; I < 7; ++I)
	{
		auto* Mist = Piece(Rig, TEXT("Cloud"), FVector::ZeroVector);
		Mist->SetVisibility(false);
		Mist->SetCastShadow(false);
		Rig->Clouds.Add(Mist);
	}
	return Rig;
}

void URealmSkyDragonVisual::Present(float Seconds, int32 Health, uint32 Target, uint16 CastHeading)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	ShotAge += Seconds;
	BreathAge += Seconds;
	Phase = FMath::Fmod(Phase + Seconds * 2.65, UE_DOUBLE_TWO_PI);
	Recoil = Health < PreviousHealth ? 1. : FMath::Max(0., Recoil - Seconds * 3.6);
	PreviousHealth = Health;
	if (CastHeading && !LastCast)
	{
		Desired = (CastHeading - 1) * .01;
		BreathAge = 0.;
		ShotAge = 2.;
	}
	else if (BreathAge > .9 && Target && Target != LastTarget)
	{
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Aim = Victim->GetActorLocation() + FVector(0.,0.,105.);
			Desired = (Aim - Point).Rotation().Yaw;
			ShotAge = 0.;
		}
	}
	else if (BreathAge > .9 && ShotAge > .66 && Travel.Size2D() > .1 && Travel.Size2D() < 390.)
	{
		Desired = Travel.Rotation().Yaw;
	}
	LastTarget = Target;
	LastCast = CastHeading;
	Heading = FMath::FixedTurn(Heading, Desired, Seconds * (BreathAge < .9 ? 850. : 355.));
	// Integrate tail first so the new heading advances by one joint per update.
	for (int32 I = 8; I >= 0; --I)
	{
		const double Angle = I ? Bend[I-1] : Heading;
		Bend[I] += FMath::FindDeltaAngleDegrees(Bend[I], Angle) * (1. - FMath::Exp(-Seconds * 15.));
		Bend[I] = FRotator::NormalizeAxis(Bend[I]);
	}
	Pose();
}

void URealmSkyDragonVisual::Pose()
{
	const double Coil = FMath::SmoothStep(0., 1.12, Fall);
	const double Draw = FMath::Sin(FMath::Clamp(BreathAge / .34, 0., 1.) * UE_DOUBLE_PI);
	const double Exhale = FMath::SmoothStep(.21, .36, BreathAge) * (1. - FMath::SmoothStep(.63, .95, BreathAge));
	const double Snap = FMath::SmoothStep(.04, .16, ShotAge) * (1. - FMath::SmoothStep(.32, .61, ShotAge));
	const FRotator Facing(0., Heading, 0.);
	const FVector Root = Facing.RotateVector(Neck + FVector(-66. * Draw - 130. * Coil, 0.,
		17. * FMath::Sin(Phase) + 45. * Draw - 68. * Exhale - 96. * Coil));
	const double Dive = Snap * (Aim - GetComponentTransform().TransformPosition(Root)).Rotation().Pitch;
	Head->SetRelativeLocationAndRotation(Root, FRotator(14. * Draw - 37. * Exhale + Dive - 42. * Coil,
		Heading + 64. * Coil, 26. * Recoil + 29. * Coil));
	Jaw->SetRelativeRotation(FRotator(-32. * Exhale - 21. * Snap, 0., 0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		Whiskers[I]->SetRelativeRotation(FRotator(11. * FMath::Sin(Phase + I) + 21. * Coil,
			Side * (6. * FMath::Sin(Phase - .6) + 29. * Coil), 0.));
		Horns[I]->SetRelativeRotation(FRotator(36. * Coil - 9. * Draw, Side * 15. * Coil, 0.));
	}
	FVector Joint = Root;
	for (int32 I = 0; I < 9; ++I)
	{
		const double Wave = Phase - I * .716;
		const FRotator R(9. * FMath::Sin(Wave) + (I < 2 ? 15. * Draw - 18. * Exhale : 0.),
			Bend[I] + 12. * FMath::Cos(Wave) + Coil * (I * 33. - 67.), 6. * FMath::Cos(Wave) + 46. * Coil);
		Spine[I]->SetRelativeLocationAndRotation(Joint, R);
		Joint += R.RotateVector(Links[I]);
	}
	const FVector Muzzle = GetComponentTransform().InverseTransformPosition(Head->GetSocketLocation(TEXT("Mouth")));
	for (int32 I = 0; I < Clouds.Num(); ++I)
	{
		const bool bBreath = BreathAge < 1.;
		const double T = bBreath ? (BreathAge - .28) / .62 : (ShotAge - .115) / .434;
		auto* Cloud = Clouds[I].Get();
		const bool bShowMist = Fall >= 0. || (T > 0. && T < 1. && (bBreath || !I));
		if (Cloud->IsVisible() != bShowMist)
		{
			Cloud->SetVisibility(bShowMist);
		}
		if (!bShowMist)
		{
			continue;
		}
		if (Fall >= 0.)
		{
			Cloud->SetRelativeLocation(Spine[I + 1]->GetRelativeLocation());
			Cloud->SetRelativeScale3D(FVector(2.4 * Coil));
			continue;
		}
		// Match FRealmGroundBurst::Contains with a 90 degree cone centered on the cast.
		const auto Ray = FRotator(0., Desired - 45. + 90. * I / (Clouds.Num() - 1), 0.);
		const FVector End = bBreath ? Ray.Vector() * 1600. - FVector(0.,0.,GetOwner()->GetActorLocation().Z - 65.)
			: GetComponentTransform().InverseTransformPosition(Aim);
		Cloud->SetRelativeLocationAndRotation(FMath::Lerp(Muzzle, End, T), (End - Muzzle).Rotation());
		Cloud->SetRelativeScale3D(FVector((bBreath ? 2.48 : 1.06) * FMath::Sin(T * UE_DOUBLE_PI)));
	}
}

void URealmSkyDragonVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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

void URealmSkyDragonVisual::Wreck()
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
	Shell->Tags.Add(TEXT("SkyDragonRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Shell->Tags.Add(Unit->GetDefinitionId());
	Rig->Heading = Heading;
	Rig->Phase = Phase;
	for (int32 I = 0; I < 9; ++I)
	{
		Rig->Bend[I] = Bend[I];
	}
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmSkyDragonVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	SetRelativeLocation({0.,0.,-1040. * FMath::Square(FMath::Clamp(Seconds / 1.31, 0., 1.))});
	Pose();
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.98, 1.44, Seconds)));
}
