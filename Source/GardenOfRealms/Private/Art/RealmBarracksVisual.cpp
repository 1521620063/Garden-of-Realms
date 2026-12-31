#include "Art/RealmBarracksVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"

URealmBarracksVisual::URealmBarracksVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmBarracksVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmBarracksVisual>() || Assemble(Site, Color, Site->GetDefinitionId() == TEXT("TAI_B03")));
}

URealmBarracksVisual* URealmBarracksVisual::Assemble(AActor* Owner, UMaterialInterface* Color, bool bYard)
{
	TMap<FName, UStaticMesh*> Meshes;
	const TArray<const TCHAR*> Parts = bYard
		? TArray<const TCHAR*>{TEXT("Base"), TEXT("Gallery"), TEXT("DoorL"), TEXT("DoorR"),
			TEXT("WingL"), TEXT("WingR"), TEXT("Dummy"), TEXT("Rack"), TEXT("Swords")}
		: TArray<const TCHAR*>{TEXT("Base"), TEXT("Roof"), TEXT("DoorL"), TEXT("DoorR"),
			TEXT("WallL"), TEXT("WallR"), TEXT("Target"), TEXT("Lamp")};
	for (const TCHAR* Name : Parts)
	{
		const auto Path = bYard
			? FString::Printf(TEXT("/Game/Civilizations/Taixu/DiscipleYard/TAI_B03_%s.TAI_B03_%s"), Name, Name)
			: FString::Printf(TEXT("/Game/Civilizations/Federation/Barracks/FED_B03_%s.FED_B03_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmBarracksVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name, FVector Pivot, USceneComponent* Parent = nullptr)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent ? Parent : Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation(Pivot);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(bYard ? TEXT("Yard") : TEXT("Barracks")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), FVector::ZeroVector);
	if (bYard)
	{
		Rig->Roof = Piece(TEXT("Gallery"), {0.,-192.,292.});
		Rig->Walls.Add(Piece(TEXT("WingL"), {-365.,0.,24.}));
		Rig->Walls.Add(Piece(TEXT("WingR"), {365.,0.,24.}));
		Rig->Doors.Add(Piece(TEXT("DoorL"), {-79.,-134.,24.}));
		Rig->Doors.Add(Piece(TEXT("DoorR"), {79.,-134.,24.}));
		Rig->Dummy = Piece(TEXT("Dummy"), {-221.,192.,48.});
		Rig->Rack = Piece(TEXT("Rack"), {229.,194.,24.});
		Rig->Target = Piece(TEXT("Swords"), {229.,194.,76.});
		Rig->March = NewObject<UStaticMeshComponent>(Owner);
		Rig->March->SetupAttachment(Rig);
		Rig->March->SetCanEverAffectNavigation(false);
		Rig->March->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rig->March->SetVisibility(false);
		Rig->March->ComponentTags.Add(TEXT("YardMarch"));
		Rig->March->RegisterComponent();
		return Rig;
	}
	Rig->Roof = Piece(TEXT("Roof"), {0.,-197.,292.});
	Rig->Target = Piece(TEXT("Target"), {265.,226.,173.});
	Rig->Walls.Add(Piece(TEXT("WallL"), {-342.,0.,24.}));
	Rig->Walls.Add(Piece(TEXT("WallR"), {342.,0.,24.}));
	Rig->Doors.Add(Piece(TEXT("DoorL"), {-79.,221.,24.}));
	Rig->Doors.Add(Piece(TEXT("DoorR"), {79.,221.,24.}));
	for (int32 I = 0; I < 4; ++I)
	{
		Rig->Lamps.Add(Piece(TEXT("Lamp"), {-114. + 76. * I,388.,54.}, Rig->Roof));
	}
	// Hidden enemy sites can skip their first tick. Start the drill in its idle pose.
	Rig->Target->SetRelativeLocation({265.,226.,93.});
	return Rig;
}

void URealmBarracksVisual::Drill(const FRealmProductionJob* Job, int32 Left)
{
	const double Rise = FMath::SmoothStep(.15,.75,Clock);
	Roof->SetRelativeScale3D({1.,1.,FMath::Max(.001, Rise)});
	Roof->SetRelativeLocation({0.,-192.,24. + 268. * Rise});
	Dummy->SetRelativeRotation(FRotator(4.5 * FMath::Sin(Clock * 2.8),0.,0.));
	const double Pulse = Job ? FMath::Square(FMath::Sin(Job->Steps * UE_DOUBLE_PI / 26.)) : 0.;
	Rack->SetRelativeRotation(FRotator(0.,0.,-6. * Pulse));
	Target->SetRelativeLocation({229.,194.,76. + 47. * Pulse});

	// Only the local queue drives the drill. Deployment, blocking and selection stay with production.
	if (!Job || Left > 18)
	{
		March->SetVisibility(false);
		return;
	}
	if (Trainee != Job->Definition)
	{
		Trainee = Job->Definition;
		const FString Key = Trainee.ToString() + TEXT("_Mesh");
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Civilizations/Taixu/%s.%s"), *Key, *Key));
		March->SetStaticMesh(Mesh);
		March->EmptyOverrideMaterials();
		if (Mesh && March->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			March->SetMaterialByName(TEXT("lamp"), Base->GetMaterial(Base->GetMaterialIndex(TEXT("lamp"))));
		}
	}
	const double T = FMath::SmoothStep(0.,18.,double(18 - Left));
	const double Stride = FMath::Sin(T * UE_DOUBLE_TWO_PI * 2.);
	March->SetVisibility(March->GetStaticMesh() != nullptr);
	March->SetRelativeLocationAndRotation({5. * Stride,-122. + 411. * T,24. + 8. * FMath::Abs(Stride)},
		FRotator(-4. * FMath::Abs(Stride),90.,3. * Stride));
	March->SetRelativeScale3D(FVector(.68 + .22 * T));
}

void URealmBarracksVisual::Animate(double Seconds, int32 Health, const FRealmProductionJob* Job)
{
	Clock += Seconds;
	const int32 Left = Job ? Job->Duration - Job->Steps : 100;
	const double Rise = FMath::SmoothStep(.4,1.28,Clock);
	const double Damage = Health < 400 ? 34. : Health < 800 ? 14. : 0.;
	if (!Dummy)
	{
		Roof->SetRelativeLocation({0.,-197.,48. + 244. * Rise});
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Fold = (Dummy ? 0. : (1. - FMath::SmoothStep(0.,.62,Clock)) * 85.) + Damage * (I ? .55 : 1.);
		if (Dummy)
		{
			const double Wing = FMath::SmoothStep(.25 + .18 * I,1. + .18 * I,Clock);
			Walls[I]->SetRelativeScale3D({1.,1.,FMath::Max(.001,Wing)});
			Doors[I]->SetRelativeScale3D({1.,1.,FMath::Max(.001,FMath::SmoothStep(.15,.75,Clock))});
		}
		Walls[I]->SetRelativeRotation(FRotator(Side * Fold,0.,0.));
		const int32 Start = 36 - I * 13;
		Open[I] = Left <= Start ? FMath::SmoothStep(0.,15.,double(Start - Left)) : FMath::Max(0.,Open[I] - Seconds * 2.);
		Doors[I]->SetRelativeLocation({Side * (79. + Open[I] * 152.),Dummy ? -134. : 221.,24.});
	}
	if (Dummy)
	{
		Drill(Job, Left);
		return;
	}
	const double Lift = Job ? FMath::Square(FMath::Sin(Job->Steps * UE_DOUBLE_PI / 35.)) : 0.;
	Target->SetRelativeLocation({265.,226.,93. + 143. * Lift});
	for (int32 I = 0; I < Lamps.Num(); ++I)
	{
		Lamps[I]->SetVisibility(Rise > .8 && (FMath::FloorToInt(Clock * 3.) % 4 == I || Left <= 10));
	}
}

void URealmBarracksVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		const double T = FMath::SmoothStep(0.,1.2,Fall);
		for (int32 I = 0; I < 2; ++I)
		{
			const double Side = I ? 1. : -1.;
			Walls[I]->SetRelativeRotation(FRotator(Side * T * 87.,0.,0.));
			Doors[I]->SetRelativeRotation(FRotator(0.,0.,T * 74.));
		}
		Roof->SetRelativeLocationAndRotation({0.,Dummy ? -192. : -197.,292. - T * 152.}, FRotator(0.,0.,T * 53.));
		if (Dummy)
		{
			Dummy->SetRelativeRotation(FRotator(0.,0.,T * 83.));
			Rack->SetRelativeRotation(FRotator(-52. * T,0.,0.));
			Target->SetRelativeLocationAndRotation({229. + 51. * T,194.,76. - 45. * T}, FRotator(-82. * T,0.,0.));
		}
		else
		{
			Target->SetRelativeLocation({265.,226.,93. - 118. * T});
		}
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.97,1.54,Fall)));
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const bool bOwner = Site->GetOwnerSeat() == Player->GetSeatId();
	const uint32 Id = Site->GetEntityId();
	int32 Health = Site->GetHealth();
	const FRealmProductionJob* Job = nullptr;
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
		const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			return;
		}
		Health = Row->Health;
		Job = bOwner && !Row->Jobs.IsEmpty() ? &Row->Jobs[0] : nullptr;
	}
	Animate(Seconds, Health, Job);
}

void URealmBarracksVisual::Wreck()
{
	auto* Site = Cast<ARealmBuilding>(GetOwner());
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
	auto* Dark = Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite")));
	auto* Rig = Assemble(Shell, Dark, Dummy != nullptr);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Fall = 0.;
	for (auto& Lamp : Rig->Lamps)
	{
		Lamp->SetVisibility(false);
	}
	Shell->Tags.Add(Dummy ? TEXT("YardRemnant") : TEXT("BarracksRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
