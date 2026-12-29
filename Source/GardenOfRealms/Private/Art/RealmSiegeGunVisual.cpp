#include "Art/RealmSiegeGunVisual.h"

#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"

bool URealmSiegeGunVisual::Attach(ARealmEntity* Entity, UMaterialInterface* SeatColor)
{
	return Entity->FindComponentByClass<URealmSiegeGunVisual>() || Assemble(Entity, SeatColor);
}

URealmSiegeGunVisual* URealmSiegeGunVisual::Assemble(AActor* Actor, UMaterialInterface* SeatColor)
{
	auto* Rig = NewObject<URealmSiegeGunVisual>(Actor);
	return Rig->Build(Actor, SeatColor, TEXT("SiegeGun"), TEXT("FED_U08"), TEXT("Siege"),
		{TEXT("Barrel"), TEXT("Arm"), TEXT("Jack"), TEXT("Foot")}) ? Rig : nullptr;
}

bool URealmSiegeGunVisual::ReadAnchors(UStaticMesh* Mesh)
{
	for (int32 I = 0; I < 2; ++I)
	{
		const auto* Anchor = Mesh->FindSocket(I ? TEXT("Brace_R") : TEXT("Brace_L"));
		if (!Anchor)
		{
			return false;
		}
		Hinges[I] = Anchor->RelativeLocation;
	}
	return true;
}

void URealmSiegeGunVisual::BuildWeapon(FPart Part)
{
	Breech = Part(Turret, TEXT("Barrel"), FVector::ZeroVector);
	for (const FVector& Hinge : Hinges)
	{
		for (double End : {-1., 1.})
		{
			auto* Arm = Part(Body, TEXT("Arm"), {End * Hinge.X, Hinge.Y, Hinge.Z});
			Arms.Add(Arm);
			Jacks.Add(Part(Arm, TEXT("Jack"), {100.,0.,0.}));
			Feet.Add(Part(Arm, TEXT("Foot"), {100.,0.,-50.}));
		}
	}
	PoseLegs(0.);
}

void URealmSiegeGunVisual::PoseLegs(double ShakeAngle)
{
	// Swing clear of the tracks before extending the hydraulic jacks.
	const double Swing = FMath::SmoothStep(0., .68, Open);
	const double Extension = FMath::SmoothStep(.58, 1., Open);
	const double Reach = 50. + 52. * Extension;
	for (int32 I = 0; I < Arms.Num(); ++I)
	{
		const double Side = I < 2 ? -1. : 1.;
		const double Angle = 125. * Swing + ShakeAngle;
		Arms[I]->SetRelativeRotation(FRotator(0., Side * (I % 2 ? 180. - Angle : Angle), 0.));
		Jacks[I]->SetRelativeScale3D({1.,1.,Reach / 50.});
		Feet[I]->SetRelativeLocation({100.,0.,-Reach});
	}
}

void URealmSiegeGunVisual::ShowState(float Seconds, uint8 Charge, bool bLocked, uint8 Steps, int32 Health, FVector Shot)
{
	Present(Seconds, bLocked, Steps, Health, Shot);
}

void URealmSiegeGunVisual::Present(float Seconds, bool bLocked, uint8 Steps, int32 Health, FVector Shot)
{
	Open = bLocked ? FMath::Clamp(1. - Steps / 60., 0., 1.) : FMath::Max(0., Open - Seconds * 2.8);
	UpdateChassis(Seconds, Health, Shot, 12. * FMath::SmoothStep(.42, 1., Open));
	const double Kick = 1. - FMath::SmoothStep(0., .48, AfterShot);
	const double Rattle = Shake * FMath::Cos(21. * (1. - Shake));
	PoseLegs(4. * Rattle + 1.5 * Kick);
	if (!bFiring && !bLocked)
	{
		Aim = FMath::FixedTurn(Aim, 0., Seconds * 140.);
	}
	Turret->SetRelativeRotation(FRotator(0., Aim, 3. * Rattle));
	const double Pitch = 32. * FMath::SmoothStep(.16, .95, Open) + 3. * Kick;
	const FRotator Elevation(Pitch, 0., 0.);
	Breech->SetRelativeLocationAndRotation(Elevation.Vector() * (-56. * Kick), Elevation);
}

URealmTrackedVisual* URealmSiegeGunVisual::BuildRemnant(AActor* Actor, UMaterialInterface* Dark)
{
	auto* Rig = Assemble(Actor, Dark);
	if (Rig)
	{
		Actor->Tags.Add(TEXT("SiegeRemnant"));
		Rig->Open = Open;
		Rig->Rest = Breech->GetRelativeRotation();
		Rig->PoseLegs(0.);
	}
	return Rig;
}

void URealmSiegeGunVisual::Settle(double Seconds)
{
	WreckAge = Seconds;
	const double Drop = FMath::SmoothStep(0., .59, Seconds);
	Breech->SetRelativeLocationAndRotation({-42. * Drop, 64. * Drop, -45. * Drop},
		FRotator(FMath::Lerp(Rest.Pitch, -11., Drop), 36. * Drop, 41. * Drop));
}
