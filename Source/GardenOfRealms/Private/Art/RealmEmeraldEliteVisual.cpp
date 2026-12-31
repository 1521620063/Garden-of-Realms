#include "Art/RealmEmeraldEliteVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Navigation/RealmRoadGraph.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

bool URealmEmeraldEliteVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Cast<ARealmUnit>(Unit) || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	return Unit->FindComponentByClass<URealmEmeraldEliteVisual>() || Assemble(Unit, Unit->GetDefinitionId(), Color);
}

URealmEmeraldEliteVisual* URealmEmeraldEliteVisual::Assemble(AActor* Owner, FName Id, UMaterialInterface* Color)
{
	const bool bHunter = Id == TEXT("EMR_U12");
	const bool bPriest = Id == TEXT("EMR_U13");
	const bool bMammoth = Id == TEXT("EMR_U14");
	const TCHAR* Folder = bHunter ? TEXT("LeafHunter") : bPriest ? TEXT("ForestPriest")
		: bMammoth ? TEXT("AncientMammoth") : TEXT("WorldTree");

	// Blender pivots are absolute. Resolve the entire set before registering any component.
	struct FJoint
	{
		FName Name;
		FName Parent;
		FVector Pivot;
		UStaticMesh* Mesh = nullptr;
	};
	TArray<FJoint, TInlineAllocator<16>> Joints;
	auto Add = [&](FString Name, FString Parent, FVector Pivot)
	{
		Joints.Add(FJoint{FName(*Name), FName(*Parent), Pivot});
	};
	if (bHunter || bPriest)
	{
		Add(TEXT("Body"), TEXT(""), {0., 0., 111.});
		Add(TEXT("Head"), TEXT("Body"), {3., 0., 186.});
		if (bHunter)
		{
			Add(TEXT("Bow"), TEXT("Body"), {58., -24., 149.});
			Add(TEXT("Arrow"), TEXT("Bow"), {58., -24., 149.});
			Add(TEXT("StringA"), TEXT("Bow"), {27., -24., 149.});
			Add(TEXT("StringB"), TEXT("Bow"), {27., -24., 149.});
		}
		else
		{
			Add(TEXT("Staff"), TEXT("Body"), {52., 42., 151.});
			Add(TEXT("Pod"), TEXT("Staff"), {72., 42., 334.});
		}
	}
	else if (bMammoth)
	{
		Add(TEXT("Body"), TEXT(""), {0., 0., 245.});
		Add(TEXT("Head"), TEXT("Body"), {151., 0., 282.});
		Add(TEXT("Trunk"), TEXT("Head"), {257., 0., 225.});
		Add(TEXT("TrunkTip"), TEXT("Trunk"), {294.1, 0., 109.1});
	}
	else
	{
		Add(TEXT("Body"), TEXT(""), {0., 0., 229.});
		Add(TEXT("Head"), TEXT("Body"), {44., 0., 445.4});
		Add(TEXT("Crown"), TEXT("Body"), {0., 0., 545.});
	}
	for (double S : {-1., 1.})
	{
		const FString Side = S < 0. ? TEXT("L") : TEXT("R");
		if (bHunter || bPriest)
		{
			Add(TEXT("Arm") + Side, TEXT("Body"), {0., 32. * S, 171.});
			Add(TEXT("Bracer") + Side, TEXT("Body"), {27., 41. * S, 138.2});
			Add(TEXT("Thigh") + Side, TEXT(""), {0., 16.5 * S, 111.});
			Add(TEXT("Boot") + Side, TEXT(""), {6.5, 16.5 * S, 60.});
			if (bHunter)
			{
				Add(TEXT("Cape") + Side, TEXT("Body"), {-10.2, 28.7 * S, 172.9});
			}
			else
			{
				Add(TEXT("Vine") + Side, TEXT("Body"), {-17.3, 31.1 * S, 176.5});
			}
		}
		else if (bMammoth)
		{
			Add(TEXT("Ear") + Side, TEXT("Head"), {165., 66.5 * S, 302.1});
			Add(TEXT("Tusk") + Side, TEXT("Head"), {235.4, 46. * S, 210.7});
			for (FString Leg : {TEXT("Fore"), TEXT("Hind")})
			{
				const double X = Leg == TEXT("Fore") ? 121. : -125.;
				Add(Leg + Side, TEXT(""), {X, 68. * S, 237.7});
				Add(Leg + TEXT("Foot") + Side, TEXT(""), {X, 68. * S, 118.});
			}
		}
		else
		{
			Add(TEXT("Root") + Side, TEXT(""), {0., 62.1 * S, 216.2});
			Add(TEXT("Bough") + Side, TEXT("Body"), {0., 58. * S, 514.3});
			Add(TEXT("Arm") + Side, TEXT("Body"), {0., 144.3 * S, 453.8});
			Add(TEXT("Hand") + Side, TEXT("Arm") + Side, {102., 246. * S, 186.});
			if (S > 0.)
			{
				Add(TEXT("Seed"), TEXT("HandR"), {157., 246., 145.});
			}
		}
	}
	for (auto& Joint : Joints)
	{
		const FString Key = Id.ToString() + TEXT("_") + Joint.Name.ToString();
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/%s/%s.%s"), Folder, *Key, *Key);
		Joint.Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Joint.Mesh)
		{
			return nullptr;
		}
	}
	auto* Rig = NewObject<URealmEmeraldEliteVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Team = Color;
	Rig->Previous = Owner->GetActorLocation();
	Rig->RegisterComponent();
	for (const auto& Joint : Joints)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
		USceneComponent* Parent = Rig;
		FVector Offset = Joint.Pivot;
		if (!Joint.Parent.IsNone())
		{
			Parent = Rig->Parts.FindChecked(Joint.Parent);
			Offset -= Joints.FindByPredicate([&](const auto& Other) { return Other.Name == Joint.Parent; })->Pivot;
		}
		Mesh->SetupAttachment(Parent);
		Mesh->SetRelativeLocation(Offset);
		Mesh->SetStaticMesh(Joint.Mesh);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(FName(*(TEXT("Elite") + Joint.Name.ToString())));
		if (Joint.Name == TEXT("Body"))
		{
			Mesh->SetMaterialByName(TEXT("lamp"), Color);
		}
		Mesh->RegisterComponent();
		Rig->Parts.Add(Joint.Name, Mesh);
	}
	return Rig;
}

URealmEmeraldEliteVisual::URealmEmeraldEliteVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

namespace
{
void AlignEliteLink(UStaticMeshComponent* Mesh, FVector Start, FVector End, FVector Rest)
{
	const FVector Segment = End - Start;
	Mesh->SetRelativeLocationAndRotation(Start, FQuat::FindBetweenVectors(Rest, Segment));
	Mesh->SetRelativeScale3D(FVector(Segment.Size() / Rest.Size()));
}

double ElitePulse(double Time, double Peak, double End)
{
	return FMath::SmoothStep(0., Peak, Time) * (1. - FMath::SmoothStep(Peak, End, Time));
}
}

void URealmEmeraldEliteVisual::Launch(UStaticMeshComponent* Payload, FVector Rest, double Arc)
{
	if (ShotAge < .2 || ShotAge >= .74)
	{
		Payload->SetVisibility(true);
		Payload->SetRelativeLocationAndRotation(Rest, FRotator::ZeroRotator);
		return;
	}
	if (!bThrown)
	{
		Release = Payload->GetAttachParent()->GetComponentTransform().TransformPosition(Rest);
		bThrown = true;
	}
	const double T = FMath::Clamp((ShotAge - .2) / .38, 0., 1.);
	const FVector Path = Aim.GetClampedToMaxSize(950.);
	const FVector Lift(0., 0., 4. * Arc);
	Payload->SetVisibility(T < 1.);
	Payload->SetWorldLocationAndRotation(Release + Path * T + Lift * (T * (1. - T)),
		(Path + Lift * (1. - 2. * T)).Rotation());
}

void URealmEmeraldEliteVisual::Humanoid()
{
	const bool bHunter = Parts.Contains(TEXT("Bow"));
	const double Swing = Speed * FMath::Sin(Stride);
	const double Draw = ElitePulse(ShotAge, .16, .21);
	const double Cast = ElitePulse(ShotAge, .25, .66);
	const double Breath = FMath::Sin(Phase);
	const double Drop = bHunter ? Power * 22. + 12. * Speed : 0.;
	auto* Body = Part(TEXT("Body"));
	Body->SetRelativeLocationAndRotation({0., 0., 111. - Drop + 5. * FMath::Abs(Swing) + Breath},
		FRotator(-Drop * .5 - 7. * Speed + 10. * Flinch, 7. * Swing, 18. * Flinch));
	Part(TEXT("Head"))->SetRelativeRotation(FRotator(Drop * .4, -7. * Swing, 0.));
	FVector Hands[2];
	if (bHunter)
	{
		auto* Bow = Part(TEXT("Bow"));
		const FVector Grip(58. - 14. * Power + 8. * Draw, -24., 38. + 34. * Draw - 12. * Speed);
		const FQuat Tilt = FRotator(-9. * Cast, 0., 33. * (1. - Cast) + 24. * Power).Quaternion();
		Bow->SetRelativeLocationAndRotation(Grip, Tilt);
		const FVector Nock(-31. - 30. * Draw, 0., 0.);
		Hands[0] = Grip;
		Hands[1] = Grip + Tilt.RotateVector(Nock);
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Bind(0., I ? 81. : -81., 0.);
			AlignEliteLink(Part(I ? TEXT("StringB") : TEXT("StringA")), Nock, Bind + FVector(-31., 0., 0.), Bind);
		}
		Launch(Part(TEXT("Arrow")), Nock + FVector(31., 0., 0.), 12.);
	}
	else
	{
		Hands[0] = {44. + Swing * 17., -14.7, 50. + 22. * Power + 5. * Breath};
		Hands[1] = {52. + Cast * 14., 42., 40. + 12. * Draw + 5. * Breath};
		Part(TEXT("Staff"))->SetRelativeLocationAndRotation(Hands[1],
			FRotator(31. * Draw - 36. * Cast - 12. * Power + Breath * 3., 0., 7. * Swing));
		Launch(Part(TEXT("Pod")), {20., 0., 183.}, 85.);
	}
	const FVector Point = GetOwner()->GetActorLocation();
	for (int32 I = 0; I < 2; ++I)
	{
		const double S = I ? 1. : -1.;
		auto* Arm = Part(I ? TEXT("ArmR") : TEXT("ArmL"));
		const FVector Shoulder(0., S * 32., 60.);
		const FVector Reach = Hands[I] - Shoulder;
		const FVector Dir = Reach.GetSafeNormal();
		const FVector Bend = FVector::VectorPlaneProject(FVector(-.35, S, -.8), Dir).GetSafeNormal();
		const FVector Elbow = Shoulder + .5 * Reach + Bend * FMath::Sqrt(FMath::Max(0., 1849. - Reach.SizeSquared() * .25));
		const FVector Bind = bHunter ? (I ? FVector(0., -65., 10.8) : FVector(31., 17., 10.8))
			: (I ? FVector(25., 1., 12.8) : FVector(17., 26.3, 22.8));
		AlignEliteLink(Arm, Shoulder, Elbow, {27., S * 9., -32.8});
		AlignEliteLink(Part(I ? TEXT("BracerR") : TEXT("BracerL")), Elbow, Hands[I], Bind);
		if (bHunter)
		{
			Part(I ? TEXT("CapeR") : TEXT("CapeL"))->SetRelativeRotation(
				FRotator(-19. * Speed + 4. * Breath, S * (18. * Power - 43. * Cast), 0.));
		}
		else
		{
			auto* Vine = Part(I ? TEXT("VineR") : TEXT("VineL"));
			Vine->SetRelativeRotation(FRotator(-30. * Speed + 5. * Breath, S * (33. * Power + 9. * Swing), 0.));
			Vine->SetRelativeScale3D({1., 1., 1. + .48 * Power});
		}
		const FVector Hip = Body->GetRelativeTransform().TransformPosition({0., S * 16.5, 0.});
		FVector Knee(6.5 + 30. * S * Swing + Drop * .77, S * 16.5, 60.);
		Knee.Z += Speed * 29. * FMath::Max(0., S * FMath::Cos(Stride))
			+ FRealmRoadGraph::RaisedRoadScale(Point) * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Knee).Y) - Point.Z;
		Part(I ? TEXT("BootR") : TEXT("BootL"))->SetRelativeLocation(Knee);
		AlignEliteLink(Part(I ? TEXT("ThighR") : TEXT("ThighL")), Hip, Knee, {6.5, 0., -51.});
	}
}

void URealmEmeraldEliteVisual::Mammoth()
{
	const double Lift = ElitePulse(StompAge, .24, .39);
	const double Land = ElitePulse(FMath::Max(0., StompAge - .34), .09, .39);
	const double Strike = ElitePulse(ShotAge, .2, .65);
	const double Swing = Speed * FMath::Sin(Stride);
	const double Sway = FMath::Sin(Phase);
	auto* Body = Part(TEXT("Body"));
	Body->SetRelativeLocationAndRotation({0., 0., 245. + 26. * Lift - 25. * Land + 6. * Swing},
		FRotator(13. * Lift - 7. * Land, 0., 5. * Swing + 18. * Flinch));
	Part(TEXT("Head"))->SetRelativeRotation(FRotator(26. * Strike + 7. * Lift - 8. * Land, 9. * Swing, 0.));
	Part(TEXT("Trunk"))->SetRelativeRotation(FRotator(12. * Sway + 32. * Strike, 0., 12. * Swing));
	Part(TEXT("TrunkTip"))->SetRelativeRotation(FRotator(19. * FMath::Cos(Phase) + 29. * Lift, 0., 0.));
	Part(TEXT("EarL"))->SetRelativeRotation(FRotator(0., 18. * Sway, 0.));
	Part(TEXT("EarR"))->SetRelativeRotation(FRotator(0., -18. * Sway, 0.));
	const FVector Point = GetOwner()->GetActorLocation();
	const FName Legs[] = {TEXT("ForeL"), TEXT("ForeR"), TEXT("HindL"), TEXT("HindR")};
	const FName Feet[] = {TEXT("ForeFootL"), TEXT("ForeFootR"), TEXT("HindFootL"), TEXT("HindFootR")};
	for (int32 I = 0; I < 4; ++I)
	{
		const bool bFront = I < 2;
		const double X = bFront ? 121. : -125.;
		const double Y = I % 2 ? 68. : -68.;
		const double Cycle = Stride + (I % 2 ? UE_DOUBLE_PI : 0.) + (bFront ? 0. : 1.7);
		const FVector Hip = Body->GetRelativeTransform().TransformPosition({X, Y, -7.3});
		FVector Knee(X + 51. * Speed * FMath::Sin(Cycle), Y, 118. + (bFront ? 81. * Lift : 0.));
		Knee.Z += Speed * 37. * FMath::Max(0., FMath::Cos(Cycle))
			+ FRealmRoadGraph::RaisedRoadScale(Point) * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Knee).Y) - Point.Z;
		AlignEliteLink(Part(Legs[I]), Hip, Knee, {0., 0., -119.7});
		Part(Feet[I])->SetRelativeLocation(Knee);
	}
}

void URealmEmeraldEliteVisual::Tree()
{
	const double Swing = Speed * FMath::Sin(Stride);
	const double Wind = FMath::Sin(Phase);
	const double Throw = ElitePulse(ShotAge, .25, .79);
	const bool bHigh = Aim.Z > 400.;
	Part(TEXT("Body"))->SetRelativeRotation(FRotator(-6. * Speed, 9. * Swing, 16. * Flinch - 4. * Swing));
	Part(TEXT("Crown"))->SetRelativeRotation(FRotator(5. * Wind, -17. * Swing, 6. * Swing));
	Part(TEXT("Crown"))->SetRelativeScale3D({1. + .18 * Power, 1. + .22 * Power, 1.});
	const FVector Point = GetOwner()->GetActorLocation();
	for (int32 I = 0; I < 2; ++I)
	{
		const double S = I ? 1. : -1.;
		FVector Root(81. * S * Swing, 62.1 * S, 216.2 + 48. * Speed * FMath::Max(0., S * FMath::Cos(Stride)));
		Root.Z += FRealmRoadGraph::RaisedRoadScale(Point) * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Root).Y) - Point.Z;
		Part(I ? TEXT("RootR") : TEXT("RootL"))->SetRelativeLocation(Root);
		Part(I ? TEXT("BoughR") : TEXT("BoughL"))->SetRelativeRotation(FRotator(0., 0., S * (39. * Power + 5. * Wind)));
		Part(I ? TEXT("ArmR") : TEXT("ArmL"))->SetRelativeRotation(
			FRotator(-S * 19. * Swing + Throw * (I ? (bHigh ? 92. : 53.) : -18.), 0., -S * 14. * Power));
		Part(I ? TEXT("HandR") : TEXT("HandL"))->SetRelativeRotation(FRotator(I ? -27. * Throw : 4. * Wind, 0., 0.));
	}
	Launch(Part(TEXT("Seed")), {55., 0., -41.}, bHigh ? 171. : 59.);
}

void URealmEmeraldEliteVisual::Present(float Seconds, const FPose& Pose)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Delta = Point - Previous;
	Previous = Point;
	const bool bMammoth = Parts.Contains(TEXT("Trunk"));
	const bool bTree = Parts.Contains(TEXT("Seed"));
	const double Distance = Delta.Size2D();
	if (Distance > .1 && Distance < 300.)
	{
		Speed = 1.;
		Heading = Delta.Rotation().Yaw;
		const double Length = bMammoth ? 430. : bTree ? 552. : 289.;
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / Length, UE_DOUBLE_TWO_PI);
	}
	else
	{
		Speed = FMath::Max(0., Speed - 5. * Seconds);
	}
	Phase = FMath::Fmod(Phase + Seconds * 2.8, UE_DOUBLE_TWO_PI);
	ShotAge += Seconds;
	StompAge = Pose.bStomp && !Last.bStomp ? 0. : StompAge + Seconds;
	if (Pose.Target && Pose.Target != Last.Target)
	{
		ShotAge = 0.;
		Aim = Pose.Aim;
		bThrown = false;
	}
	if (ShotAge < .6 && !Aim.IsNearlyZero())
	{
		Heading = Aim.Rotation().Yaw;
	}
	Power = FMath::FInterpConstantTo(Power, Pose.bField || Pose.bConcealed ? 1. : 0., double(Seconds), 4.);
	Flinch = Pose.Health < Last.Health ? 1. : FMath::Max(0., Flinch - 3. * Seconds);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	if (bMammoth)
	{
		Mammoth();
	}
	else if (bTree)
	{
		Tree();
	}
	else
	{
		Humanoid();
	}
	Last = Pose;
}

void URealmEmeraldEliteVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
	FPose Pose;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const uint8 Seat = Player->GetSeatId();
		if (!Fog->CanObserve(Seat, Id))
		{
			return;
		}
		Pose.Health = Unit->GetHealth();
		const auto* Contact = Fog->Contacts(Seat).Find(Id);
		Pose.bConcealed = Contact && Contact->bConcealed;
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		Pose.bField = Civ && Civ->Abilities.FieldSteps(Id) > 0;
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		if (Combat)
		{
			Pose.bStomp = Combat->VisibleCastHeading(Id, Seat) != 0;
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
		Pose.bConcealed = Row->bConcealed;
		Pose.bField = Row->bFieldPose;
		Pose.bStomp = Row->CastHeading != 0;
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

void URealmEmeraldEliteVisual::Wreck()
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
	Shell->Tags.Add(TEXT("EmeraldEliteRemnant"));
	Shell->Tags.Add(Unit->GetDefinitionId());
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmEmeraldEliteVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Fold = FMath::SmoothStep(0., .72, Seconds);
	const double Drop = FMath::SmoothStep(.12, 1.08, Seconds);
	auto* Body = Part(TEXT("Body"));
	if (Parts.Contains(TEXT("Trunk")))
	{
		Body->SetRelativeLocationAndRotation({0., 0., 245. - 117. * Fold}, FRotator(-13. * Fold, 0., 25. * Drop));
		Part(TEXT("TuskL"))->SetRelativeRotation(FRotator(14. * Drop, -30. * Fold, 0.));
		Part(TEXT("TuskR"))->SetRelativeRotation(FRotator(28. * Drop, 18. * Fold, 0.));
		Part(TEXT("Trunk"))->SetRelativeRotation(FRotator(62. * Fold, 0., 0.));
		for (FString Leg : {TEXT("Fore"), TEXT("Hind")})
		{
			const bool bFore = Leg == TEXT("Fore");
			for (FString Side : {TEXT("L"), TEXT("R")})
			{
				auto* Upper = Part(FName(*(Leg + Side)));
				auto* Foot = Part(FName(*(Leg + TEXT("Foot") + Side)));
				const FVector Hip = Body->GetRelativeTransform().TransformPosition(
					{bFore ? 121. : -125., Side == TEXT("L") ? -68. : 68., -7.3});
				Upper->SetRelativeLocationAndRotation(Hip, FRotator((bFore ? 67. : -68.) * Fold, 0., 0.));
				const FVector Knee = Upper->GetRelativeTransform().TransformPosition({0., 0., -119.7});
				Foot->SetRelativeLocationAndRotation(Knee, FRotator((bFore ? -66. : 66.) * Fold, 0., 0.));
			}
		}
	}
	else if (Parts.Contains(TEXT("Crown")))
	{
		Body->SetRelativeLocationAndRotation({0., 0., 229. - 98. * Fold}, FRotator(-47. * Drop, 0., 44. * Fold));
		Part(TEXT("Seed"))->SetVisibility(false);
		Part(TEXT("BoughL"))->SetRelativeLocation({-89. * Fold, -58. - 145. * Drop, 285.3 - 281. * Drop});
		Part(TEXT("BoughR"))->SetRelativeLocation({59. * Fold, 58. + 132. * Drop, 285.3 - 204. * Drop});
		Part(TEXT("Crown"))->SetRelativeScale3D(FVector(1. - .72 * Drop));
	}
	else
	{
		const bool bHunter = Parts.Contains(TEXT("Bow"));
		Body->SetRelativeLocationAndRotation({0., 0., 111. - 64. * Fold}, FRotator(-12. * Fold, 0., (bHunter ? 81. : 36.) * Drop));
		for (int32 I = 0; I < 2; ++I)
		{
			const double S = I ? 1. : -1.;
			auto* Thigh = Part(I ? TEXT("ThighR") : TEXT("ThighL"));
			Thigh->SetRelativeLocationAndRotation({0., S * 16.5, 111. - 64. * Fold}, FRotator(56. * Fold, 0., 0.));
			Part(I ? TEXT("BootR") : TEXT("BootL"))->SetRelativeLocationAndRotation(
				Thigh->GetRelativeTransform().TransformPosition({6.5, 0., -51.}), FRotator(-83. * Fold, 0., 0.));
			if (bHunter)
			{
				Part(I ? TEXT("CapeR") : TEXT("CapeL"))->SetRelativeRotation(FRotator(0., -49. * S * Fold, 0.));
			}
		}
		if (bHunter)
		{
			Part(TEXT("Arrow"))->SetVisibility(false);
			Part(TEXT("Bow"))->SetRelativeRotation(FRotator(0., 0., -81. * Drop));
		}
		else
		{
			Part(TEXT("Staff"))->SetRelativeRotation(FRotator(-81. * Fold, 0., 0.));
			Part(TEXT("Pod"))->SetWorldLocation(GetComponentTransform().TransformPosition({72. + 94. * Fold, 42. + 79. * Drop, 334. - 314. * Fold}));
		}
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1., 1.46, Seconds)));
}
