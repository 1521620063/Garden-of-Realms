#include "Art/RealmRailTankVisual.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Core/RealmEntity.h"

bool URealmRailTankVisual::Attach(ARealmEntity* Entity, UMaterialInterface* SeatColor)
{
	return Entity->FindComponentByClass<URealmRailTankVisual>() || Assemble(Entity, SeatColor);
}

URealmRailTankVisual* URealmRailTankVisual::Assemble(AActor* Actor, UMaterialInterface* SeatColor)
{
	auto* Rig = NewObject<URealmRailTankVisual>(Actor);
	return Rig->Build(Actor, SeatColor, TEXT("RailTank"), TEXT("FED_U06"), TEXT("Tank"),
		{TEXT("Skirt"), TEXT("Breech"), TEXT("Vent"), TEXT("Rail"), TEXT("Cell")}) ? Rig : nullptr;
}

void URealmRailTankVisual::BuildWeapon(FPart Part)
{
	Breech = Part(Turret, TEXT("Breech"), FVector::ZeroVector);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Sign = I ? 1. : -1.;
		auto* Skirt = Part(Body, TEXT("Skirt"), {0.,143. * Sign,110.});
		if (I)
		{
			Skirt->SetRelativeScale3D({1.,-1.,1.});
		}
		Skirts.Add(Skirt);
		Vents.Add(Part(Turret, TEXT("Vent"), {-107.,67. * Sign,18.}));
		auto* Rail = Part(Breech, TEXT("Rail"), {87.,41. * Sign,20.});
		Rails.Add(Rail);
		auto* Cell = Part(Rail, TEXT("Cell"), {6.,0.,23.});
		Cell->SetVisibility(false);
		Cells.Add(Cell);
	}
}

void URealmRailTankVisual::ShowState(float Seconds, uint8 Charge, bool bLocked, uint8 Steps, int32 Health, FVector Shot)
{
	Present(Seconds, Charge, Health, Shot);
}

void URealmRailTankVisual::Present(float Seconds, uint8 Charge, int32 Health, FVector Shot)
{
	const bool bNewShot = !bFiring && Shot.SizeSquared2D() > .01;
	UpdateChassis(Seconds, Health, Shot, 0.);
	Sweep = FMath::Fmod(Sweep + Seconds, UE_DOUBLE_TWO_PI);
	if (!bFiring)
	{
		Aim = FMath::FixedTurn(Aim, 19. * FMath::Sin(Sweep), Seconds * 65.);
	}
	Turret->SetRelativeRotation(FRotator(0., Aim, 0.));
	if (bNewShot)
	{
		bDischarge = bFull;
	}
	bFull = Charge >= 60;
	const double Kick = 1. - FMath::SmoothStep(0., .31, AfterShot);
	Breech->SetRelativeLocation({-27. * Kick,0.,0.});
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Skirts[I]->SetRelativeRotation(FRotator(0.,0.,Side * 11. * Shake * FMath::Cos(18. * (1. - Shake))));
		Rails[I]->SetRelativeLocation({87., Side * (41. - 11. * Kick), 20.});
		const double Vent = FMath::Clamp((AfterShot - .09 * I) / .52, 0., 1.);
		Vents[I]->SetRelativeRotation(FRotator(32. * FMath::Sin(UE_DOUBLE_PI * Vent),0.,0.));
		const bool bPulse = bDischarge && AfterShot < .12;
		const double Progress = bPulse ? 1. : FMath::Clamp(Charge / 60., 0., 1.);
		Cells[I]->SetVisibility(Progress > 0.);
		Cells[I]->SetRelativeLocation({6. + (bPulse ? 140. : 280. * Progress), 0., 23.});
		Cells[I]->SetRelativeScale3D({bPulse ? 11.7 : 1., 1., 1.});
	}
}

URealmTrackedVisual* URealmRailTankVisual::BuildRemnant(AActor* Actor, UMaterialInterface* Dark)
{
	auto* Rig = Assemble(Actor, Dark);
	if (Rig)
	{
		Actor->Tags.Add(TEXT("TankRemnant"));
	}
	return Rig;
}

void URealmRailTankVisual::Settle(double Seconds)
{
	if (WreckAge < 0.)
	{
		Belts[0]->RemoveInstance(15);
		Belts[0]->RemoveInstance(14);
		TrackRest = Tracks[0]->GetRelativeTransform();
	}
	WreckAge = Seconds;
	const double Drop = FMath::SmoothStep(0., .5, Seconds);
	Breech->SetRelativeRotation(FRotator(-14. * Drop, 0., 0.));
	Tracks[0]->SetRelativeLocationAndRotation(TrackRest.TransformPosition({-33. * Drop, -38. * Drop, 0.}),
		TrackRest.GetRotation() * FRotator(0., -8. * Drop, 0.).Quaternion());
	Skirts[0]->SetRelativeRotation(FRotator(0., 0., 31. * Drop));
}
