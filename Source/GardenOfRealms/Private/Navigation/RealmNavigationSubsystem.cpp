#include "Navigation/RealmNavigationSubsystem.h"

#include "Buildings/RealmPlacement.h"
#include "Civilizations/RealmCivilizationComponent.h"

#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmEntity.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmFormation.h"
#include "Navigation/RealmTideSubsystem.h"

namespace
{
constexpr double StepSeconds = .05;
constexpr double Bank = 2800.;
constexpr double Gap = 270.;
constexpr double ExitLaneOffset = 210.;

// L_NavTest uses Y along the river crossing. The old road bends under the raised deck.
FVector RoadPoint(double Y, uint8 Layer, int32 Direction)
{
	const double Offset = Layer == 1 ? -920. * FMath::Clamp((FMath::Abs(Y) - 500.) / 900., 0., 1.) : 0.;
	const double Height = Layer == 1 ? 0. : 800. * FMath::Clamp((Bank - FMath::Abs(Y)) / 1400., 0., 1.);
	return FVector(Offset + Direction * 180., Y, Height);
}
}

void URealmNavigationSubsystem::Configure(const URealmCatalogAsset* Data, bool bUseBridge)
{
	Catalog = Data;
	bBridge = bUseBridge;
	bBay = false;
	Corridors.Reset();
	OldRoadDirections.Reset();
	bFrozen = false;
	CurrentStep = 0;
	Elapsed = 0.;
	Layers.Reset();
	Marches.Reset();
}

void URealmNavigationSubsystem::ConfigureBay(int32 SeatCount)
{
	bBay = true;
	bBridge = false;
	Graph = FRealmRoadGraph();
	Graph.ConfigureLayout(SeatCount);
}

const FRealmUnitDefinition* URealmNavigationSubsystem::UnitSpec(uint32 Id) const
{
	const auto* Entity = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id);
	return Catalog && Entity ? Catalog->GetCatalog().GetUnits().Find(Entity->GetDefinitionId()) : nullptr;
}

bool URealmNavigationSubsystem::IsAir(uint32 Id) const
{
	const auto* Unit = UnitSpec(Id);
	return Unit && Unit->Movement == TEXT("空");
}

FVector URealmNavigationSubsystem::FormationSlot(uint32 Id, FVector Goal, uint8 Layer, int32 Index, int32 Count, double HalfMap) const
{
	if (bBay)
	{
		const auto* Unit = UnitSpec(Id);
		if (Unit && Unit->Movement != TEXT("空"))
		{
			return Graph.FormationSlot(Goal, Layer, Unit->Movement == TEXT("大型地面"), Index, Count, HalfMap);
		}
	}
	return FRealmFormation::Slot(FormationCenter(Id, Goal, Count), Index, Count, HalfMap);
}

FVector URealmNavigationSubsystem::FormationCenter(uint32 Id, FVector Goal, int32 Count) const
{
	if (bBridge)
	{
		if (IsAir(Id))
		{
			return Goal;
		}
		// Keep the entire formation on the chosen bank. A training crossing is a transit zone.
		const double Margin = Bank + 300. + FRealmFormation::HalfDepth(Count);
		if (FMath::Abs(Goal.Y) < Margin)
		{
			Goal.Y = Goal.Y < 0. ? -Margin : Margin;
		}
	}
	return Goal;
}

FRealmPath URealmNavigationSubsystem::Plan(uint32 UnitId, FVector Goal, uint8 RoadLayer) const
{
	FRealmPath Path;
	const auto* Entity = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(UnitId);
	const auto* Unit = Catalog && Entity ? Catalog->GetCatalog().GetUnits().Find(Entity->GetDefinitionId()) : nullptr;
	if (!Unit || Goal.ContainsNaN() || RoadLayer > 1)
	{
		return Path;
	}
	const FVector Start = Entity->GetActorLocation();
	Path.bAir = Unit->Movement == TEXT("空");
	if (Path.bAir)
	{
		Goal.Z = Start.Z;
		Path.Points.Add({Goal, 0});
		return Path;
	}
	if (bBay)
	{
		const bool bHeavy = Unit->Movement == TEXT("大型地面");
		const bool bDenied = RoadLayer == 1 && FMath::Abs(Start.Y) >= Bank
			&& !GetWorld()->GetSubsystem<URealmTideSubsystem>()->CanEnter(UnitId, URealmTideSubsystem::BayOldRoad);
		Path = Graph.Route(Start, Goal, Corridors.FindRef(UnitId), bDenied ? 0 : RoadLayer, bHeavy);
		Path.bUsedAlternate |= bDenied;
		return Path;
	}
	Goal.Z = 0.;
	Goal = FormationCenter(UnitId, Goal, 1);
	const int32 Direction = Goal.Y < 0. ? -1 : 1;
	if (bBridge && Start.Y * Direction < Bank)
	{
		const bool bInside = FMath::Abs(Start.Y) < Bank;
		const bool bLarge = Unit->Movement == TEXT("大型地面");
		const uint8 Layer = bInside ? GetLayer(UnitId) : (bLarge ? 0 : RoadLayer);
		Path.bUsedAlternate = bLarge && RoadLayer == 1;
		// Reissuing on a ramp must neither switch layers nor skip the remaining ramp.
		if (bInside)
		{
			Path.Points.Add({RoadPoint(Start.Y, Layer, Direction), Layer});
		}
		for (double Along : {-Bank, -1400., -500., 500., 1400., Bank})
		{
			if (Along > Start.Y * Direction || (!bInside && Along == -Bank))
			{
				Path.Points.Add({RoadPoint(Along * Direction, Layer, Direction), Layer});
			}
		}
	}
	Path.Points.Add({Goal, 0});
	return Path;
}

void URealmNavigationSubsystem::AppendRoute(uint32 Id, uint32 Sequence, TArray<FVector>& Points) const
{
	const FRealmMarch* March = Marches.Find(Id);
	if (March && March->Sequence == Sequence)
	{
		for (int32 Index = March->Next; Index < March->Path.Points.Num() - 1; ++Index)
		{
			Points.Add(March->Path.Points[Index].Location);
		}
	}
}

uint8 URealmNavigationSubsystem::GetLayer(uint32 Id) const
{
	if (GetWorld()->GetNetMode() == NM_Client)
	{
		const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
		if (Player)
		{
			const auto* Contact = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->Contacts(Player->GetSeatId()).Find(Id);
			return Contact ? Contact->Layer : 0;
		}
	}
	return Layers.FindRef(Id);
}

bool URealmNavigationSubsystem::Blink(uint32 Id, FVector Goal, uint8 Layer, double DashRange, FRealmPath* OutPath)
{
	auto* Entity = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id);
	if (!Entity || !Entity->HasAuthority() || bFrozen || GetLayer(Id) != Layer || Goal.ContainsNaN())
	{
		return false;
	}
	const auto Path = Plan(Id, Goal, Layer);
	if (Path.bUsedAlternate || Path.Points.IsEmpty() || !Path.Points.Last().Location.Equals(Goal, .01)
		|| (bBay && !Graph.IsOldRoadOpen() && Corridors.FindRef(Id) == 1))
	{
		return false;
	}
	FVector From = Entity->GetActorLocation();
	double Travel = 0.;
	for (const auto& Point : Path.Points)
	{
		Travel += FVector::Dist2D(From, Point.Location);
		From = Point.Location;
		if (Point.Layer != Layer || (DashRange > 0. && Travel > DashRange))
		{
			return false;
		}
	}
	if (!GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.CanLand(Id, Goal, Layer, DashRange > 0. ? &Path : nullptr)
		|| !Entity->SetActorLocation(Goal))
	{
		return false;
	}
	if (OutPath)
	{
		*OutPath = Path;
	}
	GetWorld()->GetSubsystem<URealmOrderRouter>()->Retire(Id);
	Marches.Remove(Id);
	if (bBay && FMath::Abs(Goal.Y) < FRealmRoadGraph::Bank)
	{
		Corridors.Add(Id, Layer);
		Layers.Add(Id, Layer);
	}
	else
	{
		Corridors.Remove(Id);
		Layers.Remove(Id);
	}
	return true;
}

void URealmNavigationSubsystem::PlanShoreExit(int8 Direction)
{
	// Decide when the leader reaches shore. Vehicles can move into the exit after closure.
	double Depth = Bank;
	for (const auto& Pair : Marches)
	{
		const auto& March = Pair.Value;
		if (March.bEvacuating && March.Direction == Direction && !March.bExitAssigned)
		{
			Depth = FMath::Max(Depth, Direction * March.Path.Points.Last().Location.Y);
		}
	}
	const double EntryX = -920. + Direction * ExitLaneOffset;
	const FVector Entry(EntryX, Direction * Bank, 0.);
	constexpr double TurnDistance = 20.;
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	TArray<FVector> Obstacles;
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		for (uint32 Id : Registry->OwnedIds(Seat))
		{
			const auto* Entity = Registry->Find(Id);
			const auto* March = Marches.Find(Id);
			if (!Entity || (March && March->bEvacuating && March->Direction == Direction))
			{
				continue;
			}
			FVector Point = Entity->GetActorLocation();
			const double Along = Direction * Point.Y;
			if (Along >= Bank && Along <= Depth + Gap && UnitSpec(Id) && !IsAir(Id))
			{
				Point.Z = 0.;
				Obstacles.Add(Point);
			}
		}
	}
	// Search outward from the exit within the active layout, checking the whole turn.
	double ExitX = EntryX;
	for (int32 Ring = 0; ; ++Ring)
	{
		bool bInBounds = false;
		bool bFound = false;
		for (int32 Side : {-1, 1})
		{
			const double X = EntryX + Side * Ring * FRealmFormation::Pitch;
			if (FMath::Abs(X) + Gap > Graph.MapHalfExtent())
			{
				continue;
			}
			bInBounds = true;
			const FVector Corner(X, Direction * (Bank + TurnDistance), 0.);
			const FVector End(X, Direction * Depth, 0.);
			if (!Obstacles.ContainsByPredicate([&](const FVector& Point)
			{
				return FMath::PointDistToSegment(Point, Entry, Corner) < Gap
					|| FMath::PointDistToSegment(Point, Corner, End) < Gap;
			}))
			{
				ExitX = X;
				bFound = true;
				break;
			}
		}
		if (bFound || !bInBounds)
		{
			break;
		}
	}
	for (auto& Pair : Marches)
	{
		auto& March = Pair.Value;
		if (!March.bEvacuating || March.Direction != Direction || March.bExitAssigned)
		{
			continue;
		}
		March.bExitAssigned = true;
		auto& Points = March.Path.Points;
		Points.Last().Location.X = ExitX;
		if (!FMath::IsNearlyEqual(ExitX, EntryX))
		{
			const FVector Corner(ExitX, Direction * (Bank + TurnDistance), 0.);
			Points.Insert(FRealmPathPoint{Corner, 0}, Points.Num() - 1);
		}
	}
}

void URealmNavigationSubsystem::AdvanceTide()
{
	const auto* Tide = GetWorld()->GetSubsystem<URealmTideSubsystem>();
	const auto Next = Tide->Evaluate(CurrentStep + 1);
	// Change only at scheduled boundaries so the standalone practice switch still works.
	if (Next.bOpen != Tide->Evaluate(CurrentStep).bOpen)
	{
		Graph.SetOldRoad(Next.bOpen);
	}
	if (Graph.IsOldRoadOpen() || OldRoadDirections.IsEmpty())
	{
		return;
	}
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	TArray<uint32> Departing;
	for (const auto& Entry : OldRoadDirections)
	{
		const auto* March = Marches.Find(Entry.Key);
		if ((!March || !March->bEvacuating) && Corridors.FindRef(Entry.Key) == 1 && Registry->Find(Entry.Key))
		{
			Departing.Add(Entry.Key);
		}
	}
	// The rear vehicle stops nearest the gate. Leaders drive far enough to free its space.
	auto Along = [&](uint32 Id)
	{
		return Registry->Find(Id)->GetActorLocation().Y * OldRoadDirections.FindChecked(Id);
	};
	Departing.Sort([&](uint32 A, uint32 B)
	{
		const double First = Along(A);
		const double Second = Along(B);
		return First == Second ? A > B : First < Second;
	});
	if (Departing.IsEmpty())
	{
		return;
	}
	constexpr double ShoreMargin = 350.;
	int32 Depth[2] = {};
	for (uint32 Id : Departing)
	{
		const FVector From = Registry->Find(Id)->GetActorLocation();
		const int8 Direction = OldRoadDirections.FindChecked(Id);
		const int32 Row = Depth[Direction > 0]++;
		const double Distance = Bank + ShoreMargin + Row * FRealmFormation::Pitch;
		const FVector Exit(-920. + Direction * ExitLaneOffset, Direction * Distance, 0.);
		auto& March = Marches.Add(Id);
		March.Path = Graph.Route(From, Exit, 1, 1, false);
		for (auto& Point : March.Path.Points)
		{
			if (Point.Layer == 1)
			{
				Point.Location.X += Direction * (ExitLaneOffset - 170.);
			}
		}
		// Merge onto the outgoing lane before the first bend, including parked units.
		const double LeadY = From.Y + Direction * 50.;
		if ((March.Path.Points[0].Location.Y - LeadY) * Direction > 0.)
		{
			const double Center = -920. * FMath::Clamp((FMath::Abs(LeadY) - 500.) / 900., 0., 1.);
			March.Path.Points.Insert(FRealmPathPoint{FVector(Center + Direction * ExitLaneOffset, LeadY, 0.), 1}, 0);
		}
		March.Direction = Direction;
		March.Speed = UnitSpec(Id)->SpeedCmPerSec;
		March.bEvacuating = true;
	}
}

void URealmNavigationSubsystem::Step()
{
	if (!Catalog || bFrozen || GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}
	auto* Router = GetWorld()->GetSubsystem<URealmOrderRouter>();
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	if (bBay)
	{
		AdvanceTide();
	}
	TArray<uint32> Moving;
	for (auto It = Marches.CreateIterator(); It; ++It)
	{
		if (It.Value().bEvacuating)
		{
			if (Registry->Find(It.Key()))
			{
				Moving.Add(It.Key());
			}
			else
			{
				It.RemoveCurrent();
			}
			continue;
		}
		// A path calculated before closing may still be waiting at the entrance.
		if (bBay && !Graph.IsOldRoadOpen() && It.Value().Path.Points[It.Value().Next].Layer == 1)
		{
			It.RemoveCurrent();
			continue;
		}
		const auto& Queue = Router->GetQueue(It.Key());
		const FVector* Approach = Router->GetApproach(It.Key());
		if (Queue.IsEmpty() || Queue[0].Sequence != It.Value().Sequence
			|| ((Queue[0].Kind == ERealmOrderKind::Interact || Queue[0].Kind == ERealmOrderKind::Attack)
				&& (!Approach || !Approach->Equals(It.Value().Path.Points.Last().Location))))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Layers.CreateIterator(); It; ++It)
	{
		if (!Registry->Find(It.Key()))
		{
			OldRoadDirections.Remove(It.Key());
			Corridors.Remove(It.Key());
			It.RemoveCurrent();
		}
	}

	// Advance leaders first. Stable entity IDs break ties at the merge.
	for (uint32 Id : Router->ActiveIds())
	{
		const auto* Existing = Marches.Find(Id);
		if (Existing && Existing->bEvacuating)
		{
			continue;
		}
		const auto& Queue = Router->GetQueue(Id);
		const FVector* Approach = Router->GetApproach(Id);
		if (Queue.IsEmpty() || Router->IsEngaged(Id) || (!Approach && Queue[0].Kind != ERealmOrderKind::Move && Queue[0].Kind != ERealmOrderKind::AttackMove))
		{
			continue;
		}
		const auto& Order = Queue[0];
		if (!Marches.Contains(Id))
		{
			if (Approach && Registry->Find(Id)->GetActorLocation().Equals(*Approach, .01))
			{
				continue;
			}
			FRealmPath Path = Plan(Id, Approach ? *Approach : Order.Destination, Order.RoadLayer);
			if (Path.Points.IsEmpty())
			{
				Router->Complete(Id);
				continue;
			}
			auto& March = Marches.Add(Id);
			March.Sequence = Order.Sequence;
			March.Speed = Catalog->GetCatalog().GetUnits().FindChecked(Registry->Find(Id)->GetDefinitionId()).SpeedCmPerSec;
			const double StartY = Registry->Find(Id)->GetActorLocation().Y;
			March.Direction = Path.Points.Num() == 1 ? 0 : (Path.Points.Last().Location.Y < StartY ? -1 : 1);
			March.Path = MoveTemp(Path);
		}
		Moving.Add(Id);
	}
	auto Progress = [&](uint32 Id)
	{
		return Registry->Find(Id)->GetActorLocation().Y * Marches.FindChecked(Id).Direction;
	};
	Moving.Sort([&](uint32 A, uint32 B)
	{
		const double First = Progress(A);
		const double Second = Progress(B);
		return First == Second ? A < B : First > Second;
	});
	TMap<int32, double> Tail;
	for (uint32 Id : Moving)
	{
		auto& March = Marches.FindChecked(Id);
		auto* Entity = Registry->Find(Id);
		const FVector From = Entity->GetActorLocation();
		const auto& Target = March.Path.Points[March.Next];
		const FVector Delta = Target.Location - From;
		const auto* Civ = Router->Civilization.Get();
		const double Rate = Civ ? Civ->MovementRate(*Entity) : 1.;
		FVector Next = From + Delta.GetClampedToMaxSize(March.Speed * Rate * StepSeconds);
		if (March.Direction != 0 && (March.bEvacuating || March.Next < March.Path.Points.Num() - 1))
		{
			// Independent crossings at the same Y do not share a traffic queue.
			const int32 Crossing = bBay && !March.bEvacuating ? FMath::RoundToInt(Target.Location.X / 5000.) : 0;
			// The final waypoint is on dry ground, but the queue still belongs to the old road.
			const int32 Lane = Crossing * 4 + (March.bEvacuating ? 1 : Target.Layer) * 2 + (March.Direction > 0);
			double& Last = Tail.FindOrAdd(Lane, BIG_NUMBER);
			const double Along = Next.Y * March.Direction;
			if (Along > Last - Gap)
			{
				// A waiting unit still occupies the lane and holds back the following unit.
				Last = From.Y * March.Direction;
				continue;
			}
			Last = Along;
			if (!bBay && FMath::Abs(Next.Y) < Bank)
			{
				Layers.Add(Id, Target.Layer);
			}
			else
			{
				Layers.Remove(Id);
			}
		}
		if (bBay)
		{
			if (!March.Path.bAir && FMath::Abs(Next.Y) < FRealmRoadGraph::Bank)
			{
				if (Target.Layer == 1 && !FMath::IsNearlyZero(Delta.Y))
				{
					OldRoadDirections.Add(Id, Delta.Y > 0. ? 1 : -1);
				}
				Corridors.Add(Id, Target.Layer);
				Layers.Add(Id, FRealmRoadGraph::LayerAt(Next, Target.Layer));
			}
			else
			{
				OldRoadDirections.Remove(Id);
				Corridors.Remove(Id);
				Layers.Remove(Id);
			}
		}
		Entity->SetActorLocation(Next);
		const bool bReached = Next.Equals(Target.Location, .01);
		if (bReached && March.bEvacuating && !March.bExitAssigned && March.Direction * Next.Y >= Bank)
		{
			PlanShoreExit(March.Direction);
		}
		if (bReached && ++March.Next == March.Path.Points.Num())
		{
			const bool bEvacuating = March.bEvacuating;
			Marches.Remove(Id);
			if (!bEvacuating && !Router->GetApproach(Id))
			{
				Router->Complete(Id);
			}
		}
	}
	AfterMovement.Broadcast();
	BeforeProduction.Broadcast();
	ProductionPhase.Broadcast();
	CombatPhase.Broadcast(++CurrentStep);
	GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	if (!bFrozen)
	{
		AfterVision.Broadcast(CurrentStep);
	}
}

void URealmNavigationSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Elapsed += DeltaTime;
	while (Elapsed >= StepSeconds)
	{
		Elapsed -= StepSeconds;
		Step();
	}
}

TStatId URealmNavigationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(URealmNavigationSubsystem, STATGROUP_Tickables);
}
