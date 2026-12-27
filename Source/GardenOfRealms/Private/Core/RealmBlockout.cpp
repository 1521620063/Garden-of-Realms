#include "Core/RealmBlockout.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

void FRealmBlockout::Populate(UWorld* World, const URealmCatalogAsset* Data, URealmProductionComponent* Production)
{
	for (TActorIterator<ARealmEntity> It(World); It; ++It)
	{
		Dress(*It, Data);
	}
	auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	Rules.OnBuilt.AddWeakLambda(Production, [Data](ARealmBuilding* Site) { Dress(Site, Data); });
	Production->OnProduced.AddWeakLambda(Production, [Data](ARealmUnit* Recruit) { Dress(Recruit, Data); });
}

void FRealmBlockout::Dress(ARealmEntity* Entity, const URealmCatalogAsset* Data)
{
	auto* Box = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto* Round = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	auto* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	auto* Iron = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Iron.MI_Iron"));
	auto* Ivory = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Tile.MI_Tile"));
	auto* Jade = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Jade.MI_Jade"));
	auto* Gold = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Gold.MI_Gold"));
	auto* Aqua = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Aqua.MI_Aqua"));
	auto* Clay = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Practice/MI_Clay.MI_Clay"));
	auto Part = [Entity](UStaticMesh* Shape, UMaterialInterface* Material, FVector Offset, FVector Scale)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Entity);
		Mesh->SetupAttachment(Entity->GetRootComponent());
		Mesh->SetStaticMesh(Shape);
		Mesh->SetMaterial(0, Material);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetRelativeLocation(Offset);
		Mesh->SetRelativeScale3D(Scale);
		Mesh->RegisterComponent();
	};
	if (Entity->IsA<ARealmDeposit>())
	{
		Part(Round, Jade, {0,0,15}, {7.2,7.2,.3});
		for (int32 I = -1; I <= 1; ++I)
		{
			const double H = I == 0 ? 3.6 : 2.2;
			Part(Round, Aqua, {I * 90.,I * 180.,H * 50.}, {1.9,1.9,H});
			Part(Cone, Ivory, {I * 90.,I * 180.,H * 100. + 70.}, {1.9,1.9,1.4});
		}
		return;
	}
	UMaterialInterface* Colors[] = {Aqua, Clay, Gold, Jade, Ivory};
	const uint8 Seat = Entity->GetOwnerSeat();
	if (Seat >= UE_ARRAY_COUNT(Colors))
	{
		return;
	}
	auto* Color = Colors[Seat];
	const auto Id = Entity->GetDefinitionId();
	const bool bCourt = Id.ToString().StartsWith(TEXT("EMR_"));
	if (const auto* Building = Data->GetCatalog().GetBuildings().Find(Id))
	{
		const double W = Building->Grid.X * 2. - .3;
		const double D = Building->Grid.Y * 2. - .3;
		auto* Shape = bCourt ? Round : Box;
		Part(Shape, Iron, {0,0,70}, {W,D,1.4});
		Part(Shape, Ivory, {0,0,202}, {W-.5,D-.5,1.25});
		Part(Shape, Color, {0,0,290}, {W,D,.55});
		if (Id.ToString().EndsWith(TEXT("_B01")))
		{
			Part(Round, Iron, {0,0,438}, {4.,4.,2.4});
			Part(Cone, Gold, {0,0,683}, {bCourt ? 8. : 4.,bCourt ? 8. : 4.,2.5});
		}
		else
		{
			Part(Shape, Jade, {0,0,351}, {W*.5,D*.5,.7});
		}
	}
	else if (const auto* Unit = Data->GetCatalog().GetUnits().Find(Id))
	{
		if (Unit->Armor == TEXT("步兵"))
		{
			Part(Round, Color, {0,0,75}, {1.1,1.1,1.5});
			Part(bCourt ? Cone : Round, Ivory, {0,0,178}, {1.1,1.1,.65});
			Part(Box, Iron, {43,53,107}, {.29,1.46,.29});
			return;
		}
		const bool bWorker = URealmHarvestComponent::CanHarvest(Id);
		Part(Box, Iron, {0,0,57}, {2.3,2.64,1.14});
		Part(Box, Color, {0,0,140}, {2.18,2.54,.54});
		Part(bCourt ? Cone : Round, bWorker ? Gold : Ivory, {0,0,194}, {1.45,1.45,.62});
		if (Unit->Movement == TEXT("大型地面"))
		{
			Part(Box, Iron, {0,124,195}, {.38,2.55,.4});
		}
	}
}
