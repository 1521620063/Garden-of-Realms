#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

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

#endif
