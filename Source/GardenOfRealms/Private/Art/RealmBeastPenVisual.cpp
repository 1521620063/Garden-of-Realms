#include "Art/RealmBeastPenVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmBeastPenVisual::URealmBeastPenVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmBeastPenVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmBeastPenVisual>() || Assemble(Site, Color));
}

URealmBeastPenVisual* URealmBeastPenVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TArray<FString> Names = {TEXT("Base"), TEXT("FenceL"), TEXT("FenceR"), TEXT("Posts"), TEXT("Roof"),
		TEXT("Bar"), TEXT("Bells"), TEXT("Saddle"), TEXT("Brace"), TEXT("Inner"), TEXT("Outer")};
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/BeastPen/EMR_B07_%s.EMR_B07_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmBeastPenVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("Pen")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	Rig->FenceL = Piece(TEXT("FenceL"), {-442.,0.,28.});
	Rig->FenceR = Piece(TEXT("FenceR"), {442.,0.,28.});
	Rig->Posts = Piece(TEXT("Posts"), {280.,-98.,28.});
	Rig->Roof = Piece(TEXT("Roof"), {280.,-98.,430.});
	Rig->Bar = Piece(TEXT("Bar"), {137.,-96.,387.});
	Rig->Bells = Piece(TEXT("Bells"), {137.,-96.,387.});
	Rig->Saddle = Piece(TEXT("Saddle"), {-101.,-149.,28.});
	Rig->Brace = Piece(TEXT("Brace"), {-101.,-149.,221.});
	Rig->Brace->SetVisibility(false);
	Rig->Inner = Piece(TEXT("Inner"), {0.,120.,28.});
	Rig->Outer = Piece(TEXT("Outer"), {0.,350.,28.});
	return Rig;
}

void URealmBeastPenVisual::Pose(double Seconds, bool bOwner, bool bDamaged, const FRealmProductionJob* Job)
{
	Clock += Seconds;
	const double Age = !bOwner || Job ? 2. : Clock;
	const double Rail = FMath::SmoothStep(0.,.68,Age);
	const double Raise = FMath::SmoothStep(.68,1.62,Age);
	const double Cover = FMath::SmoothStep(1.62,1.96,Age);
	for (auto* Part : {FenceL.Get(), FenceR.Get(), Inner.Get(), Outer.Get()})
	{
		Part->SetRelativeScale3D({1.,1.,.01 + .99 * Rail});
	}
	FenceL->SetRelativeRotation(FRotator(bDamaged ? 9. : 0.,0.,0.));
	Posts->SetRelativeScale3D({1.,1.,.01 + .99 * Raise});
	Saddle->SetRelativeScale3D({1.,1.,.01 + .99 * Raise});
	Roof->SetVisibility(Age >= 1.62);
	Roof->SetRelativeScale3D({1.,1.,.01 + .99 * Cover});
	Bar->SetVisibility(Age >= 1.62);
	Bells->SetVisibility(Age >= 1.62);
	const double Swing = 2.1 * FMath::Sin(Clock * 1.46);
	Bar->SetRelativeRotation(FRotator(0.,0.,Swing));
	Bells->SetRelativeRotation(FRotator(9. * FMath::Sin(Clock * 2.3),0.,Swing));

	// Only paid steps move the saddle brace and open the gates, including on a blocked exit.
	const int32 Paid = Job ? Job->Steps : 0;
	const int32 Left = Job ? Job->Duration - Paid : 0;
	const bool bFitting = Paid > 0 && Left > 44;
	Brace->SetVisibility(bFitting);
	const double Stroke = .5 + .5 * FMath::Cos(double(Paid % 32) * UE_DOUBLE_PI / 16.);
	Brace->SetRelativeLocation({-101.,-149.,221. + 54. * Stroke});
	if (Job && Left <= 44)
	{
		InnerOpen = FMath::SmoothStep(0.,16.,44. - Left);
		OuterOpen = FMath::SmoothStep(0.,16.,24. - Left);
	}
	else
	{
		OuterOpen = FMath::Max(0.,OuterOpen - Seconds * 3.);
		InnerOpen = FMath::Max(0.,InnerOpen - Seconds * 3.);
	}
	// Slide into separate tracks behind the fixed rails.
	Inner->SetRelativeLocation({318. * InnerOpen,120. - 48. * FMath::Min(1.,InnerOpen * 8.),28.});
	Outer->SetRelativeLocation({-318. * OuterOpen,350. - 48. * FMath::Min(1.,OuterOpen * 8.),28.});
}

void URealmBeastPenVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Slip = FMath::SmoothStep(0.,.55,Fall);
	const double Drop = FMath::Clamp((Fall - .17) / .74,0.,1.);
	FenceL->SetRelativeRotation(FRotator(63. * Slip,0.,0.));
	FenceR->SetRelativeRotation(FRotator(-51. * Slip,0.,0.));
	Posts->SetRelativeScale3D({1.,1.,1. - .89 * Drop * Drop});
	Roof->SetRelativeLocationAndRotation({280. - 67. * Drop,-98.,430. - 358. * Drop * Drop},
		FRotator(-16. * Drop,0.,8. * Drop));
	Bar->SetRelativeLocationAndRotation({137.,-96.,387. - 333. * Drop * Drop},FRotator(0.,0.,4. * Slip));
	Bells->SetRelativeTransform(Bar->GetRelativeTransform());
	Inner->SetRelativeRotation(FRotator(0.,0.,76. * Slip));
	Outer->SetRelativeRotation(FRotator(0.,0.,64. * Slip));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.08,1.58,Fall)));
}

void URealmBeastPenVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
			InnerOpen = OuterOpen = 0.;
			Pose(0.,false,false,nullptr);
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

void URealmBeastPenVisual::Wreck()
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
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("slate"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Inner->SetRelativeLocation(Inner->GetRelativeLocation());
	Rig->Outer->SetRelativeLocation(Outer->GetRelativeLocation());
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("PenRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
