#include "Art/RealmScholarVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

URealmScholarVisual::URealmScholarVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmScholarVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmScholarVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color, Unit->GetDefinitionId());
	if (Rig)
	{
		Rig->Present(0.f, -1, 0, 0);
	}
	return Rig != nullptr;
}

URealmScholarVisual* URealmScholarVisual::Assemble(AActor* Owner, UMaterialInterface* Color, FName Type)
{
	const bool bWater = Type == TEXT("ARC_U03");
	const bool bStorm = Type == TEXT("ARC_U05");
	const bool bWalker = Type == TEXT("ARC_U07");
	const bool bMedic = Type == TEXT("ARC_U09");
	const bool bSpace = Type == TEXT("ARC_U12");
	const bool bMaster = Type == TEXT("ARC_U13");
	const auto* Folder = bSpace ? TEXT("SpaceMage") : bMaster ? TEXT("Elementalist")
		: bWalker ? TEXT("LightningWalker") : bMedic ? TEXT("Healer") : bWater ? TEXT("Apprentice")
		: bStorm ? TEXT("StarMage") : TEXT("FrostMage");
	const FString Key = Type.ToString();
	const FString Path = FString::Printf(TEXT("/Game/Civilizations/Arcane/%s_Mesh.%s_Mesh"), *Key, *Key);
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, *Path);
	const auto* Anchor = Hull ? Hull->FindSocket(bSpace ? TEXT("Focus") : bWalker ? TEXT("Hand_R") : bMedic ? TEXT("Book") : TEXT("Grip")) : nullptr;
	if (!Anchor)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	auto Load = [&](const TCHAR* Name, bool bShared = false)
	{
		const FString Part = (bShared ? FString(TEXT("ARC_U03")) : Key) + TEXT("_") + Name;
		const FString AssetPath = FString::Printf(TEXT("/Game/Civilizations/Arcane/%s/%s.%s"),
			bShared ? TEXT("Apprentice") : Folder, *Part, *Part);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *AssetPath);
		Assets.Add(Name, Asset);
		return Asset != nullptr;
	};
	for (auto* Name : {TEXT("Body"), TEXT("Arm"), TEXT("Cuff"), TEXT("Palm"), TEXT("Thigh"), TEXT("Boot")})
	{
		if (!Load(Name, true))
		{
			return nullptr;
		}
	}
	if (!Load(TEXT("Head")) || !Load(TEXT("Hem"), !bWalker && !bMedic))
	{
		return nullptr;
	}
	if (bWalker)
	{
		if (!Hull->FindSocket(TEXT("Hand_L")) || !Load(TEXT("BladeR")) || !Load(TEXT("BladeL")))
		{
			return nullptr;
		}
	}
	else if (bMedic)
	{
		if (!Load(TEXT("Spine")) || !Load(TEXT("LeafR")) || !Load(TEXT("LeafL")) || !Load(TEXT("Link")))
		{
			return nullptr;
		}
	}
	else if (bSpace)
	{
		if (!Load(TEXT("Orbit")) || !Load(TEXT("Meridian")) || !Load(TEXT("Focus")) || !Load(TEXT("Gate")))
		{
			return nullptr;
		}
	}
	else if (!Load(TEXT("Staff")) || (bWater && !Load(TEXT("Drop")))
		|| (bMaster && (!Load(TEXT("Crown")) || !Load(TEXT("Shard0")) || !Load(TEXT("Shard1")) || !Load(TEXT("Shard2"))))
		|| (bStorm && (!Load(TEXT("ForkL")) || !Load(TEXT("ForkR")))))
	{
		return nullptr;
	}
	auto* Rod = Assets.FindRef(TEXT("Staff"));
	if (bMaster && !Rod->FindSocket(TEXT("Break")))
	{
		return nullptr;
	}
	if (Rod && (!Rod->FindSocket(TEXT("StaffTip")) || !Rod->FindSocket(TEXT("Grip"))
		|| (!bWater && !Rod->FindSocket(TEXT("Support")))))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmScholarVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Previous = Owner->GetActorLocation();
	Rig->Team = Color;
	Rig->RegisterComponent();
	auto Piece = [&](USceneComponent* Parent, const TCHAR* Name, FVector Pivot, const TCHAR* Suffix = TEXT(""))
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Name));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(FName(*(FString(bWalker || bMedic ? TEXT("Specialist") : TEXT("Scholar")) + Name + Suffix)));
		Mesh->SetRelativeLocation(Pivot);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Body = Piece(Rig, TEXT("Body"), {0.,0.,98.});
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Head = Piece(Rig->Body, TEXT("Head"), {3.,0.,72.});
	Rig->Hem = Piece(Rig->Body, TEXT("Hem"), {-10.,0.,10.});
	Rig->Grip = Anchor->RelativeLocation - FVector(0.,0.,98.);
	if (bWalker)
	{
		Rig->Blades.Add(Piece(Rig->Body, TEXT("BladeR"), Rig->Grip));
		Rig->Blades.Add(Piece(Rig->Body, TEXT("BladeL"),
			Hull->FindSocket(TEXT("Hand_L"))->RelativeLocation - FVector(0.,0.,98.)));
	}
	else if (bMedic)
	{
		Rig->Spine = Piece(Rig->Body, TEXT("Spine"), Rig->Grip);
		Rig->Leaves.Add(Piece(Rig->Spine, TEXT("LeafR"), FVector::ZeroVector));
		Rig->Leaves.Add(Piece(Rig->Spine, TEXT("LeafL"), FVector::ZeroVector));
		Rig->Link = Piece(Rig, TEXT("Link"), FVector::ZeroVector);
		Rig->Link->SetCastShadow(false);
		Rig->Link->SetVisibility(false);
	}
	else if (bSpace)
	{
		Rig->Focus = Piece(Rig->Body,TEXT("Focus"),Rig->Grip);
		Rig->Orbit = Piece(Rig->Body,TEXT("Orbit"),Rig->Grip);
		Rig->Meridian = Piece(Rig->Body,TEXT("Meridian"),Rig->Grip);
		Rig->Entrance = Piece(Rig,TEXT("Gate"),FVector::ZeroVector);
		Rig->Exit = Piece(Rig,TEXT("Gate"),FVector::ZeroVector);
		Rig->Entrance->ComponentTags.Add(TEXT("ScholarEntrance"));
		Rig->Exit->ComponentTags.Add(TEXT("ScholarExit"));
		for (auto* Gate : {Rig->Entrance.Get(),Rig->Exit.Get()})
		{
			Gate->SetCastShadow(false);
			Gate->SetVisibility(false);
		}
	}
	else
	{
		Rig->Staff = Piece(Rig->Body, TEXT("Staff"), Rig->Grip);
		if (bMaster)
		{
			Rig->Crown = Piece(Rig->Staff,TEXT("Crown"),Rod->FindSocket(TEXT("Break"))->RelativeLocation);
			for (auto* Name : {TEXT("Shard0"),TEXT("Shard1"),TEXT("Shard2")})
			{
				auto* Stone = Piece(Rig->Body,Name,FVector::ZeroVector);
				Stone->ComponentTags.Add(TEXT("ScholarShard"));
				Rig->Shards.Add(Stone);
			}
		}
	}
	if (bWater)
	{
		Rig->Drop = Piece(Rig->Body, TEXT("Drop"), {51.,-48.,55.});
	}
	if (bStorm)
	{
		const FVector Hinge = Rod->FindSocket(TEXT("StaffTip"))->RelativeLocation.GetSafeNormal() * 157.;
		Rig->Forks.Add(Piece(Rig->Staff, TEXT("ForkR"), Hinge));
		Rig->Forks.Add(Piece(Rig->Staff, TEXT("ForkL"), Hinge));
	}
	for (double Side : {1., -1.})
	{
		const auto* Suffix = Side > 0. ? TEXT("R") : TEXT("L");
		Rig->Arms.Add(Piece(Rig->Body, TEXT("Arm"), {0.,Side * 32.,59.}, Suffix));
		Rig->Forearms.Add(Piece(Rig->Body, TEXT("Cuff"), FVector::ZeroVector, Suffix));
		Rig->Hands.Add(Piece(Rig->Body, TEXT("Palm"), FVector::ZeroVector, Suffix));
		auto* Leg = Piece(Rig, TEXT("Thigh"), {0.,Side * 17.,98.}, Suffix);
		Rig->Thighs.Add(Leg);
		Rig->Boots.Add(Piece(Leg, TEXT("Boot"), {4.,0.,-46.}, Suffix));
	}
	return Rig;
}

void URealmScholarVisual::PoseArms(double Release, double Spell)
{
	const FVector Rest(13.,16.,-35.);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		auto* Arm = Arms[I].Get();
		auto* Sleeve = Forearms[I].Get();
		const FVector Shoulder = Arm->GetRelativeLocation();
		const bool bFree = I && Drop;
		const FVector Palm(51. - 22. * Speed, -48., 24. + 39. * Spell + 3. * FMath::Sin(Phase));
		FVector Hold = Palm;
		if (Focus)
		{
			Hold = {43. + 11. * Recoil - 12. * Speed, Side * (53. - 23. * Spell),
				44. + Side * 12. * FMath::Sin(Phase) + 22. * Spell};
		}
		else if (Spine)
		{
			Hold = Spine->GetRelativeTransform().TransformPosition(
				Leaves[I]->GetRelativeTransform().TransformPosition({0.,Side * 42.,-8.}));
		}
		else if (!Blades.IsEmpty())
		{
			Hold = Blades[I]->GetRelativeLocation();
		}
		else if (!bFree)
		{
			Hold = Staff->GetRelativeTransform().TransformPosition(
				Staff->GetSocketTransform(I ? TEXT("Support") : TEXT("Grip"), RTS_Component).GetLocation());
		}
		const FVector Hand = FMath::Lerp(Hold, FVector(34., Side * 42., -10.), Release);
		// Bend the elbow out and down in the plane of the two grips.
		const FVector Reach = Hand - Shoulder;
		const FVector Aim = Reach.GetSafeNormal();
		const FVector Bend = FVector::VectorPlaneProject(FVector(0.,Side * .75,-1.), Aim).GetSafeNormal();
		const double Mid = Reach.Size() * .5;
		const FVector Elbow = Shoulder + Reach * .5 + Bend * FMath::Sqrt(FMath::Max(0., 41. * 41. - Mid * Mid));
		Arm->SetRelativeRotation(FQuat::FindBetweenNormals(Rest.GetSafeNormal(), (Elbow - Shoulder).GetSafeNormal()));
		Arm->SetRelativeScale3D(FVector((Elbow - Shoulder).Size() / Rest.Size()));
		Sleeve->SetRelativeLocationAndRotation(Elbow, FQuat::FindBetweenNormals(FVector::ForwardVector, (Hand - Elbow).GetSafeNormal()));
		Sleeve->SetRelativeScale3D({(Hand - Elbow).Size() / 38.,1.,1.});
		Hands[I]->SetRelativeLocationAndRotation(Hand, FRotator(0.,0.,bFree ? -60. * Spell + 15. * FMath::Sin(Phase) : 0.));
		if (bFree)
		{
			Drop->SetRelativeLocation(Hand + FVector(0.,0.,31. + 8. * FMath::Sin(Phase * 2.) + 48. * Spell));
			Drop->SetRelativeScale3D(FVector(1. - .85 * Spell));
		}
	}
}

void URealmScholarVisual::PoseRings(double Spell, double Release)
{
	const double Tilt = 9. * FMath::Sin(Phase) + 17. * Speed;
	const double Close = FMath::Max(Spell,FMath::SmoothStep(.48,.94,Recoil));
	const double Open = 1. - Close;
	const FVector Pivot = Grip + FVector(-14. * Speed,8. * FMath::Sin(Phase),6. * FMath::Cos(Phase));
	// The landing poses are relative to the feet, independent of the torso's pitch.
	auto Pose = [&](UStaticMeshComponent* Ring, double Side)
	{
		const FTransform Upright(FRotator(17. * Side * Open,Tilt,Side * (51. * Open + 14. * Flinch)),Pivot);
		const FTransform Down(FRotator(0.,Side * 35.,0.),{75.,Side * 48.,12. + 8. * Side});
		FTransform Orient;
		Orient.Blend(Upright,Down.GetRelativeTransform(Body->GetRelativeTransform()),Release);
		Ring->SetRelativeTransform(Orient);
	};
	Pose(Orbit,1.);
	Pose(Meridian,-1.);
	const double Flight = FMath::Clamp((.78 - Recoil) / .62,0.,1.);
	if (bLaunched && Recoil > .16 && Release == 0.)
	{
		const FVector Origin = Orbit->GetComponentLocation();
		const FQuat Direction = FQuat::FindBetweenNormals(FVector::UpVector,(SpearTarget - Origin).GetSafeNormal());
		Focus->SetWorldLocationAndRotation(FMath::Lerp(Origin,SpearTarget,Flight),Direction);
	}
	else
	{
		bLaunched = false;
		Focus->SetRelativeLocationAndRotation(Pivot,FRotator(0.,0.,12. * FMath::Sin(Phase)));
	}
	Focus->SetRelativeScale3D(FVector((1. - Release) * (1. - .65 * Spell)));
	const bool bCast = SpellAge < .76 && !From.Equals(To,1.) && Fall < 0.;
	Entrance->SetVisibility(bCast);
	Exit->SetVisibility(bCast);
	if (bCast)
	{
		const double T = SpellAge / .76;
		Entrance->SetWorldLocationAndRotation(From,FRotator(0.,T * 148.,0.));
		Exit->SetWorldLocationAndRotation(To,FRotator(0.,-T * 148.,0.));
		Entrance->SetRelativeScale3D(FVector(1.35 * (1. - FMath::SmoothStep(.05,.85,T))));
		Exit->SetRelativeScale3D(FVector(1.35 * FMath::Sin(T * UE_DOUBLE_PI)));
	}
}

void URealmScholarVisual::PoseShards(double Spell, double Release)
{
	const FVector Tip = Staff->GetRelativeTransform().TransformPosition(
		Staff->GetSocketTransform(TEXT("StaffTip"),RTS_Component).GetLocation());
	const double Gather = FMath::SmoothStep(.6,1.,Recoil) * (1. - Spell);
	for (int32 I = 0; I < Shards.Num(); ++I)
	{
		const double Angle = Phase - .62 * Speed + I * UE_DOUBLE_TWO_PI / 3.;
		const double Wave = FMath::Sin(Angle);
		const double Radius = 91. + 37. * Spell;
		const FVector Float(-8.5 + Radius * FMath::Cos(Angle) - 22. * Speed, Radius * Wave,
			108. + 18. * Wave - 45. * Spell + 26. * Flinch * FMath::Cos(Angle));
		const FVector Floor = Body->GetRelativeTransform().InverseTransformPosition({-42. + I * 66.,-68. + I * 57.,22.});
		const double Loss = FMath::SmoothStep(.12 * I,.76 + .12 * I,Release);
		Shards[I]->SetRelativeLocationAndRotation(FMath::Lerp(FMath::Lerp(Float,Tip,Gather),Floor,Loss),
			FRotator(12. * Wave + 96. * Loss,Angle * 57.29578,19. * Flinch));
	}
	Crown->SetRelativeRotation(FRotator(0.,82. * Release,0.));
}

void URealmScholarVisual::PoseSpecialist(double Swing, double Dash, double FallAmount)
{
	if (Spine)
	{
		Spine->SetRelativeLocationAndRotation(Grip + FVector(-11. * Speed,0.,32. * Raise - 33. * FallAmount),
			FRotator(13. * Speed + 9. * Raise,0.,6. * Swing));
		for (int32 I = 0; I < 2; ++I)
		{
			const double Side = I ? -1. : 1.;
			const double Flutter = FMath::Abs(FMath::Sin(Phase * 2. + I * 1.5));
			const double Angle = FMath::Lerp(8. + 6. * Flutter + 44. * Flinch * Flutter, 85., FallAmount);
			Leaves[I]->SetRelativeRotation(FRotator(0.,0.,-Side * Angle));
		}
		return;
	}
	const double Cross = FMath::Square(FMath::Max(0., FMath::Sin(Phase))) * (1. - Speed)
		* (1. - Recoil) * (1. - Dash) * (1. - FallAmount);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const double Cut = (I == int32(bOffHand) ? Recoil : 0.) * (1. - FallAmount);
		const FVector Hand(Grip.X + 25. * Cut - 27. * Dash - 17. * Side * Swing - 28. * FallAmount,
			Side * (Grip.Y - 22. * Cross + 10. * Speed), Grip.Z + Side * 13. * Cross + 18. * Cut - 11. * FallAmount);
		Blades[I]->SetRelativeLocationAndRotation(Hand,
			FRotator(-31. * Cut - 58. * FallAmount + 12. * Flinch,
				Side * (47. * Dash - 85. * Cross - 59. * Cut), Side * 16. * Flinch));
	}
}

void URealmScholarVisual::UpdateLink(uint32 Target)
{
	if (!Link)
	{
		return;
	}
	const auto* Patient = Target ? GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target) : nullptr;
	const bool bShow = Patient && !Patient->IsHidden()
		&& Patient->GetOwnerSeat() == CastChecked<ARealmUnit>(GetOwner())->GetOwnerSeat();
	Link->SetVisibility(bShow);
	if (bShow)
	{
		const FVector Start = Hands[0]->GetComponentLocation() + GetForwardVector() * 9.;
		const FVector Delta = Patient->GetActorLocation() + FVector(0.,0.,105.) - Start;
		Link->SetWorldLocationAndRotation(Start, Delta.Rotation());
		Link->SetRelativeScale3D({Delta.Size() / 100.,1.,1.});
	}
}

void URealmScholarVisual::Present(float Seconds, int32 Cooldown, uint32 Target, int32 Health)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	if (Focus && LastCooldown == 0 && Cooldown > 0)
	{
		From = Previous;
		To = Point;
	}
	Previous = Point;
	const double Distance = Travel.Size2D();
	const bool bDash = !Blades.IsEmpty() && LastCooldown == 0 && Cooldown > 0;
	DashAge = bDash ? 0. : DashAge + Seconds;
	if (bDash && Distance > .1)
	{
		Heading = Travel.Rotation().Yaw;
		Speed = 0.;
	}
	else if (Distance > .1 && Distance < 300.)
	{
		Heading = Travel.Rotation().Yaw;
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 258., UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - Seconds * 5.);
	}
	if (Target && Target != LastTarget)
	{
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Heading = (Victim->GetActorLocation() - Point).Rotation().Yaw;
			if (Focus)
			{
				SpearTarget = Victim->GetActorLocation() + FVector(0.,0.,85.);
				bLaunched = true;
			}
		}
		Recoil = 1.;
		bOffHand = !bOffHand;
	}
	else
	{
		Recoil = FMath::Max(0., Recoil - Seconds * 2.8);
	}
	LastTarget = Target;
	// A restored cooldown is not a new cast.
	SpellAge = LastCooldown == 0 && Cooldown > 0 ? 0. : SpellAge + Seconds;
	LastCooldown = Cooldown;
	Flinch = Health > 0 && Health < PreviousHealth ? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	PreviousHealth = Health;
	Phase = FMath::Fmod(Phase + Seconds * 2.6, UE_DOUBLE_TWO_PI);
	const double Spell = FMath::SmoothStep(0., .23, SpellAge) * (1. - FMath::SmoothStep(.39, .76, SpellAge));
	const double Swing = Speed * FMath::Sin(Stride);
	const double Dash = 1. - FMath::SmoothStep(.12,.47,DashAge);
	Raise = FMath::FInterpConstantTo(Raise, Spine && Target ? 1. : 0., Seconds, 5.);
	const double Hip = 98. - 14. * Dash - Speed * (7. - 5. * FMath::Abs(FMath::Cos(Stride)));
	SetRelativeRotation(FRotator(0., Heading, 0.));
	Body->SetRelativeLocationAndRotation({0.,0.,Hip}, FRotator(-10. * Speed + 9. * Flinch - 27. * Dash, 5. * Swing, 17. * Flinch + (Blades.IsEmpty() ? 0. : 12. * Swing)));
	Head->SetRelativeRotation(FRotator(Forks.IsEmpty() ? 0. : 23. + 8. * Spell, 12. * FMath::Sin(Phase), 0.));
	Hem->SetRelativeRotation(FRotator(-Speed * (27. + 6. * FMath::Sin(Stride * 2.)),0.,7. * Swing));
	const double Idle = FMath::Sin(Phase);
	if (Focus)
	{
		PoseRings(Spell,0.);
	}
	else if (Crown)
	{
		Staff->SetRelativeLocationAndRotation(Grip + FVector(10. * Recoil,0.,14. * Speed - 12. * Spell),
			FRotator(4. * Idle - 21. * Speed - 38. * Spell - 18. * Recoil,0.,14. * Flinch));
		PoseShards(Spell,0.);
	}
	else if (Spine || !Blades.IsEmpty())
	{
		PoseSpecialist(Swing, Dash, 0.);
	}
	else if (Drop)
	{
		Staff->SetRelativeLocationAndRotation(Grip + FVector(29. * Recoil - 35. * Speed,0.,12. * Recoil),
			FRotator(6. * Idle - 25. * Recoil, 104. * Speed, 0.));
	}
	else if (Forks.IsEmpty())
	{
		const double Slash = Spell * FMath::Lerp(-32., 37., FMath::SmoothStep(.16, .50, SpellAge));
		Staff->SetRelativeLocationAndRotation(Grip + FVector(18. * Recoil,0.,7. * Speed),
			FRotator(3. * Idle + 18. * Speed - 16. * Recoil, Slash, 19. * Flinch));
	}
	else
	{
		Staff->SetRelativeLocationAndRotation(Grip + FVector(0.,0.,22. * Spell + 6. * Speed),
			FRotator(4. * Idle - 13. * Speed + 9. * Recoil,0.,11. * Flinch));
		const double Spread = 22. * FMath::Max(Spell, Recoil) + Flinch * 12. * FMath::Cos(Phase * 17.);
		for (int32 I = 0; I < 2; ++I)
		{
			Forks[I]->SetRelativeRotation(FRotator(0.,0.,I ? -Spread : Spread));
		}
	}
	PoseArms(0., Spell);
	UpdateLink(Target);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const double Knee = 38. * Side * Swing + 11. * Speed;
		const double Bend = Speed * (18. + 47. * FMath::Max(0., Side * FMath::Cos(Stride)));
		const FRotator Upper(Knee,0.,0.);
		const FRotator Lower(Knee - Bend,0.,0.);
		const FVector Foot = Upper.RotateVector({4.,0.,-46.})
			+ Lower.RotateVector({Knee < Bend ? 23. : -16.,0.,-52.});
		const FVector Offset(Foot.X, Side * 17., 0.);
		const double Ground = FRealmRoadGraph::RaisedRoadScale(Point)
			* FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Offset).Y) - Point.Z;
		Thighs[I]->SetRelativeLocationAndRotation({0.,Side * 17.,FMath::Max(Hip, Ground - Foot.Z)}, Upper);
		Boots[I]->SetRelativeRotation(FRotator(-Bend,0.,0.));
	}
}

void URealmScholarVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		const auto* Orders = GetWorld()->GetSubsystem<URealmOrderRouter>();
		const bool bOwn = Player->GetSeatId() == Unit->GetOwnerSeat();
		const auto* Civ = Orders && bOwn ? Orders->Civilization.Get() : nullptr;
		const int32 Cooldown = Civ ? Civ->AbilityCooldown(*Unit) : -1;
		uint32 Target = Shot ? Shot->Target : 0;
		if (Spine && Civ && Civ->Support.State(Id) == ERealmSupportState::Working)
		{
			const auto& Queue = Orders->GetQueue(Id);
			Target = Queue.IsEmpty() ? 0 : Queue[0].TargetEntityId;
		}
		Present(Seconds, Cooldown, Target, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		const uint32 Target = Spine ? (Row->Owner == Player->GetSeatId()
			&& Row->SupportState == static_cast<uint8>(ERealmSupportState::Working) ? Row->Target : 0)
			: (Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0]);
		Present(Seconds, Row->AbilityCooldown, Target, Row->Health);
	}
}

void URealmScholarVisual::Wreck()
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
	auto* Rig = Assemble(Shell, Team, Unit->GetDefinitionId());
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(Focus || Crown ? TEXT("ArchmageRemnant") : Staff ? TEXT("ScholarRemnant") : TEXT("SpecialistRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->Heading = Heading;
	Rig->Present(0.f, -1, 0, 1);
	if (Staff)
	{
		Rig->ReleasePose = Staff->GetRelativeTransform() * Body->GetRelativeTransform();
	}
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmScholarVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Kneel = FMath::SmoothStep(0., .44, Seconds);
	const double Release = FMath::SmoothStep(.07, .54, Seconds);
	const double Hip = 98. - 42. * Kneel;
	Body->SetRelativeLocationAndRotation({0.,0.,Hip}, FRotator(-46. * Kneel,0.,(Drop ? 38. : 7.) * Kneel));
	Head->SetRelativeRotation(FRotator(-27. * Kneel,0.,0.));
	Hem->SetRelativeRotation(FRotator(-34. * Kneel,0.,0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Pitch = I ? 78. : 0.;
		Thighs[I]->SetRelativeLocationAndRotation({0.,I ? -17. : 17.,Hip}, FRotator(Pitch * Kneel,0.,0.));
		Boots[I]->SetRelativeRotation(FRotator((I ? -78. : -87.) * Kneel,0.,0.));
	}
	if (Drop)
	{
		Drop->SetVisibility(false);
	}
	if (Staff)
	{
		const FVector Axis = Staff->GetSocketTransform(TEXT("StaffTip"), RTS_Component).GetLocation().GetSafeNormal();
		const FTransform Ground(FQuat::FindBetweenNormals(Axis,FVector::ForwardVector), FVector(14.,83.,Drop ? 12. : 34.));
		FTransform Loose;
		Loose.Blend(ReleasePose, Ground, Release);
		Staff->SetRelativeTransform(Loose.GetRelativeTransform(Body->GetRelativeTransform()));
		if (Crown)
		{
			PoseShards(0.,Release);
		}
		PoseArms(Release,0.);
	}
	else if (Focus)
	{
		PoseRings(0.,Release);
		PoseArms(Release,0.);
	}
	else
	{
		PoseSpecialist(0.,0.,Kneel);
		PoseArms(0.,0.);
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.96,1.43,Seconds)));
}
