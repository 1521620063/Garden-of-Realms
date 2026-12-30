#include "Art/RealmOpticalMech.h"

#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

URealmOpticalMech::URealmOpticalMech()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmOpticalMech::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	return Unit->FindComponentByClass<URealmOpticalMech>() || Assemble(Unit, Color);
}

URealmOpticalMech* URealmOpticalMech::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Cannon"), TEXT("ShoulderL"), TEXT("ShoulderR"),
		TEXT("ThighL"), TEXT("ThighR"), TEXT("ShinL"), TEXT("ShinR"), TEXT("GreaveL"), TEXT("GreaveR"),
		TEXT("FootL"), TEXT("FootR")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Optical/FED_U12_%s.FED_U12_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmOpticalMech>(Owner);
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
		Piece->ComponentTags.Add(FName(*(FString(TEXT("Optical")) + Name)));
		if (Piece->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Piece->SetMaterialByName(TEXT("lamp"), Color);
		}
		Piece->RegisterComponent();
		return Piece;
	};
	Rig->Body = Part(Rig, TEXT("Body"), {0.,0.,154.});
	Rig->Cannon = Part(Rig->Body, TEXT("Cannon"), {2.,65.,35.});
	for (bool bRight : {false, true})
	{
		const double Side = bRight ? 1. : -1.;
		Rig->Shoulders.Add(Part(Rig->Body, bRight ? TEXT("ShoulderR") : TEXT("ShoulderL"), {0.,Side * 65.,104.}));
		auto* Thigh = Part(Rig, bRight ? TEXT("ThighR") : TEXT("ThighL"), {0.,Side * 31.,154.});
		auto* Shin = Part(Thigh, bRight ? TEXT("ShinR") : TEXT("ShinL"), {23.,0.,-67.});
		Rig->Thighs.Add(Thigh);
		Rig->Shins.Add(Shin);
		Rig->Greaves.Add(Part(Shin, bRight ? TEXT("GreaveR") : TEXT("GreaveL"), {3.9,0.,-29.}));
		Rig->Feet.Add(Part(Shin, bRight ? TEXT("FootR") : TEXT("FootL"), {-23.,0.,-67.}));
	}
	return Rig;
}

void URealmOpticalMech::ShowDetected()
{
	Cloak = 1.;
	Pose(0.);
}

void URealmOpticalMech::Pose(double Kneel)
{
	const double Hip = 154. - 17. * Walk - 12. * Cloak - 108. * Kneel;
	Body->SetRelativeLocationAndRotation({0.,0.,Hip}, FRotator(-8. * Walk - 53. * Kneel,0.,0.));
	Cannon->SetRelativeLocationAndRotation({2. - 17. * Recoil,65.,35.},
		FRotator(-29. * Cloak + 13. * Recoil + 8. * Walk,0.,0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Kick = Hit * FMath::Cos((1. - Hit) * 9.);
		Shoulders[I]->SetRelativeLocationAndRotation({Side * 17. * Kick,Side * 65.,104. + Side * 13. * Kick},
			FRotator(0.,0.,Side * (165. * FMath::SmoothStep(.45,1.,Cloak) + 28. * Kick + 44. * Kneel)));
		Greaves[I]->SetRelativeRotation(FRotator(0.,Side * 170. * FMath::SmoothStep(0.,.55,Cloak),0.));

		// Solve the equal-length hip/knee segments against a level, planted sole.
		const double Phase = FMath::Fmod(Stride + I * .5, 1.);
		const double Swing = FMath::Max(0., (Phase - .5) * 2.);
		const double Reach = Walk * (Phase < .5 ? 48. - Phase * 192. : -48. * FMath::Cos(UE_DOUBLE_PI * Swing));
		const double Drop = Hip - 20. - Walk * 27. * FMath::Sin(UE_DOUBLE_PI * Swing);
		const double Aim = FMath::Atan2(Reach, Drop);
		const double Half = FMath::Acos(FMath::Clamp(FMath::Sqrt(Reach * Reach + Drop * Drop)
			/ (2. * FMath::Sqrt(23. * 23. + 67. * 67.)), 0., 1.));
		const double Bend = FMath::RadiansToDegrees(Half - FMath::Atan2(23.,67.));
		const double Pitch = FMath::RadiansToDegrees(Aim) + Bend;
		Thighs[I]->SetRelativeLocationAndRotation({0.,Side * 31.,Hip}, FRotator(Pitch,0.,0.));
		Shins[I]->SetRelativeRotation(FRotator(-2. * Bend,0.,0.));
		Feet[I]->SetRelativeRotation(FRotator(2. * Bend - Pitch,0.,0.));
	}
}

void URealmOpticalMech::Present(double Seconds, bool bConcealed, uint32 Target, int32 Health)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Delta = Point - Previous;
	Previous = Point;
	const double Distance = Delta.Size2D();
	if (Distance > .1 && Distance < 400.)
	{
		Stride = FMath::Fmod(Stride + Distance / 192., 1.);
		Heading = Delta.Rotation().Yaw;
		Walk = 1.;
	}
	else
	{
		Walk = FMath::Max(0., Walk - Seconds * 6.);
	}
	Hit = Health < LastHealth ? 1. : FMath::Max(0., Hit - Seconds * 3.);
	LastHealth = Health;
	Recoil = Target && Target != LastTarget ? 1. : FMath::Max(0., Recoil - Seconds * 4.);
	LastTarget = Target;
	if (Target)
	{
		if (const auto* Enemy = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Heading = (Enemy->GetActorLocation() - Point).Rotation().Yaw;
		}
	}
	Cloak = bConcealed && !Target ? FMath::Min(1., Cloak + Seconds * 3.) : 0.;
	SetRelativeRotation(FRotator(0.,Heading,0.));
	Pose(0.);
}

void URealmOpticalMech::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		Pose(FMath::SmoothStep(0.,.65,Fall));
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95,1.25,Fall)));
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
		const auto* Civ = Mode ? Mode->FindComponentByClass<URealmCivilizationComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto* Shot = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Item)
		{
			return Item.Source == Id && Fog->CanObserve(Player->GetSeatId(), Item.Target);
		}) : nullptr;
		Present(Seconds, Civ && Civ->Abilities.ReconSteps(Id) > 0, Shot ? Shot->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->bConcealed, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmOpticalMech::Wreck()
{
	auto* Unit = Cast<ARealmUnit>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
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
	Shell->Tags.Add(TEXT("OpticalRemnant"));
	Shell->SetLifeSpan(1.35f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
