#pragma once

#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "RealmEntity.generated.h"

UCLASS(Abstract)
class GARDENOFREALMS_API ARealmEntity : public AActor
{
	GENERATED_BODY()

public:
	ARealmEntity();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	uint32 Initialize(uint8 Seat, FName Definition);
	uint32 GetEntityId() const { return EntityId; }
	uint8 GetOwnerSeat() const { return OwnerSeat; }
	FName GetDefinitionId() const { return DefinitionId; }
	void SetVisibleTo(uint8 Seat, bool bVisible);
	bool IsVisibleTo(uint8 Seat) const;
	double GetPickHeight() const { return PickHeight; }
	double GetPickRadius() const { return PickRadius; }

protected:
	uint32 RegisterEntity(uint8 Seat, FName Definition);
	double PickHeight = 0.;
	double PickRadius = 0.;

private:
	friend struct FRealmEntitySnapshot;
	friend class URealmEntityRegistry;
	uint32 EntityId = 0;
	uint8 OwnerSeat = MAX_uint8;
	uint8 VisibleSeats = 0;
	FName DefinitionId;
};

UCLASS()
class GARDENOFREALMS_API URealmEntityRegistry : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	ARealmEntity* Find(uint32 Id) const;
	TArray<uint32> VisibleIds(uint8 Seat) const;
	TArray<uint32> OwnedIds(uint8 Seat) const;
	void ApplyView(const struct FRealmSeatView& View, const class URealmCatalogAsset* Data);

private:
	friend struct FRealmEntitySnapshot;
	friend class ARealmEntity;
	friend class URealmFogOfWarSubsystem;
	friend class URealmProductionComponent;
	friend struct FRealmMobileWorkshop;
	friend struct FRealmCultivation;
	uint32 NextId = 1;
	TMap<uint32, TWeakObjectPtr<ARealmEntity>> Entities;
};
