#include "Core/RealmBlockout.h"
#include "Core/RealmLayout.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Art/RealmBayForestVisual.h"
#include "Art/RealmHaulerVisual.h"
#include "Art/RealmCollectorVisual.h"
#include "Art/RealmPuppetVisual.h"
#include "Art/RealmPackTrainVisual.h"
#include "Art/RealmSoulCartVisual.h"
#include "Art/RealmFamiliarVisual.h"
#include "Art/RealmDiscipleVisual.h"
#include "Art/RealmTaixuInfantryVisual.h"
#include "Art/RealmSwordRiderVisual.h"
#include "Art/RealmSkyJunkVisual.h"
#include "Art/RealmSkyDragonVisual.h"
#include "Art/RealmRiflemanVisual.h"
#include "Art/RealmElfScoutVisual.h"
#include "Art/RealmEmeraldInfantryVisual.h"
#include "Art/RealmNightInfantryVisual.h"
#include "Art/RealmEmeraldMountVisual.h"
#include "Art/RealmEmeraldEliteVisual.h"
#include "Art/RealmWraithScoutVisual.h"
#include "Art/RealmArmoredBearVisual.h"
#include "Art/RealmTimberBeastVisual.h"
#include "Art/RealmSwordmasterVisual.h"
#include "Art/RealmBlackKnightVisual.h"
#include "Art/RealmNightmareVisual.h"
#include "Art/RealmNamePriestVisual.h"
#include "Art/RealmNameTowerVisual.h"
#include "Art/RealmMemoryGalleryVisual.h"
#include "Art/RealmBlackIronFoundryVisual.h"
#include "Art/RealmNightWingNestVisual.h"
#include "Art/RealmSoulSpireVisual.h"
#include "Art/RealmNetherSteleVisual.h"
#include "Art/RealmAncientTombVisual.h"
#include "Art/RealmSoulPalaceVisual.h"
#include "Art/RealmBoneWatchVisual.h"
#include "Art/RealmNightWingsVisual.h"
#include "Art/RealmNightVeilVisual.h"
#include "Art/RealmNightBoneVisual.h"
#include "Art/RealmCorrosionCartVisual.h"
#include "Art/RealmSwordCannonVisual.h"
#include "Art/RealmGolemVisual.h"
#include "Art/RealmPyromancerVisual.h"
#include "Art/RealmScholarVisual.h"
#include "Art/RealmScoutVisual.h"
#include "Art/RealmRailTankVisual.h"
#include "Art/RealmSiegeGunVisual.h"
#include "Art/RealmFactoryVisual.h"
#include "Art/RealmAerieVisual.h"
#include "Art/RealmColossusVisual.h"
#include "Art/RealmFixedWingVisual.h"
#include "Art/RealmOpticalMech.h"
#include "Art/RealmJammer.h"
#include "Art/RealmTaiyue.h"
#include "Art/RealmSkyCarrier.h"
#include "Art/RealmWorkshopVisual.h"
#include "Art/RealmLifeSpringVisual.h"
#include "Art/RealmCouncilVisual.h"
#include "Art/RealmStationVisual.h"
#include "Art/RealmRefineryVisual.h"
#include "Art/RealmBarracksVisual.h"
#include "Art/RealmSpiritCircleVisual.h"
#include "Art/RealmBranchSanctumVisual.h"
#include "Art/RealmSwordWardVisual.h"
#include "Art/RealmVineTowerVisual.h"
#include "Art/RealmThunderArrayVisual.h"
#include "Art/RealmScriptureHallVisual.h"
#include "Art/RealmElderCouncilVisual.h"
#include "Art/RealmBeastPenVisual.h"
#include "Art/RealmEagleNestVisual.h"
#include "Art/RealmWindTreeVisual.h"
#include "Art/RealmMigrationCampVisual.h"
#include "Art/RealmAncientGroveVisual.h"
#include "Art/RealmWorldBloomVisual.h"
#include "Art/RealmSpiritForgeVisual.h"
#include "Art/RealmSwordPeakVisual.h"
#include "Art/RealmTribulationAltarVisual.h"
#include "Art/RealmHeavenShrineVisual.h"
#include "Art/RealmCampusVisual.h"
#include "Art/RealmArcaneTowerVisual.h"
#include "Art/RealmArcaneIndustryVisual.h"
#include "Art/RealmArcaneSkyVisual.h"
#include "Art/RealmArcaneGateVisual.h"
#include "Art/RealmObservatoryVisual.h"
#include "Art/RealmFusionVisual.h"
#include "Art/RealmSentryVisual.h"
#include "Art/RealmOutpostVisual.h"
#include "Art/RealmQuantumVisual.h"
#include "Art/RealmRelayVisual.h"
#include "Art/RealmSkyShieldVisual.h"
#include "Art/RealmAirbaseVisual.h"
#include "Art/RealmResearchLabVisual.h"
#include "Art/RealmSanctumVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

void FRealmBlockout::Populate(UWorld* World, const URealmCatalogAsset* Data, URealmProductionComponent* Production)
{
	for (TActorIterator<ARealmEntity> It(World); It; ++It)
	{
		Dress(*It, Data);
		// Existing buildings have already finished construction when a match is restored.
		if (It->GetDefinitionId() == TEXT("EMR_B11"))
		{
			if (auto* Grove = It->FindComponentByClass<URealmAncientGroveVisual>())
			{
				Grove->RestoreBuilt(*Production);
			}
		}
		else if (It->GetDefinitionId() == TEXT("EMR_B12"))
		{
			if (auto* Bloom = It->FindComponentByClass<URealmWorldBloomVisual>())
			{
				Bloom->RestoreBuilt(*Production);
			}
		}
	}
	auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	Rules.OnBuilt.AddWeakLambda(Production, [Data](ARealmBuilding* Site) { Dress(Site, Data); });
	Production->OnProduced.AddWeakLambda(Production, [Data](ARealmUnit* Recruit) { Dress(Recruit, Data); });
}

void FRealmBlockout::OpenField(UWorld* World, const FRealmLayoutData& Sites)
{
	if (World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	auto* Terrain = World->SpawnActor<AActor>();
	Terrain->Tags.Add(TEXT("OpenFieldRocks"));
	auto* Root = NewObject<USceneComponent>(Terrain);
	Terrain->SetRootComponent(Root);
	Root->RegisterComponent();
	auto Batch = [Terrain, Root](const TCHAR* Shape, const TCHAR* Surface)
	{
		auto* Parts = NewObject<UInstancedStaticMeshComponent>(Terrain);
		Parts->SetupAttachment(Root);
		Parts->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Shape));
		Parts->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Surface));
		Parts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Parts->SetCanEverAffectNavigation(false);
		Parts->RegisterComponent();
		return Parts;
	};
	auto* Stone = Batch(TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Game/Environment/Bay/Surface/MI_Rock.MI_Rock"));
	auto* Shale = Batch(TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Game/Environment/Bay/Surface/MI_Iron.MI_Iron"));
	auto* Pine = Batch(TEXT("/Engine/BasicShapes/Cone.Cone"), TEXT("/Game/Environment/Bay/Surface/MI_Pine.MI_Pine"));
	auto* Crown = Batch(TEXT("/Engine/BasicShapes/Cone.Cone"), TEXT("/Game/Environment/Bay/Surface/MI_Fern.MI_Fern"));
	auto* Base = Batch(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), TEXT("/Game/Environment/Bay/Surface/MI_Moss.MI_Moss"));
	FRandomStream Random(418);
	const double Radius = FRealmRoadGraph::RockRadius;
	for (const FVector& Center : Sites.Rocks)
	{
		Base->AddInstance(FTransform(FRotator::ZeroRotator, Center, FVector(Radius / 50., Radius / 50., .08)));
		for (int32 I = 0; I < 27; ++I)
		{
			const double Angle = 2.4 * I;
			const FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle), 0.);
			const double T = FMath::Sqrt(I / 27.);
			const double Size = 3. + 7. * (1. - T);
			const double Height = Random.FRandRange(7.f, 16.f) * (1.1 - .68 * T);
			const FVector Offset = Dir * (Radius * .87 * T) + FVector(0., 0., Height * 32.);
			const FRotator Rotation(Random.FRandRange(-21.f, 21.f), Random.FRandRange(0.f, 90.f), 13.);
			(I % 4 ? Stone : Shale)->AddInstance(FTransform(Rotation, Center + Offset, FVector(Size, 1.16 * Size, Height)));
			if (I > 11)
			{
				const double H = Random.FRandRange(4.f, 9.f);
				const FVector Tree = Center + Dir * (Radius * Random.FRandRange(.77f, .96f));
				Pine->AddInstance(FTransform(FRotator::ZeroRotator, Tree + FVector(0., 0., H * 49.), FVector(.52 * H, .52 * H, H)));
				Crown->AddInstance(FTransform(FRotator::ZeroRotator, Tree + FVector(0., 0., H * 79.), FVector(.37 * H, .37 * H, .81 * H)));
			}
		}
	}
}

void FRealmBlockout::ShortRing(UWorld* World)
{
	auto* Box = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto* Road = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Surface/MI_Road.MI_Road"));
	const double Radius = FRealmRoadGraph::ShortRingRadius;
	auto* Curb = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Surface/MI_Iron.MI_Iron"));
	auto* Marker = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Surface/MI_Gold.MI_Gold"));
	auto Segment = [World, Box, Road, Curb, Marker](FVector Center, FVector Scale)
	{
		auto* Actor = World->SpawnActor<AActor>();
		Actor->Tags.Add(TEXT("BayShortRing"));
		auto* Mesh = NewObject<UStaticMeshComponent>(Actor);
		Actor->SetRootComponent(Mesh);
		Mesh->SetStaticMesh(Box);
		Mesh->SetMaterial(0, Road);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetWorldLocation(Center);
		Mesh->SetWorldScale3D(Scale);
		Mesh->RegisterComponent();
		if (Center.X == 0.)
		{
			return;
		}
		auto Trim = [Actor, Mesh, Box](FVector Location, FVector Size, UMaterialInterface* Material)
		{
			auto* Part = NewObject<UStaticMeshComponent>(Actor);
			Part->SetupAttachment(Mesh);
			Part->SetStaticMesh(Box);
			Part->SetMaterial(0, Material);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->RegisterComponent();
			Part->SetWorldLocation(Location);
			Part->SetWorldScale3D(Size);
		};
		for (double Edge : {-770., 770.})
		{
			Trim({Center.X + Edge, 0., 28.}, {.6, 56., .5}, Curb);
			for (int32 Index = -5; Index <= 5; ++Index)
			{
				Trim({Center.X + Edge, Index * 500., 82.}, {1., .9, .9}, Marker);
			}
		}
	};
	for (double Sign : {-1., 1.})
	{
		Segment({Sign * Radius, 0., -12.}, {16., Radius / 50. + 16., .3});
		Segment({0., Sign * Radius, -12.}, {Radius / 50. - 16., 16., .3});
	}
}

void FRealmBlockout::Woodland(UWorld* World, FVector Center, FVector Direction)
{
	if (ARealmBayForestVisual::AddWoodland(World, Center, Direction))
	{
		return;
	}
	auto* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	auto* Round = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	auto* Box = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto* Moss = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Surface/MI_Moss.MI_Moss"));
	auto* Fern = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Surface/MI_Fern.MI_Fern"));
	auto* Jade = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Surface/MI_Jade.MI_Jade"));
	auto* Grove = World->SpawnActor<AActor>();
	auto* Root = NewObject<USceneComponent>(Grove);
	Grove->SetRootComponent(Root);
	Root->RegisterComponent();
	Grove->SetActorLocationAndRotation(Center, Direction.Rotation());
	auto Part = [Grove](UStaticMesh* Shape, UMaterialInterface* Color, FVector Offset, FVector Scale)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Grove);
		Mesh->SetupAttachment(Grove->GetRootComponent());
		Mesh->SetStaticMesh(Shape);
		Mesh->SetMaterial(0, Color);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetRelativeLocation(Offset);
		Mesh->SetRelativeScale3D(Scale);
		Mesh->RegisterComponent();
	};
	Part(Box, Moss, {0,0,4}, {40.,8.,.05});
	Part(Round, Fern, {0,0,8}, {15.,15.,.05});
	for (int32 Side : {-1,1})
	{
		for (int32 I = -4; I <= 4; ++I)
		{
			const double Height = I % 2 ? 3.2 : 4.2;
			Part(Cone, I % 2 ? Fern : Jade, {I * 475., Side * (I == 0 ? 735. : 470.), Height * 50.}, {2.8,2.8,Height});
		}
	}
}

void FRealmBlockout::Dress(ARealmEntity* Entity, const URealmCatalogAsset* Data)
{
	if (Entity->IsA<ARealmBuilding>() && FRealmPlacement::FacesNegativeY(Entity->GetDefinitionId(),
		Entity->GetActorLocation(), Entity->GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay()))
	{
		Entity->SetActorRotation(FRotator(0., 180., 0.));
	}
	auto* Box = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto* Round = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	auto* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	auto* Iron = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Signals/MI_Iron.MI_Iron"));
	auto* Ivory = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Signals/MI_Tile.MI_Tile"));
	auto* Jade = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Signals/MI_Jade.MI_Jade"));
	auto* Gold = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Signals/MI_Gold.MI_Gold"));
	auto* Aqua = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Signals/MI_Aqua.MI_Aqua"));
	auto* Clay = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Bay/Signals/MI_Clay.MI_Clay"));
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
		const auto* Field = Entity->GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
		if (Field && Field->IsOpenField())
		{
			// A cluster has one selectable deposit. Keep the unloading approach clear.
			const FVector Center = Entity->GetActorLocation();
			const bool bRich = Field->PublicRichMines().ContainsByPredicate([&](FVector P) { return P.Equals(Center, 1.); });
			const int32 Side = Field->MineSide(Center);
			auto Cluster = [Entity](UStaticMesh* Shape, UMaterialInterface* Material)
			{
				auto* Parts = NewObject<UInstancedStaticMeshComponent>(Entity);
				Parts->SetupAttachment(Entity->GetRootComponent());
				Parts->SetStaticMesh(Shape);
				Parts->SetMaterial(0, Material);
				Parts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Parts->RegisterComponent();
				return Parts;
			};
			auto* Ore = Cluster(Box, bRich ? Gold : Aqua);
			auto* Tip = Cluster(Cone, bRich ? Clay : Ivory);
			auto* Bed = Cluster(Round, bRich ? Clay : Jade);
			const int32 Count = bRich ? 42 : 26;
			FRandomStream Random(2177 + Count);
			for (int32 I = 0; I < Count; ++I)
			{
				const double Range = FMath::Sqrt(double(I) / Count);
				const double Angle = 2.4 * I;
				const double H = Random.FRandRange(1.8f, 4.8f) * (1. - .73 * Range);
				const FVector P((bRich ? 1000. : 740.) * FMath::Cos(Angle) * Range,
					Side * (130. + 515. * FMath::Sin(Angle) * Range), 0.);
				const double W = .65 + H * .34;
				const FRotator Tilt(11., I * 79., -6.);
				Bed->AddInstance(FTransform(FRotator::ZeroRotator, P, FVector(3.2, 2.5, .18)));
				Ore->AddInstance(FTransform(Tilt, P + FVector(0., 0., H * 45.), FVector(W, W, H)));
				Tip->AddInstance(FTransform(Tilt, P + FVector(0., 0., H * 106.), FVector(W * 1.18, W * 1.18, H * .54)));
			}
			return;
		}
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
	if (Id == TEXT("SoulLamp"))
	{
		Part(Round, Color, {0,0,14}, {1.45,1.45,.28});
		Part(Round, Aqua, {0,0,88}, {.86,.86,1.2});
		for (double Side : {-1., 1.})
		{
			Part(Box, Iron, {0,Side * 52.,88}, {.14,.14,1.3});
		}
		Part(Cone, Ivory, {0,0,168}, {1.37,1.37,.56});
		return;
	}
	const bool bCourt = Id.ToString().StartsWith(TEXT("EMR_"));
	if (const auto* Building = Data->GetCatalog().FindBuilding(Id))
	{
		Entity->Tags.AddUnique(Building->MeshKey);
		if ((Id == TEXT("ARC_B01") || Id == TEXT("TAI_B01") || Id == TEXT("NGT_B01"))
			&& URealmSanctumVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("FED_B06") && URealmResearchLabVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("FED_B08") && URealmAirbaseVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("FED_B09") && URealmSkyShieldVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("FED_B11") && URealmQuantumVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("FED_B12") && URealmRelayVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("FED_B10") && URealmOutpostVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("FED_B05") && URealmSentryVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("FED_B04") && URealmFusionVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if ((Id == TEXT("ARC_B08") || Id == TEXT("ARC_B09")) && URealmArcaneSkyVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("ARC_B12") && URealmObservatoryVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if ((Id == TEXT("ARC_B10") || Id == TEXT("ARC_B11")) && URealmArcaneGateVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if ((Id == TEXT("ARC_B06") || Id == TEXT("ARC_B07")) && URealmArcaneIndustryVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if ((Id == TEXT("ARC_B04") || Id == TEXT("ARC_B05")) && URealmArcaneTowerVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if ((Id == TEXT("ARC_B02") || Id == TEXT("ARC_B03")) && URealmCampusVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("TAI_B04") && URealmSpiritCircleVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("TAI_B10") && URealmBranchSanctumVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B05") && URealmVineTowerVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("TAI_B05") && URealmSwordWardVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("TAI_B09") && URealmThunderArrayVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B06") && URealmElderCouncilVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B07") && URealmBeastPenVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B08") && URealmEagleNestVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B09") && URealmWindTreeVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B10") && URealmMigrationCampVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B11") && URealmAncientGroveVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B12"))
		{
			const auto* Skill = Data->GetCatalog().GetAbilities().Find(TEXT("EMR_A17"));
			if (Skill && URealmWorldBloomVisual::Attach(Cast<ARealmBuilding>(Entity), Color, FMath::RoundToInt(Skill->CooldownS * 20.f)))
			{
				return;
			}
		}
		if (Id == TEXT("TAI_B06") && URealmScriptureHallVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("TAI_B07") && URealmSpiritForgeVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("TAI_B08") && URealmSwordPeakVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("TAI_B11") && URealmTribulationAltarVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("TAI_B12") && URealmHeavenShrineVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("NGT_B04") && URealmNameTowerVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("NGT_B06") && URealmMemoryGalleryVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("NGT_B07") && URealmBlackIronFoundryVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("NGT_B08") && URealmNightWingNestVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("NGT_B09") && URealmSoulSpireVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("NGT_B10") && URealmNetherSteleVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("NGT_B11") && URealmAncientTombVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("NGT_B12") && URealmSoulPalaceVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("NGT_B05") && URealmBoneWatchVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if ((Id == TEXT("FED_B03") || Id == TEXT("TAI_B03") || Id == TEXT("NGT_B03"))
			&& URealmBarracksVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if ((Id == TEXT("FED_B02") || Id == TEXT("TAI_B02") || Id == TEXT("EMR_B02") || Id == TEXT("NGT_B02"))
			&& URealmRefineryVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("FED_B01") && URealmStationVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B01") && URealmCouncilVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B04") && URealmLifeSpringVisual::Attach(Cast<ARealmBuilding>(Entity), Color))
		{
			return;
		}
		if (Id == TEXT("EMR_B03") && URealmWorkshopVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("FED_B07") && URealmFactoryVisual::Attach(Entity, Color))
		{
			return;
		}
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
			if (Id.ToString().EndsWith(TEXT("_B08")))
			{
				Part(Box, Iron, {0,0,411}, {W*.8,D*.25,.48});
				for (double Side : {-1.,1.})
				{
					Part(Box, Gold, {Side * W * 30.,0,453}, {.26,D*.4,.36});
				}
			}
			else if (Id.ToString().EndsWith(TEXT("_B09")))
			{
				for (double Side : {-1.,1.})
				{
					Part(Round, Iron, {0,Side * 54.,478}, {.7,.7,2.25});
					Part(Cone, Ivory, {0,Side * 54.,623}, {.71,.71,.68});
				}
			}
		}
	}
	else if (const auto* Unit = Data->GetCatalog().FindUnit(Id))
	{
		Entity->Tags.AddUnique(Unit->MeshKey);
		if (Id == TEXT("EMR_U09") && URealmWorkshopVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("FED_U08") && URealmSiegeGunVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("FED_U06") && URealmRailTankVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("FED_U02") || Id == TEXT("FED_U07")) && URealmScoutVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("ARC_U03") || Id == TEXT("ARC_U04") || Id == TEXT("ARC_U05")
			|| Id == TEXT("ARC_U07") || Id == TEXT("ARC_U09") || Id == TEXT("ARC_U12") || Id == TEXT("ARC_U13"))
			&& URealmScholarVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("ARC_U08") && URealmPyromancerVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("ARC_U06") && URealmGolemVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("TAI_U08") && URealmSwordCannonVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("TAI_U11") && URealmSkyJunkVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("TAI_U15") && URealmSkyDragonVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("TAI_U07") || Id == TEXT("TAI_U10")) && URealmSwordRiderVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("TAI_U06") && URealmSwordmasterVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("NGT_U03") || Id == TEXT("NGT_U04") || Id == TEXT("NGT_U05"))
			&& URealmNightInfantryVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("NGT_U07") && URealmNightmareVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("NGT_U09") && URealmNamePriestVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("NGT_U10") || Id == TEXT("NGT_U11")) && URealmNightWingsVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("NGT_U12") || Id == TEXT("NGT_U13")) && URealmNightVeilVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("NGT_U14") || Id == TEXT("NGT_U15")) && URealmNightBoneVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("NGT_U06") && URealmBlackKnightVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("NGT_U08") && URealmCorrosionCartVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("EMR_U02") && URealmElfScoutVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("EMR_U03") || Id == TEXT("EMR_U04") || Id == TEXT("EMR_U05"))
			&& URealmEmeraldInfantryVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("EMR_U07") || Id == TEXT("EMR_U10") || Id == TEXT("EMR_U11"))
			&& URealmEmeraldMountVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("EMR_U12") || Id == TEXT("EMR_U13") || Id == TEXT("EMR_U14") || Id == TEXT("EMR_U15"))
			&& URealmEmeraldEliteVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("NGT_U02") && URealmWraithScoutVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("EMR_U06") && URealmArmoredBearVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("EMR_U08") && URealmTimberBeastVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("TAI_U03") || Id == TEXT("TAI_U04") || Id == TEXT("TAI_U05")
			|| Id == TEXT("TAI_U09") || Id == TEXT("TAI_U12") || Id == TEXT("TAI_U13") || Id == TEXT("TAI_U14"))
			&& URealmTaixuInfantryVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("TAI_U02") && URealmDiscipleVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("ARC_U02") && URealmFamiliarVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("EMR_U01") && URealmPackTrainVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("NGT_U01") && URealmSoulCartVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("TAI_U01") && URealmPuppetVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("ARC_U01") && URealmCollectorVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("FED_U01") && URealmHaulerVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("FED_U03") || Id == TEXT("FED_U04") || Id == TEXT("FED_U05"))
			&& URealmRiflemanVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("ARC_U10") || Id == TEXT("ARC_U11")) && URealmAerieVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("ARC_U14") || Id == TEXT("ARC_U15")) && URealmColossusVisual::Attach(Entity, Color))
		{
			return;
		}
		if ((Id == TEXT("FED_U10") || Id == TEXT("FED_U11")) && URealmFixedWingVisual::Attach(Entity, Color))
		{
			return;
		}
		if (Id == TEXT("FED_U15") && URealmSkyCarrier::Attach(Entity, Color))
		{
			URealmQuantumVisual::Launch(Entity, Entity->FindComponentByClass<URealmSkyCarrier>());
			return;
		}
		if (Id == TEXT("FED_U14") && URealmTaiyue::Attach(Entity, Color))
		{
			URealmQuantumVisual::Launch(Entity, Entity->FindComponentByClass<URealmTaiyue>());
			return;
		}
		if (Id == TEXT("FED_U13") && URealmJammer::Attach(Entity, Color))
		{
			URealmQuantumVisual::Launch(Entity, Entity->FindComponentByClass<URealmJammer>());
			return;
		}
		if (Id == TEXT("FED_U12") && URealmOpticalMech::Attach(Entity, Color))
		{
			URealmQuantumVisual::Launch(Entity, Entity->FindComponentByClass<URealmOpticalMech>());
			return;
		}
		if (Id == TEXT("FED_U09"))
		{
			if (auto* Drone = URealmFactoryVisual::DroneMesh())
			{
				URealmDroneHull::Launch(Entity, Drone, Color);
				return;
			}
		}
		if (Unit->Movement == TEXT("空"))
		{
			const double Span = Unit->Limit == 1 ? 6. : Unit->Targets == TEXT("空") ? 4. : 4.8;
			Part(Box, Color, {0,0,90}, {Span,1.05,.3});
			Part(Box, Iron, {0,0,96}, {1.1,3.2,.62});
			Part(Box, Ivory, {0,103,142}, {.66,.83,.39});
			Part(Box, Color, {0,-120,136}, {1.85,.42,.65});
			for (double Side : {-1.,1.})
			{
				Part(Box, Gold, {Side * Span * 40.,-20,116}, {.41,1.7,.42});
			}
			return;
		}
		if (Unit->Armor == TEXT("步兵"))
		{
			Part(Round, Color, {0,0,75}, {1.1,1.1,1.5});
			Part(bCourt ? Cone : Round, Ivory, {0,0,178}, {1.1,1.1,.65});
			Part(Box, Iron, {43,53,107}, {.29,1.46,.29});
			return;
		}
		if (Id == TEXT("EMR_U09"))
		{
			for (double X : {-87.,87.})
			{
				for (double Y : {-121.,121.})
				{
					Part(Round, Iron, {X,Y,71}, {.82,.82,1.42});
				}
			}
			Part(Round, Jade, {0,0,178}, {3.2,4.2,1.7});
			Part(Box, Color, {0,0,263}, {3.65,3.8,.46});
			Part(Round, Jade, {0,203,186}, {1.9,1.8,1.45});
			for (double X : {-61.,61.})
			{
				Part(Cone, Ivory, {X,255,259}, {.51,.51,1.63});
			}
			Part(Cone, Gold, {0,0,318}, {2.8,3.2,.75});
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
