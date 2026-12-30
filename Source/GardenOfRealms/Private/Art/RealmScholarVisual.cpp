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
	const auto* Folder = bWater ? TEXT("Apprentice") : bStorm ? TEXT("StarMage") : TEXT("FrostMage");
	const FString Key = Type.ToString();
	const FString Path = FString::Printf(TEXT("/Game/Civilizations/Arcane/%s_Mesh.%s_Mesh"), *Key, *Key);
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, *Path);
	const auto* Anchor = Hull ? Hull->FindSocket(TEXT("Grip")) : nullptr;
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
	for (auto* Name : {TEXT("Body"), TEXT("Hem"), TEXT("Arm"), TEXT("Cuff"), TEXT("Palm"), TEXT("Thigh"), TEXT("Boot")})
	{
		if (!Load(Name, true))
		{
			return nullptr;
		}
	}
	if (!Load(TEXT("Head")) || !Load(TEXT("Staff")) || (bWater && !Load(TEXT("Drop")))
		|| (bStorm && (!Load(TEXT("ForkL")) || !Load(TEXT("ForkR")))))
	{
		return nullptr;
	}
	auto* Rod = Assets.FindChecked(TEXT("Staff"));
	if (!Rod->FindSocket(TEXT("StaffTip")) || !Rod->FindSocket(TEXT("Grip"))
		|| (!bWater && !Rod->FindSocket(TEXT("Support"))))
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Scholar")) + Name + Suffix)));
		Mesh->SetRelativeLocation(Pivot);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Body = Piece(Rig, TEXT("Body"), {0.,0.,98.});
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Head = Piece(Rig->Body, TEXT("Head"), {3.,0.,72.});
	Rig->Hem = Piece(Rig->Body, TEXT("Hem"), {-10.,0.,10.});
	Rig->Grip = Anchor->RelativeLocation - FVector(0.,0.,98.);
	Rig->Staff = Piece(Rig->Body, TEXT("Staff"), Rig->Grip);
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
		const FVector Hold = bFree ? Palm : Staff->GetRelativeTransform().TransformPosition(
			Staff->GetSocketTransform(I ? TEXT("Support") : TEXT("Grip"), RTS_Component).GetLocation());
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

void URealmScholarVisual::Present(float Seconds, int32 Cooldown, uint32 Target, int32 Health)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	const double Distance = Travel.Size2D();
	if (Distance > .1 && Distance < 300.)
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
		}
		Recoil = 1.;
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
	const double Hip = 98. - Speed * (7. - 5. * FMath::Abs(FMath::Cos(Stride)));
	SetRelativeRotation(FRotator(0., Heading, 0.));
	Body->SetRelativeLocationAndRotation({0.,0.,Hip}, FRotator(-10. * Speed + 9. * Flinch, 5. * Swing, 17. * Flinch));
	Head->SetRelativeRotation(FRotator(Forks.IsEmpty() ? 0. : 23. + 8. * Spell, 12. * FMath::Sin(Phase), 0.));
	Hem->SetRelativeRotation(FRotator(-Speed * (27. + 6. * FMath::Sin(Stride * 2.)),0.,7. * Swing));
	const double Idle = FMath::Sin(Phase);
	if (Drop)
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
		const int32 Cooldown = Unit->GetOwnerSeat() == Player->GetSeatId() && Orders && Orders->Civilization.IsValid() ? Orders->Civilization->Elements.Cooldown(Id) : -1;
		Present(Seconds, Cooldown, Shot ? Shot->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->AbilityCooldown, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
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
	Shell->Tags.Add(TEXT("ScholarRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->Heading = Heading;
	Rig->Present(0.f, -1, 0, 1);
	Rig->ReleasePose = Staff->GetRelativeTransform() * Body->GetRelativeTransform();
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
	const FVector Axis = Staff->GetSocketTransform(TEXT("StaffTip"), RTS_Component).GetLocation().GetSafeNormal();
	const FTransform Ground(FQuat::FindBetweenNormals(Axis,FVector::ForwardVector), FVector(14.,83.,Drop ? 12. : 34.));
	FTransform Loose;
	Loose.Blend(ReleasePose, Ground, Release);
	Staff->SetRelativeTransform(Loose.GetRelativeTransform(Body->GetRelativeTransform()));
	PoseArms(Release,0.);
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.96,1.43,Seconds)));
}
