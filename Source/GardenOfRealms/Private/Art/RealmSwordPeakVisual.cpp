#include "Art/RealmSwordPeakVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmSwordPeakVisual::URealmSwordPeakVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSwordPeakVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmSwordPeakVisual>() || Assemble(Site, Color));
}

URealmSwordPeakVisual* URealmSwordPeakVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TArray<FString> Names = {TEXT("Base"), TEXT("Lower"), TEXT("Upper"), TEXT("Jade"),
		TEXT("Threads"), TEXT("Deck"), TEXT("CloudL"), TEXT("CloudR"), TEXT("Span0"), TEXT("Span1"), TEXT("Span2")};
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/SwordPeak/TAI_B08_%s.TAI_B08_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmSwordPeakVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, FVector Pivot)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetRelativeLocation(Pivot);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Peak")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	// AirExit lives on the stationary base. Only the launch assembly follows the lift.
	Rig->Lower = Piece(TEXT("Lower"),{0.,-136.,60.});
	Rig->Upper = Piece(TEXT("Upper"),{0.,-136.,317.});
	Rig->Jade = Piece(TEXT("Jade"),{0.,-136.,542.});
	Rig->Threads = Piece(TEXT("Threads"),{0.,-136.,556.});
	Rig->Deck = Piece(TEXT("Deck"),{0.,-136.,694.});
	Rig->CloudL = Piece(TEXT("CloudL"),{0.,-63.,526.});
	Rig->CloudR = Piece(TEXT("CloudR"),{0.,-63.,526.});
	for (int32 I = 0; I < 3; ++I)
	{
		Rig->Spans.Add(Piece(FString::Printf(TEXT("Span%d"),I),{0.,46. + 145. * I,740.}));
	}
	return Rig;
}

void URealmSwordPeakVisual::Pose(double Seconds, bool bOwner, bool bDamaged, const FRealmProductionJob* Job)
{
	Clock += Seconds;
	const double Age = !bOwner || Job ? 3. : Clock;
	const double Foot = FMath::SmoothStep(0.,.45,Age);
	const double Crown = FMath::SmoothStep(.45,.92,Age);
	const double Cradle = FMath::SmoothStep(.92,1.24,Age);
	const double Bind = FMath::SmoothStep(1.24,1.57,Age);
	Lower->SetRelativeScale3D({1.,1.,FMath::Max(.01,Foot)});
	Upper->SetVisibility(Crown > 0.);
	Upper->SetRelativeScale3D({1.,1.,FMath::Max(.01,Crown)});
	Jade->SetVisibility(Cradle > 0.);
	Jade->SetRelativeScale3D(FVector(FMath::Max(.01,Cradle)));
	Threads->SetVisibility(Bind > 0.);
	Deck->SetVisibility(Bind > 0.);

	// Hold a fully paid launch while an aircraft occupies AirExit. A paused job keeps its paid progress.
	if (Job)
	{
		const double Remaining = Job->Duration - Job->Steps;
		Lift = FMath::SmoothStep(0.,44.,44. - Remaining);
	}
	else
	{
		Lift = FMath::Max(0.,Lift - 1.5 * Seconds);
	}
	const double Rise = 156. * Lift;
	Deck->SetRelativeLocation({0.,-136.,694. + Rise - 70. * (1. - Bind)});
	Deck->SetRelativeScale3D({1.,1.,FMath::Max(.01,Bind)});
	// Thread endpoints in the mesh are 39 and 156 cm above the pivot. Keep the lower ends on the jade.
	const double Stretch = FMath::Max(.01,(117. + Rise - 70. * (1. - Bind)) / 117.);
	Threads->SetRelativeLocation({0.,-136.,595. - 39. * Stretch});
	Threads->SetRelativeScale3D({1.,1.,Stretch});
	for (int32 I = 0; I < Spans.Num(); ++I)
	{
		const double Start = 1.57 + .26 * I;
		const double Extend = FMath::SmoothStep(Start,Start + .26,Age);
		Spans[I]->SetVisibility(Extend > 0.);
		Spans[I]->SetRelativeScale3D({1.,FMath::Max(.01,Extend),1.});
		Spans[I]->SetRelativeLocation({0.,46. + 145. * I,740. + Rise});
		Spans[I]->SetRelativeRotation(FRotator(0.,0.,bDamaged && I == 2 ? 13. : 0.));
	}

	// Rotate the gap towards the +Y flight lane before separating the two banks.
	Orbit = Lift > 0. ? FMath::FInterpConstantTo(Orbit,0.,Seconds,180.)
		: FMath::UnwindDegrees(Orbit + 17. * Seconds);
	const double Split = 35. * FMath::SmoothStep(.48,1.,Lift);
	const double Heading = Orbit;
	CloudL->SetVisibility(Bind > .5);
	CloudR->SetVisibility(Bind > .5);
	CloudL->SetRelativeRotation(FRotator(0.,Heading + Split,0.));
	CloudR->SetRelativeRotation(FRotator(0.,Heading - Split,0.));
}

void URealmSwordPeakVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Sink = FMath::SmoothStep(.26,1.32,Fall);
	const double Height = 694. + 156. * Lift;
	Deck->SetRelativeLocation({0.,-136.,FMath::Lerp(Height,78.,Sink)});
	Upper->SetRelativeLocation({0.,-136.,317. - 255. * Sink});
	Upper->SetRelativeScale3D({1.,1.,1. - .95 * Sink});
	Lower->SetRelativeScale3D({1.,1.,1. - .95 * Sink});
	Jade->SetRelativeLocation({0.,-136.,542. - 480. * Sink});
	Threads->SetVisibility(false);
	for (int32 I = 0; I < Spans.Num(); ++I)
	{
		const double Time = FMath::Max(0.,Fall - (2 - I) * .12);
		const double Side = I == 1 ? -1. : 1.;
		const double Drop = FMath::Min(Height - 24.,490. * Time * Time);
		Spans[I]->SetRelativeLocation({Side * 86. * Time,46. + 145. * I + 46. * Time,Height + 46. - Drop});
		Spans[I]->SetRelativeRotation(FRotator(74. * Time,Side * 28. * Time,Side * 104. * Time));
	}
	for (auto* Cloud : {CloudL.Get(), CloudR.Get()})
	{
		Cloud->SetRelativeLocation({0.,-63.,526. - 320. * Sink});
		Cloud->SetRelativeScale3D({1.,1.,FMath::Max(.01,1. - Sink)});
		Cloud->SetVisibility(Sink < .96);
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.32,1.88,Fall)));
}

void URealmSwordPeakVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds,Tick,Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	const uint32 Id = Site->GetEntityId();
	const FRealmProductionJob* Job = nullptr;
	bool bDamaged = Site->GetHealth() < Site->GetMaxHealth();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		if (Lines)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
		}
	}
	else
	{
		const auto& Rows = Player->BattleView().Entities;
		const auto* Row = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			return;
		}
		bDamaged = Row->Health < Row->MaxHealth;
		if (bOwner && !Row->Jobs.IsEmpty())
		{
			Job = &Row->Jobs[0];
		}
	}
	Pose(Seconds,bOwner,bDamaged,Job);
}

void URealmSwordPeakVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Site || Site->IsHidden() || !Player || !Site->IsVisibleTo(Player->GetSeatId()))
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
	Shell->SetActorTransform(Site->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Lift = Lift;
	Rig->Deck->SetRelativeScale3D(Deck->GetRelativeScale3D());
	for (int32 I = 0; I < Spans.Num(); ++I)
	{
		Rig->Spans[I]->SetRelativeTransform(Spans[I]->GetRelativeTransform());
	}
	Rig->CloudL->SetRelativeRotation(CloudL->GetRelativeRotation());
	Rig->CloudR->SetRelativeRotation(CloudR->GetRelativeRotation());
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("PeakRemnant"));
	Shell->SetLifeSpan(1.95f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
