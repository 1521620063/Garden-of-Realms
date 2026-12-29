#include "Art/RealmBridgeVisual.h"

#include "Components/BoxComponent.h"
#include "Core/RealmEntity.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmNavigationSubsystem.h"

ARealmBridgeVisual::ARealmBridgeVisual()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Crossing")));
	Tags.Add(TEXT("BayBridgeSpan"));
}

ARealmBridgeVisual* ARealmBridgeVisual::Install(UWorld* World)
{
	if (World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	for (TActorIterator<ARealmBridgeVisual> It(World); It; ++It)
	{
		return *It;
	}
	auto* Span = World->SpawnActor<ARealmBridgeVisual>();
	if (Span && !Span->Build())
	{
		Span->Destroy();
		return nullptr;
	}
	return Span;
}

bool ARealmBridgeVisual::Build()
{
	auto Load = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Environment/Bay/Span/BAY_Span_%s.BAY_Span_%s"), Name, Name);
		return LoadObject<UStaticMesh>(nullptr, *Path);
	};
	auto* Top = Load(TEXT("Deck"));
	auto* Archway = Load(TEXT("Arch"));
	auto* Road = Load(TEXT("Lower"));
	auto* Lamp = Load(TEXT("Signal"));
	Open = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Aqua.MI_Aqua"));
	Closed = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Clay.MI_Clay"));
	if (!Top || !Archway || !Road || !Lamp || !Open || !Closed)
	{
		return false;
	}
	auto Part = [this](UStaticMesh* Asset, FName Tag, FVector Position)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(this);
		Mesh->SetupAttachment(GetRootComponent());
		Mesh->SetStaticMesh(Asset);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(Tag);
		Mesh->SetRelativeLocation(Position);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Deck = Part(Top, TEXT("BayDeck"), FVector::ZeroVector);
	Deck->SetRelativeScale3D({1.,1.75,1.});
	Arch = Part(Archway, TEXT("BayArch"), FVector::ZeroVector);
	Arch->SetRelativeRotation(FRotator(0.,90.,0.));
	Part(Road, TEXT("BayLower"), FVector::ZeroVector);
	for (double Side : {-1.,1.})
	{
		Signals.Add(Part(Lamp, TEXT("BaySignal"), {-1330.,Side * 2720.,0.}));
	}
	// Independent query shapes. The road graph owns movement and the angled approaches.
	auto Slab = [this](FName Tag, FVector Center, FVector Extent)
	{
		auto* Surface = NewObject<UBoxComponent>(this);
		Surface->SetupAttachment(GetRootComponent());
		Surface->SetRelativeLocation(Center);
		Surface->SetBoxExtent(Extent);
		Surface->ComponentTags.Add(Tag);
		Surface->SetCanEverAffectNavigation(false);
		Surface->SetGenerateOverlapEvents(false);
		Surface->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Surface->SetCollisionResponseToAllChannels(ECR_Ignore);
		Surface->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Surface->RegisterComponent();
	};
	Slab(TEXT("DeckSurface"), {0.,0.,767.}, {480.,1400.,33.});
	Slab(TEXT("LowerSurface"), {0.,0.,-16.}, {330.,500.,16.});
	// Retire the old deck and road pieces only after the replacement loaded.
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const FVector P = It->GetActorLocation();
		const double X = FMath::Abs(P.X);
		const double Y = FMath::Abs(P.Y);
		const bool bDeck = X <= 460. && Y <= 1400. && P.Z >= 700. && P.Z <= 1200.;
		auto Near = [](double A, double B) { return FMath::IsNearlyEqual(A, B, .5); };
		const bool bOldRoad = (Near(P.X, -920.) || Near(P.X, -460.) || Near(P.X, 0.)) && Y <= 2501.
			&& (Near(P.Z, -40.) || (Near(P.X, -920.) && Near(P.Z, 4.5)));
		const bool bPier = (Near(X, 440.) && Y <= 1351. && (Near(P.Z, 685.) || Near(P.Z, 635.) || Near(P.Z, 246.)))
			|| (Near(X, 380.) && Near(Y, 1400.) && Near(P.Z, 325.));
		if ((bDeck || bOldRoad || bPier) && It->GetStaticMeshComponent()->GetStaticMesh()
			&& It->GetStaticMeshComponent()->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Engine/BasicShapes/")))
		{
			It->SetActorHiddenInGame(true);
			It->GetStaticMeshComponent()->SetVisibility(false);
			It->SetActorEnableCollision(false);
		}
	}
	Refresh(false);
	return true;
}

bool ARealmBridgeVisual::WantsLower(const UWorld* World)
{
	const auto* Bay = World->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	if (!Bay || !Bay->IsOldRoadOpen())
	{
		return false;
	}
#if WITH_DEV_AUTOMATION_TESTS
	if (GIsAutomationTesting)
	{
		for (TActorIterator<ARealmBridgeVisual> It(World); It; ++It)
		{
			if (It->InspectLower.IsSet())
			{
				return It->InspectLower.GetValue();
			}
		}
	}
#endif
	return FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsAltDown();
}

bool ARealmBridgeVisual::OnOtherLevel(const ARealmEntity& Entity, bool bLower)
{
	const FVector P = Entity.GetActorLocation();
	if (FMath::Abs(P.Y) >= 1400. || P.X < -1250. || P.X > 480.)
	{
		return false;
	}
	const auto* Nav = Entity.GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	return Nav->Bay() && Nav->Bay()->IsOldRoadOpen()
		&& (bLower ? FMath::Abs(P.X) <= 480. && FMath::IsNearlyEqual(P.Z, 800., 10.)
		: Nav->GetLayer(Entity.GetEntityId()) == 1);
}

void ARealmBridgeVisual::Refresh(bool bRequestLower)
{
	const auto* Bay = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	const bool bOpen = Bay && Bay->IsOldRoadOpen();
	const bool bShowDeck = !(bRequestLower && bOpen);
	if (Deck->IsVisible() != bShowDeck)
	{
		Deck->SetVisibility(bShowDeck);
		Arch->SetVisibility(bShowDeck);
	}
	if (!bInitialized || bLastOpen != bOpen)
	{
		for (UStaticMeshComponent* Lamp : Signals)
		{
			Lamp->SetMaterialByName(TEXT("amber"), bOpen ? Open.Get() : Closed.Get());
		}
		bInitialized = true;
		bLastOpen = bOpen;
	}
}

void ARealmBridgeVisual::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Refresh(WantsLower(GetWorld()));
}
