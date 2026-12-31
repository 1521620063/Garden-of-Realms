#include "Art/RealmEmeraldInfantryVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

URealmEmeraldInfantryVisual::URealmEmeraldInfantryVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmEmeraldInfantryVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmEmeraldInfantryVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Unit->GetDefinitionId(), Color);
	if (Rig)
	{
		Rig->Present(0.f, CastChecked<ARealmUnit>(Unit)->GetHealth(), false, 0, FVector::ZeroVector);
	}
	return Rig != nullptr;
}

URealmEmeraldInfantryVisual* URealmEmeraldInfantryVisual::Assemble(AActor* Owner, FName Id, UMaterialInterface* Color)
{
	const bool bGuard = Id == TEXT("EMR_U04");
	const bool bHawk = Id == TEXT("EMR_U05");
	const TCHAR* Folder = bGuard ? TEXT("VineGuard") : bHawk ? TEXT("HawkArcher") : TEXT("LongbowElf");
	TArray<FString> Names = {TEXT("Body"), TEXT("Head"), TEXT("ArmL"), TEXT("ArmR"), TEXT("BracerL"),
		TEXT("BracerR"), TEXT("ThighL"), TEXT("ThighR"), TEXT("BootL"), TEXT("BootR"), TEXT("Arrow")};
	if (bGuard)
	{
		Names.Append({TEXT("Crossbow"), TEXT("Shield"), TEXT("RootL"), TEXT("RootR")});
	}
	else
	{
		Names.Append({TEXT("Bow"), TEXT("StringA"), TEXT("StringB")});
		if (bHawk)
		{
			Names.Add(TEXT("Plume"));
		}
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
	auto* Rig = NewObject<URealmEmeraldInfantryVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Previous = Owner->GetActorLocation();
	Rig->Team = Color;
	Rig->RegisterComponent();
	auto Piece = [&](USceneComponent* Parent, FString Name, FVector Offset, bool bExtra = false)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Name));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Emerald")) + (bExtra ? FString(TEXT("Extra")) : Name))));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Body = Piece(Rig, TEXT("Body"), {0., 0., 111.});
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Head = Piece(Rig->Body, TEXT("Head"), {3., 0., 75.});
	Rig->Weapon = Piece(Rig->Body, bGuard ? TEXT("Crossbow") : TEXT("Bow"), FVector::ZeroVector);
	Rig->Arrow = Piece(Rig->Weapon, TEXT("Arrow"), FVector::ZeroVector);
	if (bGuard)
	{
		Rig->Shield = Piece(Rig->Body, TEXT("Shield"), {68., -37., 14.});
	}
	else
	{
		Rig->Cords.Add(Piece(Rig->Weapon, TEXT("StringA"), FVector::ZeroVector));
		Rig->Cords.Add(Piece(Rig->Weapon, TEXT("StringB"), FVector::ZeroVector));
		if (bHawk)
		{
			Rig->Plume = Piece(Rig->Head, TEXT("Plume"), {-12., 0., 42.});
		}
		else
		{
			Rig->Extra = Piece(Rig->Weapon, TEXT("Arrow"), FVector::ZeroVector, true);
		}
	}
	for (double Side : {-1., 1.})
	{
		const FString Suffix = Side < 0. ? TEXT("L") : TEXT("R");
		Rig->Arms.Add(Piece(Rig->Body, TEXT("Arm") + Suffix, {0., Side * 32., 60.}));
		Rig->Bracers.Add(Piece(Rig->Body, TEXT("Bracer") + Suffix, FVector::ZeroVector));
		auto* Thigh = Piece(Rig, TEXT("Thigh") + Suffix, {0., Side * 16.5, 111.});
		Rig->Thighs.Add(Thigh);
		Rig->Boots.Add(Piece(Thigh, TEXT("Boot") + Suffix, {6.5, 0., -51.}));
		if (bGuard)
		{
			Rig->Roots.Add(Piece(Rig->Shield, TEXT("Root") + Suffix, {0., Side * 31., -89.}));
		}
	}
	return Rig;
}

void URealmEmeraldInfantryVisual::PoseArms(FVector LeftHand, FVector RightHand)
{
	auto Link = [](UStaticMeshComponent* Part, FVector Start, FVector End, FVector Bind)
	{
		const FVector Segment = End - Start;
		Part->SetRelativeLocationAndRotation(Start, FQuat::FindBetweenVectors(Bind, Segment));
		Part->SetRelativeScale3D(FVector(Segment.Size() / Bind.Size()));
	};
	for (int32 I = 0; I < 2; ++I)
	{
		const FVector Shoulder = Arms[I]->GetRelativeLocation();
		const FVector Palm = I ? RightHand : LeftHand;
		const FVector Reach = Palm - Shoulder;
		const FVector Direction = Reach.GetSafeNormal();
		const FVector Out(-.35, I ? 1. : -1., -.85);
		const FVector Bend = (Out - Direction * (Out | Direction)).GetSafeNormal();
		const double Height = FMath::Sqrt(FMath::Max(0., 42. * 42. - .25 * Reach.SizeSquared()));
		const FVector Elbow = Shoulder + .5 * Reach + Bend * Height;
		const FVector Forearm = Shield ? (I ? FVector(39., -5., 25.) : FVector(26., -1., -27.))
			: I ? (Plume ? FVector(22.47, -61., 2.11) : FVector(10., -61., 20.)) : FVector(36., 15., 7.);
		Link(Arms[I], Shoulder, Elbow, I ? FVector(21., 8., -32.) : FVector(34., -4., -19.));
		Link(Bracers[I], Elbow, Palm, Forearm);
	}
}

void URealmEmeraldInfantryVisual::PoseWeapon(double Swing, double FallAmount)
{
	const double Ready = 1. - FMath::SmoothStep(.42, .7, ShotAge);
	const double Flight = FMath::SmoothStep(.2, .48, ShotAge);
	const double Kick = FMath::SmoothStep(.18, .23, ShotAge) * (1. - FMath::SmoothStep(.23, .42, ShotAge));
	const bool bLoaded = ShotAge < .48 || ShotAge >= .68;
	Arrow->SetVisibility(bLoaded && FallAmount == 0.);
	const FVector Axis = Plume ? FRotator(34., 0., 0.).Vector() : FVector::ForwardVector;
	auto Loose = [&](UStaticMeshComponent* Shaft, FVector Aim, FVector DrawOffset, double Offset)
	{
		const bool bFlying = ShotAge > .2 && ShotAge < .68;
		const FVector Travel = bFlying ? Weapon->GetComponentQuat().UnrotateVector(Aim.GetSafeNormal()) : Axis;
		const FVector Position = bFlying ? Travel * (Flight * 450.) : DrawOffset;
		Shaft->SetRelativeLocationAndRotation(Position + FVector(0., Offset, 0.), FQuat::FindBetweenVectors(Axis, Travel));
	};
	if (Shield)
	{
		const double Check = (1. - Root) * (1. - Speed) * (1. - Ready) * FMath::Max(0., FMath::Sin(Phase));
		Shield->SetRelativeLocationAndRotation({68. + (1. - Root) * (6. * Ready - 9. * Flinch), -37., 14. + 12. * Check},
			FRotator(6. * Check - 16. * Flinch * (1. - Root), 0., 0.));
		Shield->SetRelativeScale3D({1. - .42 * Flinch, 1., 1.});
		for (int32 I = 0; I < Roots.Num(); ++I)
		{
			Roots[I]->SetVisibility(Root > .01 && FallAmount == 0.);
			Roots[I]->SetRelativeScale3D(FVector(FMath::Max(.01, Root)));
			Roots[I]->SetRelativeRotation(FRotator(0., (I ? 1. : -1.) * 24. * Root, 0.));
		}
		Weapon->SetRelativeLocationAndRotation({60. - 12. * Kick, 35., 53. + 4. * Ready},
			FRotator(-7. * Check + 4. * Kick, 0., 0.));
		Loose(Arrow, PrimaryAim, FVector::ZeroVector, 0.);
		PoseArms(Shield->GetRelativeTransform().TransformPosition({-8., 0., 0.}), Weapon->GetRelativeLocation());
		return;
	}

	const double Draw = FMath::SmoothStep(0., .15, ShotAge) * (1. - FMath::SmoothStep(.15, .2, ShotAge))
		+ (1. - Ready) * (1. - Speed) * .21 * FMath::Max(0., FMath::Sin(Phase));
	const double AimPitch = Plume ? FMath::Clamp(PrimaryAim.Rotation().Pitch, 8., 76.) : 0.;
	const double Pitch = (Plume ? (AimPitch - 34.) * Ready : -9. * (1. - Ready)) - 16. * Kick + 9. * Swing;
	const double Roll = Plume ? 9. * Swing - 34. * FallAmount : (1. - Ready) * 58. * Speed + 24. * Flinch;
	const FVector Grip(70. - 13. * Speed - 17. * FallAmount, -21., 48. + 18. * Ready + 6. * Swing);
	const FQuat Tilt = FRotator(Pitch, -Body->GetRelativeRotation().Yaw, Roll).Quaternion();
	Weapon->SetRelativeLocationAndRotation(Grip, Tilt);
	const FVector Brace = Axis * (Plume ? -32. : -39.);
	const FVector Nock = Brace - Axis * (33. * Draw);
	for (int32 I = 0; I < Cords.Num(); ++I)
	{
		const FVector Bind = Plume ? FRotator(34., 0., 0.).RotateVector({0., 0., I ? -96. : 96.})
			: FVector(0., I ? 143. : -143., 0.);
		const FVector Line = Bind + Brace - Nock;
		Cords[I]->SetRelativeLocationAndRotation(Nock, FQuat::FindBetweenVectors(Bind, Line));
		Cords[I]->SetRelativeScale3D(FVector(Line.Size() / Bind.Size()));
	}
	PoseArms(Grip, Grip + Tilt.RotateVector(Nock));
	Loose(Arrow, PrimaryAim, Nock - Brace, 0.);
	if (Extra)
	{
		Extra->SetVisibility(bDouble && ShotAge < .48 && FallAmount == 0.);
		Loose(Extra, SecondaryAim, Nock - Brace, 8.);
	}
}

void URealmEmeraldInfantryVisual::Present(float Seconds, int32 Health, bool bRooted, uint32 Target, FVector Aim, uint32 Second, FVector OtherAim)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	const double Distance = Travel.Size2D();
	Root = FMath::FInterpConstantTo(Root, bRooted ? 1. : 0., double(Seconds), 5.);
	if (!bRooted && Distance > .1 && Distance < 300.)
	{
		Heading = Travel.Rotation().Yaw;
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 311., UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else
	{
		Speed = bRooted || Distance >= 300. ? 0. : FMath::Max(0., Speed - Seconds * 5.);
	}
	ShotAge += Seconds;
	if (Target && (Target != LastTarget || (Second && Second != LastSecond)))
	{
		PrimaryAim = Aim;
		SecondaryAim = OtherAim;
		bDouble = Second != 0;
		ShotAge = 0.;
	}
	LastTarget = Target;
	LastSecond = Second;
	if (ShotAge < .5)
	{
		Heading = PrimaryAim.Rotation().Yaw;
	}
	Flinch = Health > 0 && Health < PreviousHealth ? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	PreviousHealth = Health;
	Phase = FMath::Fmod(Phase + Seconds * 2.6, UE_DOUBLE_TWO_PI);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Swing = Speed * FMath::Sin(Stride);
	const double Bounce = (1. - Root) * (Speed * (15. * FMath::Abs(FMath::Cos(Stride)) - 10.) + 1.5 * FMath::Sin(Phase));
	const double Stance = FMath::SmoothStep(0., .12, ShotAge) * (1. - FMath::SmoothStep(.32, .67, ShotAge));
	Body->SetRelativeLocationAndRotation({0., 0., 111. + Bounce}, FRotator(-12. * Speed,
		Shield ? 0. : 22. * Stance, 19. * Flinch * (1. - Root)));
	Head->SetRelativeRotation(FRotator(Plume ? 13. + 19. * Stance : 4. * FMath::Sin(Phase), -Body->GetRelativeRotation().Yaw, 0.));
	if (Plume)
	{
		Plume->SetRelativeRotation(FRotator(-14. * Stance + 11. * Swing, 0., 8. * FMath::Sin(Phase)));
	}
	PoseWeapon(Swing, 0.);
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Knee = (Plume ? 52. : 41.) * Swing * Side + 8. * Speed;
		const double Bend = Speed * (19. + 37. * FMath::Max(0., Side * FMath::Cos(Stride)));
		auto* Thigh = Thighs[I].Get();
		Thigh->SetRelativeRotation(FRotator(Knee,0.,0.));
		Boots[I]->SetRelativeRotation(FRotator(-Bend,0.,0.));
		const FVector Toe = Thigh->GetRelativeRotation().RotateVector({6.5,0.,-51.})
			+ FRotator(Knee - Bend,0.,0.).RotateVector({Knee < Bend ? 18. : -15.,0.,-60.});
		const FVector Offset(Toe.X,Side * 16.5,0.);
		const double Ground = Road * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Offset).Y) - Point.Z;
		Thigh->SetRelativeLocation({0.,Offset.Y, FMath::Max(111. + Bounce, Ground - Toe.Z)});
	}
}

void URealmEmeraldInfantryVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
	uint32 Targets[2] = {};
	FVector Aim[2] = {FVector::ZeroVector, FVector::ZeroVector};
	int32 Count = 0;
	auto Add = [&](uint32 Victim, FVector Point)
	{
		if (Count < 2 && Victim != Targets[0])
		{
			Targets[Count] = Victim;
			Aim[Count++] = Point - Unit->GetActorLocation();
		}
	};
	int32 Health = Unit->GetHealth();
	bool bRooted = false;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		bRooted = Civ && Civ->RootSteps(Id) > 0;
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
		if (Combat)
		{
			for (const auto& Shot : Combat->RecentShots())
			{
				if (Shot.Source == Id && Fog->CanObserve(Player->GetSeatId(), Shot.Target))
				{
					if (const auto* Victim = Registry->Find(Shot.Target))
					{
						Add(Shot.Target, Victim->GetActorLocation());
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
		Health = Row->Health;
		bRooted = Row->RootSteps > 0;
		for (uint32 Victim : Row->ShotTargets)
		{
			if (const auto* Visible = Find(Victim))
			{
				Add(Victim, Visible->Location);
			}
		}
	}
	Present(Seconds, Health, bRooted, Targets[0], Aim[0], Targets[1], Aim[1]);
}

void URealmEmeraldInfantryVisual::Wreck()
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
	auto* Rig = Assemble(Shell, Unit->GetDefinitionId(), Team);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("EmeraldInfantryRemnant"));
	Shell->Tags.Add(Unit->GetDefinitionId());
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmEmeraldInfantryVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Kneel = FMath::SmoothStep(0., .34, Seconds);
	const double Drop = FMath::SmoothStep(.17, .66, Seconds);
	PoseWeapon(0., Kneel);
	Arrow->SetVisibility(false);
	Body->SetRelativeLocationAndRotation({0.,0.,111. - 53. * Kneel - 37. * Drop},
		FRotator(-84. * Drop, 0., 17. * (Kneel - Drop)));
	Head->SetRelativeRotation(FRotator(-8. * Drop, 32. * Drop, 0.));
	if (Plume)
	{
		Plume->SetRelativeRotation(FRotator(52. * Drop, 0., 0.));
	}
	// Dropped equipment rolls independently of the torso. Keep its lowest corner on the road.
	auto Lower = [&](UStaticMeshComponent* Part, FVector End, FRotator Rotation)
	{
		const FTransform Torso = Body->GetRelativeTransform();
		const FVector Start = Torso.TransformPosition(Part->GetRelativeLocation());
		const FQuat Turn = FQuat::Slerp(Torso.GetRotation() * Part->GetRelativeRotation().Quaternion(), Rotation.Quaternion(), Drop);
		FVector Point = FMath::Lerp(Start, End, Drop);
		const FTransform Local(Turn, FVector::ZeroVector, Part->GetRelativeScale3D());
		const double Floor = 1. - Part->GetStaticMesh()->GetBoundingBox().TransformBy(Local).Min.Z;
		Point.Z = FMath::Max(Point.Z, Floor);
		Part->SetRelativeLocationAndRotation(Torso.InverseTransformPosition(Point), Torso.GetRotation().Inverse() * Turn);
	};
	if (Shield)
	{
		Shield->SetRelativeScale3D({1. - .66 * Kneel, 1., 1.});
		Lower(Shield, {158., -60., 0.}, FRotator(-90., -13., 0.));
		Lower(Weapon, {116., 62., 0.}, FRotator(0., 18., 0.));
	}
	else
	{
		Lower(Weapon, {138., -21., 0.}, FRotator(0., 23., Plume ? -90. : 0.));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		Thighs[I]->SetRelativeLocation({0.,I ? 16.5 : -16.5, Body->GetRelativeLocation().Z});
		Thighs[I]->SetRelativeRotation(FRotator(-86. * Drop, 0., 0.));
		Boots[I]->SetRelativeRotation(FRotator(-84. * (Kneel - Drop), 0., 0.));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.42, Seconds)));
}
