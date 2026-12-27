#pragma once

#include "Network/RealmSessionService.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RealmLanSessionService.generated.h"

UCLASS()
class GARDENOFREALMS_API URealmLanSessionService : public UGameInstanceSubsystem, public IRealmSessionService
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Host(int32 MaxSeats) override;
	virtual void Find() override;
	virtual void Join(const FString& Address) override;
	virtual void Leave() override;
	void Arrived();
	void HostAborted();
	void HostTravelFailed();
#if WITH_DEV_AUTOMATION_TESTS
	void TestIncompatibleJoin(const FString& Address) { Connect(Address, 0, 0); }
#endif
	ERealmSessionAction State() const { return Flow.State(); }
	bool ShouldReopenBrowser() const { return bRetry; }
	void DismissRetry() { bRetry = false; }
	int32 Capacity() const { return Seats; }
	const FString& Status() const { return Message; }
	const TArray<FRealmSessionRoom>& GetRooms() const { return Rooms; }

private:
	void Connect(const FString& Address, int32 Rules, int32 Content);
	bool Start(ERealmSessionAction Action);
	void Finish(ERealmSessionAction Action, bool bSuccess, const FString& Reason);
	void OnCreated(FName Name, bool bSuccess);
	void OnFound(bool bSuccess);
	void OnDestroyed(FName Name, bool bSuccess);
	void Unbind();
	void Failed(UWorld* World, const FString& Reason);

	FRealmSessionFlow Flow;
	int32 Seats = 0;
	bool bRetry = false;
	bool bFailedTravel = false;
	FString Message;
	TArray<FRealmSessionRoom> Rooms;
	TSharedPtr<class IOnlineSession, ESPMode::ThreadSafe> Sessions;
	TSharedPtr<class FOnlineSessionSearch> Search;
	FDelegateHandle CreateHandle;
	FDelegateHandle FindHandle;
	FDelegateHandle NetworkHandle;
	FDelegateHandle TravelHandle;
};
