#include "Art/RealmFusionVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmFusionVisual::URealmFusionVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmFusionVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmFusionVisual>() || Assemble(Site, Color));
}

URealmFusionVisual* URealmFusionVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const TCHAR* Key : {TEXT("Base"), TEXT("Chamber"), TEXT("Lower"), TEXT("Upper"), TEXT("Arm")})
	{
		const auto Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Fusion/FED_B04_%s.FED_B04_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Key, Mesh);
	}
	auto* Rig = NewObject<URealmFusionVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("Fusion")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), 0.);
	Rig->Chamber = Piece(TEXT("Chamber"), 82.);
	Rig->Lower = Piece(TEXT("Lower"), 177.);
	Rig->Upper = Piece(TEXT("Upper"), 352.);
	Rig->Arm = Piece(TEXT("Arm"), 435.);
	return Rig;
}

void URealmFusionVisual::SetDamaged(bool bDamage)
{
	if (bDamaged != bDamage)
	{
		bDamaged = bDamage;
		auto* Dark = Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite")));
		for (auto* Ring : {Upper.Get(), Lower.Get()})
		{
			const int32 Slot = Ring->GetMaterialIndex(TEXT("ceramic"));
			Ring->SetMaterial(Slot, bDamage ? Dark : Ring->GetStaticMesh()->GetMaterial(Slot));
		}
	}
}

void URealmFusionVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (bFalling)
	{
		Clock += Seconds;
		const double Fold = FMath::SmoothStep(0.,1.1,Clock);
		Arm->SetRelativeLocation({0.,0.,435. - 185. * Fold});
		Upper->SetRelativeLocation({0.,0.,352. - 146. * Fold});
		Lower->SetRelativeLocation({0.,0.,177. - 46. * Fold});
		Chamber->SetRelativeScale3D({1.,1.,1. - .54 * Fold});
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.08,1.55,Clock)));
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
	uint32 Link = 0;
	int32 Health = Site->GetHealth();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		if (Lines && Lines->Civilization.IsValid())
		{
			Link = Lines->Civilization->Power.Links().FindRef(Id);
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
		Link = bOwner ? Row->PowerTarget : 0;
	}
	Clock += Seconds;
	const double Lift = FMath::SmoothStep(0.,.86,Clock);
	const double Lock = FMath::SmoothStep(.65,1.5,Clock);
	Chamber->SetRelativeScale3D({1.,1.,.08 + .92 * Lift});
	Arm->SetRelativeLocation({0.,0.,110. + 325. * Lift});
	Lower->SetRelativeLocationAndRotation({0.,0.,110. + 67. * Lock}, FRotator(0.,Clock * 15.,0.));
	Upper->SetRelativeLocationAndRotation({0.,0.,185. + 167. * Lock}, FRotator(0.,-Clock * 12.,0.));
	Upper->SetVisibility(Lift > .45);
	Arm->SetVisibility(Lift > .6);
	SetDamaged(Health < 700);
	const auto* Target = Link ? GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Link) : nullptr;
	const double Yaw = Target ? (Target->GetActorLocation() - Site->GetActorLocation()).Rotation().Yaw : 0.;
	Arm->SetRelativeRotation(FRotator(0., FMath::FixedTurn(Arm->GetRelativeRotation().Yaw, Yaw, 180. * Seconds), 0.));
}

void URealmFusionVisual::Wreck()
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
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->bFalling = true;
	Rig->SetDamaged(true);
	Rig->Upper->SetRelativeRotation(Upper->GetRelativeRotation());
	Rig->Lower->SetRelativeRotation(Lower->GetRelativeRotation());
	Rig->Arm->SetRelativeRotation(Arm->GetRelativeRotation());
	Shell->Tags.Add(TEXT("FusionRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
