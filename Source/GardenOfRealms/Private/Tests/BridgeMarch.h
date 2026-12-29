#pragma once

#include "Commands/RealmOrderRouter.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmCatalogAsset.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Units/RealmUnit.h"

struct FBridgeMarch
{
	TArray<uint32> Upper;
	TArray<uint32> Lower;
	TMap<uint32, FVector> Goals;

	bool Begin(UWorld* World, const URealmCatalogAsset* Catalog)
	{
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		auto* Orders = World->GetSubsystem<URealmOrderRouter>();
		Nav->Bay()->SetOldRoad(true);
		for (int32 Layer : {0,1})
		{
			for (int32 Direction : {-1,1})
			{
				for (int32 Index = 0; Index < 5; ++Index)
				{
					// Keep the deck's central deposit clear on both sides.
					constexpr double DeckStops[] = {1120., 780., 440., -440., -780.};
					const double Y = Direction * (Layer ? 720. - Index * 360. : DeckStops[Index]);
					const double Lane = 170. * Direction;
					const double Bend = Layer ? -920. * FMath::Clamp((FMath::Abs(Y) - 500.) / 900., 0., 1.) : 0.;
					auto* Unit = World->SpawnActor<ARealmUnit>(
						FVector((Layer ? -920. : 0.) + Lane, -Direction * (3200. + 380. * Index), 0.), FRotator::ZeroRotator);
					const uint32 Id = Unit->Initialize(0, TEXT("FED_U02"));
					Unit->SetMaxHealth(125);
					FRealmBlockout::Dress(Unit, Catalog);
					FRealmOrder Order;
					Order.Kind = ERealmOrderKind::Move;
					Order.Sequence = Orders->LastConsumed(0) + 1;
					Order.UnitIds = {Id};
					Order.RoadLayer = Layer;
					Order.Destination = FVector(Lane + Bend, Y, 0.);
					if (Orders->Submit(0, Order) != ERealmOrderResult::Accepted)
					{
						return false;
					}
					(Layer ? Lower : Upper).Add(Id);
					Goals.Add(Id, FVector(Lane + Bend, Y, Layer ? 0. : 800.));
				}
			}
		}
		return true;
	}

	int32 Arrived(UWorld* World) const
	{
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		int32 Count = 0;
		for (const auto& Pair : Goals)
		{
			auto* Unit = Registry->Find(Pair.Key);
			Count += Unit && Unit->GetActorLocation().Equals(Pair.Value, .5)
				&& Nav->GetLayer(Pair.Key) == (Lower.Contains(Pair.Key) ? 1 : 0);
		}
		return Count;
	}
};
