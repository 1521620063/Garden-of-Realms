#include "Art/RealmArcaneSkyVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"

namespace
{
constexpr double DeckHeights[] = {153.,269.,396.};
constexpr int32 ArcCount = 6;
}

URealmArcaneSkyVisual::URealmArcaneSkyVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmArcaneSkyVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmArcaneSkyVisual>()
			|| Assemble(Site, Color, Site->GetDefinitionId() == TEXT("ARC_B08")));
}

URealmArcaneSkyVisual* URealmArcaneSkyVisual::Assemble(AActor* Owner, UMaterialInterface* Color, bool bAltar)
{
	const FString Folder = bAltar ? TEXT("SkyAltar") : TEXT("StormSpire");
	const FString Prefix = bAltar ? TEXT("ARC_B08_") : TEXT("ARC_B09_");
	TArray<FString> Names = {TEXT("Base")};
	if (bAltar)
	{
		Names.Append({TEXT("Deck0"), TEXT("Deck1"), TEXT("Deck2"), TEXT("RimL"), TEXT("RimR"),
			TEXT("Flag0"), TEXT("Flag1"), TEXT("Flag2"), TEXT("Flag3")});
	}
	else
	{
		Names.Append({TEXT("Shaft"), TEXT("Fork"), TEXT("ArmL"), TEXT("ArmR"), TEXT("TipL"), TEXT("TipR"), TEXT("Arc")});
	}
	TMap<FString, UStaticMesh*> Meshes;
	for (const FString& Name : Names)
	{
		const FString Key = Prefix + Name;
		const FString Path = Name == TEXT("Arc") ? TEXT("/Game/Civilizations/Arcane/Healer/ARC_U09_Link.ARC_U09_Link")
			: TEXT("/Game/Civilizations/Arcane/") + Folder + TEXT("/") + Key + TEXT(".") + Key;
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmArcaneSkyVisual>(Owner);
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
	Rig->Dark = Rig->Base->GetMaterial(Rig->Base->GetMaterialIndex(TEXT("indigo")));
	if (bAltar)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			Rig->Decks.Add(Piece(FString::Printf(TEXT("Deck%d"), I), Rig, {0.,0.,DeckHeights[I]}));
		}
		Rig->Rims.Add(Piece(TEXT("RimL"), Rig->Decks[2], {-412.,0.,18.}));
		Rig->Rims.Add(Piece(TEXT("RimR"), Rig->Decks[2], {412.,0.,18.}));
		for (int32 I = 0; I < 4; ++I)
		{
			const double Side = I < 2 ? 1. : -1.;
			const double Front = I == 0 || I == 3 ? 1. : -1.;
			const FVector Offset(Side * 412. * (FMath::Cos(.86) - 1.), Front * 412. * FMath::Sin(.86), 141.);
			Rig->Flags.Add(Piece(FString::Printf(TEXT("Flag%d"), I), Rig->Rims[I < 2 ? 1 : 0], Offset));
		}
	}
	else
	{
		Rig->Shaft = Piece(TEXT("Shaft"), Rig, {0.,0.,139.});
		Rig->Fork = Piece(TEXT("Fork"), Rig, {0.,0.,533.});
		Rig->Charged = Rig->Base->GetStaticMesh()->GetMaterial(Rig->Base->GetMaterialIndex(TEXT("lamp")));
		for (const int32 Sign : {1,-1})
		{
			// Blender -Y becomes UE +Y. Each conductor inherits its arm's breakaway rotation.
			const FString Suffix = Sign > 0 ? TEXT("L") : TEXT("R");
			auto* Arm = Piece(TEXT("Arm") + Suffix, Rig->Fork, {0.,Sign*53.,0.});
			Rig->Arms.Add(Arm);
			Rig->Tips.Add(Piece(TEXT("Tip") + Suffix, Arm, {42.,Sign*80.,193.}));
		}
		for (int32 I = 0; I < ArcCount; ++I)
		{
			auto* Link = Piece(TEXT("Arc"), Rig, FVector::ZeroVector);
			Link->SetMaterial(0, Rig->Charged);
			Link->SetVisibility(false);
			Link->ComponentTags.Add(FName(*FString::Printf(TEXT("StormSegment%d"), I)));
			Rig->Arcs.Add(Link);
		}
	}
	return Rig;
}

bool URealmArcaneSkyVisual::BeginTakeoff(const FVector& Exit, FVector& Start)
{
	if (Decks.IsEmpty() || bReleased || Fall >= 0. || Open < .98
		|| !Base->GetSocketLocation(TEXT("AirExit")).Equals(Exit, 1.))
	{
		return false;
	}
	Start = Decks[2]->GetComponentTransform().TransformPosition({0.,0.,48.});
	Hold = 1.25;
	return true;
}

void URealmArcaneSkyVisual::FloatDecks(double Seconds, const FRealmProductionJob* Job, bool bDamaged)
{
	Hold = FMath::Max(0., Hold - Seconds);
	const int32 Left = Job ? Job->Duration - Job->Steps : 100;
	Open = Hold > 0. ? 1. : Left <= 52 ? FMath::SmoothStep(0., 30., 52. - Left)
		: FMath::Max(0., Open - Seconds * 1.8);
	const double Sway = Fall >= 0. ? 19. * (1. - FMath::SmoothStep(.45, 1.25, Fall)) : bDamaged ? 6. : 1.;
	for (int32 I = 0; I < 3; ++I)
	{
		const double Rise = FMath::SmoothStep(.28 * I, .94 + .28 * I, Clock);
		const double Settle = FMath::SmoothStep(.27 + I * .11, .99 + I * .11, Fall);
		const double Lift = Rise * (1. - Settle);
		const double Phase = 2.1 * Clock + I + FMath::Max(0., Fall) * 9.;
		const double Z = FMath::Lerp(122. + I * 37., DeckHeights[I] + 6. * FMath::Sin(Phase), Lift);
		Decks[I]->SetRelativeLocationAndRotation({(1. - Rise) * (I - 1.) * 137.,0.,Z},
			FRotator(Sway * FMath::Sin(Phase), (1. - Rise) * 53., Sway * FMath::Cos(Phase)));
		Decks[I]->SetRelativeScale3D({.53 + .47 * Rise,.53 + .47 * Rise,.43 + .57 * Lift});
	}
	for (int32 I = 0; I < 2; ++I)
	{
		Rims[I]->SetRelativeLocation({(I ? 1. : -1.) * (412. + 107. * Open),0.,18.});
	}
	for (int32 I = 0; I < 4; ++I)
	{
		Flags[I]->SetRelativeRotation(FRotator(0., 12. * FMath::Sin(Clock * 4.8 + I), 5. * FMath::Cos(Clock * 6. + I)));
	}
}

void URealmArcaneSkyVisual::Extinguish()
{
	for (auto& Arc : Arcs)
	{
		Arc->SetVisibility(false);
	}
	Follow = 0;
	SinceShot = 2.;
}

void URealmArcaneSkyVisual::Discharge(double Seconds, uint32 Shot, const TOptional<FVector>& Point, bool bDamaged)
{
	const bool bFalling = Fall >= 0.;
	const bool bFired = Shot && Shot != LastShot && Point.IsSet();
	LastShot = Shot;
	SinceShot = bFired ? 0. : SinceShot + Seconds;
	if (bFired)
	{
		Follow = Shot;
		Clock = FMath::Max(Clock, 1.6);
	}
	if (!Point || SinceShot > .95)
	{
		Follow = 0;
	}
	const double Rise = FMath::SmoothStep(0., .93, Clock);
	const double Drop = FMath::SmoothStep(.25, 1.14, Fall);
	const double Scale = (.04 + .96 * Rise) * (1. - .86 * Drop);
	Shaft->SetRelativeScale3D({1.,1.,Scale});
	if (!bFalling)
	{
		const FVector Axis = GetOwner()->GetActorLocation() + FVector(0.,0.,533.);
		const FRotator Aim = Follow ? (Point.GetValue() - Axis).Rotation() : FRotator::ZeroRotator;
		// The resting socket points up 78 degrees above the horizontal.
		const double Pitch = Follow ? Aim.Pitch - FMath::RadiansToDegrees(FMath::Atan2(287.,60.)) : 0.;
		Bearing = bFired ? Aim.Yaw : FMath::FixedTurn(Bearing, Aim.Yaw, 220. * Seconds);
		Elevation = bFired ? Pitch : FMath::FInterpConstantTo(Elevation, Pitch, Seconds, 145.);
	}
	Fork->SetRelativeLocationAndRotation({0.,0.,139. + 394. * Scale}, FRotator(Elevation, Bearing, 46. * Drop));
	const bool bFlash = Follow && SinceShot < .24;
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? -1. : 1.;
		const double Lock = FMath::SmoothStep(.72 + .24 * I, 1.28 + .24 * I, Clock);
		const double Break = FMath::SmoothStep(.11 * I, .97 + .11 * I, Fall);
		Arms[I]->SetRelativeLocationAndRotation({0.,Side * (53. + 157. * Break),-178. * Break},
			FRotator(Break * 44.,0.,Side * (Break * 86. + (bDamaged ? 9. : 0.))));
		Tips[I]->SetRelativeLocation({42.,Side * 80.,193. + 98. * (1. - Lock)});
		Tips[I]->SetRelativeScale3D(FVector(.01 + .99 * Lock));
		const bool bBright = bFlash || (FMath::Sin(Clock * 5.) * Side > 0.);
		auto* Material = bFalling || bDamaged ? Dark.Get() : bBright ? Charged.Get() : nullptr;
		const int32 Slot = Tips[I]->GetMaterialIndex(TEXT("crystal"));
		if (!Material)
		{
			Material = Tips[I]->GetStaticMesh()->GetMaterial(Slot);
		}
		if (Tips[I]->GetMaterial(Slot) != Material)
		{
			Tips[I]->SetMaterial(Slot, Material);
		}
	}
	const FVector Start = Fork->GetSocketLocation(TEXT("Muzzle"));
	FVector Previous = Start;
	for (int32 I = 0; I < Arcs.Num(); ++I)
	{
		auto* Arc = Arcs[I].Get();
		Arc->SetVisibility(bFlash);
		if (bFlash)
		{
			const double T = (I + 1.) / Arcs.Num();
			const double Bend = I + 1 == Arcs.Num() ? 0. : (I % 2 ? 1. : -1.) * (53. + 18. * FMath::Sin(Clock * 55. + I));
			const FVector Next = FMath::Lerp(Start, Point.GetValue(), T) + FVector(0.,0.,Bend);
			const FVector Delta = Next - Previous;
			Arc->SetWorldLocationAndRotation(Previous, Delta.Rotation());
			Arc->SetWorldScale3D({Delta.Size() / 100.,3.8,3.8});
			Previous = Next;
		}
	}
}

void URealmArcaneSkyVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, TickType, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		if (Fork)
		{
			Discharge(Seconds, 0, {}, true);
		}
		else
		{
			FloatDecks(Seconds, nullptr, true);
		}
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.24, 1.7, Fall)));
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || bReleased || Site->IsHidden())
	{
		Extinguish();
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	const uint32 Id = Site->GetEntityId();
	const FRealmProductionJob* Job = nullptr;
	bool bDamaged = Site->GetHealth() <= Site->GetMaxHealth() / 2;
	uint32 Shot = 0;
	TOptional<FVector> Point;
	if (GetNetMode() == NM_Standalone)
	{
		if (Fork)
		{
			const auto* Mode = GetWorld()->GetAuthGameMode();
			const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
			const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
			const auto* Event = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Item)
				{ return Item.Source == Id && Fog->CanObserve(Seat, Item.Target); }) : nullptr;
			Shot = Event ? Event->Target : 0;
			const uint32 Target = Shot ? Shot : Follow;
			if (Target && Fog->CanObserve(Seat, Target))
			{
				if (const auto* Unit = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
				{
					Point = Unit->GetActorLocation();
				}
			}
		}
		else if (const auto* Lines = bOwner ? Player->GetProduction() : nullptr)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
		}
	}
	else
	{
		const auto& Rows = Player->BattleView().Entities;
		const auto* Row = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id && !Item.bRemembered; });
		if (!Row)
		{
			Extinguish();
			return;
		}
		bDamaged = Row->Health <= Row->MaxHealth / 2;
		Job = bOwner && !Row->Jobs.IsEmpty() ? &Row->Jobs[0] : nullptr;
		Shot = Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0];
		const uint32 Target = Shot ? Shot : Follow;
		if (Target)
		{
			if (const auto* Unit = Rows.FindByPredicate([Target](const auto& Item)
				{ return Item.Id == Target && !Item.bRemembered; }))
			{
				Point = Unit->Location;
			}
		}
	}
	Clock = FMath::Max(Clock + Seconds, bOwner ? 0. : 1.6);
	if (Fork)
	{
		Discharge(Seconds, Shot, Point, bDamaged);
	}
	else
	{
		FloatDecks(Seconds, Job, bDamaged);
	}
}

void URealmArcaneSkyVisual::Wreck()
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
	auto* Rig = Assemble(Shell, Dark, !Fork);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Clock = Clock;
	Rig->Open = Open;
	Rig->Bearing = Bearing;
	Rig->Elevation = Elevation;
	Rig->Fall = 0.;
	Shell->Tags.Add(Fork ? TEXT("StormSpireRemnant") : TEXT("SkyAltarRemnant"));
	Shell->SetLifeSpan(1.8f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
