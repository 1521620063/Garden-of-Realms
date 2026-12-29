#include "AI/RealmAIStrategyComponent.h"

#include "AI/RealmEconomyPlanner.h"
#include "AI/RealmFactionPlanner.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmHarvestComponent.h"
#include "Navigation/RealmNavigationSubsystem.h"

void URealmAIStrategyComponent::Configure(const FRealmSeat& Seat, FVector NearMine,
	URealmHarvestComponent* Harvest, URealmProductionComponent* Production)
{
	if (SeatId != MAX_uint8 || Seat.ControllerKind != ERealmControllerKind::AI || Seat.SeatId >= MaxRealmSeats
		|| !Harvest || !Production || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	SeatId = Seat.SeatId;
	Sequence = GetWorld()->GetSubsystem<URealmOrderRouter>()->LastConsumed(SeatId);
	LocalMine = NearMine;
	Economy = Harvest;
	Lines = Production;
	GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->AfterVision.AddUObject(this, &URealmAIStrategyComponent::Update);
}

void URealmAIStrategyComponent::Update(int64 Step)
{
	if (Step % 10 == 0 && Economy.IsValid() && Lines.IsValid())
	{
		Think(FRealmSeatView::Build(SeatId, *Economy.Get(), *Lines.Get()), Step);
	}
}

bool URealmAIStrategyComponent::Submit(FRealmOrder Order)
{
	Order.Sequence = ++Sequence;
	return GetWorld()->GetSubsystem<URealmOrderRouter>()->Submit(SeatId, Order) == ERealmOrderResult::Accepted;
}

void URealmAIStrategyComponent::Think(const FRealmSeatView& View, int64 Step)
{
	if (!View.Core || View.Seat != SeatId)
	{
		return;
	}
	const auto& Rules = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	if (const auto* Data = Rules.GetData())
	{
		if (const auto Ability = FRealmFactionPlanner::ChooseAbility(View, Data->GetCatalog()))
		{
			Submit(*Ability);
		}
	}
	if (const auto Scout = Scouting.Choose(View, Step))
	{
		Submit(*Scout);
	}
	for (const auto& Order : Tactics.Choose(View, Step))
	{
		Submit(Order);
	}
	if (Step % 20 != 0)
	{
		return;
	}
	for (auto& Order : FRealmEconomyPlanner::Choose(View, LocalMine, Step))
	{
		if (Order.Kind == ERealmOrderKind::Build)
		{
			const auto* Hub = View.Own(View.Type(TEXT("_B01")));
			for (FIntPoint Cell : FRealmEconomyPlanner::Sites(Hub->Location, Order.DefinitionId))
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
