#include "Buildings/RealmPlacement.h"

#include "Buildings/RealmBuilding.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmLayout.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Network/RealmSeatView.h"
#include "Units/RealmUnit.h"

namespace
{
constexpr double Pitch = 200.;

bool Overlap(FVector A, FIntPoint Grid, FVector B, FVector2D Half)
{
	return FMath::Abs(A.X - B.X) < Grid.X * Pitch * .5 + Half.X
		&& FMath::Abs(A.Y - B.Y) < Grid.Y * Pitch * .5 + Half.Y;
}

bool Inside(FVector Center, FVector Point, double Radius)
{
	return FVector::DistSquared2D(Center, Point) <= Radius * Radius;
}
}

void URealmConstructionSubsystem::Start(const URealmCatalogAsset* Data, URealmHarvestComponent* Seats, double Boundary)
{
	Rules.Configure(GetWorld(), Data, Seats, Boundary);
	auto& After = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->AfterMovement;
	After.RemoveAll(this);
	After.AddUObject(this, &URealmConstructionSubsystem::AdvanceOneStep);
}

void FRealmPlacement::Configure(UWorld* InWorld, const URealmCatalogAsset* Data, URealmHarvestComponent* Seats, double Boundary)
{
	World = InWorld;
	Catalog = Data;
	Harvest = Seats;
	HalfMap = Boundary;
	bClosed = false;
	GroundProducers.Reset();
	GroundProducers.Add(TEXT("NGT_B04"));
	for (const auto& Pair : Data->GetCatalog().GetUnits())
	{
		if (Pair.Value.Movement != TEXT("空"))
		{
			GroundProducers.Add(Pair.Value.ProducerId);
		}
	}
	const auto* Registry = InWorld->GetSubsystem<URealmEntityRegistry>();
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		for (uint32 Id : Registry->VisibleIds(Seat))
		{
			auto* Building = Cast<ARealmBuilding>(Registry->Find(Id));
			if (Building && Building->GetOwnerSeat() == Seat)
			{
				if (const auto* Spec = Data->GetCatalog().GetBuildings().Find(Building->GetDefinitionId()))
				{
					Building->SetMaxHealth(Spec->Health);
				}
			}
		}
	}
}

const URealmCatalogAsset* FRealmPlacement::GetData() const
{
	return Catalog.Get();
}

FVector FRealmPlacement::Center(FIntPoint Cell)
{
	return {Cell.X * Pitch, Cell.Y * Pitch, 0.};
}

FVector FRealmPlacement::FootprintCenter(FIntPoint Cell, FIntPoint Grid)
{
	return Center(Cell) - FVector(Grid.X % 2 ? 0. : 100., Grid.Y % 2 ? 0. : 100., 0.);
}

bool FRealmPlacement::FacesNegativeY(FName Id, FVector Location, const FRealmRoadGraph* Bay)
{
	// Production inside the home build radius follows the base. Remote outposts keep their default exits.
	if (Bay && Bay->IsOpenField())
	{
		for (const FVector& Home : Bay->PublicStarts())
		{
			if (FVector::DistSquared2D(Home, Location) <= FMath::Square(3600.))
			{
				return Bay->MineSide(Home) < 0;
			}
		}
		// A travelling workshop can reopen outside the home construction radius.
		if (Id == TEXT("EMR_B03"))
		{
			return Location.Y < 0. || (Location.Y == 0. && Location.X < 0.);
		}
	}
	if (!Bay || Bay->MineSide(Location) > 0)
	{
		return false;
	}
	const FString Name = Id.ToString();
	return Name.EndsWith(TEXT("_B01")) || Name.EndsWith(TEXT("_B02"));
}

FVector FRealmPlacement::ExitPoint(const FRealmBuildingDefinition& Building, FVector Location, bool bAir,
	const FRealmRoadGraph* Bay)
{
	// Core scouts leave opposite the refinery. The refinery sends workers toward the deposit.
	const bool bCore = Building.Id.ToString().EndsWith(TEXT("_B01"));
	const double Side = bCore != FacesNegativeY(Building.Id, Location, Bay) ? -1. : 1.;
	return Location + FVector(0., Side * (Building.Grid.Y * Pitch * .5 + 250.), bAir ? 1200. : 0.);
}

FIntPoint FRealmPlacement::Snap(FVector Point)
{
	return {FMath::RoundToInt32(Point.X / Pitch), FMath::RoundToInt32(Point.Y / Pitch)};
}

void FRealmPlacement::ApplyLayout(FName MapId, const FRealmLayoutData& Sites)
{
	Roads.Reset();
	Exits.Reset();
	Expansions.Reset();
	for (const FVector& Location : Sites.Expansions)
	{
		MarkExpansion(Snap(Location + FVector(1200, 0, 0)), true);
	}
	if (MapId == TEXT("BAY"))
	{
		const int32 Edge = FMath::FloorToInt32(Sites.HalfExtent / Pitch);
		for (int32 X = -Edge; X <= Edge; ++X)
		{
			for (int32 Y = -16; Y <= 16; ++Y)
			{
				ProtectRoad({X, Y});
			}
		}
		// Join each flank to its own six-metre-wide lane. Continue the quay to the outermost lane.
		for (const FVector& Start : Sites.Starts)
		{
			const int32 BankSide = Start.Y > 0. ? 1 : -1;
			const int32 Quay = BankSide * FMath::RoundToInt32(FRealmRoadGraph::Quay / Pitch);
			for (int32 Side : {-1, 1})
			{
				const auto Bend = Snap(FRealmRoadGraph::Flank(Start, Side));
				for (int32 Y = FMath::Min(Bend.Y, Quay); Y <= FMath::Max(Bend.Y, Quay); ++Y)
				{
					for (int32 Offset = -1; Offset <= 1; ++Offset)
					{
						ProtectRoad({Bend.X + Offset, Y});
					}
				}
				for (int32 X = FMath::Min(Bend.X, 0) - 1; X <= FMath::Max(Bend.X, 0) + 1; ++X)
				{
					for (int32 Offset = -2; Offset <= 2; ++Offset)
					{
						ProtectRoad({X, Quay + Offset});
					}
				}
			}
		}
		// Both bridgehead plazas connect the causeway, forest road and ridge on each bank.
		for (int32 Side : {-1, 1})
		{
			for (int32 X = -101; X <= 66; ++X)
			{
				for (int32 Y = 17; Y <= 40; ++Y)
				{
					const double Radius = FMath::Sqrt(double(X * X + (Y - 30) * (Y - 30)));
					const bool bApron = X <= -94 || X >= 59 || (X >= -55 && X <= -50) || (X >= -6 && X <= 4);
					if ((Y <= 31 && bApron) || FMath::Abs(Y - 30) <= 2 || (Radius >= 5. && Radius <= 10.))
					{
						ProtectRoad({X, Y * Side});
					}
				}
			}
		}
	}
	for (int32 Index = 0; Index < Sites.Starts.Num(); ++Index)
	{
		const FIntPoint Home = Snap(Sites.Starts[Index]);
		const int32 MineSide = Sites.MineSide(Index);
		// Reserve three 2 m cells across each flank, extending beyond the 36 m build radius.
		for (int32 Side : {-1, 1})
		{
			for (int32 X = 3; X <= 19; ++X)
			{
				for (int32 Y = -1; Y <= 1; ++Y)
				{
					ProtectExit(Home + FIntPoint(Side * X, Y));
				}
			}
		}

		// Join the core exit to both flanks, leaving room for the refinery on the opposite side.
		for (int32 X = -5; X <= 5; ++X)
		{
			for (int32 Y = -5; Y <= -2; ++Y)
			{
				if (Y <= -3 || FMath::Abs(X) >= 3)
				{
					ProtectExit(Home + FIntPoint(X, Y * MineSide));
				}
			}
		}
		// Keep the unloading approach open and leave the original refinery site rebuildable.
		for (int32 X = -1; X <= 1; ++X)
		{
			for (int32 Y = 10; Y <= 19; ++Y)
			{
				ProtectExit(Home + FIntPoint(X, Y * MineSide));
			}
		}
	}
}

void FRealmPlacement::ProtectRoad(FIntPoint Cell)
{
	Roads.Add(Cell);
}

void FRealmPlacement::ProtectExit(FIntPoint Cell)
{
	Exits.Add(Cell);
}

void FRealmPlacement::MarkExpansion(FIntPoint Cell, bool bReachable)
{
	Expansions.Add(Cell, bReachable);
}

void FRealmPlacement::SetTier(uint8 Seat, int32 Age)
{
	Tiers.Add(Seat, FMath::Clamp(Age, 1, 3));
}

ERealmPlacementResult FRealmPlacement::Check(uint8 Seat, FName Id, FIntPoint Cell) const
{
	return CheckSite(Seat, Id, Cell, false);
}

ERealmPlacementResult FRealmPlacement::CheckSite(uint8 Seat, FName Id, FIntPoint Cell, bool bDeploy) const
{
	using R = ERealmPlacementResult;
	if (!World.IsValid() || !Catalog.IsValid() || (!LocalCore && (!Harvest.IsValid() || !Harvest->GetEconomy(Seat))))
	{
		return R::Unavailable;
	}
	const auto& Data = Catalog->GetCatalog();
	const auto* Spec = Data.GetBuildings().Find(Id);
	if (!Spec || FMath::Abs(Cell.X * Pitch) > HalfMap || FMath::Abs(Cell.Y * Pitch) > HalfMap)
	{
		return R::Unavailable;
	}
	const auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const FIntPoint Grid = Spec->Grid;
	const FVector Site = FootprintCenter(Cell, Grid);
	TArray<FIntPoint, TInlineAllocator<36>> Cells;
	for (int32 X = 0; X < Grid.X; ++X)
	{
		for (int32 Y = 0; Y < Grid.Y; ++Y)
		{
			const FIntPoint Point = Cell + FIntPoint(X - Grid.X / 2, Y - Grid.Y / 2);
			if (!Fog->Visible(Seat, Center(Point), 0))
			{
				return R::Unknown;
			}
			Cells.Add(Point);
		}
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Core = Registry->Find(LocalCore ? LocalCore : Harvest->GetCore(Seat));
	if (!Core || !Core->GetDefinitionId().ToString().StartsWith(Spec->CivilizationId.ToString() + TEXT("_"))
		|| Spec->Tier > FMath::Max(1, Tiers.FindRef(Seat)))
	{
		return R::Unavailable;
	}
	if (Id == Core->GetDefinitionId())
	{
		return R::FixedCore;
	}
	const bool bForward = Id.ToString().EndsWith(TEXT("_B10"));
	TMap<FName, int32> Owned;
	TArray<FVector> Outposts;
	const auto VisibleIds = Registry->VisibleIds(Seat);
	for (uint32 EntityId : VisibleIds)
	{
		const auto* Entity = Registry->Find(EntityId);
		if (Entity->GetOwnerSeat() == Seat && Entity->IsA<ARealmBuilding>())
		{
			++Owned.FindOrAdd(Entity->GetDefinitionId());
			if (Entity->GetDefinitionId().ToString().EndsWith(TEXT("_B10")))
			{
				Outposts.Add(Entity->GetActorLocation());
			}
		}
	}
	if (Spec->Limit > 0 && Owned.FindRef(Id) >= Spec->Limit)
	{
		return R::Unavailable;
	}
	for (FName Required : Spec->Prerequisites)
	{
		if (!Owned.Contains(Required))
		{
			return R::Unavailable;
		}
	}
	if (bForward)
	{
		const bool* Reachable = Expansions.Find(Cell);
		if (!Reachable)
		{
			return R::ExpansionOnly;
		}
		if (!*Reachable)
		{
			return R::Unreachable;
		}
	}
	const auto* Bay = World->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	if (Bay && Bay->OverlapsRock(Site, FVector2D(Grid) * (Pitch * .5)))
	{
		return R::InvalidSurface;
	}
	for (FIntPoint Point : Cells)
	{
		const FVector P = Center(Point);
		if (FMath::Abs(P.X) + Pitch * .5 > HalfMap || FMath::Abs(P.Y) + Pitch * .5 > HalfMap || Blocked.Contains(Point))
		{
			return R::InvalidSurface;
		}
		for (int32 X : {-1, 1})
		{
			for (int32 Y : {-1, 1})
			{
				const FVector Corner = P + FVector(X * Pitch * .5, Y * Pitch * .5, 0.);
				if (!bForward && !bDeploy && !Inside(Core->GetActorLocation(), Corner, 3600.)
					&& !Outposts.ContainsByPredicate([&](FVector Hub) { return Inside(Hub, Corner, 2400.); }))
				{
					return R::OutOfRange;
				}
			}
		}
		if (Roads.Contains(Point))
		{
			return R::ProtectedRoad;
		}
		if (Exits.Contains(Point))
		{
			return R::ProtectedExit;
		}
	}
	if (bForward && !LocalCore)
	{
		for (uint8 Other = 0; Other < MaxRealmSeats; ++Other)
		{
			const auto* Enemy = Registry->Find(Harvest->GetCore(Other));
			if (Other != Seat && Enemy)
			{
				const FVector Delta = (Site - Enemy->GetActorLocation()).GetAbs();
				const double X = FMath::Max(0., Delta.X - Grid.X * Pitch * .5);
				const double Y = FMath::Max(0., Delta.Y - Grid.Y * Pitch * .5);
				if (X * X + Y * Y <= FMath::Square(3600.))
				{
					return R::EnemyCore;
				}
			}
		}
	}
	const bool bProducer = GroundProducers.Contains(Id);
	const FVector Exit = ExitPoint(*Spec, Site, false, Bay);
	bool bBlocksExit = bProducer && (FMath::Abs(Exit.X) + ExitRadius > HalfMap || FMath::Abs(Exit.Y) + ExitRadius > HalfMap
		|| (Bay && Bay->OverlapsRock(Exit, FVector2D(ExitRadius, ExitRadius))));
	auto CheckExits = [&](const FRealmBuildingDefinition& Other, FVector Position)
	{
		const FVector2D Clearance(ExitRadius, ExitRadius);
		bBlocksExit |= (bProducer && Overlap(Position, Other.Grid, Exit, Clearance))
			|| (GroundProducers.Contains(Other.Id) && Overlap(Site, Grid, ExitPoint(Other, Position, false, Bay), Clearance));
	};
	for (uint32 EntityId : VisibleIds)
	{
		const auto* Entity = Registry->Find(EntityId);
		const auto* Building = Data.GetBuildings().Find(Entity->GetDefinitionId());
		const auto* Unit = Data.GetUnits().Find(Entity->GetDefinitionId());
		if (Entity->IsA<ARealmSoulLamp>() || (Unit && Unit->Movement == TEXT("空")))
		{
			continue;
		}
		const double Radius = Entity->GetPickRadius();
		const FVector2D Half = Building ? FVector2D(Building->Grid) * (Pitch * .5) : FVector2D(Radius, Radius);
		if (Overlap(Site, Grid, Entity->GetActorLocation(), Half))
		{
			return R::Occupied;
		}
		if (Building)
		{
			CheckExits(*Building, Entity->GetActorLocation());
		}
		else if (bProducer && Entity->IsA<ARealmDeposit>() && Inside(Exit, Entity->GetActorLocation(), Radius + ExitRadius))
		{
			bBlocksExit = true;
		}
	}
	for (const auto& Pair : Pending)
	{
		if (bDeploy || Pair.Key != Seat)
		{
			const auto& Other = Data.GetBuildings().FindChecked(Pair.Value.Definition);
			const FVector Position = FootprintCenter(Pair.Value.Cell, Other.Grid);
			CheckExits(Other, Position);
			if (Overlap(Site, Grid, Position, FVector2D(Other.Grid) * (Pitch * .5)))
			{
				return R::Occupied;
			}
		}
	}
	return bBlocksExit ? R::ProtectedExit : R::Allowed;
}

ERealmPlacementResult FRealmPlacement::Begin(uint8 Seat, FName Id, FIntPoint Cell)
{
	using R = ERealmPlacementResult;
	if (bClosed || !World.IsValid() || World->GetNetMode() == NM_Client)
	{
		return R::Unavailable;
	}
	if (Pending.Contains(Seat))
	{
		return R::Busy;
	}
	const auto Result = Check(Seat, Id, Cell);
	if (Result == R::Allowed)
	{
		Pending.Add(Seat, FRealmConstruction{Id, Cell});
	}
	return Result;
}

bool FRealmPlacement::Cancel(uint8 Seat)
{
	FRealmConstruction Job;
	if (!Harvest.IsValid() || !Pending.RemoveAndCopyValue(Seat, Job))
	{
		return false;
	}
	Harvest->GetEconomy(Seat)->Refund(Job.Paid);
	return true;
}

bool FRealmPlacement::ToggleRepair(uint8 Seat, uint32 Id)
{
	const auto* Building = World.IsValid() ? Cast<ARealmBuilding>(World->GetSubsystem<URealmEntityRegistry>()->Find(Id)) : nullptr;
	if (bClosed || !Building || Building->GetOwnerSeat() != Seat || !Harvest.IsValid() || !Harvest->GetEconomy(Seat))
	{
		return false;
	}
	if (!Repairs.Remove(Id))
	{
		Repairs.Add(Id, 0);
	}
	return true;
}

void FRealmPlacement::UpdateRepairs()
{
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	for (auto It = Repairs.CreateIterator(); It; ++It)
	{
		auto* Building = Cast<ARealmBuilding>(Registry->Find(It.Key()));
		if (!Building || !Building->NeedsRepair() || !Registry->Find(Harvest->GetCore(Building->GetOwnerSeat())))
		{
			It.RemoveCurrent();
			continue;
		}
		if (Building->RepairLocked() || (Civilization.IsValid() && Civilization->Power.IsRepairing(It.Key())))
		{
			It.Value() = 0;
			continue;
		}
		if (++It.Value() >= 20 && Harvest->GetEconomy(Building->GetOwnerSeat())->Spend(1))
		{
			Building->Repair();
			It.Value() = 0;
		}
	}
}

void FRealmPlacement::AdvanceOneStep()
{
	if (!World.IsValid() || !Catalog.IsValid() || !Harvest.IsValid() || World->GetNetMode() == NM_Client)
	{
		return;
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		for (uint32 Id : Registry->VisibleIds(Seat))
		{
			auto* Building = Cast<ARealmBuilding>(Registry->Find(Id));
			if (Building && Building->GetOwnerSeat() == Seat)
			{
				Building->AdvanceRepairLock();
			}
		}
		auto* Job = Pending.Find(Seat);
		if (!Job)
		{
			continue;
		}
		if (!Registry->Find(Harvest->GetCore(Seat)))
		{
			Pending.Remove(Seat);
			continue;
		}
		const auto& Spec = Catalog->GetCatalog().GetBuildings().FindChecked(Job->Definition);
		const int32 Total = Spec.Seconds * 20;
		if (Job->Steps + 1 == Total && Check(Seat, Job->Definition, Job->Cell) != ERealmPlacementResult::Allowed)
		{
			continue;
		}
		const int32 Due = int64(Spec.Cost) * (Job->Steps + 1) / Total;
		if (!Harvest->GetEconomy(Seat)->Spend(Due - Job->Paid))
		{
			continue;
		}
		Job->Paid = Due;
		if (++Job->Steps == Total)
		{
			const FVector Site = FootprintCenter(Job->Cell, Spec.Grid);
			auto* Building = World->SpawnActor<ARealmBuilding>(Site, FRotator::ZeroRotator);
			if (!Building || !Building->Initialize(Seat, Job->Definition))
			{
				if (Building)
				{
					Building->Destroy();
				}
				Cancel(Seat);
				continue;
			}
			Building->SetMaxHealth(Spec.Health);
			Harvest->RegisterStation(Building->GetEntityId());
			Pending.Remove(Seat);
			OnBuilt.Broadcast(Building);
		}
	}
	UpdateRepairs();
}

FString FRealmPlacement::Message(ERealmPlacementResult Result)
{
	using R = ERealmPlacementResult;
	switch (Result)
	{
	case R::Allowed: return TEXT("左键确认施工");
	case R::Unknown: return TEXT("区域未知");
	case R::FixedCore: return TEXT("核心不可重建");
	case R::OutOfRange: return TEXT("超出建设范围");
	case R::Occupied: return TEXT("位置已占用");
	case R::ProtectedRoad: return TEXT("须保留道路");
	case R::ProtectedExit: return TEXT("须保留出口");
	case R::ExpansionOnly: return TEXT("仅限扩张地");
	case R::Unreachable: return TEXT("无法到达");
	case R::Busy: return TEXT("施工队列忙碌");
	case R::InvalidSurface: return TEXT("地表不可施工");
	case R::EnemyCore: return TEXT("敌方核心保护区");
	default: return TEXT("尚未满足建造条件");
	}
}

void FRealmPlacement::ApplyView(const FRealmSeatView& View)
{
	if (World.IsValid() && World->GetNetMode() == NM_Client)
	{
		LocalCore = View.Core;
		SetTier(View.Seat, View.Age);
		Pending.Reset();
		if (!View.Construction.IsNone())
		{
			Pending.Add(View.Seat, FRealmConstruction{View.Construction, View.BuildCell, View.BuildSteps, View.BuildPaid});
		}
	}
}

bool FRealmPlacement::VisibleUnitAtLanding(const ARealmEntity& Source, FVector Point)
{
	const auto* Registry = Source.GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = Source.GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const uint8 Layer = Nav->GetLayer(Source.GetEntityId());
	// The listen server knows other seats' units. Preview only the rider's current vision.
	for (uint32 Id : Registry->VisibleIds(Source.GetOwnerSeat()))
	{
		const auto* Other = Cast<ARealmUnit>(Registry->Find(Id));
		if (Other && Other != &Source && Inside(Point, Other->GetActorLocation(), Source.GetPickRadius() + Other->GetPickRadius())
			&& Nav->GetLayer(Id) == Layer && !Nav->IsAir(Id))
		{
			return true;
		}
	}
	return false;
}

bool FRealmPlacement::CanLand(uint32 Id, FVector Point, uint8 Layer, const FRealmPath* Dash) const
{
	if (!World.IsValid() || !Catalog.IsValid() || Point.ContainsNaN() || FMath::Abs(Point.X) > HalfMap
		|| FMath::Abs(Point.Y) > HalfMap || Blocked.Contains(Snap(Point)))
	{
		return false;
	}
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Unit = Registry->Find(Id);
	if (!Unit)
	{
		return false;
	}
	const FVector2D Radius(Unit->GetPickRadius(), Unit->GetPickRadius());
	if (Nav->Bay() && Nav->Bay()->OverlapsRock(Point, Radius))
	{
		return false;
	}
	// A dash sweeps the footprint along the route. Units only block the landing.
	auto Obstructed = [&](FVector CenterPoint, FIntPoint Grid)
	{
		if (!Dash)
		{
			return Overlap(CenterPoint, Grid, Point, Radius);
		}
		const FVector Half(Grid.X * Pitch * .5 + Radius.X, Grid.Y * Pitch * .5 + Radius.Y, 1.);
		CenterPoint.Z = 0.;
		const FBox Bounds(CenterPoint - Half, CenterPoint + Half);
		FVector From = Unit->GetActorLocation();
		From.Z = 0.;
		for (const auto& Waypoint : Dash->Points)
		{
			FVector To = Waypoint.Location;
			To.Z = 0.;
			if (FMath::LineBoxIntersection(Bounds, From, To, To - From))
			{
				return true;
			}
			From = To;
		}
		return false;
	};
	if (Dash && !Layer)
	{
		for (const auto& Cell : Blocked)
		{
			if (Obstructed(Center(Cell), FIntPoint(1,1)))
			{
				return false;
			}
		}
	}
	const auto& Buildings = Catalog->GetCatalog().GetBuildings();
	for (const auto& Job : Pending)
	{
		const auto Grid = Buildings.FindChecked(Job.Value.Definition).Grid;
		if (!Layer && Obstructed(FootprintCenter(Job.Value.Cell, Grid), Grid))
		{
			return false;
		}
	}
	for (uint8 Seat = 0; Seat < MaxRealmSeats; ++Seat)
	{
		for (uint32 OtherId : Registry->VisibleIds(Seat))
		{
			const auto* Other = Registry->Find(OtherId);
			if (!Other || Other->IsA<ARealmSoulLamp>() || Id == OtherId || Nav->GetLayer(OtherId) != Layer || Nav->IsAir(OtherId))
			{
				continue;
			}
			const auto* Site = Buildings.Find(Other->GetDefinitionId());
			if (Site ? Obstructed(Other->GetActorLocation(), Site->Grid)
				: Inside(Point, Other->GetActorLocation(), Radius.X + Other->GetPickRadius()))
			{
				return false;
			}
		}
	}
	return true;
}
