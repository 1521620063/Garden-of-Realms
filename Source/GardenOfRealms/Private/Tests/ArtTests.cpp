#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Units/RealmUnit.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Serialization/Csv/CsvParser.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmMatchTravel.h"
#include "Tests/RealmOfflineWorld.h"
#include "Tests/HaulerContact.h"
#include "Network/RealmSeatView.h"
#include "Art/RealmHaulerVisual.h"
#include "Art/RealmScoutVisual.h"
#include "Art/RealmRailTankVisual.h"
#include "Art/RealmSiegeGunVisual.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "EngineUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmReleaseCoverage, "GardenOfRealms.Art.ReleaseCoverage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmReleaseCoverage::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Validated catalog"), Data))
	{
		return false;
	}
	TMap<FName, FName> Owners;
	TSet<FName> Meshes;
	auto Require = [&](FName Id, FName Key, bool bMesh)
	{
		TestTrue(TEXT("Distinct art key"), !Key.IsNone() && !Owners.Contains(Key));
		Owners.Add(Key, Id);
		if (bMesh)
		{
			Meshes.Add(Key);
		}
	};
	auto AddSubjects = [&](const auto& Subjects)
	{
		for (const auto& Pair : Subjects)
		{
			Require(Pair.Key, Pair.Value.MeshKey, true);
			Require(Pair.Key, Pair.Value.IconKey, false);
		}
	};
	AddSubjects(Data->GetCatalog().GetUnits());
	AddSubjects(Data->GetCatalog().GetBuildings());
	for (const auto& Pair : Data->GetCatalog().GetTechnologies())
	{
		Require(Pair.Key, Pair.Value.IconKey, false);
	}
	TestTrue(TEXT("Catalog scope"), Meshes.Num() == 135 && Owners.Num() == 330);
	TSet<FName> AbilityKeys;
	for (const auto& Pair : Data->GetCatalog().GetAbilities())
	{
		if (GetDefault<URealmCivilizationComponent>()->HasAbilityOrder(Pair.Key))
		{
			const FName Key(*(Pair.Key.ToString() + TEXT("_Icon")));
			Require(Pair.Key, Key, false);
			AbilityKeys.Add(Key);
		}
	}
	TestEqual(TEXT("Commandable abilities"), AbilityKeys.Num(), 71);
	const int32 ExpectedKeys = Owners.Num();
	FString Manifest;
	TSet<FString> Cooked;
	const bool bAuditPackage = FParse::Value(FCommandLine::Get(), TEXT("RealmArtManifest="), Manifest);
	if (bAuditPackage)
	{
		FString Text;
		if (!TestTrue(TEXT("UnrealPak CSV"), FFileHelper::LoadFileToString(Text, *Manifest)))
		{
			return false;
		}
		const FCsvParser Csv(MoveTemp(Text));
		for (const auto& Row : Csv.GetRows())
		{
			FString Path;
			if (Row.Num() >= 5 && FString(Row[4]).TrimStartAndEnd() == TEXT("false")
				&& FString(Row[0]).Split(TEXT("GardenOfRealms/Content/"), nullptr, &Path))
			{
				if (Path.EndsWith(TEXT(".uasset")) || Path.EndsWith(TEXT(".umap")))
				{
					Cooked.Add(TEXT("/Game/") + FPaths::GetBaseFilename(Path, false));
				}
			}
		}
		TestTrue(TEXT("Manifest includes the boot map"), Cooked.Contains(TEXT("/Game/Maps/L_Boot")));
		for (const auto& Path : Cooked)
		{
			if (Path.StartsWith(TEXT("/Game/Practice/")))
			{
				AddError(TEXT("Practice asset in battle package ") + Path);
			}
		}
	}
	TSet<FString> Required;
	auto CheckPackage = [&](const FString& Path)
	{
		Required.Add(Path);
	};
	for (const FString Path : {TEXT("/Game/Maps/L_Boot"), TEXT("/Game/Audio/S_BayStationBell"), TEXT("/Game/UI/WBP_TideWarning"),
		TEXT("/Game/Maps/L_BAY"), TEXT("/Game/Environment/Bay/Span/BAY_Span_Deck"),
		TEXT("/Game/Environment/Bay/Span/BAY_Span_Arch"), TEXT("/Game/Environment/Bay/Span/BAY_Span_Lower"),
		TEXT("/Game/Environment/Bay/Span/BAY_Span_Signal"),
		TEXT("/Game/Environment/Bay/BayStation/BAY_Station_Platform"), TEXT("/Game/Environment/Bay/BayStation/BAY_Station_Colonnade"),
		TEXT("/Game/Environment/Bay/BayStation/BAY_Station_NearRoof"), TEXT("/Game/Environment/Bay/BayStation/BAY_Station_FarRoof"),
		TEXT("/Game/Environment/Bay/BayStation/BAY_Station_Benches"), TEXT("/Game/Environment/Bay/BayStation/BAY_Station_Case"),
		TEXT("/Game/Environment/Bay/BayCauseway/BAY_Causeway_Paving"), TEXT("/Game/Environment/Bay/BayCauseway/BAY_Causeway_Edges"),
		TEXT("/Game/Environment/Bay/BayCauseway/BAY_Causeway_NorthMarkers"),
		TEXT("/Game/Environment/Bay/BayCauseway/BAY_Causeway_SouthMarkers"),
		TEXT("/Game/Environment/Bay/BaySalt/BAY_Salt_NearPond"),
		TEXT("/Game/Environment/Bay/BaySalt/BAY_Salt_NearAqua"),
		TEXT("/Game/Environment/Bay/BaySalt/BAY_Salt_NearRoad"),
		TEXT("/Game/Environment/Bay/BaySalt/BAY_Salt_OuterPond"),
		TEXT("/Game/Environment/Bay/BaySalt/BAY_Salt_OuterAqua"),
		TEXT("/Game/Environment/Bay/BaySalt/BAY_Salt_OuterRoad"),
		TEXT("/Game/Environment/Bay/BayRidge/BAY_Ridge_Road"),
		TEXT("/Game/Environment/Bay/BayRidge/BAY_Ridge_Rock"),
		TEXT("/Game/Environment/Bay/BayRidge/BAY_Ridge_Rails"),
		TEXT("/Game/Environment/Bay/BayRidge/BAY_Ridge_Beacons"),
		TEXT("/Game/Environment/Bay/BayPlaza/BAY_Plaza_Paving"),
		TEXT("/Game/Environment/Bay/BayPlaza/BAY_Plaza_Inlay"),
		TEXT("/Game/Environment/Bay/BayForest/BAY_Forest_Fir"),
		TEXT("/Game/Environment/Bay/BayForest/BAY_Forest_Pine"),
		TEXT("/Game/Environment/Bay/BayForest/BAY_Forest_Trail"),
		TEXT("/Game/Environment/Bay/BayForest/BAY_Forest_Glade"),
		TEXT("/Game/Environment/Bay/BayForest/BAY_Forest_Sign"),
		TEXT("/Game/Environment/Bay/BayShutter/BAY_Shutter_Frame"),
		TEXT("/Game/Environment/Bay/BayShutter/BAY_Shutter_Stop"),
		TEXT("/Game/Environment/Bay/BayShutter/BAY_Shutter_Warn"),
		TEXT("/Game/Environment/Bay/BayShutter/BAY_Shutter_Go"),
		TEXT("/Game/Environment/Bay/BayTrain/BAY_Train_Cab"),
		TEXT("/Game/Environment/Bay/BayTrain/BAY_Train_Coach"),
		TEXT("/Game/Environment/Bay/BayTrain/BAY_Train_Tail"),
		TEXT("/Game/Environment/Bay/BayTrain/BAY_Train_Rails")})
	{
		TestTrue(*Path, FPackageName::DoesPackageExist(Path));
		CheckPackage(Path);
	}
	TArray<FString> Missing, Temporary, Unlicensed, Unloadable;
	// These are runtime assembly pieces, data assets and the shared paints. Keep
	// the reference meshes directly under Environment/Bay out of the runtime set.
	auto CheckDirectory = [&](const TCHAR* Folder, int32 Minimum)
	{
		TArray<FString> Files;
		FPackageName::FindPackagesInDirectory(Files, FPaths::ProjectContentDir() / Folder);
		AddInfo(FString::Printf(TEXT("Art %s %d"), Folder, Files.Num()));
		TestTrue(FString::Printf(TEXT("Complete source directory %s"), Folder), Files.Num() >= Minimum);
		for (const FString& File : Files)
		{
			FString Path;
			if (!TestTrue(*File, FPackageName::TryConvertFilenameToLongPackageName(File, Path)))
			{
				continue;
			}
			CheckPackage(Path);
			const FString Object = Path + TEXT(".") + FPaths::GetCleanFilename(Path);
			const auto* Asset = LoadObject<UObject>(nullptr, *Object);
			if (!Asset)
			{
				Unloadable.AddUnique(Path);
				continue;
			}
			auto CheckMaterials = [&](const auto& Slots)
			{
				if (Slots.IsEmpty() || Slots.ContainsByPredicate([](const auto& Slot) { return !Slot.MaterialInterface; }))
				{
					Unloadable.AddUnique(Path + TEXT(" (material)"));
				}
			};
			if (const auto* Mesh = Cast<UStaticMesh>(Asset))
			{
				CheckMaterials(Mesh->GetStaticMaterials());
			}
			else if (const auto* Rig = Cast<USkeletalMesh>(Asset))
			{
				CheckMaterials(Rig->GetMaterials());
			}
		}
	};
	CheckDirectory(TEXT("Civilizations"), 1428);
	CheckDirectory(TEXT("Environment/RealmPalette"), 134);
	CheckDirectory(TEXT("Environment/Bay/Surface"), 18);
	CheckDirectory(TEXT("Environment/Bay/Signals"), 6);
	int32 Models = 0;
	int32 BaseIcons = 0;
	int32 AbilityIcons = 0;
	int32 FirstBatch = 0;
	FString Register;
	if (FFileHelper::LoadFileToString(Register, *(FPaths::ProjectDir() / TEXT("ArtSource/AssetRegister.csv"))))
	{
		const FCsvParser Csv(MoveTemp(Register));
		const auto& Rows = Csv.GetRows();
		TSet<FName> Seen;
		for (int32 I = 1; I < Rows.Num(); ++I)
		{
			const auto& Row = Rows[I];
			if (!TestEqual(TEXT("Register columns"), Row.Num(), 9))
			{
				continue;
			}
			const FName Id(Row[0]), Key(Row[1]);
			if (!TestTrue(TEXT("Registered owner and unique key"), Owners.Contains(Key) && Owners.FindRef(Key) == Id && !Seen.Contains(Key)))
			{
				continue;
			}
			Seen.Add(Key);
			const FString Role = Id.ToString().Right(3);
			const bool bMesh = Meshes.Contains(Key);
			const bool bAbility = AbilityKeys.Contains(Key);
			const bool bFirst = bMesh && (Role == TEXT("U01") || Role == TEXT("U02") || Role == TEXT("U06")
				|| Role == TEXT("U08") || Role == TEXT("B01"));
			TestEqual(*Key.ToString(), FString(Row[6]), FString(bAbility ? TEXT("Abilities") : !bMesh ? TEXT("Icons") :
				bFirst ? TEXT("First25") : TEXT("Remaining110")));
			const FString Path(Row[2]), Status(Row[3]), Source(Row[4]), License(Row[5]);
			if (Status == TEXT("Planned"))
			{
				continue;
			}
			Owners.Remove(Key);
			if (Status != TEXT("Accepted") || Path.StartsWith(TEXT("/Game/Practice/")))
			{
				Temporary.Add(Key.ToString());
			}
			if (License.TrimStartAndEnd().IsEmpty() || Source.IsEmpty() || !FPaths::FileExists(FPaths::ProjectDir() / Source))
			{
				Unlicensed.Add(Key.ToString());
			}
			if (!Path.StartsWith(TEXT("/Game/")) || FPaths::GetCleanFilename(Path) != Key.ToString()
				|| !FPackageName::DoesPackageExist(Path))
			{
				Missing.Add(Key.ToString());
				continue;
			}
			CheckPackage(Path);
			const auto* Asset = LoadObject<UObject>(nullptr, *(Path + TEXT(".") + Key.ToString()));
			if (!Asset || !(bMesh ? Asset->IsA<UStaticMesh>() || Asset->IsA<USkeletalMesh>() : Asset->IsA<UTexture2D>()))
			{
				Unloadable.Add(Key.ToString());
				continue;
			}
			Models += bMesh;
			BaseIcons += !bMesh && !bAbility;
			AbilityIcons += bAbility;
			FirstBatch += bFirst;
		}
		TestEqual(TEXT("Every catalog key tracked"), Seen.Num(), ExpectedKeys);
	}
	for (const auto& Pair : Owners)
	{
		Missing.Add(Pair.Key.ToString());
	}
	auto Report = [&](const TCHAR* Label, TArray<FString>& Items)
	{
		Items.Sort();
		AddInfo(FString::Printf(TEXT("Art %s %d"), Label, Items.Num()));
		for (const auto& Item : Items)
		{
			AddInfo(FString::Printf(TEXT("%s %s"), Label, *Item));
		}
	};
	TArray<FString> Omitted;
	if (bAuditPackage)
	{
		Omitted = Required.Difference(Cooked).Array();
		AddInfo(FString::Printf(TEXT("Art required packages %d"), Required.Num()));
	}
	Report(TEXT("Missing"), Missing);
	Report(TEXT("Temporary"), Temporary);
	Report(TEXT("Unlicensed"), Unlicensed);
	Report(TEXT("Unloadable"), Unloadable);
	Report(TEXT("Omitted"), Omitted);
	AddInfo(FString::Printf(TEXT("Art models %d/135 icons %d/195 first %d/25 package %s"), Models, BaseIcons,
		FirstBatch, bAuditPackage ? TEXT("checked") : TEXT("unchecked")));
	AddInfo(FString::Printf(TEXT("Art ability icons %d/71"), AbilityIcons));
	const bool bComplete = Models == 135 && FirstBatch == 25 && BaseIcons == 195 && AbilityIcons == 71
		&& Unlicensed.IsEmpty() && Unloadable.IsEmpty() && Temporary.IsEmpty() && Missing.IsEmpty();
	TestTrue(TEXT("Registered art intact"), bComplete);
	if (bAuditPackage || FParse::Param(FCommandLine::Get(), TEXT("RealmRequireReleaseArt")))
	{
		TestTrue(TEXT("Art"), bComplete && bAuditPackage && Omitted.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSiegeArtTest, "GardenOfRealms.Art.FederationSiegeGun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSiegeArtTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto* Gun = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,5200,0), FRotator::ZeroRotator);
	Gun->Initialize(0, TEXT("FED_U08"));
	Gun->SetMaxHealth(295);
	FRealmBlockout::Dress(Gun, Data);
	const auto Feet = Gun->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("SiegeFoot"));
	const auto Cannons = Gun->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("SiegeBarrel"));
	const auto Tips = Gun->GetComponentsByTag(USceneComponent::StaticClass(), TEXT("Muzzle"));
	if (!TestTrue(TEXT("Four independent outriggers and a single cannon"), Feet.Num() == 4 && Cannons.Num() == 1 && Tips.Num() == 1))
	{
		return false;
	}
	auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U08_Mesh.FED_U08_Mesh"));
	const auto* Tip = CastChecked<USceneComponent>(Tips[0]);
	const auto* Muzzle = Mesh ? Mesh->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Muzzle and both outrigger hinges match source"), Muzzle && Mesh->FindSocket(TEXT("Brace_L"))
		&& Mesh->FindSocket(TEXT("Brace_R")) && Muzzle->RelativeLocation.X > 440.
		&& Tip->GetComponentLocation().Equals(Gun->GetActorLocation() + Muzzle->RelativeLocation, .1));
	for (const auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Gun))
	{
		TestTrue(TEXT("Three LODs without collision"), Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	auto* Rig = Gun->FindComponentByClass<URealmSiegeGunVisual>();
	if (!TestNotNull(TEXT("Siege articulation"), Rig))
	{
		return false;
	}
	const FVector Home = Tip->GetComponentLocation();
	const auto* Foot = CastChecked<USceneComponent>(Feet[0]);
	const FVector Folded = Foot->GetComponentLocation();
	Rig->Present(.1f, true, 30, 295, FVector::ZeroVector);
	TestTrue(TEXT("Feet swing out before descending"), Foot->GetComponentLocation().Z > 60.
		&& FVector::Dist2D(Folded, Foot->GetComponentLocation()) > 100.);
	Rig->Present(.1f, true, 0, 295, FVector::ZeroVector);
	const FVector Raised = Tip->GetComponentLocation();
	TestTrue(TEXT("Barrel elevated"), Raised.Z > Home.Z + 270.);
	for (auto* Leg : Feet)
	{
		const FVector Offset = CastChecked<USceneComponent>(Leg)->GetComponentLocation() - Gun->GetActorLocation();
		TestTrue(TEXT("Four pads clear tracks and touch ground"), FMath::Abs(Offset.Y) > 260.
			&& FMath::Abs(Offset.X) > 180. && FMath::IsNearlyEqual(Offset.Z, 9., .1));
	}
	Rig->Present(.05f, true, 0, 213, FVector::ForwardVector);
	TestTrue(TEXT("Recoil"), Tip->GetComponentLocation().X < Raised.X - 40.);
	Rig->Present(.6f, false, 0, 213, FVector::ZeroVector);
	TestTrue(TEXT("Travel pose restored"), Tip->GetComponentLocation().Equals(Home, .1)
		&& Foot->GetComponentLocation().Equals(Folded, .1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmRailTankArtTest, "GardenOfRealms.Art.FederationRailTank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmRailTankArtTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	FOfflineWorld Battle(*Catalog);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto* Tank = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,5200,0), FRotator::ZeroRotator);
	Tank->Initialize(0, TEXT("FED_U06"));
	Tank->SetMaxHealth(620);
	FRealmBlockout::Dress(Tank, Catalog);
	const auto Rails = Tank->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TankRail"));
	const auto Tracks = Tank->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TankTrack"));
	if (!TestTrue(TEXT("Two independent rails and caterpillar tracks"), Rails.Num() == 2 && Tracks.Num() == 2))
	{
		return false;
	}
	auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U06_Mesh.FED_U06_Mesh"));
	const auto* Muzzle = Mesh ? Mesh->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Muzzle centered beyond both tracks"), Muzzle && Muzzle->RelativeLocation.X > 300.
		&& FMath::Abs(Muzzle->RelativeLocation.Y) < 1. && Muzzle->RelativeLocation.Z > 120.);
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Tank))
	{
		TestTrue(TEXT("LOD and pick clearance"), Part->GetStaticMesh() && Part->GetStaticMesh()->GetNumLODs() == 3
			&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	auto* Rig = Tank->FindComponentByClass<URealmRailTankVisual>();
	const auto Links = Tank->GetComponentsByTag(UInstancedStaticMeshComponent::StaticClass(), TEXT("TankLink"));
	const auto Cells = Tank->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("TankCell"));
	const auto Tips = Tank->GetComponentsByTag(USceneComponent::StaticClass(), TEXT("Muzzle"));
	if (!TestTrue(TEXT("Dual belts and capacitor cells"), Rig && Links.Num() == 2 && Cells.Num() == 2 && Tips.Num() == 1 && Muzzle))
	{
		return false;
	}
	const auto* Tip = CastChecked<USceneComponent>(Tips[0]);
	TestTrue(TEXT("Live muzzle matches FBX"), Tip->GetComponentLocation().Equals(Tank->GetActorLocation() + Muzzle->RelativeLocation, .1));
	const auto* Cell = CastChecked<USceneComponent>(Cells[0]);
	Rig->Present(.1f, 20, 620, FVector::ZeroVector);
	const double Start = Cell->GetRelativeLocation().X;
	Rig->Present(.1f, 60, 620, FVector::ZeroVector);
	TestTrue(TEXT("Charge advances along rail"), Cell->IsVisible() && Cell->GetRelativeLocation().X > Start + 150.);
	Tank->AddActorWorldOffset({0.,50.,0.});
	Rig->Present(.1f, 0, 620, FVector::ZeroVector);
	FTransform Left, Right;
	TestTrue(TEXT("Movement cuts charge and turning separates belt phases"), !Cell->IsVisible()
		&& CastChecked<UInstancedStaticMeshComponent>(Links[0])->GetInstanceTransform(0, Left)
		&& CastChecked<UInstancedStaticMeshComponent>(Links[1])->GetInstanceTransform(0, Right)
		&& !Left.Equals(Right, 1.));
	Rig->Present(.1f, 60, 620, FVector::ZeroVector);
	Rig->Present(.05f, 0, 590, FVector::ForwardVector);
	TestTrue(TEXT("Aim and discharge"), Tip->GetForwardVector().X > .99 && Cell->GetRelativeScale3D().X > 10.
		&& FMath::Abs(CastChecked<USceneComponent>(Rails[0])->GetRelativeLocation().Y) < 32.);
	Rig->Present(.7f, 0, 590, FVector::ZeroVector);
	TestTrue(TEXT("Dark on cooldown, rails return"), !Cell->IsVisible()
		&& FMath::Abs(CastChecked<USceneComponent>(Rails[0])->GetRelativeLocation().Y) > 40.);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEscortArtTest, "GardenOfRealms.Art.FederationEscort",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmEscortArtTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	FOfflineWorld Battle(*Catalog);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto* Car = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,5200,0), FRotator::ZeroRotator);
	Car->Initialize(0, TEXT("FED_U07"));
	Car->SetMaxHealth(310);
	FRealmBlockout::Dress(Car, Catalog);
	auto Part = [Car](FName Tag)
	{
		auto Found = Car->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
	};
	auto* Rig = Car->FindComponentByClass<URealmScoutVisual>();
	auto* Body = Part(TEXT("EscortBody"));
	auto* Turret = Part(TEXT("EscortTurret"));
	auto* Gun = Part(TEXT("EscortGun"));
	auto* Port = Part(TEXT("EscortPort"));
	auto* Arch = Part(TEXT("EscortArch"));
	const auto Wheels = Car->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("EscortWheel"));
	if (!TestTrue(TEXT("Exposed wheels and independent short turret"), Rig && Body && Turret
		&& Gun && Port && Arch && Wheels.Num() == 4))
	{
		return false;
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Car))
	{
		TestTrue(TEXT("Three LODs and no obstruction"), Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3
			&& !Piece->CanEverAffectNavigation() && Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	const int32 Lamp = Turret->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat stripe"), Lamp != INDEX_NONE && Turret->GetMaterial(Lamp)
		&& Turret->GetMaterial(Lamp) != Turret->GetStaticMesh()->GetMaterial(Lamp));
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U07_Mesh.FED_U07_Mesh"));
	const auto* Muzzle = Hull ? Hull->FindSocket(TEXT("Muzzle")) : nullptr;
	TestTrue(TEXT("Barrel tip follows assembly socket"), Muzzle && Gun->DoesSocketExist(TEXT("Muzzle"))
		&& (Gun->GetSocketLocation(TEXT("Muzzle")) - Car->GetActorLocation()).Equals(Muzzle->RelativeLocation, .5));
	auto* Left = CastChecked<UStaticMeshComponent>(Wheels[2]);
	auto* Right = CastChecked<UStaticMeshComponent>(Wheels[3]);
	if (Left->GetRelativeLocation().Y > Right->GetRelativeLocation().Y)
	{
		Swap(Left, Right);
	}
	const FQuat Start = Left->GetRelativeRotation().Quaternion();
	Car->AddActorWorldOffset({60.,0.,0.});
	Rig->Present(.1f, false, false, 310);
	const FQuat L = Left->GetRelativeRotation().Quaternion();
	const FQuat R = Right->GetRelativeRotation().Quaternion();
	TestTrue(TEXT("One radian and lowered suspension"), FMath::IsNearlyEqual(Start.AngularDistance(L), 1., .01)
		&& Body->GetRelativeLocation().Z < -2.);
	Car->AddActorWorldOffset({60.,15.,0.});
	Rig->Present(.1f, false, false, 310);
	TestTrue(TEXT("Outside wheel rolls farther through turn"), L.AngularDistance(Left->GetRelativeRotation().Quaternion())
		> R.AngularDistance(Right->GetRelativeRotation().Quaternion()) + .25);
	Rig->Present(.7f, false, false, 310);
	const FVector Rest = Gun->GetRelativeLocation();
	const double Home = Arch->GetRelativeLocation().Z;
	Rig->Present(.01f, false, true, 310);
	TestTrue(TEXT("Gun cycles and ejector opens"), Gun->GetRelativeLocation().X < Rest.X - 6.
		&& FMath::Abs(Port->GetRelativeRotation().Roll) > 30.);
	Rig->Present(.5f, false, false, 270);
	TestTrue(TEXT("Hit lifts arches after breech returns"), Arch->GetRelativeLocation().Z > Home + 4.
		&& Gun->GetRelativeLocation().Equals(Rest, .1) && Port->GetRelativeRotation().IsNearlyZero(.1));
	Rig->Present(.6f, false, false, 270);
	TestTrue(TEXT("Arch settles"), FMath::IsNearlyEqual(Home, Arch->GetRelativeLocation().Z, .1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmScoutArtTest, "GardenOfRealms.Art.FederationScout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmScoutArtTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	FOfflineWorld Battle(*Catalog);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto* Scout = Battle.World->SpawnActor<ARealmUnit>(FVector(4200,5200,0), FRotator::ZeroRotator);
	Scout->Initialize(0, TEXT("FED_U02"));
	Scout->SetMaxHealth(125);
	FRealmBlockout::Dress(Scout, Catalog);
	const auto Wheels = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutWheel"));
	const auto Sensors = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutSensor"));
	if (!TestTrue(TEXT("Four rolling wheels and a steerable scanner"), Wheels.Num() == 4 && Sensors.Num() == 1))
	{
		return false;
	}
	for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Scout))
	{
		const UStaticMesh* Mesh = Part->GetStaticMesh();
		TestTrue(TEXT("Project geometry with three detail levels and no pick blockers"), Mesh
			&& Mesh->GetPathName().StartsWith(TEXT("/Game/Civilizations/Federation/"))
			&& Mesh->GetNumLODs() == 3 && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U02_Mesh.FED_U02_Mesh"));
	auto* Anchor = Hull ? Hull->FindSocket(TEXT("Sensor")) : nullptr;
	auto* Sensor = CastChecked<UStaticMeshComponent>(Sensors[0]);
	TestTrue(TEXT("Scanner mounted off center on sensor anchor"), Anchor && FMath::Abs(Anchor->RelativeLocation.Y) > 40.
		&& Sensor->GetComponentLocation().Equals(Scout->GetActorLocation() + Anchor->RelativeLocation, 1.));
	auto* Rig = Scout->FindComponentByClass<URealmScoutVisual>();
	const auto Guns = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutGun"));
	const auto Doors = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutShutter"));
	if (!TestTrue(TEXT("Mast and gun assembled"), Rig && Guns.Num() == 1 && Doors.Num() == 2))
	{
		return false;
	}
	const auto* Gun = CastChecked<UStaticMeshComponent>(Guns[0]);
	const auto* Front = CastChecked<UStaticMeshComponent>(Wheels[0]);
	const auto GunHome = Gun->GetRelativeLocation();
	const auto WheelStart = Front->GetComponentQuat();
	Scout->AddActorWorldOffset({42.,0.,0.});
	Rig->Present(.25f, true, true, 125);
	TestTrue(TEXT("Travel one radius rolls one radian"), FMath::IsNearlyEqual(
		WheelStart.AngularDistance(Front->GetComponentQuat()), 1., .001));
	TestTrue(TEXT("Gun recoils and lens rises"), Gun->GetRelativeLocation().X < GunHome.X - 10.
		&& Sensor->GetRelativeRotation().Pitch > 20.);
	for (auto* Door : Doors)
	{
		TestTrue(TEXT("Clear of glass"), FMath::Abs(CastChecked<USceneComponent>(Door)->GetRelativeLocation().Y) > 20.);
	}
	Rig->Present(.25f, false, false, 90);
	const auto Aerials = Scout->GetComponentsByTag(UStaticMeshComponent::StaticClass(), TEXT("ScoutAntenna"));
	const auto* Antenna = Aerials.Num() == 1 ? CastChecked<USceneComponent>(Aerials[0]) : nullptr;
	TestTrue(TEXT("Antenna reacts independently to damage"), Antenna && !Antenna->GetRelativeRotation().IsNearlyZero(5.));
	TestTrue(TEXT("Hit rocks mast as barrel returns"), FMath::Abs(Sensor->GetRelativeRotation().Roll) > 5.
		&& Gun->GetRelativeLocation().Equals(GunHome));
	Rig->Present(.45f, false, false, 90);
	TestTrue(TEXT("Lens retracts and damage reaction settles"), FMath::IsNearlyZero(Sensor->GetRelativeRotation().Pitch)
		&& FMath::IsNearlyZero(Sensor->GetRelativeRotation().Roll));
	for (auto* Door : Doors)
	{
		TestTrue(TEXT("Shutters reset"), CastChecked<USceneComponent>(Door)->GetRelativeLocation().IsNearlyZero());
	}
	TestTrue(TEXT("Antenna settles"), Antenna && Antenna->GetRelativeRotation().IsNearlyZero(.1));
	const uint32 Id = Scout->GetEntityId();
	TestTrue(TEXT("Lethal hit queued"), Battle.Match.Combat.ScheduleImpact(1, Id, 125, Battle.State->Step() + 1));
	Battle.Nav->Step();
	TestNull(TEXT("No surviving gameplay unit"), Battle.World->GetSubsystem<URealmEntityRegistry>()->Find(Id));
	int32 Props = 0;
	for (TActorIterator<AActor> It(Battle.World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("ScoutRemnant")))
		{
			++Props;
			TestTrue(TEXT("Local cosmetic only"), !It->IsA<ARealmEntity>() && !It->GetIsReplicated()
				&& !It->GetActorEnableCollision() && It->GetLifeSpan() > 0.f && It->GetLifeSpan() <= 2.f);
		}
	}
	TestEqual(TEXT("One short-lived scout wreck"), Props, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHaulerArtTest, "GardenOfRealms.Art.Hauler",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmHaulerArtTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto& Harvest = Battle.Match.Harvest;
	const uint32 Id = Harvest.GetWorkers(0)[0];
	auto* Truck = Battle.World->GetSubsystem<URealmEntityRegistry>()->Find(Id);
	FRealmBlockout::Dress(Truck, Data);
	TInlineComponentArray<UStaticMeshComponent*> Parts(Truck);
	int32 Wheels = 0;
	UStaticMeshComponent* Rear = nullptr;
	UStaticMeshComponent* Cargo = nullptr;
	for (auto* Part : Parts)
	{
		TestTrue(TEXT("Cosmetic components do not block picking"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		if (Part->ComponentHasTag(TEXT("HaulerWheel")))
		{
			++Wheels;
			if (Part->GetRelativeLocation().X < -100.)
			{
				Rear = Part;
			}
		}
		if (Part->ComponentHasTag(TEXT("HaulerCargo")))
		{
			Cargo = Part;
		}
	}
	TestEqual(TEXT("Six independent wheels"), Wheels, 6);
	if (!TestTrue(TEXT("Empty truck starts without visible crystals"), Rear && Cargo && !Cargo->IsVisible()))
	{
		return false;
	}
	auto* Hopper = Cargo->GetAttachParent();
	const uint32 Mine = Harvest.AddDeposit(Truck->GetActorLocation() + FVector(300,550,0), 100, 0);
	Battle.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	FRealmOrder Gather;
	Gather.Kind = ERealmOrderKind::Interact;
	Gather.Sequence = 1;
	Gather.UnitIds = {Id};
	Gather.TargetEntityId = Mine;
	if (!TestTrue(TEXT("Order an actual delivery"),
		Battle.World->GetSubsystem<URealmOrderRouter>()->Submit(0, Gather) == ERealmOrderResult::Accepted))
	{
		return false;
	}
	int32 LoadedAt = 0;
	int32 Tipping = 0;
	double Travel = 0.;
	double Rotation = 0.;
	for (int32 Step = 1; Step <= 400; ++Step)
	{
		const auto Start = Truck->GetActorLocation();
		const auto StartAngle = Rear->GetRelativeRotation().Quaternion();
		Battle.Nav->Step();
		Travel += FVector::Distance(Start, Truck->GetActorLocation());
		Rotation += StartAngle.AngularDistance(Rear->GetRelativeRotation().Quaternion());
		const auto Amount = Harvest.Cargo(Id);
		if (!TestEqual(TEXT("No early cargo removal"), Cargo->IsVisible(), Amount > 0))
		{
			return false;
		}
		if (Amount && !LoadedAt)
		{
			LoadedAt = Step;
			const auto View = FRealmSeatView::Build(0, Harvest, Battle.Match.Production);
			TestTrue(TEXT("Full load in seat view"), View.Entities.ContainsByPredicate([Id](const auto& Item)
			{
				return Item.Id == Id && Item.bFullAtLoading && Item.CarriedCrystals == 100;
			}));
		}
		if (Amount && FMath::Abs(Hopper->GetRelativeRotation().Roll) > 30.)
		{
			++Tipping;
		}
		if (LoadedAt && !Amount)
		{
			AddInfo(FString::Printf(TEXT("Hauler load %d credit %d tilt %d distance %.2f wheel %.2f"),
				LoadedAt, Step, Tipping, Travel, Rotation * 54.));
			return TestTrue(TEXT("Wheels track the trip until one delivery"), Tipping > 0 && Travel > 900.
				&& FMath::IsNearlyEqual(Travel, Rotation * 54., .1)
				&& Harvest.GetEconomy(0)->GetCollected() == 100);
		}
	}
	AddError(TEXT("Truck never completed its trip"));
	return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHaulerRampTest, "GardenOfRealms.Art.HaulerRamp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmHaulerRampTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto* Truck = Battle.World->GetSubsystem<URealmEntityRegistry>()->Find(Battle.Match.Harvest.GetWorkers(0)[0]);
	Truck->SetActorLocation(FVector(170,-3200,0));
	FRealmBlockout::Dress(Truck, Data);
	auto* Rig = Truck->FindComponentByClass<URealmHaulerVisual>();
	TInlineComponentArray<UStaticMeshComponent*> Parts(Truck);
	TArray<UStaticMeshComponent*> Wheels;
	UStaticMeshComponent* Body = nullptr;
	UStaticMeshComponent* Cargo = nullptr;
	for (auto* Part : Parts)
	{
		if (Part->ComponentHasTag(TEXT("HaulerWheel")))
		{
			Wheels.Add(Part);
		}
		if (Part->ComponentHasTag(TEXT("HaulerChassis")))
		{
			Body = Part;
		}
		if (Part->ComponentHasTag(TEXT("HaulerCargo")))
		{
			Cargo = Part;
		}
	}
	if (!TestTrue(TEXT("Rig and all six wheels"), Rig && Body && Cargo && Wheels.Num() == 6))
	{
		return false;
	}
	// Measure the closest deck point independently of the suspension solver.
	double MaxGap = 0.;
	double MaxSlip = 0.;
	int32 Samples = 0;
	for (int32 Direction : {1, -1})
	{
		for (int32 I = 1; I <= 320; ++I)
		{
			const double Y = Direction * (-3200. + I * 20.);
			const double Z = FRealmRoadGraph::SurfaceZ(Y);
			const FVector Start = Wheels[0]->GetComponentLocation();
			const auto StartAngle = Wheels[0]->GetRelativeRotation().Quaternion();
			Truck->SetActorLocation(FVector(170,Y,Z));
			Rig->UpdateHaul(0, false, 0, 0);
			for (const auto* Wheel : Wheels)
			{
				MaxGap = FMath::Max(MaxGap, HaulerContactError(Wheel->GetComponentLocation()));
				++Samples;
			}
			if (I > 2)
			{
				const double Arc = 54. * StartAngle.AngularDistance(Wheels[0]->GetRelativeRotation().Quaternion());
				MaxSlip = FMath::Max(MaxSlip, FMath::Abs(Arc - FVector::Distance(Start, Wheels[0]->GetComponentLocation())));
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Ramp samples %d gap %.4f cm slip %.4f cm"), Samples, MaxGap, MaxSlip));
	TestTrue(TEXT("Contact across ramp seams"), MaxGap < .1);
	TestTrue(TEXT("Rolling on ramp seams"), MaxSlip < .1);
	for (double Y : {-2900., -2050., -1430., 0., 1560., 2450., 2850.})
	{
		Truck->SetActorLocation(FVector(-19500., Y, .5 * FRealmRoadGraph::SurfaceZ(Y)));
		Rig->UpdateHaul(0, false, 0, 0);
		for (const auto* Wheel : Wheels)
		{
			TestTrue(TEXT("Lower ridge profile"), HaulerContactError(Wheel->GetComponentLocation(), .5) < .1);
		}
	}
	// The ground-level route under the bridge must never inherit deck height.
	Truck->SetActorLocation(FVector(170,0,0));
	Rig->UpdateHaul(100, true, 0, 0);
	Truck->SetActorLocation(FVector(170,25,0));
	Rig->UpdateHaul(100, true, 0, 0);
	const auto Before = Body->GetRelativeRotation().Pitch;
	const auto WheelRotation = Wheels.Last()->GetRelativeRotation();
	Rig->UpdateHaul(100, true, 0, 0);
	const auto Dip = Body->GetRelativeRotation().Pitch;
	for (int32 I = 0; I < 20; ++I)
	{
		Rig->UpdateHaul(100, true, 0, 0);
	}
	TestTrue(TEXT("Loaded stop keeps cargo and lets suspension settle"), Cargo->IsVisible() && Before > Dip
		&& FMath::IsNearlyEqual(Body->GetRelativeRotation().Pitch, 1.3, .02)
		&& WheelRotation.Equals(Wheels.Last()->GetRelativeRotation(), .01));
	for (auto* Wheel : Wheels)
	{
		TestTrue(TEXT("Old road stays at grade"), FMath::IsNearlyEqual(Wheel->GetComponentLocation().Z, 54., .1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSampleTest, "GardenOfRealms.Art.FiveSamples",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSampleTest::RunTest(const FString& Parameters)
{
	struct FSample
	{
		const TCHAR* Folder;
		const TCHAR* Key;
		const TCHAR* Anchors;
		double MinLength;
		double MaxLength;
		bool bRigged;
	};
	const FSample Samples[] = {
		{TEXT("Civilizations/Federation"), TEXT("FED_U01_Mesh"), TEXT("Cargo"), 280., 520., false},
		{TEXT("Civilizations/Federation"), TEXT("FED_B07_Mesh"), TEXT("Exit AirExit Crane Relay"), 730., 1040., false},
		{TEXT("Civilizations/Emerald"), TEXT("EMR_U09_Mesh"), TEXT("Workshop Winch_L Winch_R"), 540., 990., true},
		{TEXT("Civilizations/Emerald"), TEXT("EMR_B01_Mesh"), TEXT("Exit Beacon"), 980., 1280., false},
		{TEXT("Environment/Bay"), TEXT("BAY_BridgeSpan"), TEXT("Deck Underpass"), 820., 1100., false}
	};
	int32 ValidSamples = 0;
	int32 MissingSockets = 0;
	for (const auto& Sample : Samples)
	{
		const FString Path = FString::Printf(TEXT("/Game/%s/%s.%s"), Sample.Folder, Sample.Key, Sample.Key);
		auto* Object = LoadObject<UObject>(nullptr, *Path, nullptr, LOAD_NoWarn);
		const auto* Mesh = Cast<UStaticMesh>(Object);
		const auto* Rig = Cast<USkeletalMesh>(Object);
		if (!TestTrue(*Path, Sample.bRigged ? Rig != nullptr : Mesh != nullptr))
		{
			continue;
		}
		const FBox Bounds = Rig ? Rig->GetBounds().GetBox() : Mesh->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const bool bScale = Size.X >= Sample.MinLength && Size.X <= Sample.MaxLength && Size.Z > 100.;
		const bool bGround = FMath::Abs(Bounds.Min.Z) < 5. && Bounds.IsInsideXY(FVector::ZeroVector);
		const bool bCollision = Rig ? Rig->GetSkeleton() && Rig->GetPhysicsAsset()
			&& Rig->GetPhysicsAsset()->SkeletalBodySetups.Num() > 0 :
			Mesh->GetBodySetup() && Mesh->GetBodySetup()->AggGeom.GetElementCount() > 0;
		AddInfo(FString::Printf(TEXT("%s bounds %s, base %.2f cm"), Sample.Key, *Size.ToString(), Bounds.Min.Z));
		TestTrue(TEXT("Scale, ground pivot and collision"), bScale && bGround && bCollision);
		const int32 Levels = Rig ? Rig->GetLODNum() : Mesh->GetNumLODs();
		TestEqual(TEXT("Three levels of detail"), Levels, 3);
		if (Rig)
		{
			TestEqual(TEXT("Complete quadruped rig"), Rig->GetRefSkeleton().GetNum(), 21);
			for (const auto& Leg : {TEXT("Fore_LFoot"), TEXT("Fore_RFoot"), TEXT("Hind_LFoot"), TEXT("Hind_RFoot")})
			{
				TestTrue(Leg, Rig->GetRefSkeleton().FindBoneIndex(FName(Leg)) != INDEX_NONE);
			}
		}
		else if (Mesh->GetName() == TEXT("BAY_BridgeSpan") && Mesh->GetBodySetup())
		{
			const auto& Hulls = Mesh->GetBodySetup()->AggGeom.ConvexElems;
			TestEqual(TEXT("Two piers and two surfaces"), Hulls.Num(), 4);
			int32 Roads = 0;
			for (const auto& Hull : Hulls)
			{
				const FBox Box = Hull.CalcAABB(FTransform::Identity, FVector::OneVector);
				if (Box.IsInsideXY(FVector::ZeroVector))
				{
					++Roads;
					TestTrue(TEXT("Open clearance under bridge"), Box.Max.Z < 16. || Box.Min.Z > 720.);
				}
			}
			TestEqual(TEXT("Two independent road hits"), Roads, 2);
		}
		else if (Mesh->GetName() == TEXT("FED_U01_Mesh"))
		{
			const auto* Cargo = Mesh->FindSocket(TEXT("Cargo"));
			TestTrue(TEXT("Cargo aft, +X forward"), Cargo && Cargo->RelativeLocation.Equals(FVector(-78,0,144), .5));
		}
		const int32 Slots = Rig ? Rig->GetMaterials().Num() : Mesh->GetStaticMaterials().Num();
		for (int32 I = 0; I < Slots; ++I)
		{
			const auto* Material = Rig ? Rig->GetMaterials()[I].MaterialInterface.Get() : Mesh->GetMaterial(I);
			TestTrue(TEXT("Sample palette"), Material && Material->GetName().StartsWith(TEXT("MI_Realm_")));
		}
		AddInfo(FString::Printf(TEXT("%s LODs %d slots %d"), Sample.Key, Levels, Slots));
		TArray<FString> Anchors;
		FString(Sample.Anchors).ParseIntoArrayWS(Anchors);
		for (const FString& Anchor : Anchors)
		{
			const FName Id(*Anchor);
			const bool bFound = Rig ? Rig->GetRefSkeleton().FindBoneIndex(Id) != INDEX_NONE : Mesh->FindSocket(Id) != nullptr;
			MissingSockets += !TestTrue(*FString::Printf(TEXT("%s / %s"), Sample.Key, *Anchor), bFound);
		}
		ValidSamples += bScale && bGround && bCollision;
	}
	TestTrue(TEXT("Samples"), ValidSamples == 5 && MissingSockets == 0);
	return true;
}

#endif
