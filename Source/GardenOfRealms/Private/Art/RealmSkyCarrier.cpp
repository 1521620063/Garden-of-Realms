#include "Art/RealmSkyCarrier.h"

#include "Combat/RealmCombatComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

URealmSkyCarrier::URealmSkyCarrier()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSkyCarrier::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	return Unit->FindComponentByClass<URealmSkyCarrier>() || Assemble(Unit, Color);
}

URealmSkyCarrier* URealmSkyCarrier::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Name : {TEXT("Deck"), TEXT("Top"), TEXT("Bottom"), TEXT("Engine"), TEXT("Door"), TEXT("Light"), TEXT("Beacon")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/SkyCarrier/FED_U15_%s.FED_U15_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmSkyCarrier>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Previous = Owner->GetActorLocation();
	Rig->RegisterComponent();
	auto Part = [&](USceneComponent* Parent, const TCHAR* Name, FVector Offset)
	{
		auto* Piece = NewObject<UStaticMeshComponent>(Owner);
		Piece->SetupAttachment(Parent);
		Piece->SetStaticMesh(Meshes.FindChecked(Name));
		Piece->SetRelativeLocation(Offset);
		Piece->ComponentTags.Add(FName(*(FString(TEXT("Carrier")) + Name)));
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Piece->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Piece->SetMaterialByName(TEXT("lamp"), Color);
		}
		Piece->RegisterComponent();
		return Piece;
	};
	Rig->Deck = Part(Rig, TEXT("Deck"), FVector::ZeroVector);
	Rig->Guns.Add(Part(Rig->Deck, TEXT("Top"), {270.,0.,215.}));
	Rig->Guns.Add(Part(Rig->Deck, TEXT("Bottom"), {270.,0.,52.}));
	for (double Side : {-1., 1.})
	{
		auto* Door = Part(Rig->Deck, TEXT("Door"), {0.,Side * 207.,178.});
		Door->SetRelativeScale3D({1.,-Side,1.});
		Rig->Doors.Add(Door);
		Rig->Engines.Add(Part(Rig->Deck, TEXT("Engine"), {-436.,Side * 142.,123.}));
		for (int32 I = 0; I < 3; ++I)
		{
			Rig->Beacons.Add(Part(Rig->Deck, TEXT("Beacon"), {154. * (1 - I),Side * 203.,194.}));
			auto* Light = Part(Rig->Deck, TEXT("Light"), {0.,Side * 207.,131.});
			Light->SetVisibility(false);
			Light->SetCastShadow(false);
			Rig->Lights.Add(Light);
		}
	}
	return Rig;
}

void URealmSkyCarrier::Dim(int32 Count)
{
	DarkPairs = FMath::Clamp(Count, 0, 3);
	for (int32 I = 0; I < Beacons.Num(); ++I)
	{
		Beacons[I]->SetVisibility(I % 3 >= DarkPairs);
	}
}

void URealmSkyCarrier::FlyEscorts(double Seconds, bool bEscorting)
{
	Deployment = FMath::FInterpConstantTo(Deployment, bEscorting ? 1. : 0., Seconds, 1.2);
	const double Open = FMath::SmoothStep(0.,.27,Deployment);
	const double Hinge = FMath::Lerp(4. + 4. * FMath::Sin(Clock * 1.5), 104., Open);
	const FVector Port = Deck->GetSocketTransform(TEXT("Hangar"), RTS_Component).GetLocation();
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Doors[I]->SetRelativeRotation(FRotator(0.,0.,-Side * Hinge));
		for (int32 J = 0; J < 3; ++J)
		{
			auto* Light = Lights[I * 3 + J].Get();
			const double T = FMath::SmoothStep(.19 + .09 * J, .81 + .09 * J, Deployment);
			Light->SetVisibility(T > 0.);
			if (T <= 0.)
			{
				continue;
			}
			const double A = Clock * 1.6 + J * UE_DOUBLE_TWO_PI / 3. + I * .45;
			const FVector Start(Port.X + (J - 1) * 102., Side * FMath::Abs(Port.Y), Port.Z);
			const FVector Patrol(602. * FMath::Sin(A), Side * (403. + 96. * FMath::Cos(A)), 279. + 74. * FMath::Sin(2. * A));
			const FVector Direction(602. * FMath::Cos(A), -Side * 96. * FMath::Sin(A), 148. * FMath::Cos(2. * A));
			Light->SetRelativeLocationAndRotation(FMath::Lerp(Start, Patrol, T), Direction.Rotation());
		}
	}
}

void URealmSkyCarrier::Track(uint32 Target)
{
	const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target);
	if (!Victim || Victim->IsHidden())
	{
		return;
	}
	const bool bAir = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->IsAir(Target);
	auto* Gun = Guns[bAir ? 0 : 1].Get();
	const FVector Aim = Victim->GetActorLocation() - Gun->GetComponentLocation();
	FRotator Local = Deck->GetComponentTransform().InverseTransformVectorNoScale(Aim).Rotation();
	Local.Pitch = bAir ? FMath::Clamp(Local.Pitch, 0., 72.) : FMath::Clamp(Local.Pitch, -78., 0.);
	Gun->SetRelativeRotation(Local);
}

void URealmSkyCarrier::Present(double Seconds, bool bEscorting, int32 Health)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	if (Travel.SizeSquared2D() > .01 && Travel.SizeSquared2D() < 160000.)
	{
		Course = Travel.Rotation().Yaw;
	}
	const double Turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(Heading, Course) / 40., -1., 1.);
	Heading = FMath::FixedTurn(Heading, Course, Seconds * 58.);
	Clock = FMath::Fmod(Clock + Seconds, UE_DOUBLE_TWO_PI * 10.);
	SetRelativeRotation(FRotator(0.,Heading,Turn * 6.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Bias = I ? -Turn : Turn;
		Engines[I]->SetRelativeScale3D({1. + Bias * .34,1.,1.});
		Engines[I]->SetRelativeRotation(FRotator(0.,-Turn * 14.,0.));
	}
	if (Health < LastHealth)
	{
		Dim(DarkPairs + 1);
	}
	LastHealth = Health;
	FlyEscorts(Seconds, bEscorting);
}

void URealmSkyCarrier::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		const double T = FMath::SmoothStep(0.,1.65,Fall);
		Dim(FMath::Max(DarkPairs, FMath::FloorToInt(Fall * 4.)));
		SetRelativeLocationAndRotation({0.,0.,-660. * T * T}, FRotator(-26. * T, Heading, 67. * T));
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.,1.7,Fall)));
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
		const auto* Civ = Mode ? Mode->FindComponentByClass<URealmCivilizationComponent>() : nullptr;
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		Present(Seconds, Civ && Civ->Abilities.FieldSteps(Id) > 0, Unit->GetHealth());
		if (Combat)
		{
			for (const auto& Shot : Combat->RecentShots())
			{
				if (Shot.Source == Id && Fog->CanObserve(Player->GetSeatId(), Shot.Target))
				{
					Track(Shot.Target);
				}
			}
		}
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->bEscorting, Row->Health);
		for (uint32 Target : Row->ShotTargets)
		{
			Track(Target);
		}
	}
}

void URealmSkyCarrier::Wreck()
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
	Rig->Heading = Heading;
	Rig->Fall = 0.;
	Rig->SetRelativeRotation(GetRelativeRotation());
	for (int32 I = 0; I < 2; ++I)
	{
		Rig->Guns[I]->SetRelativeRotation(Guns[I]->GetRelativeRotation());
		Rig->Doors[I]->SetRelativeRotation(Doors[I]->GetRelativeRotation());
	}
	Rig->Dim(DarkPairs);
	Shell->Tags.Add(TEXT("CarrierRemnant"));
	Shell->SetLifeSpan(1.8f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
