#include "Navigation/RealmNavigationSubsystem.h"
#include "Art/RealmBayCausewayVisual.h"
#include "Art/RealmBayForestVisual.h"
#include "Art/RealmBayPlazaVisual.h"
#include "Art/RealmBayRidgeVisual.h"
#include "Art/RealmBaySaltVisual.h"
#include "Art/RealmBayStationVisual.h"
#include "Art/RealmBayTrainVisual.h"
#include "Art/RealmBridgeVisual.h"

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
constexpr double ShoreMargin = 350.;

int32 TrafficLane(int32 Crossing, uint8 Layer, int8 Direction)
{
	return Crossing * 4 + Layer * 2 + (Direction > 0);
}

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
	ARealmBridgeVisual::Install(GetWorld());
	ARealmBayStationVisual::Install(GetWorld());
	bBayTrack = ARealmBayTrainVisual::Install(GetWorld());
	ARealmBayCausewayVisual::Install(GetWorld());
	ARealmBaySaltVisual::Install(GetWorld());
	BayForest = ARealmBayForestVisual::Install(GetWorld());
	ARealmBayRidgeVisual::Install(GetWorld());
	bBayPlazas = ARealmBayPlazaVisual::Install(GetWorld());
}

double URealmNavigationSubsystem::BayGroundDetailHeight(const FVector& Point) const
{
	const auto* Forest = bBay ? BayForest.Get() : nullptr;
	const double Trail = Forest ? Forest->SurfaceHeight(Point) : 0.;
	return HasBayTrack() ? FMath::Max(Trail, ARealmBayTrainVisual::TrackHeight(Point)) : Trail;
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
			FVector Slot = Graph.FormationSlot(Goal, Layer, Unit->Movement == TEXT("大型地面"), Index, Count, HalfMap);
			// Keep the old road's turning apron clear, even for orders queued before closure.
			if (FMath::Abs(Slot.Y) >= Bank && FMath::Abs(Slot.Y) < Bank + ShoreMargin
				&& FMath::Abs(Slot.X + 920.) <= ExitLaneOffset + Gap)
			{
				Slot.Y = FMath::Sign(Slot.Y) * (Bank + ShoreMargin);
			}
			return Slot;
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
		for (int32 Index = March->Detour.Num() - 1; Index >= 0; --Index)
		{
			Points.Add(March->Detour[Index]);
		}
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

namespace
{
TOptional<double> FindShoreLane(const FVector& Entry, double CornerY, double EndY, double HalfExtent,
	const TArray<FVector>& Obstacles)
{
	auto IsClear = [&](double X)
	{
		const FVector Corner(X, CornerY, 0.);
		const FVector End(X, EndY, 0.);
		return FMath::Abs(X) + Gap <= HalfExtent && !Obstacles.ContainsByPredicate([&](const FVector& Point)
		{
			return FMath::PointDistToSegment(Point, Entry, Corner) < Gap
				|| FMath::PointDistToSegment(Point, Corner, End) < Gap;
		});
	};
	// Prefer the formation lanes while the turn has space for a full column.
	for (double Offset = 0.; Offset <= HalfExtent + FMath::Abs(Entry.X); Offset += FRealmFormation::Pitch)
	{
		if (IsClear(Entry.X - Offset))
		{
			return Entry.X - Offset;
		}
		if (Offset > 0. && IsClear(Entry.X + Offset))
		{
			return Entry.X + Offset;
		}
	}

	// A passable gap may lie entirely between two columns. Project each obstacle's
	// clearance circle onto the straight stretch and check both edges of its shadow.
	TOptional<double> Best;
	double Nearest = BIG_NUMBER;
	for (const FVector& Point : Obstacles)
	{
		const double Y = FMath::Clamp(Point.Y, FMath::Min(CornerY, EndY), FMath::Max(CornerY, EndY));
		const double DY = Point.Y - Y;
		if (FMath::Abs(DY) >= Gap)
		{
			continue;
		}
		const double Radius = FMath::Sqrt(Gap * Gap - DY * DY);
		for (double X : {Point.X - Radius, Point.X + Radius})
		{
			const double Distance = FMath::Abs(X - Entry.X);
			if ((Distance < Nearest || (Distance == Nearest && X < Best.Get(Entry.X))) && IsClear(X))
			{
				Best = X;
				Nearest = Distance;
			}
		}
	}
	return Best;
}

bool UpdateShorePath(FRealmMarch& March, const FVector& From, const TArray<FVector>& Obstacles, double HalfExtent)
{
	auto& Points = March.Path.Points;
	const int8 Direction = March.Direction;
	const FVector End = Points.Last().Location;
	const FVector Target = Points[March.Next].Location;
	if (!Obstacles.ContainsByPredicate([&](const FVector& Point)
	{
		return FMath::PointDistToSegment(Point, From, Target) < Gap
			|| FMath::PointDistToSegment(Point, Target, End) < Gap;
	}))
	{
		return true;
	}
	// A new arrival can block the route after the leader has already left the gate.
	const double CornerY = Direction * FMath::Min(Direction * End.Y, Direction * From.Y + 20.);
	const auto Lane = FindShoreLane(From, CornerY, End.Y, HalfExtent, Obstacles);
	if (!Lane.IsSet())
	{
		return false;
	}
	Points.SetNum(March.Next);
	if (!FMath::IsNearlyEqual(Lane.GetValue(), From.X) && CornerY != End.Y)
	{
		Points.Add({FVector(Lane.GetValue(), CornerY, 0.), 0});
	}
	Points.Add({FVector(Lane.GetValue(), End.Y, 0.), 0});
	return true;
}
}

void URealmNavigationSubsystem::CollectShoreObstacles(TArray<FVector>& Obstacles, int8 Direction, double Depth) const
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		for (uint32 Id : Registry->OwnedIds(Seat))
		{
			const auto* Entity = Registry->Find(Id);
			const auto* March = Marches.Find(Id);
			if (!Entity || (March && March->bEvacuating))
			{
				continue;
			}
			FVector Point = Entity->GetActorLocation();
			const double Along = Direction * Point.Y;
			if (Along < Bank || Along > Depth + Gap)
			{
				continue;
			}
			const auto* Unit = UnitSpec(Id);
			if (!Unit || Unit->Movement == TEXT("空"))
			{
				continue;
			}
			Point.Z = 0.;
			Obstacles.Add(Point);
			if (March && March->Path.Points.IsValidIndex(March->Next))
			{
				// A crossing vehicle can reach the lane before a convoy can turn aside.
				// Reserve only its next second of travel on this bank, never a remote goal.
				const auto& Target = March->Path.Points[March->Next];
				if (Target.Layer == 0 && Target.Location.Y * Direction >= Bank)
				{
					const FVector Sweep = (Target.Location - Point).GetClampedToMaxSize2D(March->Speed);
					const int32 Samples = FMath::CeilToInt(Sweep.Size2D() / (Gap * .25));
					for (int32 Index = 1; Index <= Samples; ++Index)
					{
						const auto Predicted = Point + Sweep * (double(Index) / Samples);
						Obstacles.Add(FVector(Predicted.X, Predicted.Y, 0.));
					}
				}
			}
		}
	}
}

void URealmNavigationSubsystem::AdvanceTide()
{
	const auto* Tide = GetWorld()->GetSubsystem<URealmTideSubsystem>();
	const bool bNextOpen = Tide->Evaluate(CurrentStep + 1).bOpen;
	// Change only at scheduled boundaries so the standalone practice switch still works.
	if (bNextOpen != Tide->Evaluate(CurrentStep).bOpen)
	{
		Graph.SetOldRoad(bNextOpen);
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

namespace
{
// Only the moving seat's visible buildings can contribute corners to its route preview.
void CollectBuildingBounds(const URealmEntityRegistry& Registry, const FRealmCatalog& Catalog, uint8 Seat,
	TArray<FBox>& Bounds)
{
	TArray<uint32> Visible = Registry.VisibleIds(Seat);
	Visible.Sort();
	for (uint32 Id : Visible)
	{
		const auto* Entity = Registry.Find(Id);
		const auto* Site = Catalog.GetBuildings().Find(Entity->GetDefinitionId());
		if (Site)
		{
			const FVector Center = Entity->GetActorLocation();
			const FVector Half(Site->Grid.X * 100. + FRealmPlacement::ExitRadius,
				Site->Grid.Y * 100. + FRealmPlacement::ExitRadius, 1.);
			Bounds.Emplace(Center - Half, Center + Half);
		}
	}
}

bool ClearGroundLeg(FVector A, FVector B, const TArray<FBox>& Bounds)
{
	return !Bounds.ContainsByPredicate([&](const FBox& Box)
	{
		return FMath::LineBoxIntersection(Box, A, B, B - A);
	});
}

// Search visible corners only when a leg becomes obstructed. The bank is a convex
// half-plane, so two corners on the same bank cannot shortcut across the water.
bool GroundDetour(FVector From, FVector Goal, double Limit, const TArray<FBox>& Bounds, TArray<FVector>& Turns)
{
	Turns.Reset();
	TArray<FVector> Nodes{From, Goal};
	const double Side = FMath::Sign(From.Y);
	for (const FBox& Box : Bounds)
	{
		for (double X : {Box.Min.X - 1., Box.Max.X + 1.})
		{
			for (double Y : {Box.Min.Y - 1., Box.Max.Y + 1.})
			{
				if (FMath::Abs(X) <= Limit && Side * Y >= Bank && FMath::Abs(Y) <= Limit)
				{
					Nodes.Emplace(X, Y, 0.);
				}
			}
		}
	}
	TArray<int32> Parent;
	TArray<double> Distance;
	TBitArray<> Visited(false, Nodes.Num());
	Parent.Init(INDEX_NONE, Nodes.Num());
	Distance.Init(BIG_NUMBER, Nodes.Num());
	Distance[0] = 0.;
	for (;;)
	{
		int32 Best = INDEX_NONE;
		double Lowest = BIG_NUMBER;
		for (int32 I = 0; I < Nodes.Num(); ++I)
		{
			if (!Visited[I] && Distance[I] < Lowest)
			{
				const double Score = Distance[I] + FVector::Dist2D(Nodes[I], Goal);
				if (Score < Lowest)
				{
					Best = I;
					Lowest = Score;
				}
			}
		}
		if (Best == INDEX_NONE)
		{
			return false;
		}
		if (Best == 1)
		{
			for (int32 I = Parent[Best]; I > 0; I = Parent[I])
			{
				Turns.Add(Nodes[I]);
			}
			return true;
		}
		Visited[Best] = true;
		for (int32 I = 1; I < Nodes.Num(); ++I)
		{
			if (Visited[I])
			{
				continue;
			}
			const double Cost = Distance[Best] + FVector::Dist2D(Nodes[Best], Nodes[I]);
			if (Cost < Distance[I] && ClearGroundLeg(Nodes[Best], Nodes[I], Bounds))
			{
				Distance[I] = Cost;
				Parent[I] = Best;
			}
		}
	}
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
	TArray<FVector> ShoreObstacles[2];
	TMap<uint8, TArray<FBox>> Buildings;
	bool bCollectedShore[2] = {};
	for (uint32 Id : Moving)
	{
		auto& March = Marches.FindChecked(Id);
		auto* Entity = Registry->Find(Id);
		const FVector From = Entity->GetActorLocation();
		if (bBay && March.bEvacuating && March.Direction * From.Y >= Bank)
		{
			const int32 Side = March.Direction > 0;
			if (!bCollectedShore[Side])
			{
				// Leaders are processed first and have the deepest landing on each bank.
				const double Depth = March.Direction * March.Path.Points.Last().Location.Y;
				CollectShoreObstacles(ShoreObstacles[Side], March.Direction, Depth);
				bCollectedShore[Side] = true;
			}
			if (!UpdateShorePath(March, From, ShoreObstacles[Side], Graph.MapHalfExtent()))
			{
				Tail.Add(TrafficLane(0, 1, March.Direction), From.Y * March.Direction);
				continue;
			}
		}
		const auto& Target = March.Path.Points[March.Next];
		FVector Goal = Target.Location;
		if (bBay && !March.bEvacuating && !March.Path.bAir && FMath::Abs(From.Y) >= Bank
			&& Goal.Y * FMath::Sign(From.Y) >= Bank)
		{
			const uint8 Seat = Entity->GetOwnerSeat();
			if (!Buildings.Contains(Seat))
			{
				CollectBuildingBounds(*Registry, Catalog->GetCatalog(), Seat, Buildings.Add(Seat));
			}
			const auto& Bounds = Buildings.FindChecked(Seat);
			// Attack orders track the centre of the building. Approach its near face.
			for (const FBox& Box : Bounds)
			{
				if (Box.IsInsideOrOn(Goal))
				{
					Goal = Box.GetClosestPointTo(From);
					Goal += (From - Goal).GetSafeNormal2D();
					break;
				}
			}
			if (ClearGroundLeg(From, Goal, Bounds))
			{
				March.Detour.Reset();
			}
			else if ((March.Detour.IsEmpty() || !ClearGroundLeg(From, March.Detour.Last(), Bounds))
				&& !GroundDetour(From, Goal, Graph.MapHalfExtent(), Bounds, March.Detour))
			{
				continue;
			}
			if (!March.Detour.IsEmpty())
			{
				Goal = March.Detour.Last();
			}
		}
		const FVector Delta = Goal - From;
		const auto* Civ = Router->Civilization.Get();
		const double Rate = Civ ? Civ->MovementRate(*Entity) : 1.;
		FVector Next = From + Delta.GetClampedToMaxSize(March.Speed * Rate * StepSeconds);
		if (March.Direction != 0 && March.Detour.IsEmpty() && (March.bEvacuating || March.Next < March.Path.Points.Num() - 1))
		{
			// Independent crossings at the same Y do not share a traffic queue.
			const int32 Crossing = bBay && !March.bEvacuating ? FMath::RoundToInt(Target.Location.X / 5000.) : 0;
			// The final waypoint is on dry ground, but the queue still belongs to the old road.
			const int32 Lane = TrafficLane(Crossing, March.bEvacuating ? 1 : Target.Layer, March.Direction);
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
		const bool bReached = Next.Equals(Goal, .01);
		if (bReached && !March.Detour.IsEmpty())
		{
			March.Detour.Pop();
			continue;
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
