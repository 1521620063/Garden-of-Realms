#include "Art/RealmTaixuInfantryVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Combat/RealmCombatComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Navigation/RealmRoadGraph.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

namespace
{
	const FVector Hip(0., 0., 111.);
	struct FTaixuArm
	{
		FVector Shoulder;
		FVector Elbow;
		FVector Hand;
	};

	// Rest pivots in UE centimetres from export_taixu_infantry.py, right arm first.
	const FTaixuArm LightArms[] = {
		{{0.,32.,175.}, {16.,54.,139.}, {52.,55.,125.}},
		{{0.,-32.,175.}, {-11.,-55.,137.}, {23.,-44.,127.}}
	};
	const FTaixuArm HeavyArms[] = {
		{{0.,36.,175.}, {19.,49.,144.}, {48.,12.,162.}},
		{{0.,-36.,175.}, {12.,-48.,134.}, {38.,-8.,137.}}
	};
	const FTaixuArm HerbalistArms[] = {
		{{0.,32.,175.}, {8.,62.,147.}, {34.,64.9,190.}},
		{{0.,-32.,175.}, {12.,-57.,139.}, {44.,-37.2,123.5}}
	};
	const FTaixuArm ThunderArms[] = {
		{{0.,32.,175.}, {18.,64.,163.}, {45.,73.,201.}},
		{{0.,-32.,175.}, {18.,-64.,163.}, {45.,-73.,201.}}
	};
}

bool URealmTaixuInfantryVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	return Unit->FindComponentByClass<URealmTaixuInfantryVisual>() || Assemble(Unit, Color, Unit->GetDefinitionId());
}

URealmTaixuInfantryVisual* URealmTaixuInfantryVisual::Assemble(AActor* Owner, UMaterialInterface* Color, FName Type)
{
	const bool bLight = Type == TEXT("TAI_U03");
	const bool bThunder = Type == TEXT("TAI_U05");
	const bool bHerbalist = Type == TEXT("TAI_U09");
	const TCHAR* Folder = bHerbalist ? TEXT("Herbalist") :
		bLight ? TEXT("OuterDisciple") : bThunder ? TEXT("ThunderDisciple") : TEXT("GreatSword");
	const FString Code = Type.ToString();
	const auto* Hull = LoadObject<UStaticMesh>(nullptr,
		*FString::Printf(TEXT("/Game/Civilizations/Taixu/%s_Mesh.%s_Mesh"), *Code, *Code));
	const FName Socket = bHerbalist ? TEXT("Flask") : bThunder ? TEXT("Focus") : TEXT("SwordTip");
	const auto* Anchor = Hull ? Hull->FindSocket(Socket) : nullptr;
	if (!Anchor)
	{
		return nullptr;
	}
	const TCHAR* Weapon = bHerbalist ? TEXT("Gourd") : bThunder ? TEXT("Seal") : TEXT("Blade");
	TArray<const TCHAR*> Names = {TEXT("Body"), TEXT("Head"), TEXT("Sleeve"), TEXT("SleeveFar"),
		TEXT("Palm"), TEXT("PalmFar"), TEXT("Thigh"), TEXT("Boot"), Weapon};
	if (bLight)
	{
		Names.Add(TEXT("Sheath"));
	}
	if (bHerbalist)
	{
		Names.Append({TEXT("Bag"), TEXT("Stopper"), TEXT("Pill")});
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : Names)
	{
		const FString Key = Code + TEXT("_") + Name;
		auto* Asset = LoadObject<UStaticMesh>(nullptr,
			*FString::Printf(TEXT("/Game/Civilizations/Taixu/%s/%s.%s"), Folder, *Key, *Key));
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	const auto* Local = Assets.FindChecked(Weapon)->FindSocket(Socket);
	if (!Local)
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmTaixuInfantryVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Team = Color;
	Rig->Previous = Owner->GetActorLocation();
	Rig->Tip = Local->RelativeLocation;
	Rig->Grip = Anchor->RelativeLocation - Rig->Tip - Hip;
	Rig->RegisterComponent();
	auto Piece = [&](USceneComponent* Parent, const TCHAR* Name, FVector Pivot)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Name));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Taixu")) + Name)));
		Mesh->SetRelativeLocation(Pivot);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Body = Piece(Rig,TEXT("Body"),Hip);
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Head = Piece(Rig->Body,TEXT("Head"),{3.,0.,75.});
	if (bHerbalist)
	{
		Rig->Gourd = Piece(Rig->Body, Weapon, Rig->Grip);
		Rig->Stopper = Piece(Rig->Gourd, TEXT("Stopper"), Rig->Tip);
		Rig->Bag = Piece(Rig->Body, TEXT("Bag"), {28.,-36.,6.});
		Rig->Pill = Piece(Rig, TEXT("Pill"), FVector::ZeroVector);
		Rig->Pill->SetCastShadow(false);
		Rig->Pill->SetVisibility(false);
	}
	else if (!bThunder)
	{
		Rig->Blade = Piece(Rig->Body,Weapon,Rig->Grip);
	}
	if (bLight)
	{
		Rig->Sheath = Piece(Rig->Body,TEXT("Sheath"),LightArms[1].Hand - Hip);
	}
	const auto* Arms = bHerbalist ? HerbalistArms : bLight ? LightArms : bThunder ? ThunderArms : HeavyArms;
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		Rig->Sleeves.Add(Piece(Rig->Body,I ? TEXT("SleeveFar") : TEXT("Sleeve"),Arms[I].Shoulder - Hip));
		Rig->Palms.Add(Piece(Rig->Body,I ? TEXT("PalmFar") : TEXT("Palm"),Arms[I].Elbow - Hip));
		auto* Leg = Piece(Rig,TEXT("Thigh"),{0.,Side * 16.5,111.});
		Rig->Thighs.Add(Leg);
		Rig->Boots.Add(Piece(Leg,TEXT("Boot"),{6.5,0.,-51.}));
		if (bThunder)
		{
			auto* Seal = Piece(Rig->Body,Weapon,Rig->Grip * FVector(1.,Side,1.));
			Seal->SetRelativeScale3D({1.,Side,1.});
			Rig->Seals.Add(Seal);
		}
	}
	return Rig;
}

URealmTaixuInfantryVisual::URealmTaixuInfantryVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void URealmTaixuInfantryVisual::Reach(int32 I, FVector Hand)
{
	// Solve each elbow in the torso plane so both grips follow the same rotating hilt.
	const auto& Rest = (Gourd ? HerbalistArms : Sheath ? LightArms : Blade ? HeavyArms : ThunderArms)[I];
	const FVector Upper = Rest.Elbow - Rest.Shoulder;
	const FVector Lower = Rest.Hand - Rest.Elbow;
	const FVector Shoulder = Rest.Shoulder - Hip;
	const FVector Delta = Hand - Shoulder;
	const FVector Aim = Delta.GetSafeNormal();
	const FVector Pole(0., I ? -1. : 1., -.8);
	const FVector Bend = FVector::VectorPlaneProject(Pole, Aim).GetSafeNormal();
	const double ReachLength = FMath::Max(1., Delta.Size());
	const double Along = (Upper.SizeSquared() - Lower.SizeSquared() + Delta.SizeSquared()) / (2. * ReachLength);
	const double Out = FMath::Sqrt(FMath::Max(0., Upper.SizeSquared() - Along * Along));
	const FVector Elbow = Shoulder + Aim * Along + Bend * Out;
	auto Align = [](UStaticMeshComponent* Part, FVector Start, FVector Segment, FVector RestVector)
	{
		Part->SetRelativeLocationAndRotation(Start,
			FQuat::FindBetweenNormals(RestVector.GetSafeNormal(), Segment.GetSafeNormal()));
		Part->SetRelativeScale3D(FVector(Segment.Size() / RestVector.Size()));
	};
	Align(Sleeves[I], Shoulder, Elbow - Shoulder, Upper);
	Align(Palms[I], Elbow, Hand - Elbow, Lower);
}

void URealmTaixuInfantryVisual::PoseMedicine(double Swing)
{
	const double T = AttackAge;
	const double Wave = FMath::Sin(Phase * 3.);
	const double Open = FMath::SmoothStep(.03, .16, T) * (1. - FMath::SmoothStep(.88, 1.09, T));
	const double Pour = FMath::SmoothStep(.13, .34, T) * (1. - FMath::SmoothStep(.5, .85, T));
	const double Offer = FMath::SmoothStep(.07, .32, T) * (1. - FMath::SmoothStep(.7, 1., T));
	const double Listen = (1. - Speed) * (1. - Open);
	Head->SetRelativeRotation(FRotator(-18. * Offer, 16. * Listen, 13. * Listen));
	Bag->SetRelativeRotation(FRotator(-9. * Speed + 4. * Swing, 0., 0.));
	const FVector Ready = Grip + FVector(7. * Swing, 0., 5. * Wave * Listen - 16. * Speed);
	const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, FVector(.24,-.92,-.31).GetSafeNormal());
	Gourd->SetRelativeLocationAndRotation(FMath::Lerp(Ready, FVector(56.,45.,86.), Pour),
		FQuat::Slerp(FRotator(9. * Wave * Listen, 0., -6. * Swing).Quaternion(), Tilt, Pour));
	Stopper->SetRelativeLocationAndRotation(Tip + FVector(-22.,9.,23.) * Open, FRotator(47. * Open,0.,0.));
	Reach(0, Gourd->GetRelativeTransform().TransformPosition(HerbalistArms[0].Hand - Hip - Grip));
	const FVector Hold = Bag->GetRelativeTransform().TransformPosition({16.,-1.2,6.5});
	const FVector Palm = FMath::Lerp(Hold, FVector(66.,-7.,42.), Offer);
	Reach(1, Palm);
	Pill->SetVisibility(T >= .31 && T < .86);
	if (Pill->IsVisible())
	{
		const FVector Start = Gourd->GetSocketLocation(TEXT("Flask"));
		const FVector Hand = Body->GetComponentTransform().TransformPosition(Palm + FVector(0.,0.,14.));
		const double Flight = FMath::Clamp((T - .53) / .33, 0., 1.);
		const FVector Point = FMath::Lerp(Start, Hand, FMath::SmoothStep(.31, .46, T));
		Pill->SetWorldLocation(FMath::Lerp(Point, Patient, Flight)
			+ FVector::UpVector * (110. * FMath::Sin(UE_DOUBLE_PI * Flight)));
		Pill->SetRelativeScale3D(FVector(1. + .9 * FMath::Sin(UE_DOUBLE_PI * Flight)));
	}
}

void URealmTaixuInfantryVisual::PoseWeapons(double Swing, double Strike)
{
	const double Wave = FMath::Sin(Phase);
	if (!Blade)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const double Side = I ? -1. : 1.;
			const FVector Hand(45. + 9. * Side * Swing, Side * (73. - 31. * Strike), 90. + 24. * Strike);
			Reach(I, Hand);
			const double Orbit = Phase * 2. + Side * .65;
			const FVector Seal(Grip.X + 19. * FMath::Cos(Orbit) + 52. * Strike,
				Side * (Grip.Y + 13. * FMath::Sin(Orbit) - 53. * Strike), Grip.Z + 6. * Wave + 28. * Strike);
			Seals[I]->SetRelativeLocationAndRotation(Seal, FRotator(5. * Wave, Side * 14. * Wave, -Side * 9. * Strike));
		}
		return;
	}
	if (Sheath)
	{
		const double Brush = FMath::SmoothStep(.6, 1., Wave) * (1. - Speed) * (1. - Strike);
		const FVector Mouth = LightArms[1].Hand - Hip;
		const FVector Down = FVector(-1.,0.,-.32).GetSafeNormal();
		const FQuat Stow = FQuat::FindBetweenNormals(Tip.GetSafeNormal(), Down);
		const double Cut = FMath::SmoothStep(.15, .47, AttackAge);
		const double Turn = FMath::SmoothStep(.48, .69, AttackAge);
		const FQuat Slash = FRotator(13., FMath::Lerp(68.,-68.,Cut), 75. + 94. * Turn).Quaternion();
		const FVector Hold = Mouth - Down * 20.;
		const FVector Drawn(59., 37. - 42. * Cut, 38.);
		Blade->SetRelativeLocationAndRotation(FMath::Lerp(Hold, Drawn, Strike), FQuat::Slerp(Stow, Slash, Strike));
		Reach(1, FMath::Lerp(Mouth, FVector(39.,13.,39.), Brush));
	}
	else
	{
		const FVector Ready = Grip + FVector(-13. * Speed, 18. * Speed, 13. * Speed + 4. * Swing);
		const FQuat Thrust = FQuat::FindBetweenNormals(Tip.GetSafeNormal(), FVector::ForwardVector);
		const FQuat Recover(FVector::ForwardVector, FMath::SmoothStep(.35, .62, AttackAge) * 1.9);
		const FQuat Rest = FRotator(10. * Speed, 16. * Speed, 3. * Wave).Quaternion();
		Blade->SetRelativeLocationAndRotation(FMath::Lerp(Ready, FVector(76.,9.,45.), Strike),
			FQuat::Slerp(Rest, Recover * Thrust, Strike));
		Reach(1, Blade->GetRelativeTransform().TransformPosition(HeavyArms[1].Hand - HeavyArms[0].Hand));
	}
	Reach(0, Blade->GetRelativeLocation());
}

void URealmTaixuInfantryVisual::Present(float Seconds, uint32 Target, uint16 CastHeading, int32 Health)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	const double Distance = Travel.Size2D();
	const bool bHeavy = Blade && !Sheath;
	if (Distance > .1 && Distance < 300.)
	{
		if (AttackAge > .55)
		{
			Heading = Travel.Rotation().Yaw;
		}
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / (bHeavy ? 386. : 312.), UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - Seconds * 5.);
	}
	AttackAge += Seconds;
	if (CastHeading && !LastCast)
	{
		Heading = (CastHeading - 1) * .01;
		AttackAge = 0.;
	}
	else if (!CastHeading && Target && Target != LastTarget && AttackAge > .55)
	{
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Heading = (Victim->GetActorLocation() - Point).Rotation().Yaw;
			if (Gourd)
			{
				// Use the witnessed position once. Never follow a patient through fog.
				Patient = Victim->GetActorLocation() + FVector(0.,0.,132.);
			}
			AttackAge = 0.;
		}
	}
	LastCast = CastHeading;
	LastTarget = Target;
	Flinch = Health > 0 && Health < PreviousHealth ? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	PreviousHealth = Health;
	Phase = FMath::Fmod(Phase + Seconds * 2.5, UE_DOUBLE_TWO_PI);
	const double Strike = FMath::SmoothStep(0., .23, AttackAge) * (1. - FMath::SmoothStep(.46, .82, AttackAge));
	const double Swing = Speed * FMath::Sin(Stride);
	const double Lift = Speed * FMath::Abs(FMath::Cos(Stride));
	const double Bounce = Lift * (Blade ? 9. : 18.) - Speed * (bHeavy ? 10. : 5.);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	Body->SetRelativeLocationAndRotation({bHeavy ? 17. * Strike : 0.,0.,111. + Bounce + 1.5 * FMath::Sin(Phase)},
		FRotator(-12. * Speed - (bHeavy ? 11. : 0.) * Strike + 14. * Flinch, 5. * Swing, 23. * Flinch));
	Head->SetRelativeRotation(FRotator(Blade ? 7. * Speed : 11. + 15. * Strike, 11. * FMath::Sin(Phase) * (1. - Strike), 0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const double Knee = (Blade && !Sheath ? 32. : 41.) * Swing * Side + 8. * Speed;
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
	if (Gourd)
	{
		PoseMedicine(Swing);
	}
	else
	{
		PoseWeapons(Swing, Strike);
	}
}

void URealmTaixuInfantryVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		if (Gourd)
		{
			const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
			Present(Seconds, Civ ? Civ->Support.VisiblePillTarget(Id, Player->GetSeatId()) : 0, 0, Unit->GetHealth());
			return;
		}
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto* Shot = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Event)
		{
			return Event.Source == Id && Fog->CanObserve(Player->GetSeatId(), Event.Target);
		}) : nullptr;
		Present(Seconds, Shot ? Shot->Target : 0,
			Combat ? Combat->VisibleCastHeading(Id, Player->GetSeatId()) : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		const uint32 Target = Gourd ? Row->PillTarget : Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0];
		Present(Seconds, Target, Row->CastHeading, Row->Health);
	}
}

void URealmTaixuInfantryVisual::Wreck()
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
	Shell->Tags.Add(TEXT("TaixuInfantryRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Shell->Tags.Add(Unit->GetDefinitionId());
	if (Blade)
	{
		Rig->Released = Blade->GetRelativeTransform() * Body->GetRelativeTransform();
	}
	if (Gourd)
	{
		Rig->Released = Gourd->GetRelativeTransform() * Body->GetRelativeTransform();
	}
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmTaixuInfantryVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Drop = FMath::SmoothStep(.18, .65, Seconds);
	const double Plant = FMath::SmoothStep(0., .18, Seconds);
	Body->SetRelativeLocationAndRotation({0.,0.,111. - 49. * Drop}, FRotator(-32. * Drop, 0., 0.));
	Head->SetRelativeRotation(FRotator(-24. * Drop,0.,0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		Thighs[I]->SetRelativeLocation({0.,Side * 16.5,Body->GetRelativeLocation().Z});
		Boots[I]->SetRelativeRotation(FRotator(-88. * Drop,0.,0.));
		if (Gourd)
		{
			Reach(I, FMath::Lerp(HerbalistArms[I].Hand - Hip, FVector(31.,Side * 42.,-10.), Drop));
		}
		else if (!Blade)
		{
			Reach(I, FMath::Lerp(ThunderArms[I].Hand - Hip, FVector(44.,Side * 19.,5.), Drop));
			const FVector P(49. + 24. * Drop, Side * (87. + 115. * Drop), 246. - 237. * Drop);
			const FTransform Pose(FRotator(-90. * Drop, 74. * Side * Drop, 0.), P, {1.,Side,1.});
			Seals[I]->SetRelativeTransform(Pose.GetRelativeTransform(Body->GetRelativeTransform()));
		}
	}
	if (Blade)
	{
		// Keep the tip planted while the hands lower and the body kneels.
		const double Height = 145. - 45. * Drop;
		const FVector Hold(54. + 27. * Drop, 36., Height);
		const FVector Aim(FMath::Sqrt(Tip.SizeSquared() - Height * Height), 0., -Height);
		const FQuat Rotation = FQuat::FindBetweenNormals(Tip.GetSafeNormal(), Aim.GetSafeNormal());
		FTransform Pose;
		Pose.Blend(Released, FTransform(Rotation, Hold), Plant);
		Blade->SetRelativeTransform(Pose.GetRelativeTransform(Body->GetRelativeTransform()));
		Reach(0, Blade->GetRelativeLocation());
		Reach(1, Sheath ? LightArms[1].Hand - Hip :
			Blade->GetRelativeTransform().TransformPosition(HeavyArms[1].Hand - HeavyArms[0].Hand));
	}
	if (Gourd)
	{
		const double T = FMath::Clamp(Seconds / .62, 0., 1.);
		FVector Point = FMath::Lerp(Released.GetLocation(), FVector(73.,151.,34.), T);
		Point.Z += 188. * T * (1. - T);
		const auto Roll = FQuat::Slerp(Released.GetRotation(), FRotator(-90.,38.,0.).Quaternion(), T);
		Gourd->SetRelativeTransform(FTransform(Roll, Point).GetRelativeTransform(Body->GetRelativeTransform()));
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.96, 1.43, Seconds)));
}
