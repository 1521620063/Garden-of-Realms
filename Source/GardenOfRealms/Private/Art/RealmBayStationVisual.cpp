#include "Art/RealmBayStationVisual.h"

#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"

namespace RealmBayStation
{
const FVector Center(-10500., 0., 5.);

// Match only the old station kit. The longer tile underneath still carries the road.
bool IsProxy(const AStaticMeshActor& Actor)
{
	const FVector P = Actor.GetActorLocation() - Center;
	if (FMath::Abs(P.X) > 431. || FMath::Abs(P.Y) > 901.)
	{
		return false;
	}
	const UStaticMesh* Mesh = Actor.GetStaticMeshComponent()->GetStaticMesh();
	if (!Mesh || !Mesh->GetPathName().StartsWith(TEXT("/Engine/BasicShapes/")))
	{
		return false;
	}
	const FName Shape = Mesh->GetFName();
	const FVector Folded(FMath::Abs(P.X), FMath::Abs(P.Y), P.Z);
	if (Shape == TEXT("Cube") && (Folded.Equals({430.,0.,25.}, .5)
		|| Folded.Equals({300.,0.,520.}, .5) || P.Equals({300.,-300.,40.}, .5)
		|| (P.X > 0. && (Folded.Equals({300.,600.,33.5}, .5) || Folded.Equals({340.,600.,100.}, .5)))))
	{
		return true;
	}
	for (int32 I = 0; I < 7; ++I)
	{
		if ((Shape == TEXT("Cube") && FVector(Folded.X, P.Y, P.Z).Equals({430., -900. + 300. * I,265.}, .5))
			|| (Shape == TEXT("Cone") && P.Equals({I % 2 ? 321. : 279.,-360. + 20. * I,110.}, .5)))
		{
			return true;
		}
	}
	return false;
}
}

ARealmBayStationVisual::ARealmBayStationVisual()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Station")));
	Tags.Add(TEXT("BayStation"));
}

ARealmBayStationVisual* ARealmBayStationVisual::Install(UWorld* World)
{
	if (!World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	for (TActorIterator<ARealmBayStationVisual> It(World); It; ++It)
	{
		return *It;
	}
	auto* Station = World->SpawnActor<ARealmBayStationVisual>(RealmBayStation::Center, FRotator::ZeroRotator);
	if (Station && !Station->Build())
	{
		Station->Destroy();
		return nullptr;
	}
	return Station;
}

bool ARealmBayStationVisual::Build()
{
	UStaticMeshComponent* Platform = nullptr;
	for (const TCHAR* Part : {TEXT("Platform"), TEXT("Colonnade"), TEXT("NearRoof"), TEXT("FarRoof"), TEXT("Benches"), TEXT("Case")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Environment/Bay/BayStation/BAY_Station_%s.BAY_Station_%s"), Part, Part);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		const FName Name(Part);
		if (!Asset || (Platform && !Platform->DoesSocketExist(Name)))
		{
			return false;
		}
		auto* Piece = NewObject<UStaticMeshComponent>(this);
		if (Platform)
		{
			Piece->SetupAttachment(Platform, Name);
		}
		else
		{
			Piece->SetupAttachment(GetRootComponent());
			Platform = Piece;
		}
		Piece->SetStaticMesh(Asset);
		Piece->ComponentTags.Add(Name);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetGenerateOverlapEvents(false);
		Piece->SetCanEverAffectNavigation(false);
		Piece->RegisterComponent();
		if (Name == TEXT("NearRoof"))
		{
			NearRoof = Piece;
		}
		else if (Name == TEXT("Colonnade"))
		{
			Colonnade = Piece;
		}
	}

	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		if (RealmBayStation::IsProxy(**It))
		{
			It->SetActorHiddenInGame(true);
			It->GetStaticMeshComponent()->SetVisibility(false);
			It->SetActorEnableCollision(false);
		}
	}
	return true;
}

void ARealmBayStationVisual::Refresh(uint8 Seat)
{
	// Even on a listen server the canopy must never reveal an unseen enemy.
	const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	bool bOccupied = false;
	for (const auto& Pair : Fog->Contacts(Seat))
	{
		const FRealmContact& Contact = Pair.Value;
		const FVector Local = Contact.Position - RealmBayStation::Center;
		if (!Contact.bRemembered && !Contact.bBuilding && Contact.Owner != MAX_uint8 && Contact.Layer == 0
			&& FMath::Abs(Local.X) < 450. && FMath::Abs(Local.Y) < 1300. && !Nav->IsAir(Pair.Key))
		{
			bOccupied = true;
			break;
		}
	}
	if (NearRoof->IsVisible() == bOccupied)
	{
		NearRoof->SetVisibility(!bOccupied);
		Colonnade->SetVisibility(!bOccupied);
	}
}

void ARealmBayStationVisual::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	Refresh(Player && Player->IsLocalController() ? Player->GetSeatId() : MAX_uint8);
}
