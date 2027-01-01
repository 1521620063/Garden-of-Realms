#include "Art/RealmAncientGroveVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"

URealmAncientGroveVisual::URealmAncientGroveVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmAncientGroveVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmAncientGroveVisual>() || Assemble(Site, Color));
}

URealmAncientGroveVisual* URealmAncientGroveVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Key : {TEXT("Base"), TEXT("RootL"), TEXT("RootR"), TEXT("TrunkL"), TEXT("TrunkR"),
		TEXT("CrownL"), TEXT("CrownR"), TEXT("CrackL"), TEXT("CrackR"), TEXT("Bridge"), TEXT("Motes")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/AncientGrove/EMR_B11_%s.EMR_B11_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (FName(Key) != TEXT("Base") && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Key)))
		{
			return nullptr;
		}
		Meshes.Add(Key, Mesh);
	}
	auto* Rig = NewObject<URealmAncientGroveVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	const auto* Ground = Meshes.FindChecked(TEXT("Base"));
	auto Piece = [&](const FString& Key, UStaticMeshComponent* Parent = nullptr)
	{
		const FName Name(*Key);
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent ? static_cast<USceneComponent*>(Parent) : Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		if (Name != TEXT("Base"))
		{
			const FVector Pivot = Ground->FindSocket(Name)->RelativeLocation;
			Part->SetRelativeLocation(Parent ? Pivot - Parent->GetRelativeLocation() : Pivot);
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(TEXT("Grove") + Key)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"));
	Rig->Base->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Bridge = Piece(TEXT("Bridge"));
	Rig->Motes = Piece(TEXT("Motes"));
	Rig->Motes->SetCastShadow(false);
	Rig->LightPivot = Rig->Motes->GetRelativeLocation();
	for (int32 I = 0; I < 2; ++I)
	{
		const FString Side = I == 0 ? TEXT("L") : TEXT("R");
		Rig->Roots.Add(Piece(TEXT("Root") + Side));
		Rig->Trunks.Add(Piece(TEXT("Trunk") + Side));
		Rig->Crowns.Add(Piece(TEXT("Crown") + Side));
		Rig->CrownPivot[I] = Rig->Crowns[I]->GetRelativeLocation();
		Rig->Cracks.Add(Piece(TEXT("Crack") + Side, Rig->Trunks[I]));
		Rig->Cracks[I]->SetVisibility(false);
	}
	Rig->ResetLane();
	return Rig;
}

void URealmAncientGroveVisual::ResetLane()
{
	Opening = Hold = 0.;
	Bridge->SetRelativeRotation(FRotator(0., 0., -64.));
	for (int32 I = 0; I < 2; ++I)
	{
		Crowns[I]->SetRelativeLocation(CrownPivot[I]);
	}
}

void URealmAncientGroveVisual::Pose(bool bDamaged)
{
	const double RootsUp = .04 + .96 * FMath::SmoothStep(0., .64, Age);
	const double Rise = .02 + .98 * FMath::SmoothStep(.72, 1.56, Age);
	const double Leaves = .03 + .97 * FMath::SmoothStep(1.34, 2., Age);
	const double Fold = FMath::SmoothStep(.12, 1.14, Fall);
	const double Spread = 108. * FMath::SmoothStep(0., 32., Opening);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I == 0 ? -1. : 1.;
		Roots[I]->SetRelativeScale3D({RootsUp, RootsUp, RootsUp});
		auto* Trunk = Trunks[I].Get();
		Trunk->SetRelativeScale3D({1., 1., Rise * (1. - .52 * Fold)});
		Trunk->SetRelativeRotation(FRotator(Side * 64. * Fold, 0., 0.));
		Cracks[I]->SetVisibility(bDamaged);
		// The crown follows the top of its arch while the bark stays attached to the trunk.
		const FVector Branch = CrownPivot[I] - Trunk->GetRelativeLocation() + FVector(Side * Spread, 0., 0.);
		Crowns[I]->SetRelativeLocationAndRotation(Trunk->GetRelativeTransform().TransformPosition(Branch), Trunk->GetRelativeRotation());
		Crowns[I]->SetRelativeScale3D(FVector(Leaves * (1. - .78 * Fold)));
	}
	const double Lower = FMath::Max(Fold, FMath::SmoothStep(40., 72., Opening));
	Bridge->SetRelativeRotation(FRotator(0., 0., -64. * (1. - Lower)));
	Bridge->SetVisibility(Age > .7);
	Motes->SetVisibility(Age >= 1.72 && Fall < 0.);
	Motes->SetRelativeLocationAndRotation(LightPivot + FVector(16. * FMath::Cos(Age * 1.7), 0., 28. * FMath::Sin(Age * 2.1)),
		FRotator(0., Age * 29., 0.));
}

void URealmAncientGroveVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		Pose(true);
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.22, 1.75, Fall)));
		return;
	}
	Refresh(Seconds, nullptr);
}

void URealmAncientGroveVisual::RestoreBuilt(const URealmProductionComponent& Production)
{
	Age = 2.;
	Refresh(0.f, &Production);
}

void URealmAncientGroveVisual::Refresh(float Seconds, const URealmProductionComponent* InitialProduction)
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		ResetLane();
		return;
	}
	const uint32 Id = Site->GetEntityId();
	const bool bOwner = Player->GetSeatId() == Site->GetOwnerSeat();
	bool bDamaged = Site->GetHealth() < Site->GetMaxHealth();
	const FRealmProductionJob* Job = nullptr;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = InitialProduction ? InitialProduction : Player->GetProduction();
		if (bOwner && Lines && !Lines->GetJobs(Id).IsEmpty())
		{
			Job = &Lines->GetJobs(Id)[0];
		}
	}
	else
	{
		const auto& Rows = Player->BattleView().Entities;
		const auto* Row = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			ResetLane();
			return;
		}
		bDamaged = Row->Health < Row->MaxHealth;
		if (bOwner && !Row->Jobs.IsEmpty())
		{
			Job = &Row->Jobs[0];
		}
	}
	Age = FMath::Max(Age + Seconds, !bOwner || Job ? 2. : 0.);
	// Only the owner's paid steps can open the lane. A paid but blocked job holds it open.
	if (!bOwner)
	{
		Opening = Hold = 0.;
	}
	else if (Job && Job->Duration - Job->Steps <= 80)
	{
		Opening = 80. - (Job->Duration - Job->Steps);
		Hold = Opening >= 72. ? .18 : 0.;
	}
	else if (Hold > 0.)
	{
		Hold -= Seconds;
	}
	else
	{
		Opening = FMath::Max(0., Opening - Seconds * 125.);
	}
	Pose(bDamaged);
}

void URealmAncientGroveVisual::Wreck()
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
	Rig->Age = Age;
	Rig->Opening = Opening;
	Rig->Fall = 0.;
	Rig->Pose(true);
	Shell->Tags.Add(TEXT("GroveRemnant"));
	Shell->SetLifeSpan(1.8f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
