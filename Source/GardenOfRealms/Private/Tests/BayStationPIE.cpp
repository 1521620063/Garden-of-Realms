#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Commands/RealmPlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "EngineUtils.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Navigation/RealmNavigationSubsystem.h"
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

int32 ReadForest(UWorld* World)
{
	int32 Found = 0;
	int32 Cut = 0;
	int32 Paths = 0;
	int32 Trees = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("BayForest")))
		{
			continue;
		}
		TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(*It);
		for (const auto* Part : Parts)
		{
			if (!Part->IsRegistered() || !Part->IsVisible() || It->IsHidden())
			{
				return -1;
			}
			if (Part->ComponentHasTag(TEXT("Trail")) || Part->ComponentHasTag(TEXT("Glade")))
			{
				Paths += Part->GetInstanceCount();
			}
			if (!Part->ComponentHasTag(TEXT("Fir")) && !Part->ComponentHasTag(TEXT("Pine")))
			{
				continue;
			}
			Trees += Part->GetInstanceCount();
			for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
			{
				FTransform Pose;
				if (!Part->GetInstanceTransform(Index, Pose, true))
				{
					return -1;
				}
				const FVector Point = Pose.GetLocation();
				if (FMath::Abs(Point.X + 9700.) < .1 && FMath::Abs(FMath::Abs(Point.Y) - 4700.) < .1)
				{
					const int32 Bit = Point.Y < 0. ? 1 : 2;
					Found |= Bit;
					if (Pose.GetScale3D().IsNearlyZero())
					{
						Cut |= Bit;
					}
					else if (!Pose.GetScale3D().Equals(FVector(1.2), .01))
					{
						return -1;
					}
				}
			}
		}
	}
	return Found == 3 && Trees == 186 + 5 * 18 && Paths == 10 ? Cut : -1;
}

int32 ReadTrain(ARealmPlayerController& Player)
{
	auto* World = Player.GetWorld();
	const int64 Step = Player.HasAuthority()
		? World->GetSubsystem<URealmNavigationSubsystem>()->SimulationStep() : Player.BattleView().Step;
	if (Step < 1 || Step > 400)
	{
		return -1;
	}
	AActor* Train = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("BayTrain")))
		{
			if (Train)
			{
				return -1;
			}
			Train = *It;
		}
	}
	if (!Train || Train->IsHidden() || !Player.GetPawn())
	{
		return -1;
	}
	TSet<FPrimitiveComponentId> Hidden;
	Player.UpdateHiddenComponents(Player.GetPawn()->GetActorLocation(), Hidden);
	auto Shown = [&Hidden](const UStaticMeshComponent* Part)
	{
		return Part->IsVisible() && !Part->bHiddenInGame && !Hidden.Contains(Part->GetPrimitiveSceneId());
	};
	const auto Tracks = Train->GetComponentsByTag(UInstancedStaticMeshComponent::StaticClass(), TEXT("Rails"));
	const auto* Track = Tracks.Num() == 1 ? Cast<UInstancedStaticMeshComponent>(Tracks[0]) : nullptr;
	if (!Track || !Track->IsRegistered() || !Track->GetStaticMesh() || !Shown(Track) || Track->GetInstanceCount() != 14)
	{
		return -1;
	}
	const FName Cars[] = {TEXT("Cab"), TEXT("Coach"), TEXT("Tail")};
	int32 Cut = 0;
	for (int32 Index = 0; Index < int32(UE_ARRAY_COUNT(Cars)); ++Index)
	{
		const auto Parts = Train->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Cars[Index]);
		const auto* Car = Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
		if (!Car || !Car->IsRegistered() || !Car->GetStaticMesh())
		{
			return -1;
		}
		if (!Shown(Car))
		{
			Cut |= 1 << Index;
		}
		// Only the live car transform from this world is observed. Never drive the visual from the test.
		const FVector Expected(-10500., 1000. + Step * 43.75 - Index * 1000., 22.);
		if (Step < 240 && (!Car->GetComponentLocation().Equals(Expected, .1) || Car->GetForwardVector().Y < .999))
		{
			UE_LOG(LogTemp, Error, TEXT("GARDEN train seat=%d step=%lld car=%s expected=%s observed=%s"),
				Player.GetSeatId(), Step, *Cars[Index].ToString(), *Expected.ToString(), *Car->GetComponentLocation().ToString());
			return -1;
		}
	}
	return int32(Step) * 10000 + Cut;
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

	if (FParse::Param(FCommandLine::Get(), TEXT("RealmBayTrainPIE")))
	{
		const int32 Pose = ReadTrain(Player);
		return Pose < 0 ? -1 : Pose + (Local + 1) * 1000 + Visible * 100;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("RealmBayForestPIE")))
	{
		const int32 ForestCut = ReadForest(World);
		return ForestCut < 0 ? -1 : (Local + 1) * 1000 + Visible * 100 + ForestCut;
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
	const bool bForest = FParse::Param(FCommandLine::Get(), TEXT("RealmBayForestPIE"));
	const bool bTrain = FParse::Param(FCommandLine::Get(), TEXT("RealmBayTrainPIE"));
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 3
		|| (!bTrain && !bForest && !FParse::Param(FCommandLine::Get(), TEXT("RealmBayStationPIE"))))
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
	const double X = bForest ? -9700. : -10500.;
	const FVector Stops[] = {{X, FCString::Atod(*Args[1]), 0.}, {X, FCString::Atod(*Args[2]), 0.}};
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
