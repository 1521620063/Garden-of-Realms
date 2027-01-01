#include "Art/RealmNightVeilVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

namespace NightVeil
{
	enum EPart
	{
		Body, Head, ThighL, ThighR, BootL, BootR, ArmL, ArmR, BracerL, BracerR, CloakL, CloakR,
		BladeL, BladeR, Staff, Window, Petal, Count
	};
	const TCHAR* const Names[] = {
		TEXT("Body"), TEXT("Head"), TEXT("ThighL"), TEXT("ThighR"), TEXT("BootL"), TEXT("BootR"),
		TEXT("ArmL"), TEXT("ArmR"), TEXT("BracerL"), TEXT("BracerR"), TEXT("CloakL"), TEXT("CloakR"),
		TEXT("BladeL"), TEXT("BladeR"), TEXT("Staff"), TEXT("Window"), TEXT("Petal")
	};
	static_assert(UE_ARRAY_COUNT(Names) == Count);
}

URealmNightVeilVisual::URealmNightVeilVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmNightVeilVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Cast<ARealmUnit>(Unit) || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmNightVeilVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Unit->GetDefinitionId(), Color, false);
	if (Rig)
	{
		Rig->Pose();
	}
	return Rig != nullptr;
}

URealmNightVeilVisual* URealmNightVeilVisual::Assemble(AActor* Owner, FName Type, UMaterialInterface* Color, bool bRemnant)
{
	using namespace NightVeil;
	const bool bBlades = Type == TEXT("NGT_U12");
	UStaticMesh* Meshes[Count] = {};
	for (int32 I = 0; I < Count; ++I)
	{
		if (bBlades ? I >= Staff : (I == BladeL || I == BladeR))
		{
			continue;
		}
		const FString Key = Type.ToString() + TEXT("_") + Names[I];
		const FString Path = TEXT("/Game/Civilizations/EternalNight/NightVeil/") + Key + TEXT(".") + Key;
		Meshes[I] = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Meshes[I] || !Meshes[Body]->FindSocket(Names[I]))
		{
			return nullptr;
		}
	}
	if (!Meshes[BracerL]->FindSocket(TEXT("Hand_L")) || !Meshes[BracerR]->FindSocket(TEXT("Hand_R"))
		|| (!bBlades && !Meshes[Staff]->FindSocket(TEXT("StaffTip"))))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmNightVeilVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	Rig->bAssassin = bBlades;
	Rig->Team = Color;
	Rig->Parts.SetNum(Count);
	Rig->Bind.SetNumZeroed(Count);
	auto Piece = [&](USceneComponent* Parent, UStaticMesh* Mesh, const TCHAR* Name)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("NightVeil")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	for (int32 I = 0; I < Count; ++I)
	{
		if (!Meshes[I])
		{
			continue;
		}
		USceneComponent* Parent = Rig;
		if (I == Window || I == Petal)
		{
			Parent = Rig->Parts[Staff];
		}
		Rig->Bind[I] = Meshes[Body]->FindSocket(Names[I])->RelativeLocation;
		auto* Part = Piece(Parent, Meshes[I], Names[I]);
		Rig->Parts[I] = Part;
		if (I == Window || I == Petal)
		{
			Part->SetRelativeLocation(Rig->Bind[I] - Rig->Bind[Staff]);
		}
		if (Meshes[I]->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
	}
	if (!bRemnant)
	{
		if (bBlades)
		{
			Rig->Veil = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/RealmPalette/MI_Realm_veil.MI_Realm_veil"));
		}
		auto* Mesh = bBlades ? Meshes[BladeR] : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		Rig->Projectile = Piece(Rig, Mesh, TEXT("Projectile"));
		Rig->Projectile->SetVisibility(false);
		Rig->Projectile->SetCastShadow(false);
		if (!bBlades)
		{
			Rig->Projectile->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
				TEXT("/Game/Environment/RealmPalette/MI_Realm_indigo.MI_Realm_indigo")));
		}
	}
	return Rig;
}

void URealmNightVeilVisual::SetCloak(bool bConcealed)
{
	using namespace NightVeil;
	if (!bAssassin || bConcealed == bVeiled)
	{
		return;
	}
	bVeiled = bConcealed;
	// Only visible actors acquire the translucent material. Fog controls the actor itself.
	for (int32 I = Body; I <= CloakR; ++I)
	{
		auto* Part = Parts[I].Get();
		const UStaticMesh* Mesh = Part->GetStaticMesh();
		const int32 Band = Mesh->GetMaterialIndex(TEXT("lamp"));
		for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
		{
			UMaterialInterface* Base = Mesh->GetMaterial(Slot);
			if (Slot == Band)
			{
				Base = Team;
			}
			Part->SetMaterial(Slot, bVeiled && Veil && Slot != Band ? Veil.Get() : Base);
		}
		Part->SetCastShadow(!bVeiled);
	}
	Parts[BladeL]->SetVisibility(!bVeiled);
	Parts[BladeR]->SetVisibility(!bVeiled);
	if (bVeiled)
	{
		ShotAge = 1.;
		Projectile->SetVisibility(false);
	}
}

void URealmNightVeilVisual::StepLegs(double Swing)
{
	using namespace NightVeil;
	const FVector Point = GetOwner()->GetActorLocation();
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	const auto& Torso = Parts[Body]->GetRelativeTransform();
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Air = FMath::Max(0., Side * FMath::Cos(Stride)) * Speed;
		const double Bend = (bAssassin ? 18. : 10.) * Speed + (bAssassin ? 39. : 27.) * Air;
		const FRotator Upper((bAssassin ? 33. : 24.) * Side * Swing + .52 * Bend, 0., 0.);
		const FRotator Lower(Upper.Pitch - Bend, 0., 0.);
		const FVector Knee = Upper.RotateVector(Bind[BootL + I] - Bind[ThighL + I]);
		const auto Box = Parts[BootL + I]->GetStaticMesh()->GetBoundingBox();
		const FVector Sole = Knee + Lower.RotateVector({Lower.Pitch < 0. ? Box.Max.X : Box.Min.X, 0., Box.Min.Z});
		FVector Hip = Torso.TransformPosition(Bind[ThighL + I]);
		const double Y = Point.Y + GetComponentQuat().RotateVector(Hip + Sole).Y;
		Hip.Z = Road * FRealmRoadGraph::SurfaceZ(Y) - Point.Z - Sole.Z + Air * (bAssassin ? 19. : 11.);
		Parts[ThighL + I]->SetRelativeLocationAndRotation(Hip, Upper);
		Parts[BootL + I]->SetRelativeLocationAndRotation(Hip + Knee, Lower);
	}
}

void URealmNightVeilVisual::Pose()
{
	using namespace NightVeil;
	const double Swing = FMath::Sin(Stride) * Speed;
	const double Breath = FMath::Sin(Phase);
	const double Draw = FMath::SmoothStep(0., .12, ShotAge) * (1. - FMath::SmoothStep(.12, .23, ShotAge));
	const double Strike = FMath::SmoothStep(.1, .23, ShotAge) * (1. - FMath::SmoothStep(.25, .6, ShotAge));
	const double Open = FMath::SmoothStep(.18, .31, ShotAge) * (1. - FMath::SmoothStep(.31, .69, ShotAge));
	const double Lean = bAssassin ? 17. * Speed + 9. * Fold : 4. * Speed;
	const double Hips = 108. + 1.2 * Breath - (bAssassin ? 6. : 2.) * FMath::Abs(Swing);
	Parts[Body]->SetRelativeLocationAndRotation({-8. * Hit, 0., Hips}, FRotator(-Lean - 8. * Strike + 15. * Hit,
		(bAssassin ? 7. : 2.) * Swing + 19. * Draw - 14. * Strike, -13. * Hit));
	const auto& Torso = Parts[Body]->GetRelativeTransform();
	Parts[Head]->SetRelativeLocationAndRotation(Torso.TransformPosition(Bind[Head]),
		Torso.GetRotation() * FRotator(.65 * Lean + 3. * Breath, -7. * Swing + 11. * Strike, 0.).Quaternion());
	StepLegs(Swing);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Flare = 26. * Open + 5. * Breath + 7. * Speed;
		Parts[CloakL + I]->SetRelativeLocationAndRotation(Torso.TransformPosition(Bind[CloakL + I]),
			FRotator(-16. * Speed + 3. * Breath - 14. * Open, Side * (41. * Fold - Flare) + Swing * 8.,
				Side * (18. * Fold - Flare * .55)));
		const double Raise = bAssassin ? -22. * Swing * Side + (I ? 46. * Strike - 29. * Draw : -21. * Strike)
			: -7. * Swing * Side + (I ? 35. * Strike : 11. * Breath);
		const double Curl = bAssassin ? 12. * Fold + 9. * Breath + (I ? 51. * Draw - 17. * Strike : -9. * Swing)
			: I ? 16. * Draw + 7. * Speed + 2. * Breath : 18. * Breath + 12. * Strike;
		const FVector Shoulder = Torso.TransformPosition(Bind[ArmL + I]);
		const auto Arm = Torso.GetRotation() * FRotator(Raise, 0., 0.).Quaternion();
		const FVector Elbow = Shoulder + Arm.RotateVector(Bind[BracerL + I] - Bind[ArmL + I]);
		const auto Wrist = Torso.GetRotation() * FRotator(Curl, Side * (9. * Draw - 22. * Fold), 0.).Quaternion();
		Parts[ArmL + I]->SetRelativeLocationAndRotation(Shoulder, Arm);
		Parts[BracerL + I]->SetRelativeLocationAndRotation(Elbow, Wrist);
		if (bAssassin)
		{
			const FVector Hand = Elbow + Wrist.RotateVector(Bind[BladeL + I] - Bind[BracerL + I]);
			Parts[BladeL + I]->SetRelativeLocationAndRotation(Hand, Wrist * FRotator(-7. * Speed, Side * 9. * Swing, 0.).Quaternion());
		}
		else if (I)
		{
			const FVector Hand = Elbow + Wrist.RotateVector(Bind[Staff] - Bind[BracerR]);
			Parts[Staff]->SetRelativeLocationAndRotation(Hand, FRotator(-30. * Strike + 6. * Swing + 3. * Breath,
				0., 13. * Hit + (bWithering ? 9. : 0.)));
			Parts[Window]->SetRelativeRotation(FRotator(0., 0., Spin));
			Parts[Petal]->SetRelativeRotation(FRotator(0., 0., Spin + 21. * Hit));
			Parts[Petal]->SetRelativeLocation(Bind[Petal] - Bind[Staff] + FVector(16. * Hit, 0., -18. * Hit));
		}
	}
	const bool bFlying = !bVeiled && ShotAge >= .18 && ShotAge < .54;
	Projectile->SetVisibility(bFlying);
	if (bAssassin)
	{
		Parts[BladeR]->SetVisibility(!bVeiled && !bFlying);
	}
	if (bFlying)
	{
		if (!bLaunched)
		{
			Release = bAssassin ? Parts[BracerR]->GetSocketLocation(TEXT("Hand_R")) : Parts[Staff]->GetSocketLocation(TEXT("StaffTip"));
			bLaunched = true;
		}
		const double T = (ShotAge - .18) / .36;
		const FVector Path = Impact - Release;
		const FRotator Angle = Path.Rotation() + FRotator(bAssassin ? 180. + T * 720. : 0., 0., 0.);
		Projectile->SetWorldLocationAndRotation(Release + Path * T + FVector(0., 0., 240. * T * (1. - T)), Angle);
		Projectile->SetRelativeScale3D(bAssassin ? FVector(1.) : FVector(.41 + .24 * FMath::Sin(T * UE_DOUBLE_PI)));
	}
}

void URealmNightVeilVisual::Present(float Seconds, int32 Health, bool bConcealed, bool bWither, uint32 Target, FVector Aim)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const double Distance = bObserved ? FVector::Dist2D(Point, Previous) : 0.;
	if (!bObserved)
	{
		Speed = Hit = 0.;
		LastTarget = 0;
		ShotAge = 1.;
		Fold = bConcealed ? 1. : 0.;
	}
	SetCloak(bConcealed);
	Fold = FMath::FInterpConstantTo(Fold, bVeiled ? 1. : 0., double(Seconds), 4.);
	bWithering = bWither;
	Spin = FRotator::NormalizeAxis(Spin + Seconds * (bWithering ? -175. : 64.));
	Phase = FMath::Fmod(Phase + 2.7 * Seconds, UE_DOUBLE_TWO_PI);
	ShotAge += Seconds;
	StillTime = Distance > .1 ? 0. : StillTime + Seconds;
	if (Distance > .1 && Distance < 260.)
	{
		if (ShotAge > .48)
		{
			Heading = (Point - Previous).Rotation().Yaw;
		}
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / (bAssassin ? 238. : 188.), UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else if (StillTime > .075 || Distance >= 260.)
	{
		Speed = FMath::Max(0., Speed - Seconds * 5.);
	}
	if (Target && Target != LastTarget && !bVeiled)
	{
		ShotAge = 0.;
		Heading = (Aim - Point).Rotation().Yaw;
		Impact = Aim + FVector(0., 0., 70.);
		bLaunched = false;
	}
	LastTarget = bVeiled ? 0 : Target;
	Hit = bObserved && Health < PreviousHealth ? 1. : FMath::Max(0., Hit - Seconds * 3.);
	PreviousHealth = Health;
	Previous = Point;
	bObserved = true;
	SetWorldRotation(FRotator(0., Heading, 0.));
	Pose();
}

void URealmNightVeilVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		const auto* Combat = Civ ? Civ->Combat.Get() : nullptr;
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
		Present(Seconds, Unit->GetHealth(), Civ && Civ->Abilities.ReconSteps(Id) > 0,
			Civ && Civ->Abilities.FieldSteps(Id) > 0, Target, Aim);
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
	Present(Seconds, Row->Health, Row->bConcealed, Row->bFieldPose, Target, Aim);
}

void URealmNightVeilVisual::Wreck()
{
	using namespace NightVeil;
	const auto* Unit = Cast<ARealmEntity>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Unit || bReleased || Unit->IsHidden() || !Player || !Unit->IsVisibleTo(Player->GetSeatId())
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
	UMaterialInterface* Charcoal = Parts[Body]->GetStaticMesh()->GetMaterial(Parts[Body]->GetMaterialIndex(TEXT("graphite")));
	auto* Rig = Assemble(Shell, Unit->GetDefinitionId(), Charcoal, true);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("NightVeilRemnant"));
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

void URealmNightVeilVisual::Collapse(double Seconds)
{
	using namespace NightVeil;
	Fall = Seconds;
	auto Drop = [&](int32 Index, FVector End, FRotator Angle, double Delay)
	{
		const double T = FMath::Clamp((Fall - Delay) / .57, 0., 1.);
		const double Slide = FMath::SmoothStep(0., 1., T);
		const auto& Start = LastPose[Index];
		const FQuat Spin = FQuat::Slerp(Start.GetRotation(), Angle.Quaternion(), Slide);
		FVector Place = FMath::Lerp(Start.GetLocation(), End, Slide);
		Place.Z = FMath::Max(1. - Parts[Index]->GetStaticMesh()->GetBoundingBox().TransformBy(FTransform(Spin)).Min.Z,
			FMath::Lerp(Start.GetLocation().Z, End.Z, T * T));
		Parts[Index]->SetRelativeLocationAndRotation(Place, Spin);
	};
	const double Lean = bAssassin ? 31. : 0.;
	Drop(Body, {14., 0., 0.}, FRotator(-81., Lean, 9.), .06);
	Drop(Head, {85., Lean, 0.}, FRotator(-75., Lean, 18.), .1);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Drop(ThighL + I, {-5., 18. * Side, 0.}, FRotator(-76., Side * 10., 0.), 0.);
		Drop(BootL + I, {-59., 30. * Side, 0.}, FRotator(-73., Side * 17., 0.), 0.);
		Drop(ArmL + I, {60., 42. * Side, 0.}, FRotator(-52., Side * 10., 29. * Side), .07);
		Drop(BracerL + I, {48., 61. * Side, 0.}, FRotator(-13., Side * 34., 0.), .085);
		Drop(CloakL + I, {65., 29. * Side, 32.}, FRotator(-82., Lean - 14. * Side, 0.), .11);
		if (bAssassin)
		{
			Drop(BladeL + I, {74., Side * 102., 0.}, FRotator(22., Side * 18., 0.), .1);
		}
	}
	if (!bAssassin)
	{
		Drop(Staff, {50., 127., 0.}, FRotator(-89., 9., 0.), .075);
		Parts[Window]->SetRelativeTransform(LastPose[Window]);
		const double Crack = FMath::SmoothStep(.2, .79, Fall);
		FTransform Fragment = LastPose[Petal];
		Fragment.AddToTranslation({0., 66. * Crack, 58. * Crack});
		Fragment.ConcatenateRotation(FRotator(0., 0., 126. * Crack).Quaternion());
		Parts[Petal]->SetRelativeTransform(Fragment);
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1., 1.44, Seconds)));
}
