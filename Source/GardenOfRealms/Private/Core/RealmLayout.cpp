#include "Core/RealmLayout.h"

#include "Core/RealmMatchRules.h"

const URealmLayout* URealmLayout::LoadForMatch(const FRealmMatchConfig& Config, FRealmLayoutData& OutLayout)
{
	OutLayout = {};
	if (FRealmMatchRules::Validate(Config) != ERealmConfigResult::Valid)
	{
		return nullptr;
	}
	const FString Id = Config.LayoutId.ToString().ToUpper();
	const FString Path = FString::Printf(TEXT("/Game/Data/Maps/DA_%s.DA_%s"), *Id, *Id);
	const auto* Layout = LoadObject<URealmLayout>(nullptr, *Path, nullptr, LOAD_NoWarn);
	return Layout && Layout->Resolve(Config.MapId, Config.Seats.Num(), OutLayout) ? Layout : nullptr;
}

bool URealmLayout::Resolve(FName MapId, uint8 SeatCount, FRealmLayoutData& OutLayout) const
{
	// A failed switch must not leave resources from the previous layout active.
	OutLayout = {};
	static const TSet<FName> Maps{TEXT("BAY"), TEXT("VAL"), TEXT("SEA"), TEXT("SUN"), TEXT("STA")};
	if (SeatCount < 2 || SeatCount > 5 || !Maps.Contains(MapId)
		|| LayoutId != FName(*FString::Printf(TEXT("%s_%d"), *MapId.ToString(), SeatCount))
		|| !FMath::IsFinite(HalfExtent) || HalfExtent <= 0. || Starts.Num() != SeatCount
		|| NearMines.Num() != SeatCount || Expansions.Num() != SeatCount || RichMines.Num() != (SeatCount < 4 ? 1 : 2))
	{
		return false;
	}

	TArray<FVector> Sites;
	for (const auto* Group : {&Starts, &NearMines, &Expansions, &RichMines})
	{
		for (const FVector& Site : *Group)
		{
			if (Site.ContainsNaN() || FMath::Abs(Site.X) > HalfExtent || FMath::Abs(Site.Y) > HalfExtent
				|| Sites.ContainsByPredicate([&](const FVector& Other) { return Site.Equals(Other, 1.); }))
			{
				return false;
			}
			Sites.Add(Site);
		}
	}

	constexpr double ForestDistance = 6600.;
	TArray<FRealmLayoutWoodland> Woodlands;
	for (int32 Index = 0; Index < SeatCount; ++Index)
	{
		const FVector Delta = Expansions[Index] - Starts[Index];
		if (Delta.Size2D() <= ForestDistance)
		{
			return false;
		}
		const FVector Direction = Delta.GetSafeNormal2D();
		Woodlands.Add({Starts[Index] + Direction * ForestDistance, Direction});
	}
	OutLayout.HalfExtent = HalfExtent;
	OutLayout.Starts = Starts;
	OutLayout.NearMines = NearMines;
	OutLayout.Expansions = Expansions;
	OutLayout.RichMines = RichMines;
	OutLayout.Woodlands = MoveTemp(Woodlands);
	return true;
}
