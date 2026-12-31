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
	const FTaixuArm LordArms[] = {
		{{0.,41.,179.}, {13.,63.,147.}, {57.8,56.2,172.4}},
		{{0.,-41.,179.}, {13.,-63.,147.}, {57.8,-56.2,172.4}}
	};
	const FTaixuArm MasterArms[] = {
		{{0.,32.,175.}, {20.,53.,134.}, {75.5,45.4,140.3}},
		{{0.,-32.,175.}, {20.,-53.,134.}, {75.5,-45.4,140.3}}
	};
	const FTaixuArm ShadeArms[] = {
		{{0.,32.,175.}, {6.,55.,144.}, {36.,63.,119.}},
		{{0.,-32.,175.}, {6.,-55.,144.}, {36.,-63.,119.}}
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
	const bool bShade = Type == TEXT("TAI_U12");
	const bool bMaster = Type == TEXT("TAI_U13");
	const bool bLord = Type == TEXT("TAI_U14");
	const TCHAR* Folder = bLord ? TEXT("SwordLord") : bMaster ? TEXT("FormationMaster") : bShade ? TEXT("Shade") : bHerbalist ? TEXT("Herbalist") :
		bLight ? TEXT("OuterDisciple") : bThunder ? TEXT("ThunderDisciple") : TEXT("GreatSword");
	const FString Code = Type.ToString();
	const auto* Hull = LoadObject<UStaticMesh>(nullptr,
		*FString::Printf(TEXT("/Game/Civilizations/Taixu/%s_Mesh.%s_Mesh"), *Code, *Code));
	const FName Socket = bHerbalist ? TEXT("Flask") : (bThunder || bMaster) ? TEXT("Focus") : TEXT("SwordTip");
	const FName AnchorName = bLord ? FName(TEXT("SwordRoot")) : bShade ? FName(TEXT("Hand_R")) : Socket;
	const auto* Anchor = Hull ? Hull->FindSocket(AnchorName) : nullptr;
	if (!Anchor)
	{
		return nullptr;
	}
	const TCHAR* Weapon = bLord ? TEXT("GreatBlade") : bMaster ? TEXT("Jewel") : bHerbalist ? TEXT("Gourd") : bThunder ? TEXT("Seal") : TEXT("Blade");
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
	if (bShade)
	{
		Names.Add(TEXT("Cape"));
	}
	if (bMaster)
	{
		Names.Append({TEXT("Petal"), TEXT("Cuff"), TEXT("CuffFar")});
	}
	if (bLord)
	{
		Names.Append({TEXT("Wing"), TEXT("Mantle")});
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
	if (!Local || (bShade && (!Hull->FindSocket(TEXT("Hand_L"))
		|| !Assets.FindChecked(TEXT("Palm"))->FindSocket(TEXT("Hand_R"))
		|| !Assets.FindChecked(TEXT("PalmFar"))->FindSocket(TEXT("Hand_L")))))
	{
		return nullptr;
	}
	if (bLord && (!Assets.FindChecked(Weapon)->FindSocket(TEXT("Wing_R"))
		|| !Assets.FindChecked(Weapon)->FindSocket(TEXT("Wing_L"))))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmTaixuInfantryVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Team = Color;
	Rig->Previous = Owner->GetActorLocation();
	Rig->Tip = Local->RelativeLocation;
	Rig->Grip = Anchor->RelativeLocation - Hip - ((bShade || bLord) ? FVector::ZeroVector : Rig->Tip);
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
	else if (bLord)
	{
		Rig->GreatBlade = Piece(Rig, Weapon, Anchor->RelativeLocation);
		Rig->Mantle = Piece(Rig->Body, TEXT("Mantle"), {-20.,0.,53.});
		for (const TCHAR* Name : {TEXT("Wing_R"), TEXT("Wing_L")})
		{
			const auto* Hinge = Assets.FindChecked(Weapon)->FindSocket(Name);
			Rig->Wings.Add(Piece(Rig->GreatBlade, TEXT("Wing"), Hinge->RelativeLocation));
		}
	}
	else if (bMaster)
	{
		Rig->Jewel = Piece(Rig, Weapon, Hip + Rig->Grip);
		for (int32 I = 0; I < 8; ++I)
		{
			auto* Sector = Piece(Rig->Jewel, TEXT("Petal"), FVector::ZeroVector);
			Sector->SetRelativeRotation(FRotator(0., 45. * I, 0.));
			Rig->Petals.Add(Sector);
		}
	}
	else if (bShade)
	{
		Rig->Cape = Piece(Rig->Body, TEXT("Cape"), {-12.,0.,67.});
		Rig->Ink = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Environment/RealmPalette/MI_Realm_veil.MI_Realm_veil"));
	}
	else if (!bThunder)
	{
		Rig->Blade = Piece(Rig->Body,Weapon,Rig->Grip);
	}
	if (bLight)
	{
		Rig->Sheath = Piece(Rig->Body,TEXT("Sheath"),LightArms[1].Hand - Hip);
	}
	const auto* Arms = bLord ? LordArms : bMaster ? MasterArms : bShade ? ShadeArms : bHerbalist ? HerbalistArms :
		bLight ? LightArms : bThunder ? ThunderArms : HeavyArms;
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		Rig->Sleeves.Add(Piece(Rig->Body,I ? TEXT("SleeveFar") : TEXT("Sleeve"),Arms[I].Shoulder - Hip));
		Rig->Palms.Add(Piece(Rig->Body,I ? TEXT("PalmFar") : TEXT("Palm"),Arms[I].Elbow - Hip));
		auto* Leg = Piece(Rig,TEXT("Thigh"),{0.,Side * 16.5,111.});
		Rig->Thighs.Add(Leg);
		Rig->Boots.Add(Piece(Leg,TEXT("Boot"),{6.5,0.,-51.}));
		if (bMaster)
		{
			Rig->Cuffs.Add(Piece(Rig->Body, I ? TEXT("CuffFar") : TEXT("Cuff"), {46.,Side * 51.,26.}));
		}
		if (bShade)
		{
			auto* Sword = Piece(Rig->Body, Weapon, Arms[I].Hand - Hip);
			Sword->SetRelativeScale3D({1.,Side,1.});
			Rig->Swords.Add(Sword);
		}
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
	const auto& Rest = (GreatBlade ? LordArms : Jewel ? MasterArms : Cape ? ShadeArms : Gourd ? HerbalistArms :
		Sheath ? LightArms : Blade ? HeavyArms : ThunderArms)[I];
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

void URealmTaixuInfantryVisual::PoseLord(double Seconds, double Swing)
{
	const double Time = AttackAge * (bFastThrust ? 4. / 3. : 1.);
	const double Drop = FMath::SmoothStep(.05, .55, Fall);
	const double Push = Fall >= 0. ? 0. : FMath::SmoothStep(.035, .25, Time) * (1. - FMath::SmoothStep(.4, .73, Time));
	const FVector Rest = Hip + Grip + FVector(-40. * Trail - 45. * WingOpen, 0., 7. * FMath::Sin(Phase));
	// Cant the sword rack away from the travel axis to keep both tips readable in profile.
	const FQuat Rack(FVector::UpVector, FMath::DegreesToRadians(33. + 5. * FMath::Sin(Phase)));
	FTransform Pose(Rack, Rest);
	if (Fall >= 0.)
	{
		// Plant the point below the surface, with one wing falling before its partner.
		Pose.Blend(Released, FTransform(Rack, FVector(-130., 0., -Tip.Z - 18.)), Drop);
	}
	else if (Push > 0.)
	{
		// Pass the right shoulder on an arc. Do not track a victim after the shot.
		const FVector Target = GetComponentTransform().InverseTransformPosition(ThrowPoint);
		const FVector Direction = (Target - FVector(90.,0.,183.)).GetSafeNormal();
		const FQuat Aim = FQuat::FindBetweenNormals(Tip.GetSafeNormal(), Direction);
		const FVector End = Target - Aim.RotateVector(Tip);
		const double Arch = 4. * Push * (1. - Push);
		Pose.SetRotation(FQuat::Slerp(Rack, Aim, Push));
		Pose.SetLocation(FMath::Lerp(Rest, End, Push) + FVector(0., 191., 174.) * Arch);
	}
	GreatBlade->SetRelativeTransform(Pose);
	Trail = FMath::FInterpTo(Trail, Speed, Seconds, 4.5);
	Mantle->SetRelativeRotation(FRotator(-15. * Trail - 26. * Drop, -7. * Swing + 3. * FMath::Sin(Phase), 0.));
	if (Fall < 0.)
	{
		WingOpen = FMath::FInterpConstantTo(WingOpen, bAscended ? 1. : 0., Seconds, 4.);
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const double Slip = FMath::SmoothStep(.05 + .16 * I, .51 + .16 * I, Fall);
		const double Angle = FMath::Lerp(119. * WingOpen, I ? 26. : 67., Slip);
		Wings[I]->SetRelativeRotation(FQuat(FVector::ForwardVector, Side * FMath::DegreesToRadians(Angle)));
		FVector Hand = LordArms[I].Hand - Hip + FVector(8. * Side * Swing, 0., 3. * FMath::Sin(Phase));
		Hand = FMath::Lerp(Hand, FVector(89., Side * 31., 70.), Push);
		Reach(I, FMath::Lerp(Hand, FVector(35., Side * 54., 4.), Drop));
	}
}

void URealmTaixuInfantryVisual::PoseDisk(double Swing, double Strike)
{
	const double Drop = FMath::SmoothStep(0., .68, Fall);
	const double Lift = bStorm ? Strike : 0.;
	const double Flip = bStorm ? 0. : Strike;
	const FVector Rest = Hip + Grip;
	const FVector Center = Rest + FVector(17. * Flip - 59. * Lift, 0., 35. * Flip + 154. * Lift + 2. * FMath::Sin(Phase));
	const FQuat Yaw(FVector::UpVector, Spin);
	const FQuat TipForward(FVector::RightVector, 1.48 * Flip + .42 * Flinch);
	FTransform Disk(TipForward * Yaw, Center);
	if (Fall >= 0.)
	{
		// Tilt on release, then settle flat so each free sector lands on its underside.
		const auto Tilt = FQuat(FVector::ForwardVector, 1.08 * FMath::Sin(Drop * UE_DOUBLE_PI));
		Disk.Blend(Released, FTransform(Yaw, FVector(129.,0.,8.)), Drop);
		Disk.SetRotation(Tilt * Disk.GetRotation());
	}
	Jewel->SetRelativeTransform(Disk);
	for (int32 I = 0; I < Petals.Num(); ++I)
	{
		const FQuat Radial(FVector::UpVector, I * UE_DOUBLE_PI / 4.);
		const double Spread = FMath::SmoothStep(.16, .69, Fall) * (I % 2 ? 61. : 39.);
		const FVector Offset = Radial.RotateVector(FVector(Spread, 0., 0.));
		Petals[I]->SetRelativeLocationAndRotation(Offset, Radial);
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		FVector Hand = FMath::Lerp(MasterArms[I].Hand, FVector(54.,Side * 8.,197.), Lift);
		Hand += FVector(-18. * Flip, Side * 4. * Flip, 16. * Flip);
		Hand = FMath::Lerp(Hand, FVector(50.,Side * 39.,51.), Drop);
		Reach(I, Body->GetRelativeTransform().InverseTransformPosition(Hand));
		const FVector Cuff = Palms[I]->GetRelativeTransform().TransformPosition({26.,-Side * 2.,3.});
		Cuffs[I]->SetRelativeLocationAndRotation(Cuff, FRotator(-33. * Speed - 8. * Side * Swing
			- 4. * FMath::Sin(Phase) - 45. * Drop, 0., 8. * Side * Lift));
	}
}

void URealmTaixuInfantryVisual::SetShadeConcealed(bool bConcealed)
{
	if (!Cape || bReleased || Fall >= 0. || bVeiled == bConcealed)
	{
		return;
	}
	bVeiled = bConcealed;
	// Change only this rig. In particular, do not reveal a hidden actor or change selection.
	TArray<USceneComponent*> Pieces;
	GetChildrenComponents(true, Pieces);
	for (auto* Piece : Pieces)
	{
		auto* Mesh = Cast<UStaticMeshComponent>(Piece);
		if (!Mesh)
		{
			continue;
		}
		Mesh->SetCastShadow(!bVeiled);
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			if (Mesh == Body && Slot == Body->GetStaticMesh()->GetMaterialIndex(TEXT("lamp")))
			{
				continue;
			}
			Mesh->SetMaterial(Slot, bVeiled && Ink ? Ink.Get() : Mesh->GetStaticMesh()->GetMaterial(Slot));
		}
	}
	if (bVeiled)
	{
		AttackAge = 2.;
	}
}

void URealmTaixuInfantryVisual::PoseShade(double Swing, double Drop)
{
	const double Fold = FMath::Max(Tuck, Speed);
	Cape->SetRelativeRotation(FRotator(-19. * Speed + 4. * FMath::Sin(Phase) + 26. * Drop,
		-8. * Swing, 0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const double Age = AttackAge - .155 * I;
		const double Throw = FMath::SmoothStep(-.01, .12, Age) * (1. - FMath::SmoothStep(.28, .58, Age));
		const FVector Rest = ShadeArms[I].Hand - Hip;
		const FVector Run(36. + Side * 18. * Swing, Side * (49. - Tuck * 8.), 18. + 9. * Tuck);
		const FVector ReachOut(70., Side * 9., 57.);
		FVector Hand = FMath::Lerp(FMath::Lerp(Rest, Run, Fold), ReachOut, Throw);
		Hand = FMath::Lerp(Hand, FVector(23.,Side * 9.,41.), Drop);
		Reach(I, Hand);
		const FName Socket = I ? TEXT("Hand_L") : TEXT("Hand_R");
		const FVector GripPoint = Palms[I]->GetSocketLocation(Socket);
		auto* Sword = Swords[I].Get();
		const FVector Mirror(1.,Side,1.);
		const FVector Axis = (Tip * Mirror).GetSafeNormal();
		const FVector Inward(-146.,Side * (19. - Hand.Y * Side), -16.);
		const FQuat Draw = FQuat::FindBetweenNormals(Axis, Inward.GetSafeNormal());
		const FQuat Tucked = FQuat::Slerp(FQuat::Identity, Draw, Fold);
		const double Flight = FMath::Clamp((Age - .095) / .34, 0., 1.);
		if (Flight > 0. && Flight < 1. && Fall < 0.)
		{
			const FVector Arc = GetRightVector() * (Side * 84.) + FVector::UpVector * 67.;
			const FVector Path = ThrowPoint - GripPoint;
			const FVector Tangent = Path + Arc * (UE_DOUBLE_PI * FMath::Cos(Flight * UE_DOUBLE_PI));
			const FVector TipPoint = FMath::Lerp(GripPoint, ThrowPoint, Flight)
				+ Arc * FMath::Sin(Flight * UE_DOUBLE_PI);
			const double Scale = 1. - FMath::SmoothStep(.82, 1., Flight);
			const auto Direction = Tangent.GetSafeNormal();
			Sword->SetWorldLocationAndRotation(TipPoint - Direction * Tip.Size() * Scale * Flight,
				FQuat::FindBetweenNormals(Axis, Direction));
			Sword->SetRelativeScale3D(Mirror * Scale);
		}
		else
		{
			const double Scale = Flight < 1. || Fall >= 0. ? 1. : FMath::SmoothStep(.46, .71, Age);
			Sword->SetWorldLocationAndRotation(GripPoint, Body->GetComponentQuat() * Tucked);
			Sword->SetRelativeScale3D(Mirror * Scale);
		}
	}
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
	const bool bHeavy = GreatBlade || (Blade && !Sheath);
	if (GreatBlade && GetNetMode() == NM_Standalone)
	{
		bAscended = CastChecked<ARealmUnit>(GetOwner())->MobileSteps() > 0;
	}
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
		if (Jewel)
		{
			bStorm = true;
		}
		else
		{
			Heading = (CastHeading - 1) * .01;
		}
		AttackAge = 0.;
	}
	else if (!CastHeading && Target && Target != LastTarget && AttackAge > .55)
	{
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			bStorm = false;
			Heading = (Victim->GetActorLocation() - Point).Rotation().Yaw;
			if (GreatBlade)
			{
				bFastThrust = bAscended;
				ThrowPoint = Victim->GetActorLocation() + FVector(0.,0.,110.);
			}
			if (Cape)
			{
				ThrowPoint = Victim->GetActorLocation() + FVector(0.,0.,94.);
			}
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
		FRotator((Cape ? -26. : -12.) * Speed - (bHeavy ? 11. : 0.) * Strike + 14. * Flinch, 5. * Swing, 23. * Flinch));
	Head->SetRelativeRotation(FRotator(Blade ? 7. * Speed : 11. + 15. * Strike, 11. * FMath::Sin(Phase) * (1. - Strike), 0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const double Knee = (Blade && !Sheath ? 32. : 41.) * Swing * Side + 8. * Speed;
		const double Bend = Speed * (19. + 37. * FMath::Max(0., Side * FMath::Cos(Stride)));
		auto* Thigh = Thighs[I].Get();
		Thigh->SetRelativeRotation(FRotator(Knee, Cape ? -Side * 16. * Swing : 0., 0.));
		Boots[I]->SetRelativeRotation(FRotator(-Bend,0.,0.));
		const FVector Toe = Thigh->GetRelativeRotation().RotateVector({6.5,0.,-51.})
			+ FRotator(Knee - Bend,0.,0.).RotateVector({Knee < Bend ? 18. : -15.,0.,-60.});
		const FVector Offset(Toe.X,Side * 16.5,0.);
		const double Ground = Road * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Offset).Y) - Point.Z;
		Thigh->SetRelativeLocation({0.,Offset.Y, FMath::Max(111. + Bounce, Ground - Toe.Z)});
	}
	if (GreatBlade)
	{
		PoseLord(Seconds, Swing);
	}
	else if (Jewel)
	{
		Spin = FMath::Fmod(Spin + Seconds * (.84 + (bStorm ? 5. : 1.) * Strike), UE_DOUBLE_TWO_PI);
		PoseDisk(Swing, Strike);
	}
	else if (Cape)
	{
		Tuck = FMath::FInterpConstantTo(Tuck, bVeiled ? 1. : 0., Seconds, 5.);
		PoseShade(Swing);
	}
	else if (Gourd)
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
		if (Cape)
		{
			const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
			SetShadeConcealed(Civ && Civ->Abilities.ReconSteps(Id) > 0);
		}
		Present(Seconds, Shot ? Shot->Target : 0,
			Combat ? Combat->VisibleCastHeading(Id, Player->GetSeatId()) : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		bAscended = Row->MobileSteps > 0;
		SetShadeConcealed(Row->bConcealed);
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
	if (Cape)
	{
		Rig->SetShadeConcealed(bVeiled);
		Rig->Tuck = Tuck;
	}
	if (Jewel)
	{
		Rig->Released = Jewel->GetRelativeTransform();
		Rig->Spin = Spin;
	}
	if (GreatBlade)
	{
		Rig->Released = GreatBlade->GetRelativeTransform();
		Rig->WingOpen = WingOpen;
		Rig->Trail = Trail;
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
		else if (!Blade && !Cape && !Jewel && !GreatBlade)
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
	if (Cape)
	{
		Body->SetRelativeRotation(FRotator(-57. * Drop, 0., 24. * Drop));
		PoseShade(0., Drop);
	}
	if (Jewel)
	{
		PoseDisk(0., 0.);
	}
	if (GreatBlade)
	{
		PoseLord(0., 0.);
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.96, 1.43, Seconds)));
}
