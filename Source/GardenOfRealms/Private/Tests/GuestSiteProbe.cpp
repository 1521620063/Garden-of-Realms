#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmCatalogAsset.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Units/RealmUnit.h"

namespace
{
TAutoConsoleVariable<int32> GuestSiteX(TEXT("Realm.GuestSiteX"), -1, TEXT("PIE build point X in cm"));
TAutoConsoleVariable<int32> GuestSiteY(TEXT("Realm.GuestSiteY"), -1, TEXT("PIE build point Y in cm"));

void FindGuestSite(const TArray<FString>& Args, UWorld* World)
{
	GuestSiteX.AsVariable()->Set(-1, ECVF_SetByCode);
	GuestSiteY.AsVariable()->Set(-1, ECVF_SetByCode);
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || (Args[0] != TEXT("FED_B03") && Args[0] != TEXT("FED_B04")
			&& Args[0] != TEXT("FED_B05") && Args[0] != TEXT("FED_B06")
			&& Args[0] != TEXT("FED_B08") && Args[0] != TEXT("FED_B09") && Args[0] != TEXT("FED_B10")))
	{
		return;
	}
	const auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	const FName Kind(*Args[0]);
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("FED_B01"))
		{
			continue;
		}
		const FIntPoint Home = FRealmPlacement::Snap(It->GetActorLocation());
		if (Kind == TEXT("FED_B10"))
		{
			TArray<FIntPoint> Sites;
			Rules.ExpansionSites().GetKeys(Sites);
			Sites.Sort([Home](FIntPoint A, FIntPoint B)
			{
				return (A - Home).SizeSquared() < (B - Home).SizeSquared();
			});
			for (TActorIterator<ARealmUnit> Unit(World); Unit; ++Unit)
			{
				if (Unit->GetOwnerSeat() != 1 || Unit->GetDefinitionId() != TEXT("FED_U02"))
				{
					continue;
				}
				auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
				const auto Start = Unit->GetActorLocation();
				for (const auto Cell : Sites)
				{
					const auto Point = FRealmPlacement::Center(Cell);
					Unit->SetActorLocation(Point + FVector(0.,800.,0.));
					Fog->RefreshCurrent();
					if (Rules.Check(1, Kind, Cell) == ERealmPlacementResult::Allowed)
					{
						GuestSiteX.AsVariable()->Set(static_cast<int32>(Point.X), ECVF_SetByCode);
						GuestSiteY.AsVariable()->Set(static_cast<int32>(Point.Y), ECVF_SetByCode);
						return;
					}
				}
				Unit->SetActorLocation(Start);
				Fog->RefreshCurrent();
				return;
			}
			return;
		}
		const int32 Side = Kind == TEXT("FED_B03") ? -1 : 1;
		for (int32 X : {7, 8, 9, 6, 10, 11, 12, 5, 4, -7, -8, -9, -6, -10})
		{
			for (int32 Y : {-7, 6, -5, 4, -3, 2, 0, -9, 8, -10, 10, -11, 11})
			{
				const auto Cell = Home + FIntPoint(Side * X, Y);
				if (Rules.Check(1, Kind, Cell) == ERealmPlacementResult::Allowed)
				{
					const auto Point = FRealmPlacement::Center(Cell);
					GuestSiteX.AsVariable()->Set(static_cast<int32>(Point.X), ECVF_SetByCode);
					GuestSiteY.AsVariable()->Set(static_cast<int32>(Point.Y), ECVF_SetByCode);
					return;
				}
			}
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs GuestSiteProbe(TEXT("Realm.TestGuestSite"), TEXT("Find a legal guest construction cell in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FindGuestSite));

void StageOutpostContact(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || (Args[0] != TEXT("1200") && Args[0] != TEXT("1201")))
	{
		return;
	}
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("FED_B10"))
		{
			continue;
		}
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		bool bPlaced = false;
		for (TActorIterator<ARealmUnit> Unit(World); Unit; ++Unit)
		{
			if (Unit->GetOwnerSeat() == 1 && Unit->GetDefinitionId() == TEXT("FED_U02"))
			{
				Unit->SetActorLocation(It->GetActorLocation() + FVector(0.,3500.,0.));
			}
			if (!bPlaced && Unit->GetOwnerSeat() == 0 && Unit->GetDefinitionId() == TEXT("NGT_U01"))
			{
				Unit->SetActorLocation(It->GetActorLocation() + FVector(FCString::Atoi(*Args[0]),0.,0.));
				Fog->SetConcealed(Unit->GetEntityId(), true);
				bPlaced = true;
			}
		}
		Fog->RefreshCurrent();
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs OutpostContactProbe(TEXT("Realm.TestOutpostContact"), TEXT("Stage a concealed host worker near a guest outpost in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StageOutpostContact));

void StageHostAircraft(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("FED_B09"))
		{
			TArray<FString> Errors;
			const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
			if (!Data)
			{
				return;
			}
			const FVector At = It->GetActorLocation() + FVector(0.,1120.,1200.);
			if (auto* Plane = World->SpawnActor<ARealmUnit>(At, FRotator::ZeroRotator))
			{
				Plane->Initialize(0, TEXT("NGT_U10"));
				Plane->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("NGT_U10")).Health);
				FRealmBlockout::Dress(Plane, Data);
				World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			}
			return;
		}
	}
}

FAutoConsoleCommandWithWorld HostAircraftProbe(TEXT("Realm.TestHostAircraft"), TEXT("Stage an opposing aircraft near guest air defense in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageHostAircraft));
}

#endif
