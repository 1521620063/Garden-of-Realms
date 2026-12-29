#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RealmUserSettings.generated.h"

struct FRealmLocalOptions
{
	FKey AttackMove = EKeys::A;
	FKey Stop = EKeys::S;
	FKey Guard = EKeys::H;
	int32 CameraPercent = 100;
	bool bEdgeScroll = true;
	bool bShowTips = true;
	bool bReduceFlashes = false;
	bool bReduceMotion = false;
	bool bColorAssist = false;
	bool bMuted = false;
	int32 Music = 80;
	int32 Effects = 100;
	int32 Voice = 100;
	int32 Ambience = 80;

	float Gain(int32 FRealmLocalOptions::*Group) const
	{
		return bMuted ? 0.f : FMath::Clamp(this->*Group, 0, 100) / 100.f;
	}

	bool IsCommand(FKey Key) const { return Key == AttackMove || Key == Stop || Key == Guard; }
};

UCLASS()
class GARDENOFREALMS_API URealmUserSettings : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	static const FRealmLocalOptions& For(const UWorld* World);
	bool TryBind(FName Action, FKey Key);
	void ResetInputDefaults();
	bool ReadOptions(const FString& Path);
	bool SaveOptions(const FString& Path) const;
	static FString LocalPath();
	FSimpleMulticastDelegate OnOptionsApplied;
	FRealmLocalOptions Options;
};
