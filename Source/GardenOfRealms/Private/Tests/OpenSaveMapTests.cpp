#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmMatchTravel.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenSaveMap, "GardenOfRealms.OpenMap.Save.MapIdentityAndEdges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenSaveMap::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (int32 Count = 2; Count <= MaxRealmSeats; ++Count)
	{
		const auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), Count, TEXT("FED"), Count - 1, 791);
		FRealmLayoutData Layout;
		FOfflineWorld Live(*Data);
		if (!TestTrue(TEXT("Load the full-size field"), URealmLayout::LoadForMatch(Config, Layout)
			&& Layout.HalfExtent == 60000. && Live.Start(Config)))
		{
			return false;
		}
		const auto* Registry = Live.World->GetSubsystem<URealmEntityRegistry>();
		const auto Workers = Live.Match.Harvest.GetWorkers(0);
		if (!TestTrue(TEXT("Starting collector"), !Workers.IsEmpty() && Registry->Find(Workers[0])))
		{
			return false;
		}
		const uint32 Id = Workers[0];
		const FVector Edge(Layout.HalfExtent - 100., 0., 0.);
		auto* Worker = Registry->Find(Id);
		Worker->SetActorLocation(Edge);
		Live.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		Live.Nav->Step();

		const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
		ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
		FText Error;
		FRealmOfflineSnapshot Save, Read;
		if (!TestTrue(TEXT("Capture at the far edge"), Live.Match.Capture(Config, Save))
			|| !TestTrue(TEXT("Write and read a private slot"), FRealmSaveGame::Write(Slot, Save, Error)
				&& FRealmSaveGame::Read(Slot, Read, Error))
			|| !TestTrue(TEXT("Map and layout survive serialization"), Read.Match.MapId == TEXT("OPEN")
				&& Read.Match.LayoutId == Config.LayoutId && Read.Simulation == Save.Simulation))
		{
			return false;
		}
		FOfflineWorld Restored(*Data);
		if (!TestTrue(TEXT("Restore ground navigation without a tide"), Restored.Match.RestoreFresh(Read)
			&& Restored.Nav->Bay() && Restored.Nav->Bay()->IsOpenField() && !Restored.Nav->Bay()->IsOldRoadOpen()
			&& Restored.Nav->Bay()->MapHalfExtent() == Layout.HalfExtent))
		{
			return false;
		}
		const auto* Resumed = Restored.World->GetSubsystem<URealmEntityRegistry>()->Find(Id);
		TestTrue(TEXT("Collector and sight restored"), Resumed && Resumed->GetActorLocation().Equals(Worker->GetActorLocation())
			&& Restored.World->GetSubsystem<URealmFogOfWarSubsystem>()->Explored(0, Edge, 0));

		Read.Match.MapId = TEXT("BAY");
		Read.Match.LayoutId = FName(*FString::Printf(TEXT("BAY_%d"), Count));
		TestFalse(TEXT("Do not interpret the field as BAY"), FRealmMatchSnapshot::Validate(*Data, Read));
		Worker->SetActorLocation(FVector(Layout.HalfExtent + 1., 0., 0.));
		TestFalse(TEXT("Reject an out-of-bounds actor"), Live.Match.Capture(Config, Save));
	}
	return true;
}

#endif
