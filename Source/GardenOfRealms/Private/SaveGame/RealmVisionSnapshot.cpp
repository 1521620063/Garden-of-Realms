#include "FogOfWar/RealmFogOfWarSubsystem.h"

#include "Buildings/RealmBuilding.h"
#include "Core/RealmEntity.h"
#include "Engine/World.h"
#include "SaveGame/RealmSnapshotBounds.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
constexpr uint32 VisionVersion = 1;

// Only exploration, concealment and old footprints persist. The live observers and
// contacts are derived from the restored world after its road layers and skills.
bool TransferHistory(FArchive& Ar, FRealmVision& View, int64 Step, const URealmEntityRegistry& Registry)
{
	auto Cells = View.History.Array();
	Cells.Sort([](const FIntVector& A, const FIntVector& B)
	{
		if (A.Z != B.Z)
		{
			return A.Z < B.Z;
		}
		return A.X == B.X ? A.Y < B.Y : A.X < B.X;
	});
	int32 Count = Cells.Num();
	Ar << Count;
	const FRealmSnapshotBounds Bounds(Registry.GetWorld());
	const int32 Extent = Bounds.CellLimit;
	if (Ar.IsError() || Count < 0 || Count > (Bounds.MaxLayer + 1) * (2 * Extent + 1) * (2 * Extent + 1)
		|| (Ar.IsLoading() && Count > (Ar.TotalSize() - Ar.Tell()) / 12))
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		FIntVector Cell = Ar.IsSaving() ? Cells[I] : FIntVector::ZeroValue;
		Ar << Cell.X << Cell.Y << Cell.Z;
		if (Ar.IsError() || Cell.X < -Extent || Cell.X > Extent || Cell.Y < -Extent || Cell.Y > Extent
			|| Cell.Z < 0 || Cell.Z > Bounds.MaxLayer)
		{
			return false;
		}
		if (Ar.IsLoading())
		{
			if (View.History.Contains(Cell))
			{
				return false;
			}
			View.History.Add(Cell);
		}
	}
	TArray<uint32> Old;
	for (const auto& Pair : View.Markers)
	{
		if (Pair.Value.bRemembered)
		{
			Old.Add(Pair.Key);
		}
	}
	Old.Sort();
	int32 Sites = Old.Num();
	Ar << Sites;
	if (Ar.IsError() || Sites < 0 || Sites > 65536
		|| (Ar.IsLoading() && Sites > (Ar.TotalSize() - Ar.Tell()) / 37))
	{
		return false;
	}
	uint32 Previous = 0;
	for (int32 I = 0; I < Sites; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Old[I] : 0;
		FRealmContact Marker = Ar.IsSaving() ? View.Markers.FindChecked(Id) : FRealmContact{};
		Ar << Id << Marker.Position.X << Marker.Position.Y << Marker.Position.Z << Marker.Step << Marker.Layer;
		const auto* Actor = Registry.Find(Id);
		if (Ar.IsError() || Id <= Previous || Marker.Layer > Bounds.MaxLayer || Marker.Step < 0 || Marker.Step > Step
			|| Marker.Position.ContainsNaN() || Marker.Position.GetAbsMax() > Bounds.PointLimit
			|| (Actor && !Actor->IsA<ARealmBuilding>()))
		{
			return false;
		}
		Previous = Id;
		if (Ar.IsLoading())
		{
			// The building may since have moved or died. Do not infer an owner from its current state.
			Marker.bBuilding = true;
			Marker.bRemembered = true;
			View.Markers.Add(Id, Marker);
		}
	}
	return true;
}

bool TransferVision(FArchive& Ar, TArray<FRealmVision>& Views, TSet<uint32>& Concealed,
	int64& Step, const URealmEntityRegistry& Registry)
{
	uint32 Version = VisionVersion;
	int32 Seats = Views.Num();
	Ar << Version << Seats << Step;
	if (Ar.IsError() || Version != VisionVersion || Seats != Views.Num() || Step < 0 || Step >= MAX_int64)
	{
		return false;
	}
	auto Hidden = Concealed.Array();
	Hidden.Sort();
	int32 Count = Hidden.Num();
	Ar << Count;
	if (Ar.IsError() || Count < 0 || Count > Seats * 80)
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		uint32 Id = Ar.IsSaving() ? Hidden[I] : 0;
		Ar << Id;
		const auto* Entity = Registry.Find(Id);
		if (Ar.IsError() || !Entity || Entity->GetOwnerSeat() >= Seats || (Ar.IsLoading() && Concealed.Contains(Id)))
		{
			return false;
		}
		Concealed.Add(Id);
	}
	for (auto& View : Views)
	{
		if (!TransferHistory(Ar, View, Step, Registry))
		{
			return false;
		}
	}
	return !Ar.IsError();
}
}

bool URealmFogOfWarSubsystem::CaptureVision(TArray<uint8>& Out) const
{
	if (!Active() || !Catalog || GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	auto Saved = Views;
	auto Hidden = Concealed;
	int64 Step = CurrentStep;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!TransferVision(Writer, Saved, Hidden, Step, *Registry))
	{
		return false;
	}
	Out = MoveTemp(Bytes);
	return true;
}

bool URealmFogOfWarSubsystem::RestoreVision(const TArray<uint8>& Bytes)
{
	if (!Active() || !Catalog || GetWorld()->GetNetMode() != NM_Standalone)
	{
		return false;
	}
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	TArray<FRealmVision> Saved;
	Saved.SetNum(Views.Num());
	TSet<uint32> Hidden;
	int64 Step = 0;
	FMemoryReader Reader(Bytes, true);
	if (!TransferVision(Reader, Saved, Hidden, Step, *Registry) || !Reader.AtEnd())
	{
		return false;
	}
	Views = MoveTemp(Saved);
	Concealed = MoveTemp(Hidden);
	CurrentStep = Step;
	RefreshCurrent();
	return true;
}
