#include "SaveGame/RealmMovementSnapshot.h"

#include "Buildings/RealmBuilding.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmMatchRules.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Units/RealmUnit.h"

namespace
{
bool Point(FArchive& Ar, FVector& Value, double Limit)
{
	Ar << Value.X << Value.Y << Value.Z;
	return !Ar.IsError() && !Value.ContainsNaN() && Value.GetAbsMax() <= Limit;
}

bool TransferMarch(FArchive& Ar, FRealmMarch& March, const FRealmUnitDefinition& Spec, double Limit, bool bBay, uint8 MaxLayer)
{
	int32 Points = March.Path.Points.Num();
	int32 Corners = March.Detour.Num();
	uint8 Flags = uint8(March.bEvacuating) | (March.Path.bUsedAlternate << 1);
	Ar << March.Sequence << March.Direction << March.Next << Flags << Points << Corners;
	if (Ar.IsError() || Flags > 3 || March.Direction < -1 || March.Direction > 1
		|| March.Next < 0 || March.Next >= Points || Points > 4096 || Corners < 0 || Corners > 4096)
	{
		return false;
	}
	March.Path.bAir = Spec.Movement == TEXT("空");
	March.Speed = Spec.SpeedCmPerSec;
	March.bEvacuating = (Flags & 1) != 0;
	March.Path.bUsedAlternate = (Flags & 2) != 0;
	if (March.bEvacuating ? (!bBay || !March.Direction || March.Path.bAir) : !March.Sequence)
	{
		return false;
	}
	if (Ar.IsLoading())
	{
		March.Path.Points.SetNumZeroed(Points);
		March.Detour.SetNumZeroed(Corners);
	}
	for (auto& Node : March.Path.Points)
	{
		Ar << Node.Layer;
		if (Node.Layer > MaxLayer || !Point(Ar, Node.Location, Limit))
		{
			return false;
		}
	}
	for (auto& Corner : March.Detour)
	{
		if (!Point(Ar, Corner, Limit))
		{
			return false;
		}
	}
	return true;
}

bool TransferOrder(FArchive& Ar, FRealmOrder& Order, const ARealmEntity& Owner, const URealmEntityRegistry& Registry,
	uint32 Last, double Limit, uint8 MaxLayer)
{
	using K = ERealmOrderKind;
	uint8 Kind = uint8(Order.Kind);
	uint8 Append = Order.bAppend;
	Ar << Kind << Order.Sequence << Order.TargetEntityId << Order.RoadLayer << Append;
	if (!Point(Ar, Order.Destination, Limit) || !Order.Sequence || Order.Sequence > Last
		|| Kind > uint8(K::Ability) || Kind == uint8(K::Stop) || Order.RoadLayer > MaxLayer || Append > 1)
	{
		return false;
	}
	Order.Kind = K(Kind);
	Order.bAppend = Append != 0;
	Order.UnitIds = {Owner.GetEntityId()};
	if ((Order.Kind == K::Rally) != Owner.IsA<ARealmBuilding>())
	{
		return false;
	}
	// An attack can lose its target during combat. Preserve its observed position only.
	const auto* Target = Registry.Find(Order.TargetEntityId);
	if (Order.Kind == K::Attack)
	{
		if (!Target)
		{
			Order.Kind = K::Move;
			Order.TargetEntityId = 0;
			return true;
		}
		return Target->GetOwnerSeat() != Owner.GetOwnerSeat() && !Target->IsA<ARealmDeposit>();
	}
	if (Order.Kind == K::Interact)
	{
		return URealmHarvestComponent::CanHarvest(Owner.GetDefinitionId()) && Order.TargetEntityId
			&& (!Target || Target->IsA<ARealmDeposit>() || (Target->IsA<ARealmBuilding>()
				&& Target->GetOwnerSeat() == Owner.GetOwnerSeat() && Target->GetDefinitionId().ToString().EndsWith(TEXT("_B02"))));
	}
	if (Order.Kind == K::Ability)
	{
		// Only continuous field support occupies a command queue.
		const auto Type = Owner.GetDefinitionId();
		if (Type != TEXT("FED_U09") && Type != TEXT("ARC_U09"))
		{
			return false;
		}
		Order.DefinitionId = Type == TEXT("FED_U09") ? TEXT("FED_A09") : TEXT("ARC_A09");
		return Order.TargetEntityId && (!Target || Target->GetOwnerSeat() == Owner.GetOwnerSeat());
	}
	return !Order.TargetEntityId;
}

struct FMovementData
{
	int64 Step = 0;
	bool bOpen = false;
	TArray<uint32> Sequences;
	TMap<uint32, FVector> Positions;
	TMap<uint32, TArray<FRealmOrder>> Orders;
	TMap<uint32, FVector> Approaches;
	TSet<uint32> Engaged;
	TMap<uint32, FRealmMarch> Marches;
	TMap<uint32, uint8> Layers;
	TMap<uint32, uint8> Corridors;
	TMap<uint32, int8> Directions;

	bool Transfer(FArchive& Ar, const FRealmMatchConfig& Config, const URealmEntityRegistry& Registry,
		const FRealmCatalog& Catalog, double Limit, const FRealmRoadGraph* Graph)
	{
		if (FRealmMatchRules::Validate(Config) != ERealmConfigResult::Valid || Limit <= 0.
			|| Sequences.Num() != Config.Seats.Num())
		{
			return false;
		}
		uint32 Version = 1;
		int32 Count = Sequences.Num();
		const bool bOpenField = Graph && Graph->IsOpenField();
		const bool bBay = Graph && !bOpenField;
		const uint8 MaxLayer = bOpenField ? 0 : 1;
		const uint8 Terrain = bOpenField ? 2 : uint8(bBay);
		uint8 SavedTerrain = Terrain;
		uint8 Open = bOpen;
		Ar << Version << Step << Count << SavedTerrain << Open;
		if (Ar.IsError() || Version != 1 || Step < 0 || Step >= MAX_int64 || Count != Sequences.Num()
			|| bOpenField != (Config.MapId == TEXT("OPEN")) || SavedTerrain != Terrain || Open > uint8(bBay))
		{
			return false;
		}
		bOpen = Open != 0;
		for (int32 I = 0; I < Count; ++I)
		{
			const auto& Seat = Config.Seats[I];
			if (Seat.SeatId != I || Seat.ControllerKind != (I ? ERealmControllerKind::AI : ERealmControllerKind::Human))
			{
				return false;
			}
			Ar << Sequences[I];
			TArray<uint32> Ids = Registry.OwnedIds(I);
			Ids.RemoveAll([&](uint32 Id)
			{
				const auto* Entity = Registry.Find(Id);
				return !Entity->IsA<ARealmUnit>() && !Entity->IsA<ARealmBuilding>();
			});
			Ids.Sort();
			int32 Number = Ids.Num();
			Ar << Number;
			if (Ar.IsError() || Number != Ids.Num())
			{
				return false;
			}
			for (uint32 Id : Ids)
			{
				const auto* Entity = Registry.Find(Id);
				const auto* Spec = Catalog.FindUnit(Entity->GetDefinitionId());
				const bool bUnit = Entity->IsA<ARealmUnit>();
				const auto* Site = Catalog.GetBuildings().Find(Entity->GetDefinitionId());
				if (bUnit ? (!Spec || Spec->CivilizationId != Seat.CivilizationId)
					: (!Site || Site->CivilizationId != Seat.CivilizationId))
				{
					return false;
				}
				// Match the stable definition as well as the ID, even with no active orders.
				const FString Name = Entity->GetDefinitionId().ToString();
				ANSICHAR SavedName[16] = {};
				if (Name.Len() >= UE_ARRAY_COUNT(SavedName))
				{
					return false;
				}
				if (Ar.IsSaving())
				{
					FCStringAnsi::Strncpy(SavedName, TCHAR_TO_ANSI(*Name), UE_ARRAY_COUNT(SavedName));
				}
				Ar.Serialize(SavedName, sizeof(SavedName));
				if (Ar.IsError() || SavedName[15] || FCStringAnsi::Stricmp(SavedName, TCHAR_TO_ANSI(*Name)) != 0)
				{
					return false;
				}
				uint32 SavedId = Id;
				uint8 Flags = uint8(Approaches.Contains(Id)) | (Engaged.Contains(Id) << 1) | (Marches.Contains(Id) << 2);
				uint8 Layer = Layers.Contains(Id) ? Layers[Id] : MAX_uint8;
				uint8 Corridor = Corridors.Contains(Id) ? Corridors[Id] : MAX_uint8;
				int8 Direction = Directions.FindRef(Id);
				Ar << SavedId << Flags << Layer << Corridor << Direction;
				if (Ar.IsError() || Id != SavedId || Flags > 7 || (Layer != MAX_uint8 && Layer > MaxLayer)
					|| (Corridor != MAX_uint8 && (!bBay || Corridor > 1)) || Direction < -1 || Direction > 1
					|| (Direction && Corridor != 1) || (!bUnit && (Flags || Layer != MAX_uint8 || Corridor != MAX_uint8)))
				{
					return false;
				}
				if (bUnit)
				{
					FVector Location = Entity->GetActorLocation();
					if (!Point(Ar, Location, Limit))
					{
						return false;
					}
					Positions.Add(Id, Location);
				}
				if (Layer != MAX_uint8)
				{
					Layers.Add(Id, Layer);
				}
				if (Corridor != MAX_uint8)
				{
					Corridors.Add(Id, Corridor);
				}
				if (Direction)
				{
					Directions.Add(Id, Direction);
				}
				int32 Num = Orders.Contains(Id) ? Orders[Id].Num() : 0;
				Ar << Num;
				if (Ar.IsError() || Num < 0 || Num > 65536 || (Ar.IsLoading() && Num > (Ar.TotalSize() - Ar.Tell()) / 35))
				{
					return false;
				}
				if (Num)
				{
					auto& Queue = Orders.FindOrAdd(Id);
					Queue.SetNum(Num);
					for (auto& Order : Queue)
					{
						if (!TransferOrder(Ar, Order, *Entity, Registry, Sequences[I], Limit, MaxLayer))
						{
							return false;
						}
					}
				}
				if (Flags & 1)
				{
					if (!Num || !Point(Ar, Approaches.FindOrAdd(Id), Limit))
					{
						return false;
					}
				}
				if (Flags & 2)
				{
					if (!Num || Orders[Id][0].Kind != ERealmOrderKind::AttackMove)
					{
						return false;
					}
					Engaged.Add(Id);
				}
				if ((Flags & 4) && !TransferMarch(Ar, Marches.FindOrAdd(Id), *Spec, Limit, bBay, MaxLayer))
				{
					return false;
				}
			}
		}
		return !Ar.IsError();
	}
};
}

bool FRealmMovementSnapshot::Capture(const URealmNavigationSubsystem& Nav, const FRealmMatchConfig& Config,
	TArray<uint8>& Out)
{
	auto* World = Nav.GetWorld();
	if (!World || World->GetNetMode() != NM_Standalone || !Nav.Catalog || Nav.bFrozen)
	{
		return false;
	}
	const auto* Router = World->GetSubsystem<URealmOrderRouter>();
	FMovementData Data;
	Data.Step = Nav.CurrentStep;
	Data.bOpen = Nav.bBay && Nav.Graph.IsOldRoadOpen();
	Data.Sequences = Router->LastSequence;
	Data.Orders = Router->Queues;
	Data.Approaches = Router->Approaches;
	Data.Engaged = Router->Engaged;
	Data.Marches = Nav.Marches;
	Data.Layers = Nav.Layers;
	Data.Corridors = Nav.Corridors;
	Data.Directions = Nav.OldRoadDirections;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!Data.Transfer(Writer, Config, *World->GetSubsystem<URealmEntityRegistry>(), Nav.Catalog->GetCatalog(),
		Router->HalfMap, Nav.Bay()))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool FRealmMovementSnapshot::Restore(URealmNavigationSubsystem& Nav, const FRealmMatchConfig& Config,
	int64 Step, const TArray<uint8>& Bytes)
{
	auto* World = Nav.GetWorld();
	if (!World || World->GetNetMode() != NM_Standalone || !Nav.Catalog || Nav.bFrozen)
	{
		return false;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	const auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	FMovementData Data;
	Data.Sequences.Init(0, Router->LastSequence.Num());
	FMemoryReader Reader(Bytes, true);
	if (!Data.Transfer(Reader, Config, *Registry, Nav.Catalog->GetCatalog(), Router->HalfMap, Nav.Bay())
		|| Data.Step != Step || !Reader.AtEnd())
	{
		return false;
	}
	for (const auto& Pair : Data.Positions)
	{
		Registry->Find(Pair.Key)->SetActorLocation(Pair.Value);
	}
	Router->LastSequence = MoveTemp(Data.Sequences);
	Router->Queues = MoveTemp(Data.Orders);
	Router->Approaches = MoveTemp(Data.Approaches);
	Router->Engaged = MoveTemp(Data.Engaged);
	Nav.CurrentStep = Step;
	Nav.Elapsed = 0.;
	Nav.Graph.SetOldRoad(Data.bOpen);
	Nav.Marches = MoveTemp(Data.Marches);
	// The entity pass restores bridge layers for lamps, which do not issue movement orders.
	for (const auto& Pair : Nav.Layers)
	{
		const auto* Entity = Registry->Find(Pair.Key);
		if (Entity && Entity->GetDefinitionId() == TEXT("SoulLamp"))
		{
			Data.Layers.Add(Pair.Key, Pair.Value);
		}
	}
	Nav.Layers = MoveTemp(Data.Layers);
	Nav.Corridors = MoveTemp(Data.Corridors);
	Nav.OldRoadDirections = MoveTemp(Data.Directions);
	return true;
}
