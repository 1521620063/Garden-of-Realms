#include "Core/RealmMatchTravel.h"
#include "Core/RealmMatchRules.h"

#include "Kismet/GameplayStatics.h"

bool URealmMatchTravel::LaunchBayPreview(int32 Count, bool bWorkshop)
{
#if !UE_BUILD_SHIPPING
	if ((Count == 2 || Count == 5) && GetWorld() && GetWorld()->GetNetMode() == NM_Standalone
		&& UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_Boot"))
	{
		FRealmMatchConfig Config;
		Config.MapId = TEXT("BAY");
		Config.LayoutId = Count == 2 ? TEXT("BAY_2") : TEXT("BAY_5");
		Config.Seats.SetNum(Count);
		const FName Civs[] = {TEXT("FED"), TEXT("EMR"), TEXT("ARC"), TEXT("TAI"), TEXT("NGT")};
		for (auto& Seat : Config.Seats)
		{
			Seat.CivilizationId = Civs[Seat.SeatId];
			Seat.ControllerKind = Seat.SeatId == 0 ? ERealmControllerKind::Human : ERealmControllerKind::AI;
			Seat.bReady = true;
		}
		if (bWorkshop)
		{
			Swap(Config.Seats[0].CivilizationId, Config.Seats[1].CivilizationId);
		}
		Prepare(Config);
		bWorkshopPreview = bWorkshop;
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_BAY"));
		return true;
	}
#endif
	return false;
}

TOptional<FRealmMatchConfig> URealmMatchTravel::Consume(const FString& LevelName, bool bCatalogValid)
{
	TOptional<FRealmMatchConfig> Candidate = MoveTemp(Pending);
	Pending.Reset();
	bWorkshopPreview = false;
	if (!bCatalogValid || !Candidate || FRealmMatchRules::Validate(*Candidate) != ERealmConfigResult::Valid
		|| !LevelName.Equals(TEXT("L_") + Candidate->MapId.ToString(), ESearchCase::IgnoreCase))
	{
		return {};
	}
	return Candidate;
}
