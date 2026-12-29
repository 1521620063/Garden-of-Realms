#include "Core/RealmMatchSummary.h"

#include "Core/RealmGameState.h"
#include "Core/RealmTypes.h"

FRealmMatchSummary BuildSummary(const ARealmGameState& State)
{
	FRealmMatchSummary Result;
	if (!State.IsFinished())
	{
		Result.Outcome = TEXT("会战未结算");
		return Result;
	}
	Result.Winner = State.Winner();
	Result.bDraw = State.IsDraw();
	TArray<FString> Drawn;
	TMap<int64, TArray<FString>> Losses;
	for (uint8 Id = 0; Id < MaxRealmSeats; ++Id)
	{
		if (State.IsAlive(Id) || State.Eliminated(Id))
		{
			Result.SurvivalSteps.Add(Id, State.TimePlayed(Id));
		}
		if (State.Drew(Id))
		{
			Drawn.Add(FString::FromInt(Id + 1));
		}
		else if (State.Eliminated(Id))
		{
			Losses.FindOrAdd(State.TimePlayed(Id)).Add(FString::FromInt(Id + 1));
		}
	}
	Result.Outcome = Result.bDraw
		? FString::Printf(TEXT("第 %s 席平局"), *FString::Join(Drawn, TEXT("、")))
		: FString::Printf(TEXT("第 %d 席获胜"), Result.Winner + 1);
	Losses.KeySort([](int64 A, int64 B) { return A < B; });
	TArray<FString> Groups;
	for (const auto& Loss : Losses)
	{
		Groups.Add(FString::Join(Loss.Value, TEXT("、")));
	}
	Result.LossOrder = FString::Join(Groups, TEXT(" → "));
	return Result;
}
