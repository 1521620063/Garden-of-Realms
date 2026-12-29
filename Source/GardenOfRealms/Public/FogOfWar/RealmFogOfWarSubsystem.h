#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "RealmFogOfWarSubsystem.generated.h"

class URealmCatalogAsset;

struct FRealmContact
{
	FVector Position = FVector::ZeroVector;
	int64 Step = 0;
	uint8 Layer = 0;
	bool bRemembered = false;
	bool bBuilding = false;
	bool bOwned = false;
	bool bConcealed = false;
	uint8 Owner = MAX_uint8;
};

struct FRealmObserver
{
	FVector Position;
	double Sight;
	double Detection;
	uint8 Layer;
};

struct FRealmVision
{
	TArray<FRealmObserver> Observers;
	TSet<FIntVector> History;
	TMap<uint32, FRealmContact> Markers;
};

UCLASS()
class GARDENOFREALMS_API URealmFogOfWarSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Configure(const URealmCatalogAsset* Data, uint8 SeatCount);
	bool Active() const { return !Views.IsEmpty(); }
	void Advance();
	void RefreshCurrent();
	bool CaptureVision(TArray<uint8>& Out) const;
	bool RestoreVision(const TArray<uint8>& Bytes);
	void ApplyView(const struct FRealmSeatView& View, const URealmCatalogAsset* Data);
	void SetConcealed(uint32 Id, bool bHidden);
	void Refresh(int64 Step, const TMap<uint32, uint8>& Layers);
	bool CanObserve(uint8 SeatId, uint32 EntityId) const;
	// Private sound cues and skill previews must use a current observer snapshot.
	TOptional<FVector> CuePosition(uint8 Seat, uint32 Id) const;
	bool Visible(uint8 Seat, FVector Position, uint8 Layer) const;
	bool Explored(uint8 Seat, FVector Position, uint8 Layer) const;
	const TMap<uint32, FRealmContact>& Contacts(uint8 Seat) const;

private:
	UPROPERTY(Transient)
	TObjectPtr<const URealmCatalogAsset> Catalog;
	TArray<FRealmVision> Views;
	TSet<uint32> Concealed;
	int64 CurrentStep = 0;
	bool Covered(uint8 Seat, FVector Point, uint8 Layer, bool bDetection) const;
};
