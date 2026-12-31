#include "Art/RealmEagleNestVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmEagleNestVisual::URealmEagleNestVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmEagleNestVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmEagleNestVisual>() || Assemble(Site, Color));
}

URealmEagleNestVisual* URealmEagleNestVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TArray<FString> Names = {TEXT("Base"), TEXT("Trunk"), TEXT("ForkL"), TEXT("ForkR"),
		TEXT("Bowl"), TEXT("PlumeL"), TEXT("PlumeR"), TEXT("PerchL"), TEXT("PerchR")};
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/EagleNest/EMR_B08_%s.EMR_B08_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmEagleNestVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("Nest")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	Rig->Trunk = Piece(TEXT("Trunk"), {0.,-52.,25.});
	Rig->ForkL = Piece(TEXT("ForkL"), {0.,-52.,230.});
	Rig->ForkR = Piece(TEXT("ForkR"), {0.,-52.,230.});
	Rig->Bowl = Piece(TEXT("Bowl"), {0.,-52.,545.});
	Rig->PlumeL = Piece(TEXT("PlumeL"), {-283.,-52.,614.});
	Rig->PlumeR = Piece(TEXT("PlumeR"), {283.,-52.,614.});
	Rig->PerchL = Piece(TEXT("PerchL"), {-172.,204.,630.});
	Rig->PerchR = Piece(TEXT("PerchR"), {172.,204.,630.});
	// Carry the feather and hinge pivots with the bowl, leaving AirExit on the fixed base.
	for (auto* PieceOnRim : {Rig->PerchL.Get(), Rig->PerchR.Get(), Rig->PlumeL.Get(), Rig->PlumeR.Get()})
	{
		PieceOnRim->AttachToComponent(Rig->Bowl, FAttachmentTransformRules::KeepWorldTransform);
	}
	return Rig;
}

void URealmEagleNestVisual::Pose(double Seconds, bool bOwner, bool bDamaged, const FRealmProductionJob* Job)
{
	Clock += Seconds;
	const double Age = !bOwner || Job ? 2. : Clock;
	const double Grow = .01 + .99 * FMath::SmoothStep(0.,.66,Age);
	const double Rise = .01 + .99 * FMath::SmoothStep(.66,1.86,Age);
	Trunk->SetRelativeScale3D({1.,1.,Grow});
	for (auto* Fork : {ForkL.Get(), ForkR.Get()})
	{
		Fork->SetVisibility(Age > .66);
		Fork->SetRelativeScale3D({1.,1.,Rise});
	}
	Bowl->SetVisibility(Age > .84,true);
	Bowl->SetRelativeLocationAndRotation({0.,-52.,230. + 315. * Rise},FRotator(0.,0.,bDamaged ? 12. : 0.));
	PlumeL->SetRelativeRotation(FRotator(5. * FMath::Sin(Clock * 2.17),0.,0.));
	PlumeR->SetRelativeRotation(FRotator(-5. * FMath::Sin(Clock * 2.17 + .7),0.,0.));

	// The last three seconds of paid training unfold the perches. A blocked flight stays ready.
	if (Job)
	{
		const int32 Remaining = Job->Duration - Job->Steps;
		Opening = FMath::SmoothStep(0.,48.,60. - Remaining);
	}
	else
	{
		Opening = FMath::Max(0.,Opening - Seconds * 1.8);
	}
	PerchL->SetRelativeRotation(FRotator(0.,104. * Opening,0.));
	PerchR->SetRelativeRotation(FRotator(0.,-104. * Opening,0.));
}

void URealmEagleNestVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Break = FMath::SmoothStep(0.,.71,Fall);
	const double Tip = FMath::SmoothStep(.18,1.02,Fall);
	const double Drop = FMath::Clamp((Fall - .22) / .86,0.,1.);
	ForkL->SetRelativeRotation(FRotator(71. * Break,0.,0.));
	ForkR->SetRelativeRotation(FRotator(-56. * Break,0.,0.));
	Trunk->SetRelativeScale3D({1.,1.,1. - .68 * Tip});
	Bowl->SetRelativeLocationAndRotation({-105. * Tip,-52. + 93. * Tip,545. - 399. * Drop * Drop},
		FRotator(0.,16. * Tip,12. + 87. * Tip));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.12,1.68,Fall)));
}

void URealmEagleNestVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
			Opening = 0.;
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

void URealmEagleNestVisual::Wreck()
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
	Rig->PerchL->SetRelativeRotation(PerchL->GetRelativeRotation());
	Rig->PerchR->SetRelativeRotation(PerchR->GetRelativeRotation());
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("NestRemnant"));
	Shell->SetLifeSpan(1.77f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
