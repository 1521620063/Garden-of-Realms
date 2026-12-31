#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordWardAssets, "GardenOfRealms.Art.SwordWardAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSwordWardAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B05")) : nullptr;
	if (!TestNotNull(TEXT("SwordWard definition"), Spec))
	{
		return false;
	}
	for (const TCHAR* Name : {TEXT("Mesh"), TEXT("Base"), TEXT("Rack0"), TEXT("Rack1"), TEXT("Rack2"),
		TEXT("Blade0"), TEXT("Blade1"), TEXT("Blade2"), TEXT("Patrol0"), TEXT("Patrol1")})
	{
		const bool bWhole = FCString::Strcmp(Name, TEXT("Mesh")) == 0;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/%sTAI_B05_%s.TAI_B05_%s"),
			bWhole ? TEXT("") : TEXT("SwordWard/"), Name, Name);
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Mesh))
		{
			continue;
		}
		TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
		if (bWhole)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Low two by two plinth"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 130. && Bounds.Max.Z < 200.
				&& Bounds.Min.X >= -200. && Bounds.Max.X <= 200. && Bounds.Min.Y >= -200. && Bounds.Max.Y <= 200.
				&& Bounds.GetSize().X > 360. && Bounds.GetSize().Y > 360.);
		}
		if (bWhole || FCString::Strcmp(Name, TEXT("Base")) == 0)
		{
			const auto* Muzzle = Mesh->FindSocket(TEXT("Muzzle"));
			TestTrue(TEXT("Central blade tip"), Muzzle && Muzzle->RelativeLocation.Equals(FVector(181.,0.,154.), .1));
		}
	}
	return true;
}

#endif
