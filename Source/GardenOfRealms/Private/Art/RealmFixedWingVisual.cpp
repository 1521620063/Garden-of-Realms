#include "Art/RealmFixedWingVisual.h"

#include "Art/RealmAirbaseVisual.h"
#include "Buildings/RealmBuilding.h"
#include "EngineUtils.h"
#include "Combat/RealmCombatComponent.h"
#include "Combat/RealmAbilityResolver.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

URealmFixedWingVisual::URealmFixedWingVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmFixedWingVisual::Attach(ARealmEntity* Plane, UMaterialInterface* Color)
{
	if (Plane->FindComponentByClass<URealmFixedWingVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Plane, Plane->GetDefinitionId() == TEXT("FED_U11"), Color);
	const auto* Player = Cast<ARealmPlayerController>(Plane->GetWorld()->GetFirstPlayerController());
	if (Rig && Player && Player->GetSeatId() == Plane->GetOwnerSeat())
	{
		for (TActorIterator<ARealmBuilding> It(Plane->GetWorld()); It; ++It)
		{
			auto* Base = It->FindComponentByClass<URealmAirbaseVisual>();
			if (Base && It->GetOwnerSeat() == Plane->GetOwnerSeat()
				&& Base->BeginTakeoff(Plane->GetActorLocation(), Rig->TakeoffStart))
			{
				Rig->TakeoffAge = 0.;
				Rig->Heading = 90.;
				Rig->SetWorldLocationAndRotation(Rig->TakeoffStart, FRotator(0.,90.,0.));
				break;
			}
		}
	}
	return Rig != nullptr;
}

URealmFixedWingVisual* URealmFixedWingVisual::Assemble(AActor* Owner, bool bBomber, UMaterialInterface* Color)
{
	const TCHAR* Folder = bBomber ? TEXT("Bomber") : TEXT("Falcon");
	const TCHAR* Key = bBomber ? TEXT("FED_U11") : TEXT("FED_U10");
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"),TEXT("WingL"),TEXT("WingR"),TEXT("FlapL"),TEXT("FlapR"),
		bBomber ? TEXT("DoorL") : TEXT("MissileL"), bBomber ? TEXT("DoorR") : TEXT("MissileR"),
		bBomber ? TEXT("Bomb") : TEXT("Nozzle")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/%s/%s_%s.%s_%s"), Folder, Key, Name, Key, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmFixedWingVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->bHeavy = bBomber;
	Rig->Previous = Owner->GetActorLocation();
	Rig->RegisterComponent();
	auto Part = [&](USceneComponent* Parent, const TCHAR* Name, FVector Pivot)
	{
		auto* Piece = NewObject<UStaticMeshComponent>(Owner);
		Piece->SetupAttachment(Parent);
		Piece->SetStaticMesh(Assets.FindChecked(Name));
		Piece->SetRelativeLocation(Pivot);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->ComponentTags.Add(FName(*(FString(TEXT("Flight")) + Name)));
		if (Piece->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Piece->SetMaterialByName(TEXT("lamp"), Color);
		}
		Piece->RegisterComponent();
		return Piece;
	};
	Rig->Body = Part(Rig, TEXT("Body"), FVector::ZeroVector);
	for (bool bRight : {false,true})
	{
		const double Side = bRight ? 1. : -1.;
		const FVector Pivot = bBomber ? FVector(0.,Side * 61.,91.) : FVector(25.,Side * 42.,70.);
		auto* Wing = Part(Rig->Body, bRight ? TEXT("WingR") : TEXT("WingL"), Pivot);
		Rig->Wings.Add(Wing);
		const FVector Flap = bBomber ? FVector(0.,Side * 212.,140.) : FVector(-116.,Side * 104.,70.);
		Rig->Flaps.Add(Part(Wing, bRight ? TEXT("FlapR") : TEXT("FlapL"), Flap - Pivot));
		if (bBomber)
		{
			Rig->Stores.Add(Part(Rig->Body, bRight ? TEXT("DoorR") : TEXT("DoorL"), {0.,Side * 62.,24.}));
		}
		else
		{
			const FVector Rail = Wing->GetSocketTransform(bRight ? TEXT("Rail_R") : TEXT("Rail_L"), RTS_Component).GetLocation();
			Rig->Stores.Add(Part(Wing, bRight ? TEXT("MissileR") : TEXT("MissileL"), Rail));
		}
	}
	if (bBomber)
	{
		for (int32 I = 0; I < FRealmGroundBurst::SalvoCount; ++I)
		{
			Rig->Bombs.Add(Part(Rig->Body, TEXT("Bomb"), {(1 - I) * 77.,0.,19.}));
		}
	}
	else
	{
		Rig->Nozzle = Part(Rig->Body, TEXT("Nozzle"), {-192.,0.,70.});
	}
	return Rig;
}

void URealmFixedWingVisual::Launch(double Seconds, uint32 Target)
{
	if (Target && Target != LastTarget)
	{
		if (const auto* Enemy = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			LaunchFrom[NextRail] = Stores[NextRail]->GetComponentLocation();
			LaunchTo[NextRail] = Enemy->GetActorLocation();
			FlightAge[NextRail] = 0.;
			NextRail = 1 - NextRail;
		}
	}
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Missile = Stores[I].Get();
		double& Age = FlightAge[I];
		Age = FMath::Min(2., Age + Seconds);
		if (Age < .32)
		{
			const FVector Aim = LaunchTo[I] - LaunchFrom[I];
			const double T = Age / .32;
			Missile->SetWorldLocationAndRotation(LaunchFrom[I] + Aim * (T * T) - FVector(0.,0.,40. * FMath::Sin(UE_DOUBLE_PI * T)), Aim.Rotation());
		}
		else if (Age >= 1.)
		{
			const FName Rail = I ? TEXT("Rail_R") : TEXT("Rail_L");
			Missile->SetRelativeLocationAndRotation(Wings[I]->GetSocketTransform(Rail, RTS_Component).GetLocation(), FRotator::ZeroRotator);
		}
		Missile->SetVisibility(Age < .32 || Age >= 1.);
	}
}

void URealmFixedWingVisual::BombRun(double Seconds, int32 Cooldown, bool bFire)
{
	constexpr int32 Interval = FRealmGroundBurst::SalvoInterval;
	if (Cooldown > LastCooldown && LastCooldown == 0)
	{
		CastStart = Cooldown;
	}
	LastCooldown = Cooldown;
	const int32 Step = CastStart - Cooldown;
	const bool bSalvo = Cooldown > 0 && Step >= 0 && Step < FRealmGroundBurst::SalvoCount * Interval;
	SingleAge = bFire && !bSalvo ? 0. : FMath::Min(2., SingleAge + Seconds);
	const bool bOpen = bSalvo || SingleAge < .55;
	Bay = FMath::FInterpConstantTo(Bay, bOpen ? 1. : 0., Seconds, 8.);
	for (int32 I = 0; I < 2; ++I)
	{
		Stores[I]->SetRelativeRotation(FRotator(0.,0.,(I ? -1. : 1.) * (86. * Bay + 22. * Hit * FMath::Cos((1. - Hit) * 10.))));
	}
	for (int32 I = 0; I < Bombs.Num(); ++I)
	{
		const double Age = bSalvo ? (Step - I * Interval) / 20. : I == 1 ? SingleAge : -1.;
		const double T = FMath::Clamp((Age - .05) / .42, 0., 1.);
		Bombs[I]->SetVisibility(Age < .47 || (!bOpen && Bay <= 0.));
		Bombs[I]->SetRelativeLocationAndRotation({(1 - I) * 77. + 90. * T,0.,19. - 1150. * T * T},
			FRotator(-78. * T,0.,0.));
		if (!bOpen && Bay <= 0.)
		{
			Bombs[I]->SetRelativeLocationAndRotation({(1 - I) * 77.,0.,19.}, FRotator::ZeroRotator);
		}
	}
}

void URealmFixedWingVisual::Present(double Seconds, bool bBoost, int32 Cooldown, uint32 Target, int32 Health)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	Phase = FMath::Fmod(Phase + Seconds, UE_DOUBLE_TWO_PI);
	Bank = FMath::FInterpTo(Bank, 0., Seconds, 4.);
	if (Travel.SizeSquared2D() > 1. && Travel.SizeSquared2D() < 160000.)
	{
		const double Yaw = Travel.Rotation().Yaw;
		const double Turn = FMath::FindDeltaAngleDegrees(Heading, Yaw);
		if (FMath::Abs(Turn) > 2.)
		{
			const double Limit = bHeavy ? 10. : 37.;
			Bank = FMath::Clamp(Turn, -Limit, Limit);
		}
		Heading = Yaw;
	}
	Hit = Health < LastHealth ? 1. : FMath::Max(0., Hit - Seconds * 3.);
	LastHealth = Health;
	Sweep = FMath::FInterpConstantTo(Sweep, bBoost && !bHeavy ? 1. : 0., Seconds, 4.);
	if (bHeavy)
	{
		BombRun(Seconds, Cooldown, Target && Target != LastTarget);
	}
	SetRelativeRotation(FRotator(0.,Heading,Bank * (1. - Bay)));
	if (TakeoffAge >= 0.)
	{
		TakeoffAge += Seconds;
		const double T = FMath::Min(1.,TakeoffAge / 1.45);
		const double Climb = FMath::SmoothStep(.28,1.,T);
		const double Turn = FMath::SmoothStep(.55,1.,T);
		FVector Track = FMath::Lerp(TakeoffStart, Point, T * T);
		Track.Z = FMath::Lerp(TakeoffStart.Z, Point.Z, Climb);
		SetWorldLocationAndRotation(Track, FRotator(18. * FMath::Sin(Climb * UE_DOUBLE_PI),
			90. + Turn * FMath::FindDeltaAngleDegrees(90.,Heading), Bank * Turn));
		if (T >= 1.)
		{
			TakeoffAge = -1.;
			SetRelativeLocation(FVector::ZeroVector);
		}
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Wings[I]->SetRelativeRotation(FRotator(0.,Side * 21. * Sweep, bHeavy ? 0. : Side * 14. * Hit * FMath::Cos((1. - Hit) * 12.)));
		Flaps[I]->SetRelativeRotation(FRotator((bHeavy ? 2. : 6.) * FMath::Sin(Phase * (bHeavy ? 23. : 4.)) + Side * Bank * .3,0.,0.));
	}
	if (!bHeavy)
	{
		Nozzle->SetRelativeScale3D({1. + .35 * Sweep,1. - .27 * Sweep,1. - .27 * Sweep});
		Launch(Seconds, Target);
	}
	LastTarget = Target;
}

void URealmFixedWingVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		const double T = FMath::Min(1., Fall / 1.3);
		const FVector Drift = FRotator(0.,Heading,0.).Vector() * (220. * T);
		SetRelativeLocationAndRotation(Drift - FVector(0.,0.,1100. * T * T),
			FRotator((bHeavy ? -73. : -38.) * T,Heading + (bHeavy ? 64. : 18.) * T,(bHeavy ? 17. : 112.) * T));
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.85,1.,T)));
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
		Present(Seconds, Unit->MobileSteps() > 0, Unit->CombatSkillCooldown(), Shot ? Shot->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->MobileSteps > 0, Row->AbilityCooldown, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmFixedWingVisual::Wreck()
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
	auto* Rig = Assemble(Shell, bHeavy, Dark);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Heading = Heading;
	Rig->Fall = 0.;
	Rig->SetRelativeRotation(GetRelativeRotation());
	for (int32 I = 0; I < 2; ++I)
	{
		Rig->Wings[I]->SetRelativeRotation(Wings[I]->GetRelativeRotation());
		Rig->Stores[I]->SetVisibility(bHeavy || FlightAge[I] >= 1.);
	}
	Shell->Tags.Add(TEXT("WingRemnant"));
	Shell->SetLifeSpan(1.45f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
