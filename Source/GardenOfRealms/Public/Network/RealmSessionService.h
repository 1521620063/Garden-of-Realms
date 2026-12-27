#pragma once

#include "Core/RealmTypes.h"

enum class ERealmSessionAction : uint8
{
	Idle, Host, Find, Join, Leave, Room
};

struct FRealmSessionRoom
{
	FString Address;
	int32 MaxSeats = 0;
	int32 RulesVersion = 0;
	int32 ContentRevision = 0;
	bool Compatible() const;
};

struct FRealmSessionResult
{
	ERealmSessionAction Action;
	bool bSuccess;
	FString Message;
	TArray<FRealmSessionRoom> Rooms;
};

class GARDENOFREALMS_API IRealmSessionService
{
public:
	virtual ~IRealmSessionService() = default;
	virtual void Host(int32 MaxSeats) = 0;
	virtual void Find() = 0;
	virtual void Join(const FString& Address) = 0;
	virtual void Leave() = 0;
	DECLARE_MULTICAST_DELEGATE_OneParam(FCompleted, const FRealmSessionResult&);
	FCompleted Completed;
};

struct GARDENOFREALMS_API FRealmSessionFlow
{
	bool Begin(ERealmSessionAction Operation);
	bool Finish(ERealmSessionAction Operation, bool bSuccess);
	ERealmSessionAction State() const { return Current; }
	static bool Accepts(const FString& Options);
	static FString Endpoint(const FString& Input);

private:
	ERealmSessionAction Current = ERealmSessionAction::Idle;
};
