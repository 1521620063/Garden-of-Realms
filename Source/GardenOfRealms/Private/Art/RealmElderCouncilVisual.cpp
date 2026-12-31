#include "Art/RealmElderCouncilVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmElderCouncilVisual::URealmElderCouncilVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmElderCouncilVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmElderCouncilVisual>() || Assemble(Site, Color));
}

URealmElderCouncilVisual* URealmElderCouncilVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Key : {TEXT("Base"), TEXT("Posts"), TEXT("Banners"), TEXT("Map"), TEXT("SeatsL"),
		TEXT("SeatsR"), TEXT("TableL"), TEXT("TableR"), TEXT("RollL"), TEXT("RollR")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/ElderCouncil/EMR_B06_%s.EMR_B06_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Key, Mesh);
	}
	auto* Rig = NewObject<URealmElderCouncilVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name, double Z)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation({0.,0.,Z});
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Elder")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), 0.);
	Rig->Posts = Piece(TEXT("Posts"), 32.);
	Rig->Banners = Piece(TEXT("Banners"), 321.);
	Rig->Map = Piece(TEXT("Map"), 148.);
	Rig->Seats.Add(Piece(TEXT("SeatsL"), 51.));
	Rig->Seats.Add(Piece(TEXT("SeatsR"), 51.));
	Rig->Seats[0]->SetRelativeLocation({138.,-187.,51.});
	Rig->Seats[1]->SetRelativeLocation({138.,187.,51.});
	Rig->Tables.Add(Piece(TEXT("TableL"), 32.));
	Rig->Tables.Add(Piece(TEXT("TableR"), 32.));
	Rig->Rolls.Add(Piece(TEXT("RollL"), 159.));
	Rig->Rolls.Add(Piece(TEXT("RollR"), 159.));
	Rig->SetChart(0.,148.);
	return Rig;
}

void URealmElderCouncilVisual::SetChart(double Open, double Height)
{
	const double Width = 18. + 160. * Open;
	Map->SetVisibility(Open > .001);
	Map->SetRelativeLocation({0.,0.,Height});
	Map->SetRelativeScale3D({1.,Width / 178.,1.});
	for (int32 Index = 0; Index < Rolls.Num(); ++Index)
	{
		const double Side = Index ? 1. : -1.;
		Rolls[Index]->SetRelativeLocationAndRotation({0.,Side * Width,Height + 11.},
			FRotator(0.,0.,Side * 720. * Open));
	}
}

void URealmElderCouncilVisual::Collapse()
{
	const double Tip = FMath::SmoothStep(.06,.83,Clock);
	const double Break = FMath::SmoothStep(.23,1.12,Clock);
	for (int32 Index = 0; Index < Tables.Num(); ++Index)
	{
		const double Side = Index ? 1. : -1.;
		Seats[Index]->SetRelativeRotation(FRotator(-44. * Tip,Side * 21. * Tip,0.));
		Tables[Index]->SetRelativeLocationAndRotation({-35. * Break,Side * 63. * Break,32. + 24. * Break},
			FRotator(0.,Side * 17. * Break,Side * 24. * Break));
		Rolls[Index]->SetRelativeLocationAndRotation({-126. * Tip,Side * (18. + 79. * Tip),159. - 107. * Tip},
			FRotator(0.,Side * 58. * Tip,Side * 342. * Tip));
	}
	Posts->SetRelativeScale3D({1.,1.,1. - .84 * Tip});
	Banners->SetRelativeLocationAndRotation({0.,0.,321. - 242. * Tip},FRotator(0.,0.,47. * Tip));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.12,1.63,Clock)));
}

void URealmElderCouncilVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (bFalling)
	{
		Clock += Seconds;
		Collapse();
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
	int32 Health = Site->GetHealth();
	int32 MaxHealth = Site->GetMaxHealth();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		if (Lines && !Lines->GetJobs(Id).IsEmpty())
		{
			Job = &Lines->GetJobs(Id)[0];
		}
	}
	else
	{
		// Both the listen server and guest draw only their local seat's research.
		const auto& Rows = Player->BattleView().Entities;
		const auto* Row = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			Extension = 0.;
			SetChart(0.,148.);
			return;
		}
		Health = Row->Health;
		MaxHealth = Row->MaxHealth;
		Job = bOwner && !Row->Jobs.IsEmpty() ? &Row->Jobs[0] : nullptr;
	}
	Clock += Seconds;
	const double Age = bOwner ? Clock : 2.;
	const double Arrange = FMath::SmoothStep(0.,.76,Age);
	const double Lift = FMath::SmoothStep(.5,1.43,Age);
	const double Raise = FMath::SmoothStep(.13,1.14,Age);
	for (int32 Index = 0; Index < Tables.Num(); ++Index)
	{
		const double Side = Index ? 1. : -1.;
		Seats[Index]->SetRelativeScale3D({1.,1.,.08 + .92 * Arrange});
		Seats[Index]->SetRelativeRotation(FRotator(Health < MaxHealth ? -9. : 0.,Side * 32. * (1. - Arrange),0.));
		Tables[Index]->SetRelativeScale3D({1.,1.,.04 + .96 * Lift});
	}
	Posts->SetRelativeScale3D({1.,1.,.05 + .95 * Raise});
	Banners->SetRelativeLocationAndRotation({0.,0.,32. + 289. * (.05 + .95 * Raise)},
		FRotator(0.,0.,3.8 * FMath::Sin(Clock * 2.73)));
	Banners->SetRelativeScale3D({1.,1.,.03 + .97 * Raise});

	// Paid simulation steps keep a paused chart at its current width.
	if (Job)
	{
		Extension = FMath::SmoothStep(0.,32.,double(Job->Steps));
	}
	else
	{
		Extension = bOwner ? FMath::Max(0.,Extension - Seconds * 1.4) : 0.;
	}
	SetChart(Extension,32. + 116. * (.04 + .96 * Lift));
}

void URealmElderCouncilVisual::Wreck()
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
	Shell->SetActorLocation(Site->GetActorLocation());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("slate"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->bFalling = true;
	Rig->Collapse();
	Shell->Tags.Add(TEXT("ElderRemnant"));
	Shell->SetLifeSpan(1.75f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
