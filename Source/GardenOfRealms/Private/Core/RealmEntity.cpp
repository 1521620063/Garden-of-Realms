#include "Core/RealmEntity.h"

#include "Core/RealmTypes.h"
#include "Commands/RealmOrderRouter.h"

ARealmEntity::ARealmEntity()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));
}

uint32 ARealmEntity::Initialize(uint8 Seat, FName Definition)
{
	return Seat < MaxRealmSeats ? RegisterEntity(Seat, Definition) : 0;
}

uint32 ARealmEntity::RegisterEntity(uint8 Seat, FName Definition)
{
	auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	if (!Registry || !HasAuthority() || IsActorBeingDestroyed() || EntityId != 0
		|| Definition.IsNone() || Registry->NextId == 0)
	{
		return 0;
	}
	OwnerSeat = Seat;
	DefinitionId = Definition;
	EntityId = Registry->NextId++;
	Registry->Entities.Add(EntityId, this);
	SetVisibleTo(Seat, true);
	return EntityId;
}

void ARealmEntity::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>())
	{
		Registry->Entities.Remove(EntityId);
	}
	if (auto* Router = GetWorld()->GetSubsystem<URealmOrderRouter>())
	{
		Router->Retire(EntityId);
	}
	Super::EndPlay(Reason);
}

void ARealmEntity::SetVisibleTo(uint8 Seat, bool bVisible)
{
	if (Seat < MaxRealmSeats)
	{
		const uint8 Flag = 1 << Seat;
		VisibleSeats = bVisible ? VisibleSeats | Flag : VisibleSeats & ~Flag;
	}
}

bool ARealmEntity::IsVisibleTo(uint8 Seat) const
{
	return Seat < MaxRealmSeats && (VisibleSeats & (1 << Seat)) != 0;
}

ARealmEntity* URealmEntityRegistry::Find(uint32 Id) const
{
	ARealmEntity* Entity = Entities.FindRef(Id).Get();
	return Entity && !Entity->IsActorBeingDestroyed() ? Entity : nullptr;
}

TArray<uint32> URealmEntityRegistry::VisibleIds(uint8 Seat) const
{
	TArray<uint32> Ids;
	for (const auto& Pair : Entities)
	{
		const ARealmEntity* Entity = Pair.Value.Get();
		if (Entity && !Entity->IsActorBeingDestroyed() && Entity->IsVisibleTo(Seat))
		{
			Ids.Add(Pair.Key);
		}
	}
	return Ids;
}
