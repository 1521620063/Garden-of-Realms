#include "AI/RealmAIStrategyComponent.h"
#include "Core/RealmCatalog.h"

#include "AI/RealmEconomyPlanner.h"
#include "AI/RealmFactionPlanner.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmHarvestComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Navigation/RealmTideSubsystem.h"

void URealmAIStrategyComponent::Configure(const FRealmSeat& Seat, FVector NearMine,
	URealmHarvestComponent* Harvest, URealmProductionComponent* Production, int32 MatchSeed)
{
	if (SeatId != MAX_uint8 || Seat.ControllerKind != ERealmControllerKind::AI || Seat.SeatId >= MaxRealmSeats
		|| !Harvest || !Production || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	SeatId = Seat.SeatId;
	// Derive opening choices once. The snapshot restores the patrol cursor and already stores the match seed.
	const auto* Bay = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	if (Bay && Bay->PublicStarts().IsValidIndex(Seat.SpawnIndex))
	{
		const int32 Count = Bay->PublicStarts().Num();
		if (Bay->IsOpenField() && Count > 2 && Count <= MaxRealmSeats)
		{
			SearchableStarts = ((1 << Count) - 1) & ~(1 << Seat.SpawnIndex);
		}
		FRandomStream Opening(MatchSeed);
		// OPEN swap trials must move the same opening with the player, not the land.
		const int32 OpeningIndex = Bay->IsOpenField() ? Seat.SeatId : Seat.SpawnIndex;
		for (int32 I = 0; I <= OpeningIndex; ++I)
		{
			Scouting.Waypoint = Opening.RandRange(0, FRealmScoutPlanner::WaypointCount - 1);
			bUseWestExit = Opening.RandRange(0, 1) == 0;
		}
	}
	const auto* Profiles = LoadObject<URealmDifficulties>(nullptr, TEXT("/Game/Data/AI/DA_RealmDifficulties.DA_RealmDifficulties"));
	Profile = (Profiles ? Profiles : GetDefault<URealmDifficulties>())->Profile(Seat.Difficulty);
	Profile.StrategySteps = FMath::Max(Profile.StrategySteps, 20);
	Profile.Fronts = FMath::Clamp(Profile.Fronts, 1, 3);
	Sequence = GetWorld()->GetSubsystem<URealmOrderRouter>()->LastConsumed(SeatId);
	// A takeover inherits the human queue. Single-player restore replaces Tactics with the saved AI state.
	Tactics.InheritedThrough = Sequence;
	LocalMine = NearMine;
	Economy = Harvest;
	Lines = Production;
	GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->AfterVision.AddUObject(this, &URealmAIStrategyComponent::Update);
}

void URealmAIStrategyComponent::Update(int64 Step)
{
	if (Step % 10 == 0 && Economy.IsValid() && Lines.IsValid())
	{
		const auto View = FRealmSeatView::Build(SeatId, *Economy.Get(), *Lines.Get());
		if (View.Core && SearchableStarts)
		{
			const auto Starts = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay()->PublicStarts();
			const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
			// A fixed core cannot be rebuilt. Only confirm absence on a fresh view of its exact centre.
			for (int32 I = 0; I < Starts.Num(); ++I)
			{
				const uint8 Bit = 1 << I;
				if ((SearchableStarts & Bit) && !(Tactics.ClearedStarts & Bit) && Fog->Visible(SeatId, Starts[I], 0)
					&& !View.Entities.ContainsByPredicate([Point = Starts[I]](const auto& Item)
					{
						return Item.bBuilding && FVector::DistSquared2D(Item.Location, Point) < 1.;
					}))
				{
					Tactics.ClearedStarts |= Bit;
				}
			}
		}
		Think(View, Step);
	}
}

bool URealmAIStrategyComponent::Submit(FRealmOrder Order)
{
	Order.Sequence = ++Sequence;
	if (GetWorld()->GetSubsystem<URealmOrderRouter>()->Submit(SeatId, Order) != ERealmOrderResult::Accepted)
	{
		++Rejected;
		return false;
	}
	return true;
}

void URealmAIStrategyComponent::Think(const FRealmSeatView& View, int64 Step)
{
	if (!View.Core || View.Seat != SeatId)
	{
		return;
	}
	const auto& Rules = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	const auto* Civ = Lines.IsValid() ? Lines->Civilization.Get() : nullptr;
	const auto* Bay = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	const auto* Home = View.Own(View.Type(TEXT("_B01")));
	const bool bOpenField = Bay && Bay->IsOpenField();
	const auto* Workshop = View.Civilization == TEXT("EMR") ? View.Own(TEXT("EMR_B03")) : nullptr;
	// The workshop is visible for one step before it can pack or train again.
	auto WorkshopPaused = [&]() { return Workshop && Civ && Civ->Workshops.Paused(Workshop->Id); };
	uint32 Busy = 0;
	if (const auto* Data = Rules.GetData())
	{
		if (auto Ability = FRealmFactionPlanner::ChooseAbility(View, Data->GetCatalog(), bOpenField))
		{
			const uint32 Source = Ability->UnitIds[0];
			if (Ability->DefinitionId == TEXT("EMR_A09") && !Ability->TargetEntityId)
			{
				// Search in base coordinates, then rotate the 4 x 3 workshop footprint back onto the grid.
				const bool bReverse = bOpenField && Home && Bay->MineSide(Home->Location) < 0;
				const FIntPoint Origin = FRealmPlacement::Snap(bReverse ? -Ability->Destination : Ability->Destination);
				for (const auto& Offset : {FIntPoint(0,3), FIntPoint(0,-3), FIntPoint(3,0), FIntPoint(-4,0)})
				{
					const FIntPoint Cell = bReverse ? FIntPoint(1, 0) - (Origin + Offset) : Origin + Offset;
					if (Civ && Civ->Workshops.CanDeploy(Source, Cell))
					{
						Ability->Destination = FRealmPlacement::Center(Cell);
						Submit(*Ability);
						break;
					}
				}
			}
			else if (Ability->DefinitionId != TEXT("EMR_A09") || !WorkshopPaused())
			{
				const bool bMoving = Ability->Kind == ERealmOrderKind::Move && View.Entities.ContainsByPredicate([&](const auto& Unit)
				{
					return Unit.Id == Source && Unit.OrderKind == ERealmOrderKind::Move && Unit.Goal.Equals(Ability->Destination, 50.);
				});
				// Both instant defenses preserve the queue and allow a response to a raid on this step.
				const bool bInstantArmor = Ability->DefinitionId == TEXT("ARC_A06") || Ability->DefinitionId == TEXT("NGT_A06");
				if ((bMoving || Submit(*Ability)) && !bInstantArmor)
				{
					Busy = Source;
				}
			}
		}
	}
	// The preview pairs each potential start with an expansion, without revealing stock.
	TOptional<FVector> Expansion;
	TOptional<FVector> RichMine;
	TArray<FVector, TInlineAllocator<MaxRealmSeats>> Approaches;
	if (Bay && Home)
	{
		const auto Starts = Bay->PublicStarts();
		const int32 Own = Starts.IndexOfByPredicate([Home](FVector Point)
		{
			return FVector::DistSquared2D(Point, Home->Location) < FMath::Square(100.);
		});
		if (Own != INDEX_NONE)
		{
			if (Bay->PublicExpansions().IsValidIndex(Own))
			{
				Expansion = Bay->PublicExpansions()[Own];
			}
			if (bOpenField && Bay->PublicRichMines().IsValidIndex(Own))
			{
				RichMine = Bay->PublicRichMines()[Own];
			}
			// Preserve the original time slots. A cleared slot points to the next candidate.
			for (int32 I = 1; I < Starts.Num(); ++I)
			{
				const int32 Index = (Own + I) % Starts.Num();
				if (Tactics.ClearedStarts & (1 << Index))
				{
					continue;
				}
				const FVector Point = Starts[Index];
				// Both protected exits are within spotting distance of the public site.
				const int32 Orientation = Bay->IsOpenField() ? Bay->MineSide(Point) : 1;
				const FVector Exit = Point + FVector((bUseWestExit ? -1050. : 1050.) * Orientation, 0., 0.);
				while (Approaches.Num() < I)
				{
					Approaches.Add(Exit);
				}
			}
			if (!Approaches.IsEmpty())
			{
				const FVector First = Approaches[0];
				while (Approaches.Num() < Starts.Num() - 1)
				{
					Approaches.Add(First);
				}
			}
		}
	}
	if (const auto Scout = Scouting.Choose(View, Step, Approaches, bOpenField ? Expansion : TOptional<FVector>()))
	{
		Submit(*Scout);
	}
	const auto Tide = GetWorld()->GetSubsystem<URealmTideSubsystem>()->Evaluate(Step);
	const auto* Catalog = Rules.GetData() ? &Rules.GetData()->GetCatalog() : nullptr;
	for (const auto& Order : Tactics.Choose(View, Step, Profile.Fronts, Tide.bOpen ? Tide.StepsLeft : 0, Catalog, Approaches, Bay))
	{
		if (!Order.UnitIds.Contains(Busy))
		{
			Submit(Order);
		}
	}
	if (Step % 20 != 0)
	{
		return;
	}
	if (!Catalog)
	{
		return;
	}
	// Packing can have started since the seat view was built. Reserve no funds or slots for that line.
	for (auto& Order : FRealmEconomyPlanner::Choose(View, LocalMine, Step, Profile, *Catalog, WorkshopPaused(), Expansion, RichMine))
	{
		if (Order.Kind == ERealmOrderKind::Build)
		{
			const auto* Hub = View.Own(View.Type(TEXT("_B01")));
			const int32 MineSide = Bay ? Bay->MineSide(Hub->Location) : 1;
			const auto* Building = Catalog->FindBuilding(Order.DefinitionId);
			const FIntPoint Grid = bOpenField && Building ? Building->Grid : FIntPoint::ZeroValue;
			for (FIntPoint Cell : FRealmEconomyPlanner::Sites(Hub->Location, Order.DefinitionId, MineSide, Grid))
			{
				if (Rules.Check(SeatId, Order.DefinitionId, Cell) == ERealmPlacementResult::Allowed)
				{
					Order.Destination = FRealmPlacement::Center(Cell);
					Submit(Order);
					break;
				}
			}
		}
		else
		{
			Submit(Order);
		}
	}
}
