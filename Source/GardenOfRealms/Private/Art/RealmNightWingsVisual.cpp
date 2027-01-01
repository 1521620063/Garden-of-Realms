#include "Art/RealmNightWingsVisual.h"

#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

namespace NightWings
{
	enum EPart
	{
		Body, Head, Tail, TailTip, WingL, WingR, FingerL, FingerR,
		ArmL, ArmR, ClawL, ClawR, Throat, Jaw, Count
	};
	const TCHAR* const Names[] = {
		TEXT("Body"), TEXT("Head"), TEXT("Tail"), TEXT("TailTip"), TEXT("WingL"), TEXT("WingR"),
		TEXT("FingerL"), TEXT("FingerR"), TEXT("ArmL"), TEXT("ArmR"), TEXT("ClawL"), TEXT("ClawR"),
		TEXT("Throat"), TEXT("Jaw")
	};
	constexpr EPart Parents[] = {
		Body, Body, Body, Tail, Body, Body, WingL, WingR, Body, Body, ArmL, ArmR, Head, Head
	};
	static_assert(UE_ARRAY_COUNT(Names) == Count && UE_ARRAY_COUNT(Parents) == Count);
}

URealmNightWingsVisual::URealmNightWingsVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmNightWingsVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Cast<ARealmUnit>(Unit) || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmNightWingsVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Unit->GetDefinitionId(), Color, false);
	if (Rig)
	{
		Rig->Pose(false);
	}
	return Rig != nullptr;
}

URealmNightWingsVisual* URealmNightWingsVisual::Assemble(AActor* Owner, FName Type, UMaterialInterface* Color, bool bRemnant)
{
	using namespace NightWings;
	const bool bGargoyle = Type == TEXT("NGT_U10");
	UStaticMesh* Meshes[Count] = {};
	FVector Pivots[Count] = {};
	for (int32 I = 0; I < Count; ++I)
	{
		if (bGargoyle ? I >= Throat : (I >= ArmL && I <= ClawR))
		{
			continue;
		}
		const FString Key = Type.ToString() + TEXT("_") + Names[I];
		const FString Path = TEXT("/Game/Civilizations/EternalNight/NightWings/") + Key + TEXT(".") + Key;
		Meshes[I] = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Meshes[I] || !Meshes[Body]->FindSocket(Names[I]))
		{
			return nullptr;
		}
		Pivots[I] = Meshes[Body]->FindSocket(Names[I])->RelativeLocation;
	}
	if (!Meshes[FingerL]->FindSocket(TEXT("WingTipL")) || !Meshes[FingerR]->FindSocket(TEXT("WingTipR"))
		|| !(bGargoyle ? Meshes[ClawR]->FindSocket(TEXT("Claw")) : Meshes[Head]->FindSocket(TEXT("Mouth"))))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmNightWingsVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	Rig->bStone = bGargoyle;
	Rig->Height = bGargoyle ? 110. : 142.;
	Rig->Parts.SetNum(Count);
	auto Create = [&](USceneComponent* Parent, UStaticMesh* Mesh, const TCHAR* Name, const FVector& Location)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetRelativeLocation(Location);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("NightWings")) + Name)));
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
				Parent = Rig->Parts[Parents[I]];
				Offset = Pivots[I] - Pivots[Parents[I]];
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
	auto* Dart = bGargoyle ? LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Civilizations/EternalNight/NightInfantry/NGT_U03_Bolt.NGT_U03_Bolt")) : Sphere;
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
	Rig->Projectile = Effect(Dart, TEXT("Projectile"), bGargoyle ? FVector(1.15, 2., 1.2) : FVector(.92, .72, .72),
		bGargoyle ? TEXT("slate") : TEXT("indigo"));
	if (bGargoyle)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			Rig->Trails.Add(Effect(Sphere, I ? TEXT("TrailR") : TEXT("TrailL"), {1.8, .105, .105}, TEXT("coldwick")));
			Rig->Chips.Add(Effect(Dart, I ? TEXT("ChipR") : TEXT("ChipL"), {.38, .78, .67}, TEXT("basalt")));
		}
	}
	return Rig;
}

void URealmNightWingsVisual::Pose(bool bBoost)
{
	using namespace NightWings;
	// One quick stroke followed by a glide for the interceptor. The beast keeps a slow continuous beat.
	const double Cycle = Phase / UE_DOUBLE_TWO_PI;
	const double Stroke = FMath::Min(1., Cycle / (.56 + .22 * Sweep));
	const double Beat = bStone ? FMath::Sin(UE_DOUBLE_TWO_PI * Stroke) : FMath::Sin(Phase);
	const double Flex = bStone ? FMath::Sin(UE_DOUBLE_TWO_PI * Stroke - .65) + .6 : FMath::Sin(Phase - .8);
	const double Breath = FMath::Sin(Phase);
	const double Gather = FMath::SmoothStep(0., .13, ShotAge) * (1. - FMath::SmoothStep(.13, .24, ShotAge));
	const double Cast = FMath::SmoothStep(.1, .22, ShotAge) * (1. - FMath::SmoothStep(.25, .64, ShotAge));
	const double Roll = Bank + (bStone ? 30. * Cast - 13. * Gather : 0.) + 24. * Hit;
	const double Pitch = (bStone ? -8. : -5.) * Speed + 3. * Breath + 8. * Gather - (bStone ? 6. : 23.) * Cast;
	Parts[Body]->SetRelativeLocationAndRotation({0., 0., Height + 13. * Breath - (bStone ? 0. : 50.) * Cast},
		FRotator(Pitch, 0., Roll));
	Parts[Head]->SetRelativeRotation(FRotator(-.3 * Pitch + 3. * Breath - (bStone ? 0. : 25.) * Cast, -.35 * Roll, 0.));
	Parts[Tail]->SetRelativeRotation(FRotator((bStone ? -5. : 5.) * Speed + 6. * Breath, -.55 * Bank, 0.));
	Parts[TailTip]->SetRelativeRotation(FRotator(9. * FMath::Sin(Phase - 1.), -1.18 * Bank + 7. * Breath, 0.));
	if (!bStone)
	{
		const double Pulse = 1. + .11 * Breath + .3 * Gather - .33 * Cast;
		Parts[Throat]->SetRelativeScale3D({1., Pulse, Pulse});
		Parts[Jaw]->SetRelativeRotation(FRotator(-3. - 3. * Breath - 34. * Cast, 0., 0.));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Finger = Parts[FingerL + I].Get();
		const double Side = FMath::Sign(Finger->GetRelativeLocation().Y);
		const double Inside = FMath::Max(0., Side * Bank);
		const double Lift = (bStone ? 27. : 24. - 10. * Speed) * Beat + 4. - 12. * Cast;
		const double Shudder = 23. * Hit * FMath::Cos(29. * Hit);
		Parts[WingL + I]->SetRelativeRotation(FRotator(0., Side * (6. * Speed + 10. * Sweep + .32 * Inside), -Side * Lift));
		Finger->SetRelativeRotation(FRotator(0., Side * (31. * Sweep + .5 * Inside + 6. * Cast),
			-Side * (14. * Flex + Shudder - 5. * Sweep)));
		if (bStone)
		{
			Parts[ArmL + I]->SetRelativeRotation(FRotator(-13. * Speed + (I ? 56. * Cast - 31. * Gather : -20. * Cast),
				Side * (7. * Breath + 21. * Gather - 23. * Cast), 0.));
			Parts[ClawL + I]->SetRelativeRotation(FRotator(19. * Breath - 12. * Speed + (I ? 32. * Cast : 0.),
				Side * (11. * Breath - 14. * Cast), 0.));
			Trails[I]->SetVisibility(bBoost);
			Chips[I]->SetVisibility(Hit > 0.);
			if (bBoost || Hit > 0.)
			{
				const FVector End = Finger->GetSocketLocation(I ? TEXT("WingTipR") : TEXT("WingTipL"));
				Trails[I]->SetWorldLocation(End - GetForwardVector() * 86.);
				const double T = 1. - Hit;
				Chips[I]->SetWorldLocation(End + GetComponentQuat().RotateVector({-78. * T, Side * 106. * T, -167. * T * T}));
				Chips[I]->SetRelativeRotation(FRotator(390. * T, Side * 78., 0.));
			}
		}
	}
	Fire();
}

void URealmNightWingsVisual::Fire()
{
	using namespace NightWings;
	if (ShotAge < .18 || ShotAge >= .55)
	{
		Projectile->SetVisibility(false);
		return;
	}
	if (!bLaunched)
	{
		Release = bStone ? Parts[ClawR]->GetSocketLocation(TEXT("Claw")) : Parts[Head]->GetSocketLocation(TEXT("Mouth"));
		bLaunched = true;
	}
	const double T = (ShotAge - .18) / .37;
	const FVector Path = Impact - Release;
	FRotator Spin = Path.Rotation();
	if (bStone)
	{
		Spin.Roll += T * 540.;
	}
	else
	{
		Projectile->SetRelativeScale3D(FVector(1., .8, .8) * (.53 + .59 * FMath::Sin(UE_DOUBLE_PI * T)));
	}
	Projectile->SetWorldLocationAndRotation(Release + Path * T + FVector(0., 0., 154. * T * (1. - T)), Spin);
	Projectile->SetVisibility(true);
}

void URealmNightWingsVisual::Present(float Seconds, int32 Health, bool bBoost, uint16 Cast, uint32 Target, FVector Aim)
{
	const FVector Point = GetOwner()->GetActorLocation();
	if (!bObserved)
	{
		Previous = Point;
		PreviousHealth = Health;
		Sweep = bBoost ? 1. : 0.;
		ShotAge = 1.;
		Speed = Bank = Hit = 0.;
		bObserved = true;
	}
	const FVector Travel = Point - Previous;
	Previous = Point;
	ShotAge += Seconds;
	Bank = FMath::FInterpTo(Bank, 0., double(Seconds), 3.);
	StillTime = Travel.SizeSquared2D() > .01 ? 0. : StillTime + Seconds;
	if (StillTime == 0. && Travel.SizeSquared2D() < 90000.)
	{
		Speed = 1.;
		if (ShotAge >= .5)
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
	if ((Cast && Cast != LastCast) || (!Cast && Target && Target != LastTarget))
	{
		ShotAge = 0.;
		bLaunched = false;
		Heading = Cast ? (Cast - 1) * .01 : (Aim - Point).Rotation().Yaw;
		// A cast conveys bearing only. End the local cue short of the ground without revealing its destination.
		Impact = Cast ? Point + FRotator(0., Heading, 0.).RotateVector({790., 0., -930.}) : Aim;
	}
	LastCast = Cast;
	LastTarget = Target;
	Hit = Health < PreviousHealth ? 1. : FMath::Max(0., Hit - Seconds * 2.8);
	PreviousHealth = Health;
	Sweep = FMath::FInterpConstantTo(Sweep, bBoost ? 1. : 0., double(Seconds), 5.);
	Phase = FMath::Fmod(Phase + Seconds * (bStone ? 6.5 + 3. * Sweep : 3.95), UE_DOUBLE_TWO_PI);
	SetWorldRotation(FRotator(0., Heading, 0.));
	Pose(bBoost);
}

void URealmNightWingsVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
		Present(Seconds, Unit->GetHealth(), Unit->MobileSteps() > 0, Combat ? Combat->VisibleCastHeading(Id, Seat) : 0, Target, Aim);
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
	Present(Seconds, Row->Health, Row->MobileSteps > 0, Row->CastHeading, Target, Aim);
}

void URealmNightWingsVisual::Wreck()
{
	using namespace NightWings;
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
	Shell->Tags.Add(TEXT("NightWingsRemnant"));
	Shell->Tags.Add(Unit->GetDefinitionId());
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	for (const auto& Part : Parts)
	{
		Rig->LastPose.Add(Part ? Part->GetRelativeTransform() : FTransform::Identity);
	}
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmNightWingsVisual::Collapse(double Seconds)
{
	using namespace NightWings;
	Fall = Seconds;
	const double Fold = FMath::SmoothStep(0., .56, Fall);
	const double T = FMath::Min(1., Fall / 1.35);
	const double Fade = 1. - FMath::SmoothStep(.86, 1.46, Fall);
	for (int32 I = 0; I < Count; ++I)
	{
		if (!Parts[I])
		{
			continue;
		}
		const FTransform& Start = LastPose[I];
		FTransform End = Start;
		if (I == Body)
		{
			const double Drop = FMath::Max(0., GetOwner()->GetActorLocation().Z);
			End.AddToTranslation({167. * T, 97. * T, -Drop * T * T});
			const auto Spin = FRotator(-52. * Fold, 0., bStone ? 32. * T : 223. * T);
			End.SetRotation(Start.GetRotation() * Spin.Quaternion());
			// Shrink around the falling body so fading never pulls it back up to the flight plane.
			End.SetScale3D(FVector(Fade));
		}
		else if (I >= WingL && I <= FingerR)
		{
			const double Side = FMath::Sign(Start.GetLocation().Y);
			const FRotator Closed(0., Side * (I <= WingR ? 38. : 25.), -Side * (bStone ? 47. : 16.));
			End.SetRotation(FQuat::Slerp(Start.GetRotation(), Closed.Quaternion(), Fold));
		}
		Parts[I]->SetRelativeTransform(End);
	}
}
