#include "Art/RealmHaulerVisual.h"

#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

bool URealmHaulerVisual::Attach(ARealmEntity* Truck, UMaterialInterface* SeatColor)
{
	if (Truck->FindComponentByClass<URealmHaulerVisual>())
	{
		return true;
	}
	auto Load = [](const TCHAR* Key)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Hauler/FED_U01_%s.FED_U01_%s"), Key, Key);
		return LoadObject<UStaticMesh>(nullptr, *Path);
	};
	auto* Chassis = Load(TEXT("Chassis"));
	auto* Wheel = Load(TEXT("Wheel"));
	auto* Bed = Load(TEXT("Hopper"));
	auto* Claw = Load(TEXT("Arm"));
	auto* Crystals = Load(TEXT("Crystals"));
	if (!Chassis || !Wheel || !Bed || !Claw || !Crystals)
	{
		return false;
	}
	auto* Root = NewObject<URealmHaulerVisual>(Truck);
	Root->SetupAttachment(Truck->GetRootComponent());
	Root->Previous = Truck->GetActorLocation();
	Root->RegisterComponent();
	auto Part = [Truck](USceneComponent* Parent, UStaticMesh* Mesh, FName Tag, FVector Offset)
	{
		auto* PartMesh = NewObject<UStaticMeshComponent>(Truck);
		PartMesh->SetupAttachment(Parent);
		PartMesh->SetStaticMesh(Mesh);
		PartMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PartMesh->SetCanEverAffectNavigation(false);
		PartMesh->ComponentTags.Add(Tag);
		PartMesh->SetRelativeLocation(Offset);
		PartMesh->RegisterComponent();
		return PartMesh;
	};
	Root->Body = Part(Root, Chassis, TEXT("HaulerChassis"), FVector::ZeroVector);
	Root->Body->SetMaterialByName(TEXT("ceramic"), SeatColor);
	Root->Arm = Part(Root->Body, Claw, TEXT("HaulerArm"), {25,78,127});
	Root->Hopper = Part(Root->Body, Bed, TEXT("HaulerHopper"), {-96,0,134});
	Root->Cargo = Part(Root->Hopper, Crystals, TEXT("HaulerCargo"), {0,0,14});
	Root->Cargo->SetVisibility(false);
	for (double X : {148., -40., -156.})
	{
		for (double Side : {-1., 1.})
		{
			Root->Wheels.Add(Part(Root, Wheel, TEXT("HaulerWheel"), {X, Side * 106., 54}));
		}
	}
	Root->UpdateHaul(0, false, 0, 0);
	return true;
}

void URealmHaulerVisual::UpdateHaul(int32 Amount, bool bFull, int32 Loading, int32 Unloading)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	const double Distance = Travel.Size();
	double Steering = 0.;
	if (Travel.SizeSquared2D() > .01)
	{
		const auto Direction = Travel.Rotation();
		Steering = FMath::Clamp(FMath::FindDeltaAngleDegrees(Heading, Direction.Yaw), -25., 25.);
		Heading = Direction.Yaw;
		SetRelativeRotation(Direction);
		// One radian of axle rotation covers the tyre radius in centimetres.
		Spin = FMath::Fmod(Spin + Distance / 54., 2. * UE_DOUBLE_PI);
	}
	if (Unloading > 0)
	{
		// The berth is on the station's +Y edge. The hopper tips towards local -Y.
		Heading = FMath::FixedTurn(Heading, 0., 24.);
		SetRelativeRotation(FRotator(0., Heading, 0.));
	}
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(I < 2 ? Steering : 0.));
		const FQuat Mirror(FVector::UpVector, I % 2 ? UE_DOUBLE_PI : 0.);
		Wheels[I]->SetRelativeRotation(Turn * FQuat(FVector::RightVector, Spin) * Mirror);
	}
	const double Fill = bFull ? 1. : FMath::Clamp(Amount / 100., 0., .97);
	Brake = FMath::Max(Brake * .72, FMath::Clamp((PreviousDistance - Distance) / 20., 0., 1.));
	PreviousDistance = Distance;
	Body->SetRelativeLocationAndRotation({0,0,-4. * Fill}, FRotator(1.3 * Fill - 2.2 * Brake, 0., 0.));
	const double Grab = FMath::Sin(UE_DOUBLE_PI * Loading / 100.);
	Arm->SetRelativeRotation(FRotator(5. * Grab, 12. * Grab, 0.));
	Tilt = Unloading > 0 ? 55. * FMath::SmoothStep(36., 85., double(Unloading)) : FMath::Max(0., Tilt - 6.);
	const FQuat Dump(FVector::ForwardVector, FMath::DegreesToRadians(Tilt));
	const FVector Pivot(0,-100.,0);
	Hopper->SetRelativeLocationAndRotation(FVector(-96,0,134) + Pivot - Dump.RotateVector(Pivot), Dump);
	Cargo->SetRelativeScale3D({1.,1.,.34 + .94 * Fill});
	Cargo->SetVisibility(Amount > 0);
}
