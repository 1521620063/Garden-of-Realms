#include "Art/RealmNightInfantryVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

namespace NightInfantry
{
	enum EPart
	{
		Body, Head, ThighL, ThighR, BootL, BootR, ArmL, ArmR, BracerL, BracerR, Weapon, Bolt,
		Shield, Link, PlateL, PlateR, Hook, Count
	};
	const TCHAR* const Names[] = {
		TEXT("Body"), TEXT("Head"), TEXT("ThighL"), TEXT("ThighR"), TEXT("BootL"), TEXT("BootR"),
		TEXT("ArmL"), TEXT("ArmR"), TEXT("BracerL"), TEXT("BracerR"), TEXT("Weapon"), TEXT("Bolt"),
		TEXT("Shield"), TEXT("Link"), TEXT("PlateL"), TEXT("PlateR"), TEXT("Hook")
	};
	static_assert(UE_ARRAY_COUNT(Names) == Count);
}

URealmNightInfantryVisual::URealmNightInfantryVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmNightInfantryVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmNightInfantryVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Unit->GetDefinitionId(), Color);
	if (Rig)
	{
		Rig->Health = CastChecked<ARealmUnit>(Unit)->GetHealth();
		Rig->Pose(false);
	}
	return Rig != nullptr;
}

URealmNightInfantryVisual* URealmNightInfantryVisual::Assemble(AActor* Owner, FName Type, UMaterialInterface* Color)
{
	using namespace NightInfantry;
	const bool bGuard = Type == TEXT("NGT_U03");
	const bool bHunter = Type == TEXT("NGT_U05");
	UStaticMesh* Meshes[Count] = {};
	for (int32 I = 0; I < Count; ++I)
	{
		if (((I == Shield || I == Link) && !bGuard) || ((I == PlateL || I == PlateR) && (bGuard || bHunter))
			|| (I == Hook && !bHunter))
		{
			continue;
		}
		const FString Key = Type.ToString() + TEXT("_") + Names[I];
		const FString Path = TEXT("/Game/Civilizations/EternalNight/NightInfantry/") + Key + TEXT(".") + Key;
		Meshes[I] = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Meshes[I] || !Meshes[Body]->FindSocket(Names[I]))
		{
			return nullptr;
		}
	}
	auto* Rig = NewObject<URealmNightInfantryVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	Rig->Previous = Owner->GetActorLocation();
	Rig->bShield = bGuard;
	Rig->bBow = bHunter;
	Rig->Pieces.SetNum(Count);
	Rig->Bind.SetNumZeroed(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		if (!Meshes[I])
		{
			continue;
		}
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes[I]);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Night")) + Names[I])));
		Part->RegisterComponent();
		Rig->Pieces[I] = Part;
		Rig->Bind[I] = Meshes[Body]->FindSocket(Names[I])->RelativeLocation;
	}
	Rig->Pieces[Body]->SetMaterialByName(TEXT("lamp"), Color);
	// The exported forearms end at the shield handle, barrel support or rear grip.
	const FRotator Rail(bHunter ? 32. : -12., 0., 0.);
	Rig->Hands[0] = bGuard ? Rig->Bind[Shield] - FVector(13.8, 0., 0.)
		: Rig->Bind[Weapon] + Rail.RotateVector(bHunter ? FVector(47.1, -6.2, -8.1) : FVector(47.8, -7.5, -12.9));
	Rig->Hands[1] = Rig->Bind[Weapon] + (bGuard ? FVector::ZeroVector : Rail.RotateVector(FVector(0., 0., -11.1)));
	return Rig;
}

void URealmNightInfantryVisual::AimArms(const FVector& Left, const FVector& Right)
{
	using namespace NightInfantry;
	const auto& Torso = Pieces[Body]->GetRelativeTransform();
	for (int32 I = 0; I < 2; ++I)
	{
		const FVector Shoulder = Torso.TransformPosition(Bind[ArmL + I]);
		const FVector Hand = I ? Right : Left;
		const FVector Upper = Bind[BracerL + I] - Bind[ArmL + I];
		const FVector Lower = Hands[I] - Bind[BracerL + I];
		const FVector Reach = Hand - Shoulder;
		const FVector Axis = Reach.GetSafeNormal();
		const FVector Out = Torso.TransformVector(Upper);
		const FVector Bend = (Out - Axis * (Out | Axis)).GetSafeNormal();
		const double Along = .5 * (Reach.Size() + (Upper.SizeSquared() - Lower.SizeSquared()) / FMath::Max(1., Reach.Size()));
		const double Height = FMath::Sqrt(FMath::Max(0., Upper.SizeSquared() - Along * Along));
		const FVector Elbow = Shoulder + Axis * Along + Bend * Height;
		auto Place = [&](int32 Slot, FVector Start, FVector End, FVector Rest)
		{
			const FVector Delta = End - Start;
			Pieces[Slot]->SetRelativeLocationAndRotation(Start, FQuat::FindBetweenVectors(Rest, Delta));
			Pieces[Slot]->SetRelativeScale3D(FVector(Delta.Size() / Rest.Size()));
		};
		Place(ArmL + I, Shoulder, Elbow, Upper);
		Place(BracerL + I, Elbow, Hand, Lower);
	}
}

void URealmNightInfantryVisual::Pose(bool bWall)
{
	using namespace NightInfantry;
	const double Swing = FMath::Sin(Stride) * Speed;
	const double Lift = FMath::Abs(Swing);
	const double Wind = FMath::SmoothStep(0., .15, ShotAge) * (1. - FMath::SmoothStep(.15, .24, ShotAge));
	const double Push = FMath::SmoothStep(.13, .24, ShotAge) * (1. - FMath::SmoothStep(.26, .52, ShotAge));
	const double Aim = FMath::SmoothStep(0., .15, ShotAge) * (1. - FMath::SmoothStep(.42, .72, ShotAge));
	const double Sway = FMath::Sin(Clock * 2.9);
	const double Kick = Hit * FMath::Cos((1. - Hit) * 13.);
	const double Hip = 108. - 5. * Lift + Sway;
	Pieces[Body]->SetRelativeLocationAndRotation(FVector(-6. * Hit, 0., Hip),
		FRotator(-6. * Speed + 9. * Hit, bShield ? 9. * Wind - 15. * Push : 3. * Swing, 14. * Kick));
	const auto& Torso = Pieces[Body]->GetRelativeTransform();
	Pieces[Head]->SetRelativeLocationAndRotation(Torso.TransformPosition(Bind[Head]),
		Torso.GetRotation() * FRotator(bBow ? 12. + 10. * Aim : 3. * Sway, 4. * Sway, -6. * Hit).Quaternion());
	const FVector Point = GetOwner()->GetActorLocation();
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Step = Side * Swing;
		const double Bend = Speed * (15. + 33. * FMath::Max(0., Side * FMath::Cos(Stride)));
		const FRotator Thigh((bShield ? 28. : bBow ? 43. : 33.) * Step + 9. * Speed, 0., 0.);
		const FRotator Boot(Thigh.Pitch - Bend, 0., 0.);
		const FVector Knee = Thigh.RotateVector(Bind[BootL + I] - Bind[ThighL + I]);
		const FVector Toe = Knee + Boot.RotateVector(FVector(Boot.Pitch < 0. ? 24. : -22., 0., -57.));
		FVector Leg = Bind[ThighL + I];
		const double Y = Point.Y + GetComponentQuat().RotateVector(Leg + Toe).Y;
		Leg.Z = FMath::Max(Hip, Road * FRealmRoadGraph::SurfaceZ(Y) - Point.Z - Toe.Z);
		Pieces[ThighL + I]->SetRelativeLocationAndRotation(Leg, Thigh);
		Pieces[BootL + I]->SetRelativeLocationAndRotation(Leg + Knee, Boot);
		if (Pieces[PlateL + I])
		{
			const FVector Rise(0., Side * Hit * 9., 8. * Step + Hit * 7.);
			Pieces[PlateL + I]->SetRelativeLocationAndRotation(Torso.TransformPosition(Bind[PlateL + I]) + Rise,
				Torso.GetRotation() * FRotator(8. * Step, 0., Side * (21. * Hit + 9. * Push)).Quaternion());
		}
	}
	FVector Grip = Bind[Weapon];
	double Pitch = 0.;
	FVector Left;
	if (bShield)
	{
		const double Tap = FMath::Pow(FMath::Max(0., FMath::Cos(Clock * 3.2)), 12.) * (1. - Speed) * (1. - Aim);
		Grip += FVector(13. * Tap - 26. * Wind + 39. * Push, -18. * Tap + 12. * Aim, 26. * Wind + 9. * Push);
		const FVector Guard = Bind[Shield] + FVector(7. * Speed - 5. * Tap - 10. * Hit, bWall ? 14. : -7. * Aim, 4. * Swing);
		Pieces[Shield]->SetRelativeLocationAndRotation(Torso.TransformPosition(Guard), Torso.GetRotation()
			* FRotator(10. * Kick, bWall ? 0. : -14. + 6. * Swing, 15. * Kick).Quaternion());
		Pieces[Link]->SetRelativeTransform(Pieces[Shield]->GetRelativeTransform());
		Pieces[Link]->SetVisibility(bWall);
		Left = Pieces[Shield]->GetRelativeTransform().TransformPosition(Hands[0] - Bind[Shield]);
	}
	else if (bBow)
	{
		Grip += FVector(-7. * Push, 0., 3. * Swing - 4. * Hit);
		Pitch = 3. * Sway + (bSkill ? 15. : 6.) * Aim + 8. * Push;
	}
	else
	{
		Grip += FVector(-11. * Wind + (bSkill ? 25. : 18.) * Push, 0., -12. * Speed + 4. * Lift + 11. * Aim);
		Pitch = -9. * Speed + 12. * Aim + 4. * Push;
	}
	Pieces[Weapon]->SetRelativeLocationAndRotation(Torso.TransformPosition(Grip),
		Torso.GetRotation() * FRotator(Pitch, 0., bShield ? 0. : 5. * Swing).Quaternion());
	const auto& Tool = Pieces[Weapon]->GetRelativeTransform();
	if (!bShield)
	{
		Left = Tool.TransformPosition(Hands[0] - Bind[Weapon]);
	}
	AimArms(Left, Tool.TransformPosition(Hands[1] - Bind[Weapon]));
	const FVector Rail = FRotator(bBow ? 32. : bShield ? 0. : -12., 0., 0.).Vector();
	if (bBow)
	{
		const FVector Rear = Bind[Hook] - Bind[Weapon] + Rail * (-17. * Wind + 34. * Push);
		Pieces[Hook]->SetRelativeLocationAndRotation(Tool.TransformPosition(Rear), Tool.GetRotation());
	}
	const double Flight = FMath::Clamp((ShotAge - .18) / .29, 0., 1.);
	const FVector Offset = Bind[Bolt] - Bind[Weapon] + Rail * ((bSkill ? 411. : 344.) * (ShotAge < .47 ? Flight : 0.) - (bBow ? 17. * Wind : 0.));
	Pieces[Bolt]->SetRelativeLocationAndRotation(Tool.TransformPosition(Offset), Tool.GetRotation());
	Pieces[Bolt]->SetVisibility(ShotAge < .47 || ShotAge >= .74);
}

void URealmNightInfantryVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Collapse(Fall + Seconds);
		return;
	}
	auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Player || bReleased || GetOwner()->IsHidden())
	{
		return;
	}
	const auto* Unit = CastChecked<ARealmUnit>(GetOwner());
	const uint32 Id = Unit->GetEntityId();
	const FVector Point = Unit->GetActorLocation();
	uint32 Target = 0;
	uint16 CastYaw = 0;
	int32 Current = Unit->GetHealth();
	bool bWall = false;
	FVector AimPoint = FVector::ZeroVector;
	if (GetNetMode() == NM_Standalone)
	{
		bWall = Unit->InShieldWall();
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		if (Combat)
		{
			CastYaw = Combat->VisibleCastHeading(Id, Player->GetSeatId());
			const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
			for (const auto& Shot : Combat->RecentShots())
			{
				if (Shot.Source == Id && Fog->CanObserve(Player->GetSeatId(), Shot.Target))
				{
					if (const auto* Actor = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Shot.Target))
					{
						Target = Shot.Target;
						AimPoint = Actor->GetActorLocation();
						break;
					}
				}
			}
		}
	}
	else
	{
		const auto& Rows = Player->BattleView().Entities;
		auto Visible = [&](uint32 Key)
		{
			return Rows.FindByPredicate([Key](const auto& Item) { return Item.Id == Key && !Item.bRemembered; });
		};
		const auto* Row = Visible(Id);
		if (!Row)
		{
			return;
		}
		bWall = Row->bShieldWall;
		Current = Row->Health;
		CastYaw = Row->CastHeading;
		if (!Row->ShotTargets.IsEmpty())
		{
			if (const auto* Victim = Visible(Row->ShotTargets[0]))
			{
				Target = Victim->Id;
				AimPoint = Victim->Location;
			}
		}
	}

	Clock += Seconds;
	ShotAge += Seconds;
	const FVector Move = Point - Previous;
	Previous = Point;
	const double Distance = Move.Size2D();
	if (Distance > .01 && Distance < 300.)
	{
		Stride += Distance * (bShield ? .046 : bBow ? .032 : .037);
		Speed = 1.;
		if (ShotAge > .55)
		{
			Heading = Move.Rotation().Yaw;
		}
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - 5. * Seconds);
	}
	if (CastYaw && CastYaw != LastCast)
	{
		bSkill = true;
		ShotAge = 0.;
		Heading = (CastYaw - 1) * .01;
	}
	else if (Target && Target != LastTarget && !CastYaw && ShotAge > .5)
	{
		bSkill = false;
		ShotAge = 0.;
		Heading = (AimPoint - Point).Rotation().Yaw;
	}
	LastCast = CastYaw;
	LastTarget = Target;
	Hit = Current < Health ? 1. : FMath::Max(0., Hit - Seconds * 2.8);
	Health = Current;
	SetWorldRotation(FRotator(0., Heading, 0.));
	Pose(bWall);
}

void URealmNightInfantryVisual::Wreck()
{
	using namespace NightInfantry;
	const auto* Unit = Cast<ARealmEntity>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (bReleased || !Unit || Unit->IsHidden() || !Player || !Unit->IsVisibleTo(Player->GetSeatId())
		|| ARealmBridgeVisual::OnOtherLevel(*Unit, ARealmBridgeVisual::WantsLower(GetWorld())))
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
	auto* Rig = Assemble(Shell, Unit->GetDefinitionId(), Pieces[Body]->GetMaterial(Pieces[Body]->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	// Only the soul ledger can create a lamp. The local remnant carries no team or wall marker.
	Shell->Tags.Add(TEXT("NightInfantryRemnant"));
	Shell->Tags.Add(Unit->GetDefinitionId());
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->LastPose.SetNum(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		if (Pieces[I])
		{
			Rig->LastPose[I] = Pieces[I]->GetRelativeTransform();
		}
	}
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmNightInfantryVisual::Collapse(double Seconds)
{
	using namespace NightInfantry;
	Fall = Seconds;
	auto Drop = [&](int32 Index, FVector Rest, FRotator Angle, double Delay)
	{
		const FTransform& Start = LastPose[Index];
		const double T = FMath::Clamp((Fall - Delay) / .55, 0., 1.);
		const double Slide = FMath::SmoothStep(0., 1., T);
		const FQuat Spin = FQuat::Slerp(Start.GetRotation(), Angle.Quaternion(), Slide);
		FVector Position = FMath::Lerp(Start.GetLocation(), Rest, Slide);
		const FBox Box = Pieces[Index]->GetStaticMesh()->GetBoundingBox().TransformBy(FTransform(Spin));
		Position.Z = FMath::Max(1. - Box.Min.Z, FMath::Lerp(Start.GetLocation().Z, 0., T * T));
		Pieces[Index]->SetRelativeLocationAndRotation(Position, Spin);
	};
	Pieces[Bolt]->SetVisibility(false);
	Drop(Body, {0., 0., 0.}, FRotator(-86., 8., 10.), .06);
	Drop(Head, {109., 16., 0.}, FRotator(-101., 59., 14.), .12);
	Drop(Weapon, {28., 115., 0.}, FRotator(bBow ? -32. : bShield ? 0. : 12., 17., 0.), .09);
	if (bShield)
	{
		Pieces[Link]->SetVisibility(false);
		Drop(Shield, {95., -126., 0.}, FRotator(-90., -23., 0.), .11);
	}
	if (bBow)
	{
		const auto& Tool = Pieces[Weapon]->GetRelativeTransform();
		Pieces[Hook]->SetRelativeLocationAndRotation(Tool.TransformPosition(Bind[Hook] - Bind[Weapon]), Tool.GetRotation());
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Drop(ThighL + I, {-4., 21. * Side, 0.}, FRotator(-83., -Side * 16., 0.), 0.);
		Drop(BootL + I, {-62., 39. * Side, 0.}, FRotator(-92., -Side * 28., 0.), .03);
		Drop(ArmL + I, {45., Side * 42., 0.}, FRotator(-72., Side * 20., 4.), .08);
		Drop(BracerL + I, {31., Side * 74., 0.}, FRotator(-37., 52. * Side, 76.), .15);
		if (Pieces[PlateL + I])
		{
			Drop(PlateL + I, {-46., Side * 105., 0.}, FRotator(20., Side * 60., Side * 98.), .02);
		}
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.96, 1.43, Seconds)));
}
