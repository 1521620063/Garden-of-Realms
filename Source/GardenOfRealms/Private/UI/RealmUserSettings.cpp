#include "UI/RealmUserSettings.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
constexpr const TCHAR* Section = TEXT("Realm");

bool Bindable(const FKey& Key)
{
	const FString Name = Key.ToString();
	return Name.Len() == 1 && Name[0] >= 'A' && Name[0] <= 'Z' && Key != EKeys::W && Key != EKeys::D;
}

bool ValidBindings(const FRealmLocalOptions& O)
{
	return Bindable(O.AttackMove) && Bindable(O.Stop) && Bindable(O.Guard)
		&& O.AttackMove != O.Stop && O.Stop != O.Guard && O.Guard != O.AttackMove;
}
}

FString URealmUserSettings::LocalPath()
{
#if WITH_DEV_AUTOMATION_TESTS
	FString Profile;
	FGuid Id;
	if (FParse::Value(FCommandLine::Get(), TEXT("RealmTestOptions="), Profile) && FGuid::Parse(Profile, Id))
	{
		return FPaths::ProjectSavedDir() / (TEXT("OptionsTest-") + Id.ToString() + TEXT(".ini"));
	}
#endif
	return FPaths::GeneratedConfigDir() / TEXT("RealmOptions.ini");
}

void URealmUserSettings::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ReadOptions(LocalPath());
}

const FRealmLocalOptions& URealmUserSettings::For(const UWorld* World)
{
	const auto* Instance = World ? World->GetGameInstance() : nullptr;
	const auto* Settings = Instance ? Instance->GetSubsystem<URealmUserSettings>() : nullptr;
	static const FRealmLocalOptions Defaults;
	return Settings ? Settings->Options : Defaults;
}

bool URealmUserSettings::TryBind(FName Action, FKey Key)
{
	FKey* Target = Action == TEXT("AttackMove") ? &Options.AttackMove :
		Action == TEXT("Stop") ? &Options.Stop : Action == TEXT("Guard") ? &Options.Guard : nullptr;
	if (!Target || !Bindable(Key) || (*Target != Key && Options.IsCommand(Key)))
	{
		return false;
	}
	*Target = Key;
	return true;
}

void URealmUserSettings::ResetInputDefaults()
{
	const FRealmLocalOptions Defaults;
	Options.AttackMove = Defaults.AttackMove;
	Options.Stop = Defaults.Stop;
	Options.Guard = Defaults.Guard;
	Options.CameraPercent = Defaults.CameraPercent;
	Options.bEdgeScroll = Defaults.bEdgeScroll;
}

bool URealmUserSettings::ReadOptions(const FString& Path)
{
	if (!IFileManager::Get().FileExists(*Path))
	{
		return false;
	}
	FConfigFile File;
	File.Read(Path);
	if (!File.Contains(Section))
	{
		return false;
	}
	FRealmLocalOptions Next;
	auto ReadKey = [&](const TCHAR* Name, FKey& Key)
	{
		FString Value;
		if (File.GetString(Section, Name, Value))
		{
			Key = FKey(FName(*Value));
		}
	};
	ReadKey(TEXT("AttackMove"), Next.AttackMove);
	ReadKey(TEXT("Stop"), Next.Stop);
	ReadKey(TEXT("Guard"), Next.Guard);
	if (!ValidBindings(Next))
	{
		Next = FRealmLocalOptions();
	}
	auto ReadNumber = [&](const TCHAR* Name, int32& Value, int32 Min = 0, int32 Max = 100)
	{
		int32 Number;
		if (File.GetInt(Section, Name, Number) && Number >= Min && Number <= Max)
		{
			Value = Number;
		}
	};
	ReadNumber(TEXT("CameraPercent"), Next.CameraPercent, 50, 200);
	ReadNumber(TEXT("Music"), Next.Music);
	ReadNumber(TEXT("Effects"), Next.Effects);
	ReadNumber(TEXT("Voice"), Next.Voice);
	ReadNumber(TEXT("Ambience"), Next.Ambience);
	File.GetBool(Section, TEXT("EdgeScroll"), Next.bEdgeScroll);
	File.GetBool(Section, TEXT("ShowTips"), Next.bShowTips);
	File.GetBool(Section, TEXT("ColorAssist"), Next.bColorAssist);
	File.GetBool(Section, TEXT("ReduceMotion"), Next.bReduceMotion);
	File.GetBool(Section, TEXT("ReduceFlashes"), Next.bReduceFlashes);
	File.GetBool(Section, TEXT("Muted"), Next.bMuted);
	Options = Next;
	return true;
}

bool URealmUserSettings::SaveOptions(const FString& Path) const
{
	if (!ValidBindings(Options))
	{
		return false;
	}
	FConfigFile File;
	File.SetString(Section, TEXT("AttackMove"), *Options.AttackMove.ToString());
	File.SetString(Section, TEXT("Stop"), *Options.Stop.ToString());
	File.SetString(Section, TEXT("Guard"), *Options.Guard.ToString());
	File.SetString(Section, TEXT("CameraPercent"), *FString::FromInt(Options.CameraPercent));
	File.SetString(Section, TEXT("Music"), *FString::FromInt(Options.Music));
	File.SetString(Section, TEXT("Effects"), *FString::FromInt(Options.Effects));
	File.SetString(Section, TEXT("Voice"), *FString::FromInt(Options.Voice));
	File.SetString(Section, TEXT("Ambience"), *FString::FromInt(Options.Ambience));
	File.SetBool(Section, TEXT("EdgeScroll"), Options.bEdgeScroll);
	File.SetBool(Section, TEXT("ShowTips"), Options.bShowTips);
	File.SetBool(Section, TEXT("ColorAssist"), Options.bColorAssist);
	File.SetBool(Section, TEXT("ReduceMotion"), Options.bReduceMotion);
	File.SetBool(Section, TEXT("ReduceFlashes"), Options.bReduceFlashes);
	File.SetBool(Section, TEXT("Muted"), Options.bMuted);
	return File.Write(Path, false);
}
