#include "Art/RealmFactoryVisual.h"

#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

namespace
{
UStaticMesh* FactoryMesh(const TCHAR* Name)
{
	const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Factory/FED_B07_%s.FED_B07_%s"), Name, Name);
	return LoadObject<UStaticMesh>(nullptr, *Path);
}
}

UStaticMesh* URealmFactoryVisual::DroneMesh()
{
	return FactoryMesh(TEXT("Drone"));
}

bool URealmFactoryVisual::Attach(ARealmEntity* Plant, UMaterialInterface* Color)
{
	if (Plant->FindComponentByClass<URealmFactoryVisual>())
	{
		return true;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const auto* Key : {TEXT("Shell"), TEXT("Crane"), TEXT("Light"), TEXT("Heavy"), TEXT("Gate"),
		TEXT("HatchL"), TEXT("HatchR"), TEXT("Relay"), TEXT("Drone")})
	{
		auto* Mesh = FactoryMesh(Key);
		if (!Mesh)
		{
			return false;
		}
		Assets.Add(Key, Mesh);
	}
	auto* Root = NewObject<URealmFactoryVisual>(Plant);
	Root->SetupAttachment(Plant->GetRootComponent());
	// The authored +X gate faces the +Y production lane. Keep the 10 by 8 m grid footprint.
	Root->SetRelativeRotation(FRotator(0,90,0));
	Root->SetRelativeScale3D({.8,1.2,1.});
	Root->RegisterComponent();
	auto Part = [&](USceneComponent* Parent, const TCHAR* Key, FVector Offset = FVector::ZeroVector)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Plant);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Key));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Factory")) + Key)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Part(Root, TEXT("Shell"))->SetMaterialByName(TEXT("glass"), Color);
	Root->Crane = Part(Root, TEXT("Crane"));
	Root->Light = Part(Root->Crane, TEXT("Light"), {0.,0.,30.});
	Root->Heavy = Part(Root->Crane, TEXT("Heavy"), {0.,0.,30.});
	// Keep the striped top face clear of the gantry in the 55-degree game camera.
	Root->Gate = Part(Root, TEXT("Gate"), {558.,0.,130.});
	Root->Gate->SetRelativeScale3D({3.2,1.,1.});
	Root->Left = Part(Root, TEXT("HatchL"));
	Root->Right = Part(Root, TEXT("HatchR"));
	Root->Relay = Part(Root, TEXT("Relay"));
	Root->Drone = Part(Root, TEXT("Drone"));
	Root->Drone->SetMaterialByName(TEXT("ceramic"), Color);
	Root->Drone->SetRelativeScale3D({1.25, 1./1.2, 1.});
	Root->Present(false, false, 0, false, {});
	if (Plant->GetWorld()->GetNetMode() != NM_Client)
	{
		if (auto* Lines = Plant->GetWorld()->GetSubsystem<URealmOrderRouter>()->Production.Get())
		{
			Lines->OnLinesAdvanced.AddUObject(Root, &URealmFactoryVisual::ReadProduction);
			Root->ReadProduction();
		}
	}
	return true;
}

void URealmFactoryVisual::ReadProduction()
{
	const auto* Plant = CastChecked<ARealmEntity>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	const auto* Lines = GetWorld()->GetSubsystem<URealmOrderRouter>()->Production.Get();
	const uint8 Seat = Plant->GetOwnerSeat();
	if (!Lines || !Lines->Civilization.IsValid() || Seat != (Player ? Player->GetSeatId() : 0))
	{
		Present(false, false, 0, false, {});
		return;
	}
	const auto& Grid = Lines->Civilization->Power;
	const uint32 Id = Plant->GetEntityId();
	Present(Grid.IsHeavy(Id), Grid.Rate(Id) > 1.f, Grid.Switching(Id), Lines->HasTechnology(Seat, TEXT("FED_T11")), Lines->GetJobs(Id));
}

void URealmFactoryVisual::Present(bool bHeavy, bool bBoost, int32 Remaining, bool bFast, const TArray<FRealmProductionJob>& Jobs)
{
	// A research completion during travel must not shorten a switch already underway.
	if (Remaining == 0)
	{
		SwitchDuration = 0;
	}
	else if (!SwitchDuration)
	{
		SwitchDuration = bFast && Remaining <= 60 ? 60 : 100;
	}
	const double T = SwitchDuration ? 1. - double(Remaining) / SwitchDuration : 0.;
	const double Raise = FMath::SmoothStep(0., .2, T) - FMath::SmoothStep(.8, 1., T);
	const double Travel = FMath::SmoothStep(.2, .8, T);
	const double Track = bHeavy ? 1. - Travel : Travel;
	Crane->SetRelativeLocation({155. + 180. * Track, 0., 551. + 85. * Raise});
	Light->SetVisibility(!bHeavy);
	Heavy->SetVisibility(bHeavy);
	Relay->SetVisibility(bBoost);
	const auto* Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
	const bool bBlocked = Job && Job->Duration > 0 && Job->Steps >= Job->Duration;
	Gate->SetVisibility(bBlocked);
	const bool bAir = Job && Job->Definition == TEXT("FED_U09");
	const double LeftToBuild = bAir ? Job->Duration - Job->Steps : 100.;
	Opening = bAir ? FMath::SmoothStep(0., 18., 54. - LeftToBuild) : FMath::Max(0., Opening - .08);
	Left->SetRelativeLocation({-303., -86.9 - 154. * Opening, 409. + 35. * Opening});
	Right->SetRelativeLocation({-303., 86.9 + 154. * Opening, 409. + 35. * Opening});
	Drone->SetVisibility(bAir && LeftToBuild <= 36.);
	const double Lift = FMath::SmoothStep(0., 21., 36. - LeftToBuild);
	Drone->SetRelativeLocation({-287., 0., 400. + 400. * Lift});
}

void URealmDroneHull::Launch(ARealmEntity* Unit, UStaticMesh* Mesh, UMaterialInterface* Color)
{
	auto* Hull = NewObject<URealmDroneHull>(Unit);
	Hull->SetupAttachment(Unit->GetRootComponent());
	Hull->SetStaticMesh(Mesh);
	Hull->SetMaterialByName(TEXT("ceramic"), Color);
	Hull->SetRelativeRotation(FRotator(0,90,0));
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hull->SetCanEverAffectNavigation(false);
	Hull->RegisterComponent();
	const auto* Registry = Unit->GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Local = Cast<ARealmPlayerController>(Unit->GetWorld()->GetFirstPlayerController());
	if (Unit->GetOwnerSeat() != (Local ? Local->GetSeatId() : 0))
	{
		return;
	}
	for (uint32 Id : Registry->OwnedIds(Unit->GetOwnerSeat()))
	{
		const auto* Factory = Registry->Find(Id)->FindComponentByClass<URealmFactoryVisual>();
		if (Factory && Factory->ReadyForLaunch(Unit->GetActorLocation()))
		{
			Hull->Start = Factory->LaunchPosition();
			Hull->SetWorldLocation(Hull->Start);
			Hull->SetComponentTickEnabled(true);
			break;
		}
	}
}

URealmDroneHull::URealmDroneHull()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void URealmDroneHull::TickComponent(float DeltaTime, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(DeltaTime, Tick, Function);
	Elapsed += DeltaTime;
	const double T = FMath::SmoothStep(0., .65, Elapsed);
	SetWorldLocation(FMath::Lerp(Start, GetOwner()->GetActorLocation(), T));
	if (T >= 1.)
	{
		SetComponentTickEnabled(false);
	}
}

bool URealmFactoryVisual::ReadyForLaunch(FVector Location) const
{
	// A client can receive the new unit and the empty queue in the same view.
	return Opening > .5 && Location.Equals(GetOwner()->GetActorLocation() + FVector(0,650,1200), 1.);
}

FVector URealmFactoryVisual::LaunchPosition() const
{
	return Drone->GetComponentLocation();
}
