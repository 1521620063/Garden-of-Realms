#include "SaveGame/RealmSaveGame.h"

#include "Core/RealmMatchRules.h"
#include "HAL/FileManager.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
constexpr uint32 Signature = 0x31524F47; // GOR1
constexpr uint32 Format = 2;
constexpr int32 MaxPayload = 64 * 1024 * 1024;
const FName Factions[] = {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR"), TEXT("NGT")};

bool ValidSlot(const FString& Slot)
{
	FGuid Id;
	return Slot == TEXT("RealmOffline") || (Slot.StartsWith(TEXT("RealmOffline_"), ESearchCase::CaseSensitive)
		&& FGuid::ParseExact(Slot.Mid(13), EGuidFormats::Digits, Id));
}

FString SavePath(const FString& Slot, bool bPrevious)
{
	return FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + (bPrevious ? TEXT("_Previous.sav") : TEXT(".sav")));
}

bool Offline(const FRealmMatchConfig& Config)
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

// Version 2 records the battlefield explicitly. Version 1 had no map identifier.
// Store fixed identifiers so a damaged file cannot allocate names or arbitrary arrays.
bool Header(FArchive& Ar, FRealmMatchConfig& Config, int64& Step, int32& Size)
{
	uint32 Magic = Signature;
	uint32 Version = Format;
	uint8 Count = Config.Seats.Num();
	uint8 Field = Config.MapId == TEXT("OPEN") ? 1 : 0;
	Ar << Magic << Version << Config.RulesVersion << Config.ContentRevision << Config.Seed << Step << Size << Count << Field;
	if (Ar.IsError() || Magic != Signature || Version != Format || Field > 1 || Count < 2 || Count > MaxRealmSeats
		|| Step < 0 || Size <= 0 || Size > MaxPayload)
	{
		return false;
	}
	if (Ar.IsLoading())
	{
		Config.MapId = Field ? TEXT("OPEN") : TEXT("BAY");
		Config.LayoutId = FName(*FString::Printf(TEXT("%s_%d"), *Config.MapId.ToString(), Count));
		Config.Seats.SetNum(Count);
	}
	for (auto& Seat : Config.Seats)
	{
		uint8 Faction = 0;
		if (Ar.IsSaving())
		{
			while (Faction < UE_ARRAY_COUNT(Factions) && Factions[Faction] != Seat.CivilizationId)
			{
				++Faction;
			}
		}
		uint8 Controller = uint8(Seat.ControllerKind);
		uint8 Difficulty = uint8(Seat.Difficulty);
		uint8 Ready = Seat.bReady;
		Ar << Seat.SeatId << Seat.SpawnIndex << Faction << Controller << Difficulty << Ready;
		if (Ar.IsError() || Faction >= UE_ARRAY_COUNT(Factions) || Ready > 1)
		{
			return false;
		}
		Seat.CivilizationId = Factions[Faction];
		Seat.ControllerKind = ERealmControllerKind(Controller);
		Seat.Difficulty = ERealmAIDifficulty(Difficulty);
		Seat.bReady = Ready != 0;
	}
	return Offline(Config);
}

bool LoadBytes(const FString& Path, TArray<uint8>& Bytes)
{
	TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path, FILEREAD_Silent));
	if (!Reader || Reader->TotalSize() < 0 || Reader->TotalSize() > MaxPayload + 128)
	{
		return false;
	}
	Bytes.SetNumUninitialized(int32(Reader->TotalSize()));
	Reader->Serialize(Bytes.GetData(), Bytes.Num());
	return Reader->Close() && !Reader->IsError();
}

bool Decode(const TArray<uint8>& Bytes, FRealmOfflineSnapshot& Out, FText& Error)
{
	if (Bytes.Num() < 4)
	{
		return false;
	}
	FMemoryReader Reader(Bytes, true);
	uint32 Check = 0;
	Reader << Check;
	if (Reader.IsError() || Check != FCrc::MemCrc32(Bytes.GetData() + 4, Bytes.Num() - 4))
	{
		return false;
	}
	FRealmOfflineSnapshot Temp;
	int32 Size = 0;
	if (!Header(Reader, Temp.Match, Temp.Step, Size) || Reader.TotalSize() - Reader.Tell() != Size)
	{
		if (Temp.Match.RulesVersion != RealmRulesVersion || Temp.Match.ContentRevision != RealmContentRevision)
		{
			Error = FText::FromString(TEXT("存档的规则或内容版本不兼容，原档已保留。"));
		}
		return false;
	}
	Temp.Simulation.Append(Bytes.GetData() + Reader.Tell(), Size);
	Out = MoveTemp(Temp);
	Error = FText::GetEmpty();
	return true;
}

bool ReplaceVerified(const FString& Path, const FString& Backup, const TArray<uint8>& Bytes)
{
	const FString Temp = Path + TEXT(".") + FGuid::NewGuid().ToString() + TEXT(".tmp");
	ON_SCOPE_EXIT
	{
		IFileManager::Get().Delete(*Temp, false, false, true);
	};
	TArray<uint8> Copy;
	FRealmOfflineSnapshot Verified;
	FText Error;
	if (!FFileHelper::SaveArrayToFile(Bytes, *Temp) || !LoadBytes(Temp, Copy)
		|| Copy != Bytes || !Decode(Copy, Verified, Error))
	{
		return false;
	}
#if PLATFORM_WINDOWS
	// IFileManager::Move with replacement deletes the destination before moving.
	auto& Files = IFileManager::Get();
	const auto Source = Files.ConvertToAbsolutePathForExternalAppForWrite(*Temp);
	const auto Dest = Files.ConvertToAbsolutePathForExternalAppForWrite(*Path);
	if (!Backup.IsEmpty())
	{
		const auto Previous = Files.ConvertToAbsolutePathForExternalAppForWrite(*Backup);
		return ::ReplaceFileW(*Dest, *Source, *Previous, 0, nullptr, nullptr) != 0;
	}
	return ::MoveFileExW(*Source, *Dest, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
	return false;
#endif
}
}

bool FRealmSaveGame::Write(const FString& Slot, const FRealmOfflineSnapshot& Snapshot, FText& Error)
{
	Error = FText::FromString(TEXT("无法保存当前单机会战。"));
	auto Config = Snapshot.Match;
	int64 Step = Snapshot.Step;
	int32 Size = Snapshot.Simulation.Num();
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	uint32 Check = 0;
	Writer << Check;
	if (!ValidSlot(Slot) || !Offline(Config) || !Header(Writer, Config, Step, Size))
	{
		return false;
	}
	Bytes.Append(Snapshot.Simulation);
	Check = FCrc::MemCrc32(Bytes.GetData() + 4, Bytes.Num() - 4);
	Writer.Seek(0);
	Writer << Check;
	const FString Path = SavePath(Slot, false);
	FString Backup;
	if (IFileManager::Get().FileExists(*Path))
	{
		TArray<uint8> Old;
		FRealmOfflineSnapshot Current;
		FText Reason;
		if (IFileManager::Get().IsReadOnly(*Path) || !LoadBytes(Path, Old))
		{
			return false;
		}
		if (Decode(Old, Current, Reason))
		{
			Backup = SavePath(Slot, true);
			if (IFileManager::Get().FileExists(*Backup) && IFileManager::Get().IsReadOnly(*Backup))
			{
				return false;
			}
		}
	}
	if (!ReplaceVerified(Path, Backup, Bytes))
	{
		return false;
	}
	Error = FText::GetEmpty();
	return true;
}

bool FRealmSaveGame::Read(const FString& Slot, FRealmOfflineSnapshot& Out, FText& Error, bool bPrevious)
{
	Error = FText::FromString(TEXT("找不到单机存档。"));
	if (!ValidSlot(Slot))
	{
		return false;
	}
	const FString Path = SavePath(Slot, bPrevious);
	if (!IFileManager::Get().FileExists(*Path))
	{
		return false;
	}
	Error = FText::FromString(TEXT("单机存档损坏或格式不支持，原档已保留。"));
	TArray<uint8> Bytes;
	return LoadBytes(Path, Bytes) && Decode(Bytes, Out, Error);
}
