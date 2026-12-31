#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpiritForgeAssets, "GardenOfRealms.Art.SpiritForgeAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSpiritForgeAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B07")) : nullptr;
	if (!TestNotNull(TEXT("SpiritForge definition"), Spec))
	{
		return false;
	}
	for (const TCHAR* Name : {TEXT("Mesh"), TEXT("Base"), TEXT("Frame"), TEXT("Hammer"), TEXT("Handle"),
		TEXT("Wing0"), TEXT("Wing1"), TEXT("Furnace"), TEXT("Billet"), TEXT("Door0"),
		TEXT("Door1"), TEXT("Fire"), TEXT("Anvil")})
	{
		const bool bWhole = FCString::Strcmp(Name, TEXT("Mesh")) == 0;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/%sTAI_B07_%s.TAI_B07_%s"),
			bWhole ? TEXT("") : TEXT("SpiritForge/"), Name, Name);
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Mesh))
		{
			continue;
		}
		TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
		if (bWhole)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Five by four forge below the crossbeam"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 580. && Bounds.Max.Z < 850.
				&& Bounds.Min.X >= -500. && Bounds.Max.X <= 500. && Bounds.Min.Y >= -400. && Bounds.Max.Y <= 400.
				&& Bounds.GetSize().X > 950. && Bounds.GetSize().Y > 750.);
		}
		if (bWhole || FCString::Strcmp(Name, TEXT("Base")) == 0)
		{
			const auto* Exit = Mesh->FindSocket(TEXT("Exit"));
			const FVector Landing = FRealmPlacement::ExitPoint(*Spec,FVector::ZeroVector,false);
			TestTrue(TEXT("Exit matches the production landing point"), Exit && Exit->RelativeLocation.Equals(Landing, .1));
			AddInfo(FString::Printf(TEXT("Spirit Forge ground exit %s"), *Landing.ToString()));
		}
	}
	return true;
}

#endif
