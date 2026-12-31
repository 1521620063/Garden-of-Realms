#include "Art/RealmArcaneTowerVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"

namespace
{
constexpr double RingHeights[] = {213.,422.,631.};
constexpr double ShakeDuration = .54;
const FVector PrismCenters[] = {{15.,-39.,162.},{-172. / 3.,0.,162.},{15.,39.,162.}};
}

URealmArcaneTowerVisual::URealmArcaneTowerVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmArcaneTowerVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmArcaneTowerVisual>()
			|| Assemble(Site, Color, Site->GetDefinitionId() == TEXT("ARC_B04"), false));
}

URealmArcaneTowerVisual* URealmArcaneTowerVisual::Assemble(AActor* Owner, UMaterialInterface* Color, bool bStore, bool bRemnant)
{
	const FString Folder = bStore ? TEXT("Reservoir") : TEXT("Prism");
	const FString Prefix = bStore ? TEXT("ARC_B04_") : TEXT("ARC_B05_");
	TArray<FString> Parts = {TEXT("Base")};
	if (bStore)
	{
		Parts.Append({TEXT("Dial"), TEXT("Drop"), TEXT("Bolt"), TEXT("Frost"), TEXT("Gauge")});
	}
	else
	{
		Parts.Append({TEXT("Turntable"), TEXT("Lens"), TEXT("Beam")});
	}
	for (int32 I = 0; I < 3; ++I)
	{
		Parts.Add(FString(bStore ? TEXT("Ring") : TEXT("Facet")) + FString::FromInt(I));
		if (bStore)
		{
			Parts.Add(TEXT("Mirror") + FString::FromInt(I));
		}
	}
	TMap<FString, UStaticMesh*> Meshes;
	for (const auto& Part : Parts)
	{
		const FString Key = Prefix + Part;
		const FString Path = Part == TEXT("Beam") ? TEXT("/Game/Civilizations/Arcane/Healer/ARC_U09_Link.ARC_U09_Link")
			: TEXT("/Game/Civilizations/Arcane/") + Folder + TEXT("/") + Key + TEXT(".") + Key;
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Meshes.Add(Part, Asset);
	}
	auto* Rig = NewObject<URealmArcaneTowerVisual>(Owner);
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
	if (bStore)
	{
		Rig->Dial = Piece(TEXT("Dial"), Rig, {0.,0.,422.});
		const TCHAR* Glyphs[] = {TEXT("Drop"),TEXT("Bolt"),TEXT("Frost")};
		for (int32 I = 0; I < 3; ++I)
		{
			const FString Index = FString::FromInt(I);
			Rig->Rings.Add(Piece(TEXT("Ring") + Index, Rig, {0.,0.,RingHeights[I]}));
			// Blender -Y becomes UE +Y. Mirrors are pre-rotated, signs use local axes.
			const FRotator Face(0., -120. * I, -FMath::RadiansToDegrees(.78));
			const FVector Center = FRotator(0., -120. * I, 0.).RotateVector({0.,164.,779.});
			auto* Mirror = Piece(TEXT("Mirror") + Index, Rig, Center);
			Rig->Mirrors.Add(Mirror);
			Rig->Emblems.Add(Meshes.FindChecked(Glyphs[I]));
			auto* Sign = Piece(Glyphs[I], Mirror, Face.RotateVector({0.,22.,0.}));
			Sign->SetRelativeRotation(Face);
			Sign->ComponentTags.Add(FName(*(TEXT("ReservoirSymbol") + Index)));
			Rig->Signs.Add(Sign);
		}
		if (!bRemnant)
		{
			for (int32 I = 0; I < 30; ++I)
			{
				const FRotator Rotation(0.,12. * I,0.);
				auto* Gauge = Piece(TEXT("Gauge"), Rig->Dial, Rotation.RotateVector({192.,0.,0.}));
				Gauge->SetRelativeRotation(Rotation);
				Gauge->SetVisibility(false);
				Rig->Gauges.Add(Gauge);
			}
		}
	}
	else
	{
		Rig->Table = Piece(TEXT("Turntable"), Rig, {0.,0.,128.});
		Rig->Lens = Piece(TEXT("Lens"), Rig->Table, {0.,0.,162.});
		for (int32 I = 0; I < 3; ++I)
		{
			Rig->Facets.Add(Piece(TEXT("Facet") + FString::FromInt(I), Rig->Table, PrismCenters[I]));
		}
		Rig->Beam = Piece(TEXT("Beam"), Rig, FVector::ZeroVector);
		Rig->Beam->SetVisibility(false);
	}
	return Rig;
}

void URealmArcaneTowerVisual::AnimateStore(FName Element, int32 Charge, int32 Capacity)
{
	const int32 Face = Element == TEXT("ARC_A03") ? 0 : Element == TEXT("ARC_A05") ? 1
		: Element == TEXT("ARC_A04") ? 2 : INDEX_NONE;
	const double Jolt = 19. * Shake * FMath::Cos((ShakeDuration - Shake) * 39.);
	const double Crown = FMath::SmoothStep(.8,1.55,Clock);
	for (int32 I = 0; I < 3; ++I)
	{
		const double Rise = FMath::SmoothStep(.26 * I,.64 + .26 * I,Clock);
		Rings[I]->SetRelativeLocationAndRotation({0.,0.,120. + (RingHeights[I] - 120.) * Rise},
			FRotator(0., (1. - Rise) * 52., 0.));
		Mirrors[I]->SetRelativeScale3D(FVector(.01 + .99 * Crown));
		Mirrors[I]->SetRelativeRotation(FRotator(Jolt * (I - 1.),0.,Jolt + 30. * (1. - Crown)));
		auto* Selected = Emblems[Face == INDEX_NONE ? I : Face].Get();
		if (Signs[I]->GetStaticMesh() != Selected)
		{
			Signs[I]->SetStaticMesh(Selected);
		}
	}
	Dial->SetRelativeLocationAndRotation({0.,0.,Rings[1]->GetRelativeLocation().Z},FRotator(0.,Clock * 12.,0.));
	// Energy belongs to the seat. Each dial represents the same fraction of its total capacity.
	const int32 Next = Capacity > 0 ? FMath::Clamp(Charge * Gauges.Num() / Capacity,0,Gauges.Num()) : 0;
	for (int32 I = FMath::Min(Lit,Next); I < FMath::Max(Lit,Next); ++I)
	{
		Gauges[I]->SetVisibility(I < Next);
	}
	Lit = Next;
}

void URealmArcaneTowerVisual::AnimatePrism(double Seconds, uint32 Shot, const TOptional<FVector>& Point)
{
	const FVector Origin = GetOwner()->GetActorLocation();
	if (!Point || FVector::DistSquared2D(Origin,Point.GetValue()) > FMath::Square(1700.))
	{
		Shot = 0;
		Follow = 0;
	}
	const bool bFire = Shot && Shot != PreviousShot;
	PreviousShot = Shot;
	SinceShot = bFire ? 0. : SinceShot + Seconds;
	if (bFire)
	{
		Follow = Shot;
		Clock = FMath::Max(Clock,1.);
	}
	if (SinceShot > 1.15)
	{
		Follow = 0;
	}
	const double Rise = FMath::SmoothStep(0.,1.,Clock);
	const double Aim = Follow ? (Point.GetValue() - Origin).Rotation().Yaw : 62. * FMath::Sin(Clock * 1.32);
	const double Yaw = bFire ? Aim : FMath::FixedTurn(Table->GetRelativeRotation().Yaw,Aim,245. * Seconds);
	Table->SetRelativeRotation(FRotator(0.,Yaw,0.));
	Table->SetRelativeScale3D({1.,1.,.06 + .94 * Rise});
	Lens->SetRelativeRotation(FRotator(0.,24. * Shake * FMath::Cos((ShakeDuration - Shake) * 38.),0.));
	Lens->SetRelativeLocation({-17. * (1. - FMath::SmoothStep(.04,.27,SinceShot)),0.,162.});
	const bool bLit = Follow && SinceShot < .23;
	Beam->SetVisibility(bLit);
	if (bLit)
	{
		const FVector Start = Lens->GetSocketLocation(TEXT("Muzzle"));
		const FVector Ray = Point.GetValue() + FVector(0.,0.,95.) - Start;
		const double Width = 3.6 * (1. - FMath::SmoothStep(.08,.23,SinceShot));
		Beam->SetWorldLocationAndRotation(Start, Ray.Rotation());
		Beam->SetWorldScale3D({Ray.Size() / 100.,Width,Width});
	}
}

void URealmArcaneTowerVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, TickType, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		Collapse();
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	auto StopTracking = [this]()
	{
		if (Beam)
		{
			Beam->SetVisibility(false);
			Follow = 0;
			// Keep the last target until the current short-lived shot leaves the view.
			SinceShot = 2.;
		}
	};
	if (bReleased || !Site || !Player || Site->IsHidden())
	{
		StopTracking();
		return;
	}
	const uint32 Id = Site->GetEntityId();
	const uint8 Seat = Player->GetSeatId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	int32 Health = Site->GetHealth();
	FName Element;
	int32 Charge = 0;
	int32 Capacity = 0;
	uint32 Shot = 0;
	TOptional<FVector> Point;
	if (GetNetMode() == NM_Standalone)
	{
		if (Dial)
		{
			const auto* Lines = Player->GetProduction();
			if (Lines && Lines->Civilization.IsValid())
			{
				const auto& Field = Lines->Civilization->Elements;
				Element = Field.LastElement(Site->GetOwnerSeat());
				if (bOwner)
				{
					Charge = Field.Energy(Seat);
					Capacity = Field.Capacity(Seat);
				}
			}
		}
		else
		{
			const auto* Mode = GetWorld()->GetAuthGameMode();
			const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
			const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
			const auto* Event = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Item)
			{
				return Item.Source == Id && Fog->CanObserve(Seat,Item.Target);
			}) : nullptr;
			Shot = Event ? Event->Target : 0;
			const uint32 Target = Shot ? Shot : Follow;
			if (Target && Fog->CanObserve(Seat,Target))
			{
				if (const auto* Unit = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
				{
					Point = Unit->GetActorLocation();
				}
			}
		}
	}
	else
	{
		const auto& View = Player->BattleView();
		const auto* Row = View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id && !Item.bRemembered; });
		if (!Row)
		{
			StopTracking();
			return;
		}
		Health = Row->Health;
		Element = Row->TowerElement;
		if (bOwner)
		{
			Charge = View.Elements;
			Capacity = View.ElementCapacity;
		}
		Shot = Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0];
		const uint32 Target = Shot ? Shot : Follow;
		if (Target)
		{
			if (const auto* Unit = View.Entities.FindByPredicate([Target](const auto& Item)
				{ return Item.Id == Target && !Item.bRemembered; }))
			{
				Point = Unit->Location;
			}
		}
	}
	Clock = FMath::Max(Clock + Seconds, bOwner ? 0. : 1.55);
	Shake = Health < LastHealth ? ShakeDuration : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	if (Dial)
	{
		AnimateStore(Element, Charge, Capacity);
	}
	else
	{
		AnimatePrism(Seconds,Shot,Point);
	}
}

void URealmArcaneTowerVisual::Collapse()
{
	if (Dial)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const double T = FMath::SmoothStep(.18 * (2 - I),.98 + .18 * (2 - I),Fall);
			Rings[I]->SetRelativeLocationAndRotation({0.,0.,FMath::Lerp(RingHeights[I],74. + I * 47.,T)},
				FRotator(0.,45. * T,12. * (I - 1) * T));
			const double Drop = FMath::SmoothStep(.09 * I,.86 + .09 * I,Fall);
			Mirrors[I]->SetRelativeLocationAndRotation(FRotator(0.,-120. * I,0.).RotateVector({0.,164. + 93. * Drop,779. - 679. * Drop}),
				FRotator(47. * Drop,0.,73. * Drop));
		}
		Dial->SetRelativeLocation(Rings[1]->GetRelativeLocation());
		Base->SetRelativeScale3D({1.,1.,1. - .78 * FMath::SmoothStep(.18,1.16,Fall)});
	}
	else
	{
		const double T = FMath::SmoothStep(0.,1.07,Fall);
		Lens->SetRelativeLocationAndRotation({75. * T,0.,162. - 205. * T}, FRotator(-64. * T,34. * T,0.));
		for (int32 I = 0; I < 3; ++I)
		{
			const auto& Pivot = PrismCenters[I];
			Facets[I]->SetRelativeLocationAndRotation(Pivot + Pivot.GetSafeNormal2D() * (151. * T)
				+ FVector(0.,0.,113. * T - 297. * T * T),FRotator(T * (I + 1.) * 32.,0.,T * (I - 1.) * 71.));
		}
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.12,1.63,Fall)));
}

void URealmArcaneTowerVisual::Wreck()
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
	auto* Rig = Assemble(Shell,Base->GetMaterial(Base->GetMaterialIndex(TEXT("indigo"))),Dial != nullptr,true);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	if (Table)
	{
		Rig->Table->SetRelativeRotation(Table->GetRelativeRotation());
	}
	for (int32 I = 0; I < Signs.Num(); ++I)
	{
		Rig->Signs[I]->SetStaticMesh(Signs[I]->GetStaticMesh());
	}
	Rig->Fall = 0.;
	Shell->Tags.Add(Dial ? TEXT("ReservoirRemnant") : TEXT("PrismRemnant"));
	Shell->SetLifeSpan(1.75f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
