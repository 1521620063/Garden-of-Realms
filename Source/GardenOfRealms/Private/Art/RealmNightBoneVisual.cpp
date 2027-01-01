#include "Art/RealmNightBoneVisual.h"

#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

namespace NightBone
{
	enum EPart
	{
		Body, Spine, ShoulderL, ShoulderR, ArmL, ArmR, BracerL, BracerR, Stake,
		ThighL, ThighR, BootL, BootR, Neck, Tail, TailMid, TailTip, RibBack, RibFront, FireBack, FireFront,
		WingL, WingR, FingerL, FingerR, TipL, TipR, Head, Jaw, Count
	};
	const TCHAR* const Names[] = {
		TEXT("Body"), TEXT("Spine"), TEXT("ShoulderL"), TEXT("ShoulderR"), TEXT("ArmL"), TEXT("ArmR"),
		TEXT("BracerL"), TEXT("BracerR"), TEXT("Stake"), TEXT("ThighL"), TEXT("ThighR"), TEXT("BootL"), TEXT("BootR"),
		TEXT("Neck"), TEXT("Tail"), TEXT("TailMid"), TEXT("TailTip"), TEXT("RibBack"), TEXT("RibFront"),
		TEXT("FireBack"), TEXT("FireFront"), TEXT("WingL"), TEXT("WingR"), TEXT("FingerL"), TEXT("FingerR"),
		TEXT("TipL"), TEXT("TipR"), TEXT("Head"), TEXT("Jaw")
	};
	constexpr EPart Parents[] = {
		Body, Body, Spine, Spine, Spine, Spine, ArmL, ArmR, BracerR, Body, Body, ThighL, ThighR,
		Body, Body, Tail, TailMid, Body, Body, RibBack, RibFront, Body, Body, WingL, WingR, FingerL, FingerR, Neck, Head
	};
	static_assert(UE_ARRAY_COUNT(Names) == Count && UE_ARRAY_COUNT(Parents) == Count);
}

URealmNightBoneVisual::URealmNightBoneVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmNightBoneVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Cast<ARealmUnit>(Unit) || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmNightBoneVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Unit->GetDefinitionId(), Color, false);
	if (Rig)
	{
		if (Rig->bGiant)
		{
			Rig->PoseGiant();
		}
		else
		{
			Rig->PoseDragon();
		}
	}
	return Rig != nullptr;
}

URealmNightBoneVisual* URealmNightBoneVisual::Assemble(AActor* Owner, FName Type, UMaterialInterface* Color, bool bRemnant)
{
	using namespace NightBone;
	const bool bHeavy = Type == TEXT("NGT_U14");
	UStaticMesh* Meshes[Count] = {};
	FVector Pivots[Count] = {};
	for (int32 I = 0; I < Count; ++I)
	{
		if (bHeavy ? (I >= Neck && I != Head) : (I >= Spine && I <= BootR))
		{
			continue;
		}
		const FString Key = Type.ToString() + TEXT("_") + Names[I];
		const FString Path = TEXT("/Game/Civilizations/EternalNight/NightBone/") + Key + TEXT(".") + Key;
		Meshes[I] = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Meshes[I] || !Meshes[Body]->FindSocket(Names[I]))
		{
			return nullptr;
		}
		Pivots[I] = Meshes[Body]->FindSocket(Names[I])->RelativeLocation;
	}
	if (!(bHeavy ? Meshes[BracerR]->FindSocket(TEXT("Fist")) : Meshes[Head]->FindSocket(TEXT("Mouth"))))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmNightBoneVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	Rig->bGiant = bHeavy;
	Rig->Height = bHeavy ? 208. : 212.;
	Rig->Parts.SetNum(Count);
	Rig->ComponentTags.Add(TEXT("NightBone"));
	Rig->ComponentTags.Add(Type);
	auto Create = [&](USceneComponent* Parent, UStaticMesh* Mesh, const TCHAR* Name, const FVector& Location)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetRelativeLocation(Location);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("NightBone")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	for (int32 I = 0; I < Count; ++I)
	{
		if (Meshes[I])
		{
			USceneComponent* Parent = Rig;
			FVector Offset(0., 0., Rig->Height);
			if (I != Body)
			{
				const EPart Joint = bHeavy && I == Head ? Spine : Parents[I];
				Parent = Rig->Parts[Joint];
				Offset = Pivots[I] - Pivots[Joint];
			}
			auto* Piece = Create(Parent, Meshes[I], Names[I], Offset);
			if (Meshes[I]->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
			{
				Piece->SetMaterialByName(TEXT("lamp"), Color);
			}
			Rig->Parts[I] = Piece;
		}
	}
	if (bRemnant)
	{
		return Rig;
	}
	auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	auto* Shard = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	auto Effect = [&](UStaticMesh* Mesh, const TCHAR* Name, FVector Scale, const TCHAR* Tint)
	{
		auto* Part = Create(Rig, Mesh, Name, FVector::ZeroVector);
		Part->SetRelativeScale3D(Scale);
		Part->SetCastShadow(false);
		Part->SetVisibility(false);
		const FString Key = FString(TEXT("MI_Realm_")) + Tint;
		const FString Path = TEXT("/Game/Environment/RealmPalette/") + Key + TEXT(".") + Key;
		auto* Material = LoadObject<UMaterialInterface>(nullptr, *Path);
		for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
		{
			Part->SetMaterial(Slot, Material);
		}
		return Part;
	};
	Rig->Projectile = Effect(bHeavy ? Meshes[Stake] : Sphere, TEXT("Projectile"), FVector::OneVector,
		bHeavy ? TEXT("horn") : TEXT("coldwick"));
	for (int32 I = 0; I < (bHeavy ? 10 : 7); ++I)
	{
		Rig->Bursts.Add(Effect(Shard, bHeavy ? TEXT("Slam") : TEXT("Breath"), FVector::OneVector,
			I % 2 ? TEXT("indigo") : bHeavy ? TEXT("horn") : TEXT("coldwick")));
	}
	return Rig;
}

void URealmNightBoneVisual::PoseGiant()
{
	using namespace NightBone;
	const double Breathe = FMath::Sin(Phase);
	const double Lift = FMath::SmoothStep(0., .19, CastAge) * (1. - FMath::SmoothStep(.2, .33, CastAge));
	const double Crush = FMath::SmoothStep(.2, .34, CastAge) * (1. - FMath::SmoothStep(.45, .94, CastAge));
	const double Wind = FMath::SmoothStep(0., .13, ShotAge) * (1. - FMath::SmoothStep(.13, .24, ShotAge));
	const double Throw = FMath::SmoothStep(.12, .24, ShotAge) * (1. - FMath::SmoothStep(.28, .79, ShotAge));
	const double Stride = Speed * (1. - Lift - Crush);
	const double Twist = 10. * Stride * Breathe + 31. * Wind - 29. * Throw;
	const double Hips = 7. * Stride * FMath::Cos(Phase);
	Parts[Body]->SetRelativeLocationAndRotation({0., Hips * 2., Height + 3. * Breathe + 11. * Stride * FMath::Abs(Breathe)
		+ 15. * Lift - 35. * Crush}, FRotator(0., -Twist * .25, Hips));
	Parts[Spine]->SetRelativeRotation(FRotator(11. * Lift - 27. * Crush - 6. * Throw + 12. * Hit, Twist, -Hips + 7. * Hit));
	Parts[Head]->SetRelativeRotation(FRotator(3. * Breathe - 12. * Lift + 9. * Crush, -.65 * Twist, 0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = FMath::Sign(Parts[ArmL + I]->GetRelativeLocation().Y);
		const double Swing = Side * Breathe * Stride;
		const double Knee = FMath::Max(0., Side * FMath::Cos(Phase)) * Stride;
		Parts[ThighL + I]->SetRelativeRotation(FRotator(29. * Swing + 13. * Knee + 27. * Crush, 0., -Hips));
		Parts[BootL + I]->SetRelativeRotation(FRotator(-13. * Swing - 36. * Knee - 48. * Crush, 0., 0.));
		Parts[ShoulderL + I]->SetRelativeRotation(FRotator(0., Side * 7. * Breathe,
			-Side * (8. * Breathe + 30. * Lift - 15. * Crush + 14. * Hit)));
		const double Reach = I ? -48. * Wind + 83. * Throw : 22. * Wind - 15. * Throw;
		Parts[ArmL + I]->SetRelativeRotation(FRotator(119. * Lift + 25. * Crush + Reach - Swing * 24.,
			Side * (6. * Breathe + 8. * Lift), Side * (9. * Lift - 12. * Hit)));
		Parts[BracerL + I]->SetRelativeRotation(FRotator(24. * Lift - 13. * Crush + 8. * Swing
			+ (I ? 39. * Wind - 30. * Throw : 0.), -Side * 16. * Crush, 0.));
	}
	Parts[Stake]->SetRelativeRotation(FRotator(9. + 6. * Breathe - 64. * Throw, 0., 0.));
	Parts[Stake]->SetVisibility(CastAge >= .82 && (ShotAge < .22 || ShotAge >= .94));

	const double T = (CastAge - .31) / .47;
	for (int32 I = 0; I < Bursts.Num(); ++I)
	{
		auto* Tooth = Bursts[I].Get();
		const bool bSlamActive = T >= 0. && T < 1.;
		Tooth->SetVisibility(bSlamActive);
		if (bSlamActive)
		{
			const double Radius = 95. + 180. * FMath::Sqrt(T);
			const FRotator Ray(0., 360. * I / Bursts.Num(), 0.);
			const double Spike = FMath::Sin(UE_DOUBLE_PI * T) * (I % 2 ? .74 : 1.05);
			Tooth->SetWorldLocationAndRotation(CastOrigin + Ray.Vector() * Radius + FVector(0., 0., Spike * 34.),
				FRotator(-38., Ray.Yaw, 0.));
			Tooth->SetRelativeScale3D(FVector(.46, .46, 1.46) * Spike);
		}
	}
}

void URealmNightBoneVisual::PoseDragon()
{
	using namespace NightBone;
	const double Beat = FMath::Sin(Phase);
	const double Draw = FMath::SmoothStep(0., .19, CastAge) * (1. - FMath::SmoothStep(.19, .34, CastAge));
	const double Blast = FMath::SmoothStep(.17, .29, CastAge) * (1. - FMath::SmoothStep(.97, 1.27, CastAge));
	const double Snap = FMath::SmoothStep(.03, .2, ShotAge) * (1. - FMath::SmoothStep(.25, .66, ShotAge));
	const double Sweep = -39. + 78. * FMath::SmoothStep(.24, .98, CastAge);
	const double Turn = Sweep * Blast;
	const double Pitch = 3. * Beat - 6. * Speed + 12. * Draw - 9. * Blast;
	Parts[Body]->SetRelativeLocationAndRotation({0., 0., Height + 26. * Beat - 55. * Blast},
		FRotator(Pitch, 0., Bank + 14. * Hit));
	Parts[Neck]->SetRelativeRotation(FRotator(4. * Beat - 16. * Blast - 11. * Snap, Turn * .63, -.45 * Bank));
	Parts[Head]->SetRelativeRotation(FRotator(-.43 * Pitch - 18. * Blast - 15. * Snap, Turn * .37, -.4 * Bank));
	Parts[Jaw]->SetRelativeRotation(FRotator(-4. - 3. * Beat - 33. * Blast - 23. * Snap, 0., 0.));
	for (int32 I = 0; I < 3; ++I)
	{
		const double Wave = FMath::Sin(Phase - I * .77);
		Parts[Tail + I]->SetRelativeRotation(FRotator(8. * Wave + 4. * Speed, (.4 + I * .14) * -Bank + 8. * Wave - Turn * .16, 0.));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = FMath::Sign(Parts[WingL + I]->GetRelativeLocation().Y);
		const double Bow = FMath::Max(0., Side * Bank);
		const double Pulse = 1. + .064 * FMath::Sin(Phase - I * .54) + .14 * Draw - .07 * Blast;
		Parts[RibBack + I]->SetRelativeScale3D({1., Pulse, Pulse});
		const double Ignite = FMath::SmoothStep(.02 + I * .11, .16 + I * .11, CastAge)
			* (1. - FMath::SmoothStep(.75 + I * .13, 1.08 + I * .13, CastAge));
		Parts[FireBack + I]->SetRelativeScale3D(FVector(.67 + .16 * Beat + 1.16 * Ignite + .54 * Snap));
		Parts[WingL + I]->SetRelativeRotation(FRotator(0., Side * (8. * Speed + .43 * Bow - 9. * Draw),
			-Side * ((24. - 8. * Speed) * Beat + 4. + 13. * Blast)));
		Parts[FingerL + I]->SetRelativeRotation(FRotator(0., Side * (12. * Speed + .44 * Bow),
			-Side * (19. * FMath::Sin(Phase - .75) - 10. * Blast)));
		Parts[TipL + I]->SetRelativeRotation(FRotator(0., Side * (7. * Beat + 10. * Blast),
			-Side * (16. * FMath::Sin(Phase - 1.4) + 20. * Hit)));
	}

	// Sweep from the animated jaw to the original cone even when the dragon moves after casting.
	const bool bBurning = CastAge >= .23 && CastAge < 1.08;
	const FVector Mouth = Parts[Head]->GetSocketLocation(TEXT("Mouth"));
	for (int32 I = 0; I < Bursts.Num(); ++I)
	{
		auto* Flame = Bursts[I].Get();
		Flame->SetVisibility(bBurning);
		if (bBurning)
		{
			const double Angle = FMath::Clamp(Sweep - I * 4. + 6., -45., 45.);
			const FVector End = CastOrigin + FRotator(0., Heading + Angle, 0.).Vector() * (1360. - 62. * I);
			const FVector Ray = End - Mouth;
			const double Fade = FMath::SmoothStep(.23, .32, CastAge) * (1. - FMath::SmoothStep(.93, 1.08, CastAge));
			const double Width = Fade * (1.12 + .43 * FMath::Sin(37. * CastAge - I));
			const auto Axis = FRotationMatrix::MakeFromZ(-Ray).Rotator();
			Flame->SetWorldLocationAndRotation(Mouth + Ray * .5, Axis);
			Flame->SetRelativeScale3D({Width, Width, Ray.Size() / 100.});
		}
	}
}

void URealmNightBoneVisual::Fire()
{
	using namespace NightBone;
	if (ShotAge < .22 || ShotAge >= .61)
	{
		Projectile->SetVisibility(false);
		return;
	}
	if (!bLaunched)
	{
		Release = bGiant ? Parts[BracerR]->GetSocketLocation(TEXT("Fist")) : Parts[Head]->GetSocketLocation(TEXT("Mouth"));
		bLaunched = true;
	}
	const double T = (ShotAge - .22) / .39;
	const FVector Path = Impact - Release;
	const double Arc = bGiant ? 390. : 118.;
	const FRotator Spin = (Path + FVector(0., 0., Arc * (1. - 2. * T))).Rotation();
	if (!bGiant)
	{
		Projectile->SetRelativeScale3D(FVector(1.79, .85, .85) * (.71 + .65 * FMath::Sin(UE_DOUBLE_PI * T)));
	}
	Projectile->SetWorldLocationAndRotation(Release + Path * T + FVector(0., 0., Arc * T * (1. - T)), Spin);
	Projectile->SetVisibility(true);
}

void URealmNightBoneVisual::Present(float Seconds, int32 Health, uint16 Cast, uint32 Target, FVector Aim)
{
	const FVector Point = GetOwner()->GetActorLocation();
	if (!bObserved)
	{
		Previous = Point;
		PreviousHealth = Health;
		CastAge = 2.;
		LastTarget = LastCast = 0;
		ShotAge = 1.;
		Speed = Bank = Hit = 0.;
		bObserved = true;
	}
	const FVector Travel = Point - Previous;
	Previous = Point;
	ShotAge += Seconds;
	CastAge += Seconds;
	Bank = FMath::FInterpTo(Bank, 0., double(Seconds), 3.);
	StillTime = Travel.SizeSquared2D() > .01 ? 0. : StillTime + Seconds;
	if (StillTime == 0. && Travel.SizeSquared2D() < 90000.)
	{
		Speed = 1.;
		if (ShotAge >= .55 && CastAge >= 1.25)
		{
			const double Next = Travel.Rotation().Yaw;
			const double Turn = FMath::FindDeltaAngleDegrees(Heading, Next);
			if (FMath::Abs(Turn) > 1.)
			{
				Bank = FMath::Clamp(Turn * .57, -34., 34.);
			}
			Heading = Next;
		}
	}
	else if (StillTime > .075 || Travel.SizeSquared2D() >= 90000.)
	{
		Speed = FMath::Max(0., Speed - Seconds * 5.);
	}
	if (Cast && Cast != LastCast)
	{
		CastAge = 0.;
		ShotAge = 1.;
		CastOrigin = Point;
		if (!bGiant)
		{
			Heading = (Cast - 1) * .01;
			CastOrigin.Z = 0.;
		}
	}
	else if (CastAge >= (bGiant ? .84 : 1.18) && Target && Target != LastTarget)
	{
		ShotAge = 0.;
		bLaunched = false;
		Heading = (Aim - Point).Rotation().Yaw;
		Impact = Aim + FVector(0., 0., 90.);
	}
	LastCast = Cast;
	LastTarget = Target;
	Hit = Health < PreviousHealth ? 1. : FMath::Max(0., Hit - Seconds * 2.8);
	PreviousHealth = Health;
	Phase = FMath::Fmod(Phase + Seconds * (bGiant ? 2.4 + 3.7 * Speed : 3.6 + .95 * Speed), UE_DOUBLE_TWO_PI);
	SetWorldRotation(FRotator(0., Heading, 0.));
	if (bGiant)
	{
		PoseGiant();
	}
	else
	{
		PoseDragon();
	}
	Fire();
}

void URealmNightBoneVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Collapse(Fall + Seconds);
		return;
	}
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (bReleased || !Player || GetOwner()->IsHidden())
	{
		bObserved = false;
		return;
	}
	const auto* Unit = CastChecked<ARealmUnit>(GetOwner());
	const uint32 Id = Unit->GetEntityId();
	const uint8 Seat = Player->GetSeatId();
	uint32 Target = 0;
	FVector Aim = FVector::ZeroVector;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		if (!Fog->CanObserve(Seat, Id))
		{
			bObserved = false;
			return;
		}
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		if (Combat)
		{
			for (const auto& Shot : Combat->RecentShots())
			{
				if (Shot.Source == Id)
				{
					if (const auto Point = Fog->CuePosition(Seat, Shot.Target))
					{
						Target = Shot.Target;
						Aim = Point.GetValue();
						break;
					}
				}
			}
		}
		Present(Seconds, Unit->GetHealth(), Combat ? Combat->VisibleCastHeading(Id, Seat) : 0, Target, Aim);
		return;
	}
	const auto& Rows = Player->BattleView().Entities;
	auto Find = [&](uint32 Key)
	{
		return Rows.FindByPredicate([Key](const auto& Row) { return Row.Id == Key && !Row.bRemembered; });
	};
	const auto* Row = Find(Id);
	if (!Row)
	{
		bObserved = false;
		return;
	}
	if (!Row->ShotTargets.IsEmpty())
	{
		if (const auto* Victim = Find(Row->ShotTargets[0]))
		{
			Target = Victim->Id;
			Aim = Victim->Location;
		}
	}
	Present(Seconds, Row->Health, Row->CastHeading, Target, Aim);
}

void URealmNightBoneVisual::Wreck()
{
	using namespace NightBone;
	const auto* Unit = Cast<ARealmEntity>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Unit || bReleased || Unit->IsHidden() || !Player || !Unit->IsVisibleTo(Player->GetSeatId()))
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
	Shell->SetActorTransform(Unit->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Charcoal = Parts[Body]->GetMaterial(Parts[Body]->GetMaterialIndex(TEXT("graphite")));
	auto* Rig = Assemble(Shell, Unit->GetDefinitionId(), Charcoal, true);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("NightBoneRemnant"));
	Shell->Tags.Add(Unit->GetDefinitionId());
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	for (const auto& Part : Parts)
	{
		Rig->LastPose.Add(Part ? Part->GetRelativeTransform() : FTransform::Identity);
	}
	if (bGiant)
	{
		Rig->Parts[Stake]->SetVisibility(Parts[Stake]->IsVisible());
	}
	else
	{
		Rig->Parts[FireBack]->SetVisibility(false);
		Rig->Parts[FireFront]->SetVisibility(false);
	}
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmNightBoneVisual::Collapse(double Seconds)
{
	using namespace NightBone;
	Fall = Seconds;
	const double Fold = FMath::SmoothStep(0., .62, Fall);
	const double Break = FMath::SmoothStep(.31, 1.04, Fall);
	const double Fade = 1. - FMath::SmoothStep(.9, 1.47, Fall);
	for (int32 I = 0; I < Count; ++I)
	{
		if (!Parts[I])
		{
			continue;
		}
		const FTransform& Start = LastPose[I];
		FTransform End = Start;
		const double Side = FMath::Sign(Start.GetLocation().Y);
		if (I == Body)
		{
			if (bGiant)
			{
				End.AddToTranslation({38. * Break, -31. * Fold, -65. * Fold - 94. * Break});
				End.SetRotation(Start.GetRotation() * FRotator(-10. * Fold, 6. * Fold, 24. * Break).Quaternion());
			}
			else
			{
				const double T = FMath::Min(1., Fall / 1.31);
				const double Drop = FMath::Max(0., GetOwner()->GetActorLocation().Z);
				End.AddToTranslation({210. * T, 81. * T, -Drop * T * T});
				End.SetRotation(Start.GetRotation() * FRotator(-42. * Fold, 0., 136. * T).Quaternion());
			}
			End.SetScale3D(FVector(Fade));
		}
		else if (I == Spine)
		{
			End.AddToTranslation({49. * Break, 62. * Fold, -36. * Break});
			End.SetRotation(FRotator(-29. * Fold - 32. * Break, 32. * Fold, -19. * Fold).Quaternion());
		}
		else if (I >= ArmL && I <= BracerR)
		{
			const double Prop = I <= ArmR ? 45. : -23.;
			End.SetRotation(FQuat::Slerp(Start.GetRotation(),
				FRotator(Prop, Side * 38. * Break, -Side * 53. * Break).Quaternion(), Fold));
			End.AddToTranslation({18. * Break, Side * 46. * Break, 0.});
		}
		else if (I >= WingL && I <= TipR)
		{
			const FRotator Closed(0., Side * (I <= WingR ? 49. : 24.), -Side * (I <= WingR ? 27. : 13.));
			End.SetRotation(FQuat::Slerp(Start.GetRotation(), Closed.Quaternion(), Fold));
			End.AddToTranslation({-38. * Break, Side * 21. * Break, -81. * Break});
		}
		Parts[I]->SetRelativeTransform(End);
	}
}
