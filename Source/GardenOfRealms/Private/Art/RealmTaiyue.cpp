#include "Art/RealmTaiyue.h"

#include "Art/RealmBridgeVisual.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

URealmTaiyue::URealmTaiyue()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmTaiyue::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	return Unit->FindComponentByClass<URealmTaiyue>() || Assemble(Unit, Color);
}

URealmTaiyue* URealmTaiyue::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("GunL"), TEXT("GunR"), TEXT("ShoulderL"), TEXT("ShoulderR"),
		TEXT("PlateL"), TEXT("PlateR"), TEXT("ThighL"), TEXT("ThighR"), TEXT("ShinL"), TEXT("ShinR"),
		TEXT("FootL"), TEXT("FootR")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Taiyue/FED_U14_%s.FED_U14_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmTaiyue>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Previous = Owner->GetActorLocation();
	Rig->RegisterComponent();
	auto Part = [&](USceneComponent* Parent, const TCHAR* Name, FVector Offset)
	{
		auto* Piece = NewObject<UStaticMeshComponent>(Owner);
		Piece->SetupAttachment(Parent);
		Piece->SetStaticMesh(Assets.FindChecked(Name));
		Piece->SetRelativeLocation(Offset);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->ComponentTags.Add(FName(*(FString(TEXT("Taiyue")) + Name)));
		if (Piece->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Piece->SetMaterialByName(TEXT("lamp"), Color);
		}
		Piece->RegisterComponent();
		return Piece;
	};
	Rig->Body = Part(Rig, TEXT("Body"), {0.,0.,216.});
	for (bool bRight : {false, true})
	{
		const double Side = bRight ? 1. : -1.;
		auto* Shoulder = Part(Rig->Body, bRight ? TEXT("ShoulderR") : TEXT("ShoulderL"), {0.,Side * 138.,143.});
		Rig->Shoulders.Add(Shoulder);
		Rig->Guns.Add(Part(Shoulder, bRight ? TEXT("GunR") : TEXT("GunL"), {0.,0.,-68.}));
		Rig->Plates.Add(Part(Shoulder, bRight ? TEXT("PlateR") : TEXT("PlateL"), {71.,Side * 60.,13.}));
		auto* Thigh = Part(Rig, bRight ? TEXT("ThighR") : TEXT("ThighL"), {0.,Side * 59.,216.});
		auto* Shin = Part(Thigh, bRight ? TEXT("ShinR") : TEXT("ShinL"), {32.,0.,-91.});
		Rig->Thighs.Add(Thigh);
		Rig->Shins.Add(Shin);
		Rig->Feet.Add(Part(Shin, bRight ? TEXT("FootR") : TEXT("FootL"), {-32.,0.,-91.}));
	}
	return Rig;
}

void URealmTaiyue::Pose(double Kneel, double Tip)
{
	const double Hip = 216. - Walk * (13. + 5. * FMath::Cos(Stride * UE_DOUBLE_TWO_PI * 2.)) - 115. * Kneel;
	const double Yaw = FMath::FindDeltaAngleDegrees(Heading, Facing);
	Body->SetRelativeLocationAndRotation({56. * Tip - 23. * Recoil,0.,Hip + 11. * Recoil},
		FRotator(5. * Recoil - 8. * Kneel - 63. * Tip,Yaw,0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Shoulders[I]->SetRelativeLocation({-13. * Recoil,Side * (138. - 8. * Aim),143. + 6. * Aim});
		// Keep the barrels below the shoulder plates as the torso pitches forward.
		Guns[I]->SetRelativeLocationAndRotation({-41. * Recoil,0.,-68.},
			FRotator(-18. * (1. - Aim) - 5. * Recoil + 62. * Tip,0.,0.));
		Plates[I]->SetRelativeLocationAndRotation({71. - 19. * Hit,Side * (60. - 9. * Hit),13.},
			FRotator(0.,Side * (91. * Brace - 45. * Break),0.));

		// Each planted foot travels backwards by the distance covered during half a stride.
		const double Phase = FMath::Fmod(Stride + I * .5, 1.);
		const double Swing = FMath::Max(0., (Phase - .5) * 2.);
		const double Reach = Walk * (Phase < .5 ? 58. - 232. * Phase : -58. * FMath::Cos(UE_DOUBLE_PI * Swing));
		const double Drop = Hip - 34. - Walk * 37. * FMath::Sin(UE_DOUBLE_PI * Swing);
		const double Half = FMath::Acos(FMath::Clamp(FMath::Sqrt(Reach * Reach + Drop * Drop)
			/ (2. * FMath::Sqrt(32. * 32. + 91. * 91.)), 0., 1.));
		const double Bend = FMath::RadiansToDegrees(Half - FMath::Atan2(32.,91.));
		const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Reach, Drop)) + Bend;
		Thighs[I]->SetRelativeLocationAndRotation({0.,Side * 59.,Hip}, FRotator(Pitch,0.,0.));
		Shins[I]->SetRelativeRotation(FRotator(-2. * Bend,0.,0.));
		Feet[I]->SetRelativeRotation(FRotator(2. * Bend - Pitch,0.,0.));
	}
}

void URealmTaiyue::Present(double Seconds, int32 Shield, int32 Remaining, uint32 Target, int32 Health)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Delta = Point - Previous;
	Previous = Point;
	const double Distance = Delta.Size2D();
	if (Distance > .1 && Distance < 400.)
	{
		Stride = FMath::Fmod(Stride + Distance / 232., 1.);
		Heading = Delta.Rotation().Yaw;
		Walk = 1.;
	}
	else
	{
		Walk = FMath::Max(0., Walk - Seconds * 4.);
	}
	const bool bShot = Target && Target != LastTarget;
	LastTarget = Target;
	if (Target)
	{
		if (const auto* Enemy = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Facing = (Enemy->GetActorLocation() - Point).Rotation().Yaw;
		}
	}
	else
	{
		Facing = FMath::FixedTurn(Facing, Heading, Seconds * 132.);
	}
	Aim = Target ? 1. : FMath::Max(0., Aim - Seconds * 1.4);
	Recoil = bShot ? 1. : FMath::Max(0., Recoil - Seconds * 3.2);
	const bool bBroken = LastShield > 0 && !Shield && (LastSteps > 4 || Health < LastHealth);
	Break = bBroken ? 1. : FMath::Max(0., Break - Seconds * 2.);
	Hit = Health < LastHealth || bBroken || (Shield > 0 && Shield < LastShield) ? 1. : FMath::Max(0., Hit - Seconds * 4.);
	Brace = FMath::FInterpConstantTo(Brace, Shield > 0 ? 1. : 0., Seconds, Break > 0. ? 9. : 3.);
	LastHealth = Health;
	LastShield = Shield;
	LastSteps = Remaining;
	SetRelativeRotation(FRotator(0.,Heading,0.));
	Pose(0.,0.);
}

void URealmTaiyue::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		Pose(FMath::SmoothStep(0.,.46,Fall), FMath::SmoothStep(.38,1.,Fall));
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.23,1.58,Fall)));
		return;
	}
	const auto* Unit = Cast<ARealmUnit>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Unit || !Player || Unit->IsHidden())
	{
		return;
	}
	const uint32 Id = Unit->GetEntityId();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto* Shot = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Item)
		{
			return Item.Source == Id && Fog->CanObserve(Player->GetSeatId(), Item.Target);
		}) : nullptr;
		Present(Seconds, Unit->GetShield(), Unit->MobileSteps(), Shot ? Shot->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->Shield, Row->MobileSteps, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmTaiyue::Wreck()
{
	auto* Unit = Cast<ARealmUnit>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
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
	Shell->SetActorLocation(Unit->GetActorLocation());
	Shell->SetActorEnableCollision(false);
	auto* Dark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/RealmPalette/MI_Realm_graphite.MI_Realm_graphite"));
	auto* Rig = Assemble(Shell, Dark);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Fall = 0.;
	Rig->Facing = Facing;
	Rig->Heading = Heading;
	Rig->Pose(0.,0.);
	Shell->Tags.Add(TEXT("TaiyueRemnant"));
	Shell->SetLifeSpan(1.68f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
