#include "SaveGame/RealmMatchSnapshot.h"

#include "AI/RealmAIStrategyComponent.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmGameState.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchRules.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/Crc.h"
#include "Misc/ScopeExit.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "SaveGame/RealmEntitySnapshot.h"
#include "SaveGame/RealmMovementSnapshot.h"
#include "SaveGame/RealmProductionSnapshot.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
constexpr uint32 MatchVersion = 1;
constexpr int32 PayloadLimit = 64 * 1024 * 1024;
enum EMatchPart : uint8
{
	EntitiesPart, ProductionPart, MovementPart, ConstructionPart, CombatPart,
	PowerPart, CultivationPart, SoulsPart, ElementsPart, SupportPart, WoodlandPart,
	AbilitiesPart, VisionPart, FirstStrategyPart
};

bool CheckMatch(const FRealmMatchConfig& Config)
{
	if (FRealmMatchRules::Validate(Config) != ERealmConfigResult::Valid)
	{
		return false;
	}
	for (int32 I = 0; I < Config.Seats.Num(); ++I)
	{
		const auto& Seat = Config.Seats[I];
		if (Seat.SeatId != I || Seat.ControllerKind != (I ? ERealmControllerKind::AI : ERealmControllerKind::Human))
		{
			return false;
		}
	}
	return true;
}

// The match determines the section count. Check each size before allocating,
// and verify all sections before configuring the destination world.
bool TransferParts(FArchive& Ar, TArray<TArray<uint8>>& Parts)
{
	uint32 Version = MatchVersion;
	int32 Count = Parts.Num();
	Ar << Version << Count;
	if (Ar.IsError() || Version != MatchVersion || Count != Parts.Num())
	{
		return false;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		auto& Bytes = Parts[I];
		uint8 Tag = I;
		int32 Length = Bytes.Num();
		uint32 Check = Ar.IsSaving() ? FCrc::MemCrc32(Bytes.GetData(), Length) : 0;
		Ar << Tag << Length << Check;
		if (Ar.IsError() || Tag != I || Length <= 0 || Length > PayloadLimit - Ar.Tell()
			|| (Ar.IsLoading() && Length > Ar.TotalSize() - Ar.Tell()))
		{
			return false;
		}
		if (Ar.IsLoading())
		{
			Bytes.SetNumUninitialized(Length);
		}
		Ar.Serialize(Bytes.GetData(), Length);
		if (Ar.IsError() || (Ar.IsLoading() && Check != FCrc::MemCrc32(Bytes.GetData(), Length)))
		{
			return false;
		}
	}
	return true;
}
}

bool FRealmMatchSnapshot::Capture(const FRealmMatchConfig& Config, FRealmOfflineSnapshot& Out) const
{
	auto* World = State.GetWorld();
	if (!World || World->GetNetMode() != NM_Standalone || State.IsFinished() || !CheckMatch(Config)
		|| Strategies.Num() != Config.Seats.Num() - 1)
	{
		return false;
	}
	const auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	const auto* Sites = World->GetSubsystem<URealmConstructionSubsystem>();
	const auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	const int64 Step = State.Step();
	if (!Nav->Bay() || Nav->SimulationStep() != Step || Nav->Bay()->IsOpenField() != (Config.MapId == TEXT("OPEN")))
	{
		return false;
	}
	TArray<TArray<uint8>> Parts;
	Parts.SetNum(FirstStrategyPart + Strategies.Num());
	if (!FRealmEntitySnapshot::Capture(Harvest, Data, Config, Parts[EntitiesPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Entities"));
		return false;
	}
	if (!FRealmProductionSnapshot::Capture(Production, Config, Parts[ProductionPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Production"));
		return false;
	}
	if (!FRealmMovementSnapshot::Capture(*Nav, Config, Parts[MovementPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Movement"));
		return false;
	}
	if (!Sites->Rules.CaptureConstruction(Parts[ConstructionPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Construction"));
		return false;
	}
	if (!Combat.CaptureCombat(Parts[CombatPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Combat"));
		return false;
	}
	if (!Civ.Power.CapturePower(Parts[PowerPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Power"));
		return false;
	}
	if (!Civ.Cultivation.CaptureCultivation(Parts[CultivationPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Cultivation"));
		return false;
	}
	if (!Civ.Souls.CaptureSouls(Parts[SoulsPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Souls"));
		return false;
	}
	if (!Civ.Elements.CaptureElements(Parts[ElementsPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Elements"));
		return false;
	}
	if (!Civ.Support.CaptureSupport(Parts[SupportPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Support"));
		return false;
	}
	if (!Civ.CaptureWoodland(Step, Parts[WoodlandPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Woodland"));
		return false;
	}
	if (!Civ.Abilities.CaptureAbilities(Config, Parts[AbilitiesPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Abilities"));
		return false;
	}
	if (!Fog->CaptureVision(Parts[VisionPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot capture failed at Vision"));
		return false;
	}
	for (int32 I = 0; I < Strategies.Num(); ++I)
	{
		if (!IsValid(Strategies[I]) || Strategies[I]->GetWorld() != World
			|| !Strategies[I]->CaptureStrategy(Parts[FirstStrategyPart + I]))
		{
			return false;
		}
	}
	FRealmOfflineSnapshot Temp;
	Temp.Match = Config;
	Temp.Step = Step;
	FMemoryWriter Writer(Temp.Simulation, true);
	if (!TransferParts(Writer, Parts))
	{
		return false;
	}
	Out = MoveTemp(Temp);
	return true;
}

bool FRealmMatchSnapshot::RestoreFresh(const FRealmOfflineSnapshot& Save)
{
	const auto& Config = Save.Match;
	const int64 Step = Save.Step;
	auto* World = State.GetWorld();
	if (!World || World->GetNetMode() != NM_Standalone || State.Step() || State.AliveCount()
		|| !Strategies.IsEmpty() || Harvest.GetCore(0) || !CheckMatch(Config)
		|| Step < 0 || Step > MAX_int64 - MAX_int32 || Save.Simulation.Num() > PayloadLimit)
	{
		return false;
	}
	const int32 Count = Config.Seats.Num();
	TArray<TArray<uint8>> Parts;
	Parts.SetNum(FirstStrategyPart + Count - 1);
	FMemoryReader Reader(Save.Simulation, true);
	FRealmLayoutData Layout;
	if (!TransferParts(Reader, Parts) || !Reader.AtEnd() || !URealmLayout::LoadForMatch(Config, Layout))
	{
		return false;
	}

	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	auto* Sites = World->GetSubsystem<URealmConstructionSubsystem>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	World->GetSubsystem<URealmOrderRouter>()->Start(Count, Layout.HalfExtent);
	Nav->Configure(&Data, false);
	if (Layout.bOpenField)
	{
		Nav->ConfigureOpenField(Layout);
	}
	else
	{
		Nav->ConfigureBay(Count);
		Nav->Bay()->ConfigureLayout(Layout);
	}
	if (!FRealmEntitySnapshot::Restore(Harvest, Data, Config, Parts[EntitiesPart], &Civ.Workshops))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Entities"));
		return false;
	}
	Sites->Start(&Data, &Harvest, Layout.HalfExtent);
	Sites->Rules.ApplyLayout(Config.MapId, Layout);
	for (const auto& Woods : Layout.Woodlands)
	{
		Civ.AddWoodland(Woods.Center, Woods.Direction);
	}
	Fog->Configure(&Data, Count);
	Production.Configure(&Data, &Harvest);
	Civ.Configure(&Harvest, &Production);
	Combat.Configure(&Data, &Harvest, &Production, &State);
	if (!FRealmProductionSnapshot::Restore(Production, Config, Parts[ProductionPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Production"));
		return false;
	}
	if (!FRealmMovementSnapshot::Restore(*Nav, Config, Step, Parts[MovementPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Movement"));
		return false;
	}
	if (!Sites->Rules.RestoreConstruction(Parts[ConstructionPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Construction"));
		return false;
	}
	if (!Combat.RestoreCombat(Step, Parts[CombatPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Combat"));
		return false;
	}
	if (!Civ.Power.RestorePower(Step, Parts[PowerPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Power"));
		return false;
	}
	if (!Civ.Cultivation.RestoreCultivation(Step, Parts[CultivationPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Cultivation"));
		return false;
	}
	if (!Civ.Souls.RestoreSouls(Step, Parts[SoulsPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Souls"));
		return false;
	}
	if (!Civ.Elements.RestoreElements(Step, Parts[ElementsPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Elements"));
		return false;
	}
	if (!Civ.Support.RestoreSupport(Parts[SupportPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Support"));
		return false;
	}
	if (!Civ.RestoreWoodland(Step, Parts[WoodlandPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Woodland"));
		return false;
	}
	if (!Civ.Abilities.RestoreAbilities(Config, Step, Parts[AbilitiesPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Abilities"));
		return false;
	}
	if (!Fog->RestoreVision(Parts[VisionPart]))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Snapshot restore failed at Vision"));
		return false;
	}
	// AI initialization reads the last accepted sequence for its own seat.
	for (int32 I = 1; I < Count; ++I)
	{
		const auto& Seat = Config.Seats[I];
		auto* Strategy = NewObject<URealmAIStrategyComponent>(Harvest.GetOwner());
		Strategy->RegisterComponent();
		Strategy->Configure(Seat, Layout.NearMines[Seat.SpawnIndex], &Harvest, &Production, Config.Seed);
		if (!Strategy->RestoreStrategy(Parts[FirstStrategyPart + I - 1]))
		{
			return false;
		}
		Strategies.Add(Strategy);
	}
	return true;
}

bool FRealmMatchSnapshot::Validate(const URealmCatalogAsset& Catalog, const FRealmOfflineSnapshot& Save)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!World)
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* Scratch = World->SpawnActor<ARealmGameState>();
	if (!Scratch)
	{
		return false;
	}
	FRealmMatchSnapshot Trial{Catalog, *Scratch, *NewObject<URealmHarvestComponent>(Scratch),
		*NewObject<URealmProductionComponent>(Scratch), *NewObject<URealmCivilizationComponent>(Scratch),
		*NewObject<URealmCombatComponent>(Scratch), {}};
	return Trial.RestoreFresh(Save);
}
