#include "FogOfWar/RealmFogOfWarSubsystem.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Commands/RealmOrderRouter.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Network/RealmSeatView.h"
#include "Navigation/RealmNavigationSubsystem.h"

namespace
{
constexpr double CellSize = 200.;
constexpr double NightfallSight = .7;

FIntVector Cell(FVector P, uint8 Layer)
{
	return {FMath::RoundToInt32(P.X / CellSize), FMath::RoundToInt32(P.Y / CellSize), Layer};
}

FRealmObserver ObserverFor(FName Definition, const FRealmUnitDefinition* Unit, FVector Position, uint8 Layer, bool bWindWatch)
{
	// Buildings have no sight column. Hubs and watchtowers override the 12 m default.
	const FString Id = Definition.ToString();
	const double Sight = Unit ? Unit->SightCm : Id.EndsWith(TEXT("_B01")) ? 3600. : Id.EndsWith(TEXT("_B10")) ? 2400. : 1200.;
	const double Detection = Id.EndsWith(TEXT("_U02")) ? 800. : Id.EndsWith(TEXT("_B10")) ? 1200. : 0.;
	const double Bonus = bWindWatch && Definition == TEXT("EMR_B09") ? 500. : 0.;
	return {Position, Sight + Bonus, Detection + Bonus, Layer};
}

void Explore(FRealmVision& View, const FRealmObserver& Source)
{
	const auto Origin = Cell(Source.Position, Source.Layer);
	const int32 Radius = FMath::CeilToInt(Source.Sight / CellSize);
	for (int32 X = Origin.X - Radius; X <= Origin.X + Radius; ++X)
	{
		for (int32 Y = Origin.Y - Radius; Y <= Origin.Y + Radius; ++Y)
		{
			const FVector Center(X * CellSize, Y * CellSize, 0.);
			if (FVector::DistSquared2D(Center, Source.Position) <= FMath::Square(Source.Sight))
			{
				View.History.Add(FIntVector(X, Y, Source.Layer));
			}
		}
	}
}
}

void URealmFogOfWarSubsystem::Configure(const URealmCatalogAsset* Data, uint8 SeatCount)
{
	Catalog = Data;
	Views.Reset();
	Concealed.Reset();
	CurrentStep = 0;
	if (Data && SeatCount >= 2 && SeatCount <= MaxRealmSeats && GetWorld()->GetNetMode() != NM_Client)
	{
		Views.SetNum(SeatCount);
	}
}

void URealmFogOfWarSubsystem::SetConcealed(uint32 Id, bool bHidden)
{
	if (bHidden)
	{
		Concealed.Add(Id);
	}
	else
	{
		Concealed.Remove(Id);
	}
}

bool URealmFogOfWarSubsystem::Covered(uint8 Seat, FVector Point, uint8 Layer, bool bDetection) const
{
	if (Views.IsValidIndex(Seat) && Layer <= 1)
	{
		for (const auto& Observer : Views[Seat].Observers)
		{
			const double Radius = bDetection ? Observer.Detection : Observer.Sight;
			if (Observer.Layer == Layer && Radius > 0. && FVector::DistSquared2D(Point, Observer.Position) <= Radius * Radius)
			{
				return true;
			}
		}
	}
	return false;
}

bool URealmFogOfWarSubsystem::Visible(uint8 Seat, FVector Point, uint8 Layer) const
{
	return Covered(Seat, Point, Layer, false);
}

bool URealmFogOfWarSubsystem::Explored(uint8 Seat, FVector Point, uint8 Layer) const
{
	return Views.IsValidIndex(Seat) && !Point.ContainsNaN() && (Views[Seat].History.Contains(Cell(Point, Layer))
		|| Visible(Seat, Point, Layer));
}

TOptional<FVector> URealmFogOfWarSubsystem::CuePosition(uint8 Seat, uint32 Id) const
{
	if (CanObserve(Seat, Id))
	{
		return Contacts(Seat).FindChecked(Id).Position;
	}
	return {};
}

bool URealmFogOfWarSubsystem::CanObserve(uint8 SeatId, uint32 EntityId) const
{
	const auto* Marker = Contacts(SeatId).Find(EntityId);
	return Marker && !Marker->bRemembered && GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(EntityId);
}

const TMap<uint32, FRealmContact>& URealmFogOfWarSubsystem::Contacts(uint8 Seat) const
{
	static const TMap<uint32, FRealmContact> Empty;
	return Views.IsValidIndex(Seat) ? Views[Seat].Markers : Empty;
}

void URealmFogOfWarSubsystem::RefreshCurrent()
{
	Refresh(CurrentStep, GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->RoadLayers());
}

void URealmFogOfWarSubsystem::Advance()
{
	if (Active())
	{
		Refresh(CurrentStep + 1, GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->RoadLayers());
	}
}

void URealmFogOfWarSubsystem::Refresh(int64 Step, const TMap<uint32, uint8>& Layers)
{
	if (!Active() || GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}
	CurrentStep = Step;
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto& Data = Catalog->GetCatalog();
	const auto* Router = GetWorld()->GetSubsystem<URealmOrderRouter>();
	const auto* Civ = Router->Civilization.Get();
	const auto* Lines = Router->Production.Get();
	TArray<ARealmEntity*> Entities;
	for (auto& View : Views)
	{
		View.Observers.Reset();
	}
	for (const auto& Pair : Registry->Entities)
	{
		auto* Entity = Registry->Find(Pair.Key);
		if (!Entity)
		{
			continue;
		}
		if (Civ && Civ->Cultivation.Retreating(Pair.Key))
		{
			for (int32 Seat = 0; Seat < Views.Num(); ++Seat)
			{
				Entity->SetVisibleTo(Seat, false);
			}
			Entity->SetActorHiddenInGame(true);
			continue;
		}
		Entities.Add(Entity);
		const uint8 Owner = Entity->GetOwnerSeat();
		if (!Views.IsValidIndex(Owner))
		{
			continue;
		}
		const auto Definition = Entity->GetDefinitionId();
		const auto* Unit = Data.GetUnits().Find(Definition);
		const auto* Building = Data.GetBuildings().Find(Definition);
		if (!Unit && !Building)
		{
			continue;
		}
		FRealmVision& View = Views[Owner];
		const bool bWindWatch = Definition == TEXT("EMR_B09") && Lines && Lines->HasTechnology(Owner, TEXT("EMR_T09"));
		auto Observer = ObserverFor(Definition, Unit, Entity->GetActorLocation(), Layers.FindRef(Pair.Key), bWindWatch);
		if (Civ && Unit)
		{
			Observer.Detection = FMath::Max(Observer.Detection, double(Civ->Abilities.DetectionRadius(Pair.Key)));
		}
		if (Civ && Civ->Abilities.InNightfall(Owner, Observer.Position, Observer.Layer))
		{
			Observer.Sight *= NightfallSight;
		}
		View.Observers.Add(Observer);
		Explore(View, Observer);
	}

	const auto* Instance = GetWorld()->GetGameInstance();
	const auto* Local = Instance ? Cast<ARealmPlayerController>(Instance->GetFirstLocalPlayerController()) : nullptr;
	for (int32 Seat = 0; Seat < Views.Num(); ++Seat)
	{
		auto& View = Views[Seat];
		// Age contacts using only the old snapshot. A hidden death or relocation cannot erase it.
		for (auto It = View.Markers.CreateIterator(); It; ++It)
		{
			auto& Old = It.Value();
			if (!Old.bBuilding || Old.bOwned || Visible(Seat, Old.Position, Old.Layer))
			{
				It.RemoveCurrent();
			}
			else
			{
				Old.bRemembered = true;
				Old.Owner = MAX_uint8;
			}
		}
		for (auto* Entity : Entities)
		{
			const uint32 Id = Entity->GetEntityId();
			const uint8 Layer = Layers.FindRef(Id);
			const FVector Position = Entity->GetActorLocation();
			const bool bOwned = Entity->GetOwnerSeat() == Seat;
			const bool bHidden = Concealed.Contains(Id) || (Civ && Civ->Abilities.ReconSteps(Id) && !Civ->Abilities.DetectionRadius(Id));
			const bool bObserved = bOwned || (Visible(Seat, Position, Layer)
				&& (!bHidden || Covered(Seat, Position, Layer, true)));
			Entity->SetVisibleTo(Seat, bObserved);
			if (bObserved)
			{
				View.Markers.Add(Id, FRealmContact{Position, Step, Layer, false, Entity->IsA<ARealmBuilding>(),
					bOwned, bHidden, Entity->GetOwnerSeat()});
				View.History.Add(Cell(Position, Layer));
			}
			if (Local && Local->IsLocalController() && Local->GetSeatId() == Seat)
			{
				Entity->SetActorHiddenInGame(!bObserved);
			}
		}
	}
}

void URealmFogOfWarSubsystem::ApplyView(const FRealmSeatView& View, const URealmCatalogAsset* Data)
{
	if (GetWorld()->GetNetMode() != NM_Client || !Data || View.Seat >= MaxRealmSeats)
	{
		return;
	}
	Catalog = Data;
	Views.SetNum(View.Seat + 1);
	auto& Local = Views[View.Seat];
	Local.Markers.Reset();
	Local.Observers.Reset();
	const bool bWindWatch = View.Technologies.Contains(TEXT("EMR_T09"));
	for (const auto& Item : View.Entities)
	{
		const bool bOwn = Item.Owner == View.Seat;
		const uint8 Owner = Item.bRemembered ? MAX_uint8 : Item.Owner;
		Local.Markers.Add(Item.Id, FRealmContact{Item.Location, Item.ObservedAt, Item.Layer, Item.bRemembered,
			Item.bBuilding, bOwn, Item.bConcealed, Owner});
		Local.History.Add(Cell(Item.Location, Item.Layer));
		if (bOwn && !Item.bRemembered && Item.Definition != TEXT("SoulLamp"))
		{
			const auto* Unit = Data->GetCatalog().GetUnits().Find(Item.Definition);
			auto Observer = ObserverFor(Item.Definition, Unit, Item.Location, Item.Layer, bWindWatch);
			Observer.Detection = FMath::Max(Observer.Detection, double(Item.ScanRadius));
			if (Item.bInNightfall)
			{
				Observer.Sight *= NightfallSight;
			}
			Local.Observers.Add(Observer);
			Explore(Local, Observer);
		}
	}
}
