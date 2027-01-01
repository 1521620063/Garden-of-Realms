#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Network/RealmSeatView.h"

namespace RealmBayStationPIE
{
// One process hosts both PIE worlds. Include the local seat in each response
// so accidentally reading the listen server twice cannot satisfy the client.
TAutoConsoleVariable<int32> Result(TEXT("Realm.BayStationResult"), -1, TEXT("PIE seat, scout visibility and station cutaway"));

ARealmEntity* Scout(UWorld& World, int32 Seat)
{
	const FName Definition(Seat == 0 ? TEXT("FED_U02") : TEXT("ARC_U02"));
	const auto* Registry = World.GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->OwnedIds(Seat))
	{
		auto* Entity = Registry->Find(Id);
		if (Entity && Entity->GetDefinitionId() == Definition)
		{
			return Entity;
		}
	}
	return nullptr;
}

int32 Read(ARealmPlayerController& Player, const FVector* Stops)
{
	auto* World = Player.GetWorld();
	const int32 Local = Player.GetSeatId();
	int32 Visible = 0;
	for (int32 Seat = 0; Seat < 2; ++Seat)
	{
		const auto* Unit = Scout(*World, Seat);
		const bool bObserved = Unit && Unit->IsVisibleTo(Local);
		if (Local == 1)
		{
			// The remote world must drop the actual enemy proxy and its live
			// network row, not merely suppress the station's visual response.
			const FName Type(Seat == 0 ? TEXT("FED_U02") : TEXT("ARC_U02"));
			const auto* Row = Player.BattleView().Entities.FindByPredicate([Type](const auto& Item)
			{
				return Item.Definition == Type;
			});
			if ((Row != nullptr) != bObserved || (Unit != nullptr) != bObserved ||
				(Row && (Row->bRemembered || Row->Owner != Seat || Row->Id != Unit->GetEntityId()
					|| !Row->Location.Equals(Stops[Seat], 1.))))
			{
				return 0;
			}
		}
		else if (!Unit)
		{
			return -1;
		}
		if (Unit && (Unit->IsHidden() == bObserved || !Unit->GetActorLocation().Equals(Stops[Seat], 1.)))
		{
			return 0;
		}
		if (bObserved)
		{
			Visible |= 1 << Seat;
		}
	}

	AActor* Station = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("BayStation")))
		{
			if (Station)
			{
				return -1;
			}
			Station = *It;
		}
	}
	if (!Station || Station->IsHidden() || !Player.GetPawn())
	{
		return -1;
	}
	TSet<FPrimitiveComponentId> Hidden;
	Player.UpdateHiddenComponents(Player.GetPawn()->GetActorLocation(), Hidden);
	// Bits 0 and 1 are the only pieces allowed to hide.
	const FName Tags[] = {TEXT("NearRoof"), TEXT("Colonnade"), TEXT("Platform"), TEXT("FarRoof"), TEXT("Benches"), TEXT("Case")};
	int32 Cut = 0;
	for (int32 Index = 0; Index < int32(UE_ARRAY_COUNT(Tags)); ++Index)
	{
		const auto Parts = Station->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tags[Index]);
		const auto* Mesh = Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
		if (!Mesh || !Mesh->GetStaticMesh() || !Mesh->IsRegistered())
		{
			return -1;
		}
		if (!Mesh->IsVisible() || Mesh->bHiddenInGame || Hidden.Contains(Mesh->GetPrimitiveSceneId()))
		{
			Cut |= 1 << Index;
		}
	}
	return (Local + 1) * 1000 + Visible * 100 + Cut;
}

void Run(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 3
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmBayStationPIE")))
	{
		return;
	}
	Result->Set(-1, ECVF_SetByCode);
	const bool bHost = World->GetNetMode() == NM_ListenServer;
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	if ((!bHost && World->GetNetMode() != NM_Client) || !Player || !Player->IsLocalController()
		|| Player->GetSeatId() != (bHost ? 0 : 1))
	{
		return;
	}
	const FVector Stops[] = {{-10500., FCString::Atod(*Args[1]), 0.}, {-10500., FCString::Atod(*Args[2]), 0.}};
	if (bHost && Args[0] == TEXT("Place"))
	{
		auto* Host = Scout(*World, 0);
		auto* Guest = Scout(*World, 1);
		if (Host && Guest)
		{
			Host->SetActorLocation(Stops[0]);
			Guest->SetActorLocation(Stops[1]);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			Result->Set(1, ECVF_SetByCode);
		}
	}
	else if (Args[0] == TEXT("Read"))
	{
		Result->Set(Read(*Player, Stops), ECVF_SetByCode);
	}
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.TestBayStation"), TEXT("Inspect the station from each local PIE seat"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}

#endif
