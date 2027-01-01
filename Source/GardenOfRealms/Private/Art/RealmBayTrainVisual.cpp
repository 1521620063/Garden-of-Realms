#include "Art/RealmBayTrainVisual.h"

#include "Art/RealmBayLandmark.h"
#include "Commands/RealmPlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "UI/RealmUserSettings.h"

namespace RealmBayTrain
{
constexpr double TrackX = -10500.;
constexpr double TrackStart = -2000.;
constexpr double Section = 1000.;
constexpr int32 Sections = 14;
constexpr double TrackEnd = TrackStart + Sections * Section;
constexpr double RailTop = 22.;
constexpr double TrackHalfWidth = 154.;
constexpr int64 DepartureSteps = 240;
constexpr double Run = TrackEnd - 1.5 * Section;
}

ARealmBayTrainVisual::ARealmBayTrainVisual()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Departure")));
	Tags.Add(TEXT("BayTrain"));
}

bool ARealmBayTrainVisual::Install(UWorld* World)
{
	if (!World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	for (TActorIterator<ARealmBayTrainVisual> It(World); It; ++It)
	{
		return true;
	}
	// The cab moves along the train's local +X, toward the east levee.
	auto* Train = World->SpawnActor<ARealmBayTrainVisual>(FVector(RealmBayTrain::TrackX, 0., 0.), FRotator(0., 90., 0.));
	if (Train && !Train->Build())
	{
		Train->Destroy();
		return false;
	}
	return Train != nullptr;
}

bool ARealmBayTrainVisual::Build()
{
	using namespace RealmBayTrain;
	auto* Rails = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Environment/Bay/BayTrain/BAY_Train_Rails.BAY_Train_Rails"));
	Cab = RealmBayLandmark::AddPart(*this, TEXT("Train"), TEXT("Cab"), nullptr);
	if (!Rails || !Cab || !RealmBayLandmark::AddPart(*this, TEXT("Train"), TEXT("Coach"), Cab)
		|| !RealmBayLandmark::AddPart(*this, TEXT("Train"), TEXT("Tail"), Cab))
	{
		return false;
	}
	auto* Track = NewObject<UInstancedStaticMeshComponent>(this);
	Track->SetupAttachment(GetRootComponent());
	Track->SetStaticMesh(Rails);
	Track->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Track->SetGenerateOverlapEvents(false);
	Track->SetCanEverAffectNavigation(false);
	Track->ComponentTags.Add(TEXT("Rails"));
	for (int32 I = 0; I < Sections; ++I)
	{
		Track->AddInstance(FTransform(FVector(TrackStart + (I + .5) * Section, 0., 0.)));
	}
	Track->RegisterComponent();
	// Do not show a newly assembled train before receiving the local battle clock.
	Cab->SetVisibility(false, true);
	return Track->IsRegistered() && Track->GetInstanceCount() == Sections;
}

bool ARealmBayTrainVisual::NearTrack(const FVector& Point, double Margin)
{
	using namespace RealmBayTrain;
	return FMath::Abs(Point.X - TrackX) <= TrackHalfWidth + Margin
		&& Point.Y >= TrackStart - Margin && Point.Y <= TrackEnd + Margin;
}

double ARealmBayTrainVisual::TrackHeight(const FVector& Point)
{
	using namespace RealmBayTrain;
	// Smooth the track bed into the adjoining road over the width of a tyre.
	const double Edge = FMath::Max3(FMath::Abs(Point.X - TrackX) - TrackHalfWidth, TrackStart - Point.Y, Point.Y - TrackEnd);
	return RailTop * (1. - FMath::SmoothStep(0., 56., Edge));
}

void ARealmBayTrainVisual::Refresh(int64 Step, uint8 Seat)
{
	using namespace RealmBayTrain;
	const bool bDeparting = Step > 0 && Step < DepartureSteps;
	bool bShow = bDeparting && !URealmUserSettings::For(GetWorld()).bReduceMotion;
	if (bDeparting)
	{
		const double Y = Section + Run * Step / DepartureSteps;
		Cab->SetRelativeLocation({Y, 0., RailTop});
		// Fade over the last second past the levee. The stationary rail batch stays opaque.
		const float Fade = FMath::SmoothStep(float(DepartureSteps - 20), float(DepartureSteps), float(Step));
		if (Fade != LastFade)
		{
			Cab->SetCustomPrimitiveDataFloat(0, Fade);
			for (USceneComponent* Trailer : Cab->GetAttachChildren())
			{
				CastChecked<UStaticMeshComponent>(Trailer)->SetCustomPrimitiveDataFloat(0, Fade);
			}
			LastFade = Fade;
		}
		if (bShow)
		{
			// Never infer a hidden enemy from a gap in the train on the listen server.
			const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
			const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
			for (const auto& Pair : Fog->Contacts(Seat))
			{
				const auto& Contact = Pair.Value;
				const double X = Contact.Position.X - TrackX;
				const double Along = Contact.Position.Y - Y;
				// Include the roof projection toward +X in the orthographic view.
				if (!Contact.bRemembered && Contact.Owner != MAX_uint8 && Contact.Layer == 0
					&& X > -350. && X < 620. && Along > -2750. && Along < 750. && !Nav->IsAir(Pair.Key))
				{
					bShow = false;
					break;
				}
			}
		}
	}
	if (bShow != Cab->IsVisible())
	{
		Cab->SetVisibility(bShow, true);
	}
}

void ARealmBayTrainVisual::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Player || !Player->IsLocalController())
	{
		return;
	}
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const int64 Step = Player->HasAuthority() ? Nav->SimulationStep() : Player->BattleView().Step;
	Refresh(Step, Player->GetSeatId());
	if (Step >= RealmBayTrain::DepartureSteps)
	{
		SetActorTickEnabled(false);
	}
}
