#include "Art/RealmArcaneGateVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmArcaneGateVisual::URealmArcaneGateVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmArcaneGateVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmArcaneGateVisual>()
			|| Assemble(Site, Color, Site->GetDefinitionId() == TEXT("ARC_B10")));
}

URealmArcaneGateVisual* URealmArcaneGateVisual::Assemble(AActor* Owner, UMaterialInterface* Color, bool bBeacon)
{
	const FString Folder = bBeacon ? TEXT("SpatialBeacon") : TEXT("HighCollege");
	const FString Prefix = bBeacon ? TEXT("ARC_B10_") : TEXT("ARC_B11_");
	TArray<FString> Names = {TEXT("Base")};
	if (bBeacon)
	{
		Names.Append({TEXT("ArcL"), TEXT("ArcR"), TEXT("Lens")});
	}
	else
	{
		Names.Append({TEXT("Inner"), TEXT("Outer"), TEXT("GateL"), TEXT("GateR"),
			TEXT("Stone0"), TEXT("Stone1"), TEXT("Stone2"), TEXT("Stone3")});
	}
	TMap<FString, UStaticMesh*> Meshes;
	for (const FString& Name : Names)
	{
		const FString Key = Prefix + Name;
		const FString Path = TEXT("/Game/Civilizations/Arcane/") + Folder + TEXT("/") + Key + TEXT(".") + Key;
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmArcaneGateVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, USceneComponent* Parent, FVector Offset)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation(Offset);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(Folder + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), Rig, FVector::ZeroVector);
	if (bBeacon)
	{
		Rig->Tracks.Add(Piece(TEXT("ArcL"), Rig, {0.,0.,362.}));
		Rig->Tracks.Add(Piece(TEXT("ArcR"), Rig, {0.,0.,362.}));
		Rig->Lens = Piece(TEXT("Lens"), Rig->Tracks[1], {212.,48.,0.});
	}
	else
	{
		Rig->Courts.Add(Piece(TEXT("Inner"), Rig, {0.,0.,41.}));
		Rig->Courts.Add(Piece(TEXT("Outer"), Rig, {0.,0.,41.}));
		Rig->Gates.Add(Piece(TEXT("GateL"), Rig, {-80.,100.,42.}));
		Rig->Gates.Add(Piece(TEXT("GateR"), Rig, {80.,100.,42.}));
		for (int32 I = 0; I < 4; ++I)
		{
			Rig->Stones.Add(Piece(FString::Printf(TEXT("Stone%d"), I), Rig, {0.,0.,663.}));
		}
	}
	return Rig;
}

void URealmArcaneGateVisual::Survey(bool bDamaged)
{
	// Show the opening to the fixed battle camera. The college keeps its +Y lane.
	SetRelativeRotation(FRotator(0., 62., 0.));
	const double Sweep = FMath::Sin(Clock * 1.84);
	const double Twist = bDamaged ? 11. + 4. * FMath::Sin(Clock * 7.) : 0.;
	for (int32 I = 0; I < 2; ++I)
	{
		const double Sign = I ? 1. : -1.;
		const double Rise = FMath::SmoothStep(.26 * I, 1.12 + .26 * I, Clock);
		const double Fold = FMath::SmoothStep(.13 * I, 1.09 + .13 * I, Fall);
		const double Tilt = 84. * (1. - Rise) + 78. * Fold;
		const double Height = 162. + 200. * Rise * (1. - Fold);
		Tracks[I]->SetRelativeLocationAndRotation({Sign * (46. * (1. - Rise) - 45. * Fold),0.,Height},
			FRotator(Sign * (3. * Sweep + Twist * .37), Sign * (36. * (1. - Rise) + Twist),
				Sign * Tilt + 5. * Sweep));
		Tracks[I]->SetRelativeScale3D({1.,1.,1. - .36 * Fold});
	}
	// The sensor follows the rail's local circle even as the frame tilts.
	const double Arc = .88 * FMath::Sin(Clock * 1.29);
	Lens->SetRelativeLocationAndRotation({212. * FMath::Cos(Arc),48.,212. * FMath::Sin(Arc)},
		FRotator(FMath::RadiansToDegrees(Arc), -22. * FMath::Cos(Arc), -18. * FMath::Sin(Arc)));
}

bool URealmArcaneGateVisual::BeginMarch(const FVector& Exit, FVector& Start)
{
	if (Lens || bReleased || Fall >= 0. || Open < .98 || Hold > 0.
		|| !Base->GetSocketLocation(TEXT("Exit")).Equals(Exit, 1.))
	{
		return false;
	}
	// Present a compressed silhouette at the doorway until the shoulders clear the pillars.
	Start = Base->GetComponentTransform().TransformPosition({0.,172.,45.});
	Hold = 1.14;
	return true;
}

void URealmArcaneGateVisual::RaiseCourt(double Seconds, const FRealmProductionJob* Job, bool bDamaged)
{
	Hold = FMath::Max(0., Hold - Seconds);
	if (Fall < 0. && Hold <= 0.)
	{
		const double Remaining = Job ? Job->Duration - Job->Steps : 0.;
		Lift = Job ? FMath::SmoothStep(0., 48., 56. - Remaining) : FMath::Max(0., Lift - Seconds * 1.3);
		Open = Job ? FMath::SmoothStep(0., 26., 31. - Remaining) : FMath::Max(0., Open - Seconds * 1.6);
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const double Sign = I ? 1. : -1.;
		const double Rise = FMath::SmoothStep(.34 * I, .92 + .34 * I, Clock);
		const double Sink = FMath::SmoothStep(I ? .06 : .37, I ? .96 : 1.19, Fall);
		Courts[I]->SetRelativeScale3D({1.,1.,.04 + .96 * Rise * (1. - .91 * Sink)});
		Courts[I]->SetRelativeRotation(FRotator(0., Sign * (24. * (1. - Rise) + 16. * Sink),0.));
		Gates[I]->SetRelativeLocation({Sign * (80. + 165. * Open),100.,42.});
		const double DoorRise = FMath::SmoothStep(0., .92, Clock);
		Gates[I]->SetRelativeScale3D({1.,1.,.04 + .96 * DoorRise * (1. - .91 * Sink)});
	}
	const double Join = FMath::SmoothStep(.65, 1.82, Clock);
	const double Spin = Clock * 22.;
	for (int32 I = 0; I < Stones.Num(); ++I)
	{
		const double Angle = FMath::DegreesToRadians(Spin - 90. - I * 90.);
		const double Break = FMath::Clamp((Fall - .055 * I) / 1.03, 0., 1.);
		const double Radius = 164. * (1. - Join) + (bDamaged ? 31. : 0.) + 252. * Break;
		const double Height = 221. + 442. * Join + 132. * Lift + 8. * FMath::Sin(Clock * 2.2)
			+ 108. * Break - (586. + 132. * Lift) * Break * Break;
		Stones[I]->SetRelativeLocationAndRotation({Radius * FMath::Cos(Angle),Radius * FMath::Sin(Angle),Height},
			FRotator(Break * 112., Spin + Break * 76., Break * (I % 2 ? 88. : -88.)));
		Stones[I]->SetRelativeScale3D(FVector(.05 + .95 * Join));
	}
}

void URealmArcaneGateVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, TickType, Function);
	const FRealmProductionJob* Job = nullptr;
	bool bDamaged = true;
	if (Fall >= 0.)
	{
		Fall += Seconds;
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.25, 1.7, Fall)));
	}
	else
	{
		const auto* Site = Cast<ARealmBuilding>(GetOwner());
		const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
		if (!Site || !Player || Site->IsHidden() || bReleased)
		{
			return;
		}
		const uint32 Id = Site->GetEntityId();
		const bool bOwner = Site->GetOwnerSeat() == Player->GetSeatId();
		if (GetNetMode() == NM_Standalone)
		{
			bDamaged = Site->GetHealth() <= Site->GetMaxHealth() / 2;
			if (const auto* Lines = bOwner && !Lens ? Player->GetProduction() : nullptr)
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
			bDamaged = Row->Health <= Row->MaxHealth / 2;
			Job = bOwner && !Lens && !Row->Jobs.IsEmpty() ? &Row->Jobs[0] : nullptr;
		}
		Clock = FMath::Max(Clock + Seconds, bOwner ? 0. : 1.82);
	}
	if (Lens)
	{
		Survey(bDamaged);
	}
	else
	{
		RaiseCourt(Seconds, Job, bDamaged);
	}
}

void URealmArcaneGateVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Site || !Player || Site->IsHidden() || !Site->IsVisibleTo(Player->GetSeatId()))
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
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("indigo"))), Lens != nullptr);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Clock = Clock;
	Rig->Open = Open;
	Rig->Lift = Lift;
	Rig->Fall = 0.;
	Shell->Tags.Add(Lens ? TEXT("SpatialBeaconRemnant") : TEXT("HighCollegeRemnant"));
	Shell->SetLifeSpan(1.8f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
