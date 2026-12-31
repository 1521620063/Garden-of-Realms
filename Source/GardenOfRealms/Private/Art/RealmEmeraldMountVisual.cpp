#include "Art/RealmEmeraldMountVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

URealmEmeraldMountVisual::URealmEmeraldMountVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmEmeraldMountVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Cast<ARealmUnit>(Unit) || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmEmeraldMountVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Unit->GetDefinitionId(), Color);
	if (Rig)
	{
		FRealmMountPose Initial;
		Initial.Health = CastChecked<ARealmUnit>(Unit)->GetHealth();
		Rig->Present(0.f, Initial);
	}
	return Rig != nullptr;
}

URealmEmeraldMountVisual* URealmEmeraldMountVisual::Assemble(AActor* Owner, FName Id, UMaterialInterface* Color)
{
	const bool bHorse = Id == TEXT("EMR_U07");
	const bool bGiant = Id == TEXT("EMR_U11");
	const TCHAR* Folder = bHorse ? TEXT("OrcRider") : bGiant ? TEXT("ThunderEagle") : TEXT("EagleKnight");
	TArray<FString> Names = {TEXT("Body"), TEXT("Head"), TEXT("Tail")};
	if (!bGiant)
	{
		Names.Append({TEXT("Rider"), TEXT("ThrowArm"), TEXT("ReinArm"), TEXT("Spear")});
	}
	if (bHorse)
	{
		for (FString Leg : {TEXT("ForeL"), TEXT("ForeR"), TEXT("HindL"), TEXT("HindR")})
		{
			Names.Append({Leg, Leg + TEXT("Shin"), Leg + TEXT("Hoof")});
		}
	}
	else
	{
		Names.Append({TEXT("WingL"), TEXT("WingR"), TEXT("FanL"), TEXT("FanR"), TEXT("Claws")});
	}
	TMap<FString, UStaticMesh*> Assets;
	for (const auto& Name : Names)
	{
		const FString Key = Id.ToString() + TEXT("_") + Name;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/%s/%s.%s"), Folder, *Key, *Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmEmeraldMountVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Previous = Owner->GetActorLocation();
	Rig->Team = Color;
	Rig->RegisterComponent();
	auto Piece = [&](USceneComponent* Parent, FString Name, FVector Offset)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Name));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Mount")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	const double Scale = bGiant ? 1.32 : 1.;
	Rig->Body = Piece(Rig, TEXT("Body"), {0., 0., bHorse ? 128. : 96.});
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Head = Piece(Rig->Body, TEXT("Head"), bHorse ? FVector(89., 0., 24.) : FVector(83. * Scale, 0., 26.5));
	Rig->Tail = Piece(Rig->Body, TEXT("Tail"), bHorse ? FVector(-110., 0., 19.) : FVector(-108. * Scale, 0., .9));
	if (!bGiant)
	{
		Rig->Rider = Piece(Rig->Body, TEXT("Rider"), bHorse ? FVector(-12., 0., 53.) : FVector(-13., 0., 61.));
		const FVector Shoulder = bHorse ? FVector(35., 34., 58.) : FVector(14., 31., 67.);
		Rig->ThrowArm = Piece(Rig->Rider, TEXT("ThrowArm"), Shoulder);
		Rig->ReinArm = Piece(Rig->Rider, TEXT("ReinArm"), {Shoulder.X, -Shoulder.Y, Shoulder.Z});
		Rig->Spear = Piece(Rig->ThrowArm, TEXT("Spear"), bHorse ? FVector(25., 35., -24.) : FVector(35., 37., 3.));
	}
	if (bHorse)
	{
		for (FString Leg : {TEXT("ForeL"), TEXT("ForeR"), TEXT("HindL"), TEXT("HindR")})
		{
			const bool bFore = Leg.StartsWith(TEXT("Fore"));
			const double Side = Leg.EndsWith(TEXT("L")) ? -1. : 1.;
			Rig->Legs.Add(Piece(Rig, Leg, {bFore ? 78. : -84., Side * 36., 129.}));
			Rig->Shins.Add(Piece(Rig, Leg + TEXT("Shin"), {bFore ? 82. : -101., Side * 40.5, 65.7}));
			Rig->Hooves.Add(Piece(Rig, Leg + TEXT("Hoof"), {bFore ? 71. : -72., Side * 40.5, 20.}));
		}
	}
	else
	{
		Rig->Claws = Piece(Rig->Body, TEXT("Claws"), {31., 0., -13.});
		for (double Side : {-1., 1.})
		{
			const FString Suffix = Side < 0. ? TEXT("L") : TEXT("R");
			auto* Wing = Piece(Rig->Body, TEXT("Wing") + Suffix, {22., Side * 39. * Scale, 38.1});
			Rig->Wings.Add(Wing);
			Rig->Fans.Add(Piece(Wing, TEXT("Fan") + Suffix, {61. * Scale - 22., Side * 135. * Scale, 28.3}));
		}
	}
	return Rig;
}

void URealmEmeraldMountVisual::Gallop(const FVector& Point, const FRealmMountPose& Pose)
{
	const double Bob = 9. * Speed * FMath::Sin(Stride * 2.);
	const double Breath = FMath::Sin(Phase);
	const double Press = Pose.bRushing ? 1. : 0.;
	Body->SetRelativeLocationAndRotation({0., 0., 128. + Bob + 1.5 * Breath},
		FRotator(5. * Speed * FMath::Cos(Stride) - Press * 4., 0., 12. * Flinch));
	Head->SetRelativeRotation(FRotator(-8. * Speed + Bob + 4. * Breath, 4. * Breath, 0.));
	Tail->SetRelativeRotation(FRotator(-20. * Speed, 16. * FMath::Sin(Phase * 1.6), 0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 4; ++I)
	{
		const bool bFore = I < 2;
		const double Side = I % 2 ? 1. : -1.;
		const double Cycle = Stride + (bFore ? 0. : UE_DOUBLE_PI) + (I % 2 ? 1.1 : 0.);
		const double Paw = I == 0 ? (1. - Speed) * FMath::Max(0., -Breath) : 0.;
		const FVector Hip = Body->GetRelativeTransform().TransformPosition({bFore ? 78. : -84., 36. * Side, 1.});
		FVector Ankle((bFore ? 71. : -72.) + 54. * Speed * FMath::Sin(Cycle) + 19. * Paw, Side * 40.5, 20.);
		Ankle.Z += Road * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Ankle).Y) - Point.Z
			+ 39. * Speed * FMath::Max(0., FMath::Cos(Cycle)) + 14. * Paw;
		// Bend the knee in the sagittal plane. Both links stay joined even across a ramp.
		const FVector Upper(bFore ? 4. : -17., Side * 4.5, -63.3);
		const FVector Lower(bFore ? -11. : 29., 0., -45.7);
		const FVector Axis = Ankle - Hip;
		const double Length = FMath::Max(1., Axis.Size());
		const double Along = .5 * (Length + (Upper.SizeSquared() - Lower.SizeSquared()) / Length);
		const double Bend = FMath::Sqrt(FMath::Max(0., Upper.SizeSquared() - Along * Along));
		const FVector Normal = FVector(-Axis.Z, 0., Axis.X).GetSafeNormal();
		const FVector Knee = Hip + Axis * (Along / Length) + Normal * (bFore ? Bend : -Bend);
		auto Align = [](UStaticMeshComponent* Bone, FVector Base, FVector End, FVector Bind)
		{
			Bone->SetRelativeLocationAndRotation(Base, FQuat::FindBetweenVectors(Bind, End - Base));
			Bone->SetRelativeScale3D(FVector((End - Base).Size() / Bind.Size()));
		};
		Align(Legs[I], Hip, Knee, Upper);
		Align(Shins[I], Knee, Ankle, Lower);
		Hooves[I]->SetRelativeLocation(Ankle);
	}
}

void URealmEmeraldMountVisual::Fly(const FRealmMountPose& Pose)
{
	const double Circle = Pose.bCircling ? 1. : 0.;
	const double Dive = FMath::SmoothStep(0., .24, DiveAge) * (1. - FMath::SmoothStep(.24, .77, DiveAge));
	const double Strike = Rider ? 0. : FMath::SmoothStep(0., .16, ShotAge) * (1. - FMath::SmoothStep(.16, .5, ShotAge));
	const double Beat = FMath::Sin(Phase);
	const double Roll = Bank + Circle * (27. + 9. * Beat) + 21. * Flinch;
	const double Pitch = -9. * Speed - 35. * Dive - 13. * Strike + 4. * Beat;
	Body->SetRelativeLocationAndRotation({0., Circle * 45. * FMath::Cos(Phase * .5), 96. + 19. * Beat - 325. * Dive},
		FRotator(Pitch, Circle * 24. * FMath::Sin(Phase * .5), Roll));
	Head->SetRelativeRotation(FRotator(-Pitch * .36 - Strike * 13., -Roll * .45, 0.));
	Tail->SetRelativeRotation(FRotator(-.59 * Pitch + 10. * Beat, -Roll * .7, 0.));
	Claws->SetRelativeRotation(FRotator(-37. * Speed + 26. * Dive, 0., 0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Inside = FMath::Clamp(Side * Roll / 35., 0., 1.);
		const double Lift = (Rider ? 28. : 22.) * Beat - 34. * Dive - 19. * Strike;
		Wings[I]->SetRelativeRotation(FRotator(0., Side * (8. * Speed + 19. * Inside), -Side * Lift));
		Fans[I]->SetRelativeRotation(FRotator(0., Side * (38. * Inside + 11. * Dive),
			Side * (16. * FMath::Cos(Phase) + 13. * Dive + 4. * FMath::Sin(Phase * 2.))));
	}
}

void URealmEmeraldMountVisual::Throw(const FRealmMountPose& Pose)
{
	const double Draw = FMath::SmoothStep(0., .13, ShotAge) * (1. - FMath::SmoothStep(.13, .26, ShotAge));
	const double Cast = FMath::SmoothStep(.13, .24, ShotAge) * (1. - FMath::SmoothStep(.24, .56, ShotAge));
	const double Lean = (Pose.bArmed || (bFirstStrike && ShotAge < .44)) ? 19. : Pose.bRushing ? 7. : 0.;
	Rider->SetRelativeRotation(FRotator(-Lean - Cast * 10. + Flinch * 29., -29. * Draw + 20. * Cast,
		-.72 * Body->GetRelativeRotation().Roll + Flinch * 16.));
	ThrowArm->SetRelativeRotation(FRotator(64. * Draw - 22. * Cast, 46. * Draw - 39. * Cast, 0.));
	ReinArm->SetRelativeRotation(FRotator(7. * FMath::Sin(Phase) + Lean * .6, -4. * Draw, 0.));
	const FVector Palm = ThrowArm->GetSocketLocation(TEXT("Hand_R"));
	if (ShotAge < .2 || ShotAge >= .62)
	{
		Spear->SetVisibility(true);
		Spear->SetWorldLocation(Palm);
		Spear->SetRelativeRotation(FRotator::ZeroRotator);
		return;
	}
	if (!bThrown)
	{
		Release = Palm;
		bThrown = true;
	}
	Spear->SetVisibility(ShotAge < .48);
	const double T = FMath::Clamp((ShotAge - .2) / .28, 0., 1.);
	const FVector Arc(0., 0., 114. * T * (1. - T));
	const FRotator Angle = Aim.Rotation() - FRotator(Claws ? 12.46 : 4.18, 0., 0.);
	Spear->SetWorldLocationAndRotation(Release + T * Aim.GetClampedToMaxSize(650.) + Arc, Angle);
}

void URealmEmeraldMountVisual::Present(float Seconds, const FRealmMountPose& Pose)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	const double Distance = Travel.Size2D();
	const bool bMoving = Distance > .1 && Distance < 300.;
	Speed = bMoving ? 1. : FMath::Max(0., Speed - 4. * Seconds);
	Bank = FMath::FInterpTo(Bank, 0., double(Seconds), 3.);
	if (bMoving)
	{
		const double Next = Travel.Rotation().Yaw;
		const double Turn = FMath::FindDeltaAngleDegrees(Heading, Next);
		if (FMath::Abs(Turn) > 1.)
		{
			Bank = FMath::Clamp(Turn * .58, -32., 32.);
		}
		Heading = Next;
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 443., UE_DOUBLE_TWO_PI);
	}
	Phase = FMath::Fmod(Phase + Seconds * (Claws ? (Rider ? 6.9 : 4.2) : 2.7), 2. * UE_DOUBLE_TWO_PI);
	ShotAge += Seconds;
	DiveAge += Seconds;
	if (Pose.bDiving && !Last.bDiving)
	{
		DiveAge = 0.;
	}
	if (Pose.Target && Pose.Target != Last.Target)
	{
		ShotAge = 0.;
		Aim = Pose.Aim;
		bThrown = false;
		bFirstStrike = Last.bArmed || (Pose.bRushing && !Last.bRushing);
	}
	if (ShotAge < .48 && !Aim.IsNearlyZero())
	{
		Heading = Aim.Rotation().Yaw;
	}
	Flinch = (Pose.Health < Last.Health || (Pose.Shield < Last.Shield && Pose.bCircling))
		? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	if (Claws)
	{
		Fly(Pose);
	}
	else
	{
		Gallop(Point, Pose);
	}
	if (Rider)
	{
		Throw(Pose);
	}
	Last = Pose;
}

void URealmEmeraldMountVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(Seconds, TickType, Tick);
	if (Fall >= 0.)
	{
		Collapse(Fall + Seconds);
		return;
	}
	auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Player || GetOwner()->IsHidden())
	{
		return;
	}
	const auto* Unit = CastChecked<ARealmUnit>(GetOwner());
	const uint32 Id = Unit->GetEntityId();
	FRealmMountPose Pose;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const uint8 Seat = Player->GetSeatId();
		if (!Fog->CanObserve(Seat, Id))
		{
			return;
		}
		Pose.Health = Unit->GetHealth();
		Pose.Shield = Unit->GetShield();
		Pose.bRushing = Unit->RushSteps() > 0;
		Pose.bArmed = Unit->RushArmed();
		Pose.bCircling = Unit->MobileSteps() > 0;
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		if (Combat)
		{
			Pose.bDiving = Combat->VisibleCastHeading(Id, Seat) != 0;
			for (const auto& Shot : Combat->RecentShots())
			{
				if (Shot.Source == Id)
				{
					if (const auto Point = Fog->CuePosition(Seat, Shot.Target))
					{
						Pose.Target = Shot.Target;
						Pose.Aim = Point.GetValue() - Unit->GetActorLocation();
						break;
					}
				}
			}
		}
	}
	else
	{
		const auto& Rows = Player->BattleView().Entities;
		auto Find = [&](uint32 Key)
		{
			return Rows.FindByPredicate([Key](const auto& Item) { return Item.Id == Key && !Item.bRemembered; });
		};
		const auto* Row = Find(Id);
		if (!Row)
		{
			return;
		}
		Pose.Health = Row->Health;
		Pose.Shield = Row->Shield;
		Pose.bRushing = Row->RushSteps > 0;
		Pose.bArmed = Row->bRushArmed;
		Pose.bCircling = Row->MobileSteps > 0;
		Pose.bDiving = Row->CastHeading != 0;
		for (uint32 Victim : Row->ShotTargets)
		{
			if (const auto* Target = Find(Victim))
			{
				Pose.Target = Victim;
				Pose.Aim = Target->Location - Unit->GetActorLocation();
				break;
			}
		}
	}
	Present(Seconds, Pose);
}

void URealmEmeraldMountVisual::Wreck()
{
	const auto* Unit = Cast<ARealmEntity>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Unit || bReleased || Unit->IsHidden() || !GetWorld()->IsGameWorld() || GetNetMode() == NM_DedicatedServer
		|| (Player && !Unit->IsVisibleTo(Player->GetSeatId()))
		|| (!Claws && ARealmBridgeVisual::OnOtherLevel(*Unit, ARealmBridgeVisual::WantsLower(GetWorld()))))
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
	auto* Rig = Assemble(Shell, Unit->GetDefinitionId(), Team);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("EmeraldMountRemnant"));
	Shell->Tags.Add(Unit->GetDefinitionId());
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmEmeraldMountVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Fold = FMath::SmoothStep(0., .53, Seconds);
	const double Drop = FMath::SmoothStep(.12, 1.19, Seconds);
	if (Rider)
	{
		Spear->SetVisibility(false);
		Rider->SetRelativeRotation(FRotator(27. * Fold, 0., 62. * Fold));
	}
	if (Claws)
	{
		const double Height = FMath::Min(1100., FMath::Max(0., GetOwner()->GetActorLocation().Z));
		Body->SetRelativeLocationAndRotation({167. * Drop, 118. * Drop, 96. - Height * Drop},
			FRotator(-45. * Fold, 0., 63. * Drop));
		for (int32 I = 0; I < 2; ++I)
		{
			const double Side = I ? 1. : -1.;
			Wings[I]->SetRelativeRotation(FRotator(0., 54. * Side * Fold, -26. * Side * Fold));
			Fans[I]->SetRelativeRotation(FRotator(0., 53. * Side * Fold, -68. * Side * Fold));
		}
		if (Rider)
		{
			Rider->SetRelativeLocation({-13. - 73. * Drop, 102. * Drop, 61. + 40. * Fold});
		}
	}
	else
	{
		Body->SetRelativeLocationAndRotation({0., 0., 128. - 60. * Fold}, FRotator(-14. * Fold, 0., 28. * Drop));
		Head->SetRelativeRotation(FRotator(-41. * Fold, 0., 0.));
		for (int32 I = 0; I < 4; ++I)
		{
			const bool bFore = I < 2;
			const double Side = I % 2 ? 1. : -1.;
			const FVector Hip = Body->GetRelativeTransform().TransformPosition({bFore ? 78. : -84., Side * 36., 1.});
			auto* Leg = Legs[I].Get();
			auto* Shin = Shins[I].Get();
			Leg->SetRelativeLocationAndRotation(Hip, FRotator((bFore ? 72. : -49.) * Fold, 0., 0.));
			const FVector Knee = Leg->GetRelativeTransform().TransformPosition({bFore ? 4. : -17., Side * 4.5, -63.3});
			Shin->SetRelativeLocationAndRotation(Knee, FRotator((bFore ? -64. : 53.) * Fold, 0., 0.));
			FVector Ankle = Shin->GetRelativeTransform().TransformPosition({bFore ? -11. : 29., 0., -45.7});
			Ankle.Z = FMath::Max(20., Ankle.Z);
			Hooves[I]->SetRelativeLocation(Ankle);
		}
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1., 1.46, Seconds)));
}
