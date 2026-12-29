#if WITH_DEV_AUTOMATION_TESTS

#include "SaveGame/RealmSaveGame.h"
#include "Core/RealmMatchTravel.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Crc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveRoundTrip, "GardenOfRealms.Save.RoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveRoundTrip::RunTest(const FString& Parameters)
{
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	FText Error;
	FRealmOfflineSnapshot Loaded;
	Loaded.Step = 47;
	TestTrue(TEXT("Missing slot leaves destination untouched"),
		!FRealmSaveGame::Read(Slot, Loaded, Error) && !Error.IsEmpty() && Loaded.Step == 47);
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(Slot + TEXT("_Previous"), 0);
	};

	FRealmOfflineSnapshot Input;
	Input.Simulation = {0, 4, 255, 83};
	for (int32 Count = 2; Count <= MaxRealmSeats; ++Count)
	{
		Input.Match = URealmMatchTravel::Skirmish(TEXT("BAY"), Count, TEXT("NGT"), Count - 1, -782);
		Input.Match.Seats[1].Difficulty = ERealmAIDifficulty::Hard;
		Input.Step = 3600 + Count;
		Input.Simulation[0] = Count;
		if (!TestTrue(TEXT("Write isolated slot"), FRealmSaveGame::Write(Slot, Input, Error) && Error.IsEmpty())
			|| !TestTrue(TEXT("Read saved layout"), FRealmSaveGame::Read(Slot, Loaded, Error)
				&& Loaded.Match.Seats.Num() == Count && Error.IsEmpty()))
		{
			return false;
		}
		TestTrue(TEXT("RoundTrip"), Loaded.Step == Input.Step && Loaded.Simulation == Input.Simulation
			&& Loaded.Match.Seed == Input.Match.Seed && Loaded.Match.LayoutId == Input.Match.LayoutId
			&& Loaded.Match.MapId == TEXT("BAY"));
		for (int32 I = 0; I < Count; ++I)
		{
			const auto& A = Input.Match.Seats[I];
			const auto& B = Loaded.Match.Seats[I];
			TestTrue(TEXT("Preserve seats"), A.SeatId == B.SeatId && A.SpawnIndex == B.SpawnIndex
				&& A.ControllerKind == B.ControllerKind && A.CivilizationId == B.CivilizationId
				&& A.Difficulty == B.Difficulty && A.bReady == B.bReady);
		}
	}
	TArray<uint8> Good;
	if (!TestTrue(TEXT("Inspect actual save file"), UGameplayStatics::LoadDataFromSlot(Good, Slot, 0) && Good.Num() > 36))
	{
		return false;
	}
	auto Reject = [&](const FRealmOfflineSnapshot& Invalid)
	{
		TArray<uint8> Bytes;
		TestTrue(TEXT("Invalid candidate preserves current file"), !FRealmSaveGame::Write(Slot, Invalid, Error)
			&& !Error.IsEmpty() && UGameplayStatics::LoadDataFromSlot(Bytes, Slot, 0) && Bytes == Good);
	};
	auto Invalid = Input;
	Invalid.Match.RulesVersion++;
	Reject(Invalid);
	Invalid = Input;
	Invalid.Match.ContentRevision++;
	Reject(Invalid);
	Invalid = Input;
	Invalid.Match.Seats[1].ControllerKind = ERealmControllerKind::Human;
	Reject(Invalid);
	Invalid = Input;
	Invalid.Match.Seats[1].CivilizationId = Invalid.Match.Seats[0].CivilizationId;
	Reject(Invalid);
	Invalid = Input;
	Invalid.Match.Seats[1].SpawnIndex = Invalid.Match.Seats[0].SpawnIndex;
	Reject(Invalid);
	Invalid = Input;
	Invalid.Simulation.Reset();
	Reject(Invalid);
	Invalid = Input;
	Invalid.Match.MapId = TEXT("SEA");
	Reject(Invalid);
	Invalid = Input;
	Invalid.Step = -1;
	Reject(Invalid);
	TestFalse(TEXT("Reject invalid slot path"), FRealmSaveGame::Write(TEXT("../RealmOffline"), Input, Error));

	const FString File = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav"));
	auto& Files = FPlatformFileManager::Get().GetPlatformFile();
	if (TestTrue(TEXT("Lock current save"), Files.SetReadOnly(*File, true)))
	{
		ON_SCOPE_EXIT { Files.SetReadOnly(*File, false); };
		Invalid = Input;
		++Invalid.Step;
		Reject(Invalid);
	}

	auto Corrupt = [&](const TArray<uint8>& Bytes)
	{
		TArray<uint8> After;
		TestTrue(TEXT("Damage only the test slot"), UGameplayStatics::SaveDataToSlot(Bytes, Slot, 0));
		TestTrue(TEXT("Reject corruption without changing destination or file"),
			!FRealmSaveGame::Read(Slot, Loaded, Error) && !Error.IsEmpty()
			&& Loaded.Step == Input.Step && Loaded.Simulation == Input.Simulation
			&& UGameplayStatics::LoadDataFromSlot(After, Slot, 0) && After == Bytes);
	};
	// Valid checksum, incompatible rules / content, or impossible payload length.
	for (int32 Offset : {12, 16, 32})
	{
		auto Other = Good;
		Other[Offset] ^= 1;
		const uint32 Crc = FCrc::MemCrc32(Other.GetData() + 4, Other.Num() - 4);
		FMemory::Memcpy(Other.GetData(), &Crc, sizeof(Crc));
		Corrupt(Other);
		if (Offset != 32)
		{
			TestTrue(TEXT("Explain incompatible version"), Error.ToString().Contains(TEXT("版本")));
		}
	}
	auto Damaged = Good;
	Damaged.Last() ^= 1;
	Corrupt(Damaged);
	Damaged = Good;
	Damaged.Add(0);
	Corrupt(Damaged);
	Corrupt({1, 2, 3});
	FRealmOfflineSnapshot Previous;
	TestTrue(TEXT("Recover last verified generation"), FRealmSaveGame::Read(Slot, Previous, Error, true)
		&& Previous.Step == 3604 && Previous.Match.Seats.Num() == 4 && Previous.Simulation.Num() == 4
		&& Previous.Simulation[0] == 4);
	TestTrue(TEXT("New write keeps a readable backup even after corruption"),
		FRealmSaveGame::Write(Slot, Input, Error) && FRealmSaveGame::Read(Slot, Previous, Error, true)
		&& Previous.Step == 3604 && FRealmSaveGame::Read(Slot, Loaded, Error) && Loaded.Step == 3605);
	return true;
}

#endif
