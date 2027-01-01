#include "Art/RealmJammer.h"

#include "Art/RealmWheelContact.h"
#include "Art/RealmBridgeVisual.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Units/RealmUnit.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmJammer::URealmJammer()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmJammer::Attach(ARealmEntity* Entity, UMaterialInterface* Color)
{
	return Entity->FindComponentByClass<URealmJammer>() || Assemble(Entity, Color);
}

URealmJammer* URealmJammer::Assemble(AActor* Entity, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Gun"), TEXT("Dish"), TEXT("Antenna"), TEXT("Contact"), TEXT("Wheel")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Jammer/FED_U13_%s.FED_U13_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmJammer>(Entity);
	Rig->SetupAttachment(Entity->GetRootComponent());
	Rig->Previous = Entity->GetActorLocation();
	Rig->RegisterComponent();
	auto Part = [&](USceneComponent* Parent, const TCHAR* Name, FVector Pivot)
	{
		auto* Piece = NewObject<UStaticMeshComponent>(Entity);
		Piece->SetupAttachment(Parent);
		Piece->SetStaticMesh(Meshes.FindChecked(Name));
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->ComponentTags.Add(FName(*(FString(TEXT("Jammer")) + Name)));
		Piece->SetRelativeLocation(Pivot);
		if (Piece->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Piece->SetMaterialByName(TEXT("lamp"), Color);
		}
		Piece->RegisterComponent();
		return Piece;
	};
	Rig->Body = Part(Rig, TEXT("Body"), FVector::ZeroVector);
	Rig->Gun = Part(Rig->Body, TEXT("Gun"), {117.,92.,143.});
	Rig->Dish = Part(Rig->Body, TEXT("Dish"), {-61.,0.,262.});
	Rig->Antenna = Part(Rig->Body, TEXT("Antenna"), {108.,-81.,147.});
	for (double X : {146.,0.,-146.})
	{
		for (double Y : {-103.,103.})
		{
			Rig->Wheels.Add(Part(Rig, TEXT("Wheel"), {X,Y,51.}));
		}
	}
	for (int32 I = 0; I < 3; ++I)
	{
		const FRotator Angle(0.,120. * I,0.);
		auto* Arm = Part(Rig->Dish, TEXT("Contact"), Angle.RotateVector({82.,0.,14.}));
		Arm->SetRelativeRotation(Angle);
		Rig->Contacts.Add(Arm);
	}
	Rig->Drive(0.f);
	return Rig;
}

void URealmJammer::Wreck()
{
	auto* Unit = Cast<ARealmUnit>(GetOwner());
	if (!Unit || bReleased || Unit->IsHidden() || !GetWorld()->IsGameWorld() || GetNetMode() == NM_DedicatedServer
		|| ARealmBridgeVisual::OnOtherLevel(*Unit, ARealmBridgeVisual::WantsLower(GetWorld())))
	{
		return;
	}
	if (const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		if (!Unit->IsVisibleTo(Player->GetSeatId()))
		{
			return;
		}
	}
	bReleased = true;
	auto* Shell = GetWorld()->SpawnActor<AActor>();
	if (!Shell)
	{
		return;
	}
	auto* Ground = NewObject<USceneComponent>(Shell);
	Shell->SetRootComponent(Ground);
	Ground->RegisterComponent();
	Shell->SetActorTransform(Unit->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Dark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/RealmPalette/MI_Realm_graphite.MI_Realm_graphite"));
	auto* Rig = Assemble(Shell, Dark);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("JammerRemnant"));
	Shell->SetLifeSpan(1.6f);
	Rig->RestDish = Dish->GetRelativeRotation();
	Rig->RestAntenna = Antenna->GetRelativeRotation();
	Rig->Body->SetMaterialByName(TEXT("glass"), Dark);
	Rig->Body->SetMaterialByName(TEXT("signal"), Dark);
	Rig->SetRelativeRotation(GetRelativeRotation());
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		Rig->Wheels[I]->SetRelativeTransform(Wheels[I]->GetRelativeTransform());
	}
	Rig->Body->SetRelativeTransform(Body->GetRelativeTransform());
	Rig->Settle(0.);
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmJammer::Settle(double Seconds)
{
	WreckAge = Seconds;
	const double Drop = FMath::SmoothStep(0., .58, Seconds);
	const double Bounce = FMath::Sin(Seconds * 23.) * FMath::Exp(-5. * Seconds);
	Antenna->SetRelativeRotation(FRotator(FMath::Lerp(RestAntenna.Pitch, 88., Drop),0.,0.));
	Dish->SetRelativeRotation(FRotator(FMath::Lerp(RestDish.Pitch, -38., Drop), RestDish.Yaw, 31. * Drop + 12. * Bounce));
	Dish->SetRelativeLocation({-61.,0.,262. - 32. * Drop});
	Gun->SetRelativeRotation(FRotator(-18. * Drop,0.,0.));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.2,1.55,Seconds)));
}

void URealmJammer::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (WreckAge >= 0.)
	{
		Settle(WreckAge + DeltaTime);
		return;
	}
	const auto* Controller = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Controller || GetOwner()->IsHidden())
	{
		return;
	}
	const auto* Unit = CastChecked<ARealmUnit>(GetOwner());
	const uint32 Id = Unit->GetEntityId();
	if (GetWorld()->GetNetMode() == NM_Standalone)
	{
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const uint8 Seat = Controller->GetSeatId();
		const bool bJamming = Civ && Civ->Abilities.FieldSteps(Id) > 0;
		const auto* Hit = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Shot)
		{
			return Shot.Source == Id && Fog->CanObserve(Seat, Shot.Target);
		}) : nullptr;
		Present(DeltaTime, bJamming, Hit ? Hit->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Controller->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	// Only use this seat's filtered snapshot, including on the listen server.
	if (Row && !Row->bRemembered)
	{
		Present(DeltaTime, Row->bJamming, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmJammer::Drive(float Seconds)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	const bool bMoving = Travel.SizeSquared2D() > .01 && Travel.SizeSquared() < 90000.;
	Steering = FMath::FInterpTo(Steering, 0., Seconds, 7.);
	double Arc = 0.;
	if (bMoving)
	{
		const double Yaw = Travel.Rotation().Yaw;
		const double Turn = FMath::FindDeltaAngleDegrees(Heading, Yaw);
		Arc = FMath::Clamp(FMath::DegreesToRadians(Turn) * 103., -Travel.Size2D() * .8, Travel.Size2D() * .8);
		if (FMath::Abs(Turn) > .5)
		{
			Steering = FMath::Clamp(Turn, -26., 26.);
		}
		Heading = Yaw;
	}
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	double Lift[6] = {};
	constexpr double Radius = 51.;
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		auto Offset = Wheels[I]->GetRelativeLocation();
		const FVector Sample = Point + GetComponentQuat().RotateVector(Offset);
		const double Z = RealmHubHeight(GetWorld(), Sample, Road, Radius);
		if (bMoving)
		{
			const double Distance = FMath::Sqrt(Travel.SizeSquared2D() + FMath::Square(Z - Previous.Z - Offset.Z));
			Spins[I] = FMath::Fmod(Spins[I] + (Distance + (I % 2 ? -Arc : Arc)) / Radius, UE_DOUBLE_TWO_PI);
		}
		Offset.Z = Z - Point.Z;
		Lift[I] = Offset.Z - Radius;
		const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(I < 2 ? Steering : 0.));
		const FQuat Mirror(FVector::UpVector, I % 2 ? UE_DOUBLE_PI : 0.);
		Wheels[I]->SetRelativeLocationAndRotation(Offset, Turn * FQuat(FVector::RightVector, Spins[I]) * Mirror);
	}
	Previous = Point;
	const double Front = (Lift[0] + Lift[1]) * .5;
	const double Rear = (Lift[4] + Lift[5]) * .5;
	const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Front - Rear, 292.));
	const double Roll = FMath::RadiansToDegrees(FMath::Atan2((Lift[0] - Lift[1] + Lift[4] - Lift[5]) * .5, 206.));
	Cruise = bMoving ? 1. : FMath::Max(0., Cruise - Seconds * 3.);
	Body->SetRelativeLocationAndRotation({0.,0.,(Front + Rear) * .5 - 4. * Cruise}, FRotator(Pitch, 0., Roll));
}

void URealmJammer::Present(float Seconds, bool bJamming, uint32 Target, int32 Health)
{
	Drive(Seconds);
	Raise = FMath::FInterpConstantTo(Raise, bJamming ? 1. : 0., Seconds, 2.);
	Sweep = FMath::Fmod(Sweep + Seconds * .72, UE_DOUBLE_TWO_PI);
	Shake = Health < LastHealth ? 1. : FMath::Max(0., Shake - 3. * Seconds);
	LastHealth = Health;
	const double Wobble = Shake * 21. * FMath::Cos(15. * (1. - Shake));
	const FRotator Slope = Body->GetRelativeRotation();
	const FRotator Scan(-82. * Raise, 43. * FMath::Sin(Sweep) * (1. - Raise), Wobble);
	Dish->SetRelativeRotation(Slope.Quaternion().Inverse() * Scan.Quaternion());
	Antenna->SetRelativeRotation(FRotator(69. * Cruise * (1. - Raise),0.,0.));
	for (int32 I = 0; I < Contacts.Num(); ++I)
	{
		const double Close = FMath::SmoothStep(.25 + .22 * I, .56 + .22 * I, Raise);
		Contacts[I]->SetRelativeLocation(FRotator(0.,120. * I,0.).RotateVector({82. - 19. * Close,0.,14.}));
	}
	Kick = Target && Target != LastTarget ? 1. : FMath::Max(0., Kick - Seconds * 5.);
	LastTarget = Target;
	if (Target)
	{
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			const FVector Pivot = Body->GetComponentTransform().TransformPosition({117.,92.,143.});
			Gun->SetRelativeRotation(Body->GetComponentTransform().InverseTransformVectorNoScale(Victim->GetActorLocation() - Pivot).Rotation());
		}
	}
	Gun->SetRelativeLocation(FVector(117.,92.,143.) - Gun->GetRelativeRotation().Vector() * (19. * Kick));
}
