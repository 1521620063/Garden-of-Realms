#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmEmeraldInfantryVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldInfantryAssets, "GardenOfRealms.Art.EmeraldInfantryAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmEmeraldInfantryAssets::RunTest(const FString& Parameters)
{
	const TCHAR* Folders[] = {TEXT("LongbowElf"), TEXT("VineGuard"), TEXT("HawkArcher")};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FString Prefix = FString::Printf(TEXT("EMR_U0%d_"), Index + 3);
		auto Load = [&](const FString& Name)
		{
			const FString Folder = Name == TEXT("Mesh") ? FString() : FString(Folders[Index]) + TEXT("/");
			const FString Key = Prefix + Name;
			const FString Path = TEXT("/Game/Civilizations/Emerald/") + Folder + Key + TEXT(".") + Key;
			const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
			if (TestNotNull(Key, Mesh))
			{
				TestEqual(Key + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
			}
			return Mesh;
		};
		const auto* Hull = Load(TEXT("Mesh"));
		if (!Hull)
		{
			continue;
		}
		const auto Bounds = Hull->GetBoundingBox();
		TestTrue(Prefix + TEXT(" Feet on ground"), FMath::Abs(Bounds.Min.Z) < .6 && Bounds.Max.Z > 235. && Bounds.Max.Z < 380.);
		const auto* Body = Load(TEXT("Body"));
		TestTrue(Prefix + TEXT(" Visible seat trim"), Body && Body->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
		for (const TCHAR* Part : {TEXT("Head"), TEXT("ThighL"), TEXT("ThighR"), TEXT("BootL"), TEXT("BootR"),
			TEXT("ArmL"), TEXT("ArmR"), TEXT("BracerL"), TEXT("BracerR"), TEXT("Arrow")})
		{
			Load(Part);
		}
		const bool bGuard = Index == 1;
		const auto* Weapon = Load(bGuard ? TEXT("Crossbow") : TEXT("Bow"));
		const FName Name(bGuard ? TEXT("Muzzle") : TEXT("Arrow"));
		const auto* Socket = Hull->FindSocket(Name);
		const auto* Local = Weapon ? Weapon->FindSocket(Name) : nullptr;
		const FVector Pivot = bGuard ? FVector(60., 35., 164.) : FVector(70., -21., 159.);
		TestTrue(Prefix + TEXT(" Weapon socket matches assembled model"), Socket && Local
			&& Socket->RelativeLocation.Equals(Pivot + Local->RelativeLocation, .2));
		if (bGuard)
		{
			const auto* Shield = Load(TEXT("Shield"));
			const auto* Root = Hull->FindSocket(TEXT("Root"));
			const auto* Anchor = Shield ? Shield->FindSocket(TEXT("Root")) : nullptr;
			TestTrue(TEXT("Broad shield and low root socket"), Root && Anchor && Shield
				&& Root->RelativeLocation.Equals({68., -37., 36.}, .2)
				&& (Root->RelativeLocation - Anchor->RelativeLocation).Equals({68., -37., 125.}, .2)
				&& Shield->GetBoundingBox().GetSize().Y > 106. && Shield->GetBoundingBox().GetSize().Z > 160.
				&& Socket && Socket->RelativeLocation.Equals({151., 35., 175.}, .2));
			for (const TCHAR* Side : {TEXT("RootL"), TEXT("RootR")})
			{
				const auto* Foot = Load(Side);
				TestTrue(TEXT("Long articulated root claws"), Foot && Foot->GetBoundingBox().GetSize().X > 42.);
			}
		}
		else
		{
			Load(TEXT("StringA"));
			Load(TEXT("StringB"));
			TestTrue(Prefix + TEXT(" Arrow leaves the grip"), Local && Local->RelativeLocation.IsNearlyZero(.2));
			if (Index == 0)
			{
				TestTrue(TEXT("Horizontal longbow"), Weapon && Weapon->GetBoundingBox().GetSize().Y > 264.
					&& Weapon->GetBoundingBox().GetSize().Z < 50.);
			}
			else
			{
				const auto* Plume = Load(TEXT("Plume"));
				TestTrue(TEXT("Tall recurved bow and swept feather crest"), Plume && Weapon && Bounds.Max.Z > 320.
					&& Plume->GetBoundingBox().GetSize().Z > 110. && Weapon->GetBoundingBox().GetSize().Z > 165.
					&& Weapon->GetBoundingBox().GetSize().X > 95.);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldInfantryRig, "GardenOfRealms.Art.EmeraldInfantryRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmEmeraldInfantryRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	for (int32 Kind = 3; Kind <= 5; ++Kind)
	{
		const FName Id(*FString::Printf(TEXT("EMR_U0%d"), Kind));
		auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector(400. * Kind, -6500., 0.), FRotator::ZeroRotator);
		Unit->Initialize(0, Id);
		Unit->SetMaxHealth(125);
		FRealmBlockout::Dress(Unit, Data);
		FRealmBlockout::Dress(Unit, Data);
		auto Find = [&](const TCHAR* Name) -> UStaticMeshComponent*
		{
			const FString Tag = FString(TEXT("Emerald")) + Name;
			const auto Parts = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), FName(*Tag));
			if (!TestEqual(Id.ToString() + TEXT(" ") + Tag, Parts.Num(), 1))
			{
				return nullptr;
			}
			auto* Mesh = CastChecked<UStaticMeshComponent>(Parts[0]);
			TestTrue(Tag + TEXT(" visual only"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
				&& !Mesh->CanEverAffectNavigation() && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetNumLODs() == 3);
			return Mesh;
		};
		const auto* Body = Find(TEXT("Body"));
		if (!Body)
		{
			continue;
		}
		const int32 Slot = Body->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Seat colour on mantle"), Slot >= 0 && Body->GetMaterial(Slot)
			&& Body->GetMaterial(Slot) != Body->GetStaticMesh()->GetMaterial(Slot));
		for (const TCHAR* Name : {TEXT("Head"), TEXT("ThighL"), TEXT("ThighR"), TEXT("BootL"), TEXT("BootR"),
			TEXT("ArmL"), TEXT("ArmR"), TEXT("BracerL"), TEXT("BracerR"), TEXT("Arrow")})
		{
			Find(Name);
		}
		if (Kind == 4)
		{
			const auto* Shield = Find(TEXT("Shield"));
			const auto* Bolt = Find(TEXT("Crossbow"));
			const auto* Left = Find(TEXT("RootL"));
			const auto* Right = Find(TEXT("RootR"));
			TestTrue(TEXT("Root claws retracted while free to move"), Shield && Bolt && Left && Right
				&& Shield->DoesSocketExist(TEXT("Root")) && Bolt->DoesSocketExist(TEXT("Muzzle"))
				&& !Left->IsVisible() && !Right->IsVisible());
		}
		else
		{
			const auto* Bow = Find(TEXT("Bow"));
			const auto* A = Find(TEXT("StringA"));
			const auto* B = Find(TEXT("StringB"));
			TestTrue(TEXT("Two cords share a nock"), A && B && Bow && Bow->DoesSocketExist(TEXT("Arrow"))
				&& A->GetComponentLocation().Equals(B->GetComponentLocation(), .1));
			if (Kind == 5)
			{
				Find(TEXT("Plume"));
			}
		}
		auto* Rig = Unit->FindComponentByClass<URealmEmeraldInfantryVisual>();
		auto* Arrow = Find(TEXT("Arrow"));
		auto* Leg = Find(TEXT("ThighL"));
		auto* Wrist = Find(TEXT("BracerR"));
		if (!TestNotNull(TEXT("Pose driver"), Rig) || !Arrow || !Leg || !Wrist)
		{
			continue;
		}
		Unit->AddActorWorldOffset({0., 78., 0.});
		Rig->Present(.05f, 125, false, 0, {});
		TestTrue(TEXT("Leg swings along travel"), Leg->GetRelativeRotation().Pitch < -25.
			&& Rig->GetForwardVector().Equals(FVector::RightVector, .01));
		Rig->Present(.3f, 125, Kind == 4, 0, {});
		const FVector Aim(-600., 800., Kind == 5 ? 1000. : 0.);
		const FVector Other(-800., 600., 0.);
		const uint32 Second = Kind == 3 ? 42 : 0;
		Rig->Present(0.f, 125, Kind == 4, 41, Aim, Second, Other);
		Rig->Present(.15f, 125, Kind == 4, 41, Aim, Second, Other);
		const auto* Weapon = Arrow->GetAttachParent();
		const FVector Axis = Kind == 5 ? FRotator(34., 0., 0.).Vector() : FVector::ForwardVector;
		if (Kind == 4)
		{
			const auto* Left = Find(TEXT("RootL"));
			const auto* Right = Find(TEXT("RootR"));
			TestTrue(TEXT("Root claws spread outwards"), Left && Right && Left->IsVisible() && Right->IsVisible()
				&& Left->GetRelativeRotation().Yaw < -20. && Right->GetRelativeRotation().Yaw > 20.);
		}
		else
		{
			const FVector Brace = Axis * (Kind == 5 ? -32. : -39.);
			for (int32 I = 0; I < 2; ++I)
			{
				const auto* Cord = Find(I ? TEXT("StringB") : TEXT("StringA"));
				const FVector Tip = Kind == 5 ? FRotator(34., 0., 0.).RotateVector({0., 0., I ? -96. : 96.})
					: FVector(0., I ? 143. : -143., 0.);
				const FVector Palm = Kind == 5 ? FVector(22.47, -61., 2.11) : FVector(10., -61., 20.);
				TestTrue(TEXT("Draw hand, arrow and cord meet while each bow tip stays fixed"), Cord
					&& Cord->GetRelativeLocation().Size() > 63.
					&& Cord->GetRelativeTransform().TransformPosition(Tip).Equals(Brace + Tip, .1)
					&& Arrow->GetComponentTransform().TransformPosition(Brace).Equals(Cord->GetComponentLocation(), .1)
					&& Wrist->GetComponentTransform().TransformPosition(Palm).Equals(Cord->GetComponentLocation(), .1));
			}
			TestTrue(TEXT("Bow aimed before release"), Weapon->GetComponentQuat().RotateVector(Axis).Equals(Aim.GetSafeNormal(), .01));
		}
		Rig->Present(.18f, 105, Kind == 4, 0, {});
		TestTrue(Id.ToString() + TEXT(" released shaft follows aim through recoil"), Arrow->IsVisible()
			&& Arrow->GetRelativeLocation().Size() > 150.
			&& Arrow->GetComponentQuat().RotateVector(Axis).Equals(Aim.GetSafeNormal(), .01));
		if (Kind == 3)
		{
			const auto* Extra = Find(TEXT("Extra"));
			TestTrue(TEXT("Second arrow diverges"), Extra && Extra->IsVisible() && Extra->GetForwardVector().Equals(Other.GetSafeNormal(), .01));
		}
		if (Kind == 4)
		{
			const auto* Shield = Find(TEXT("Shield"));
			TestTrue(TEXT("Shield absorbs hit while planted"), Shield && Shield->GetRelativeScale3D().X < .65
				&& Body->GetRelativeRotation().IsNearlyZero());
		}
		else
		{
			TestTrue(TEXT("Shoulder recoils"), Body->GetRelativeRotation().Roll > 15.);
		}
		Rig->Present(.25f, 105, false, 0, {});
		TestFalse(TEXT("Spent arrow hidden"), Arrow->IsVisible());
		if (Kind == 4)
		{
			const auto* Root = Find(TEXT("RootL"));
			TestTrue(TEXT("Released guard retracts claws"), Root && !Root->IsVisible());
		}
		Rig->Present(.42f, 105, false, 41, Aim);
		Rig->Present(.35f, 105, false, 0, {});
		TestTrue(TEXT("Can fire again at same target"), Arrow->IsVisible() && Arrow->GetRelativeLocation().Size() > 200.);
		if (Kind == 3)
		{
			const auto* Extra = Find(TEXT("Extra"));
			TestTrue(TEXT("Ordinary shot after volley has no extra arrow"), Extra && !Extra->IsVisible());
		}
	}
	return true;
}

#endif
