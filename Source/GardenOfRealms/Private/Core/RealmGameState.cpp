#include "Core/RealmGameState.h"

#include "Core/RealmTypes.h"
#include "Commands/RealmPlayerController.h"
#include "Engine/GameInstance.h"
#include "Net/UnrealNetwork.h"

void ARealmGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARealmGameState, PublicBattle);
}

void ARealmGameState::OnRep_PublicBattle()
{
	Alive.Reset();
	Alive.Append(PublicBattle.Survivors);
	CurrentStep = PublicBattle.Step;
	OutAt.Reset();
	for (int32 Id = 0; Id < PublicBattle.EliminationSteps.Num(); ++Id)
	{
		if (PublicBattle.EliminationSteps[Id] > 0)
		{
			OutAt.Add(Id, PublicBattle.EliminationSteps[Id]);
		}
	}
	if (!bFinished && PublicBattle.bFinished)
	{
		bFinished = true;
		if (auto* Player = Cast<ARealmPlayerController>(GetGameInstance()->GetFirstLocalPlayerController()))
		{
			Player->ShowResult();
		}
	}
}

void ARealmGameState::FinalizeStep(int64 StepNumber, const TSet<uint8>& Lost)
{
	CurrentStep = StepNumber;
	for (uint8 Seat : Lost)
	{
		if (Alive.Remove(Seat))
		{
			OutAt.Add(Seat, StepNumber);
		}
	}
	bFinished = Alive.Num() <= 1;
	if (GetNetMode() == NM_ListenServer && (StepNumber == 1 || !Lost.IsEmpty() || StepNumber % 20 == 0))
	{
		PublicBattle.Survivors = Alive.Array();
		PublicBattle.EliminationSteps.Init(0, MaxRealmSeats);
		for (const auto& Pair : OutAt)
		{
			PublicBattle.EliminationSteps[Pair.Key] = Pair.Value;
		}
		PublicBattle.Step = StepNumber;
		PublicBattle.bFinished = bFinished;
		ForceNetUpdate();
	}
}

int32 ARealmGameState::Winner() const
{
	if (bFinished && Alive.Num() == 1)
	{
		return *Alive.CreateConstIterator();
	}
	return INDEX_NONE;
}
