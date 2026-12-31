#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmScriptureHallAssets, "GardenOfRealms.Art.ScriptureHallAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmScriptureHallAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B06")) : nullptr;
	if (!TestNotNull(TEXT("ScriptureHall definition"), Spec))
	{
		return false;
	}
	for (const TCHAR* Name : {TEXT("Mesh"), TEXT("Base"), TEXT("Floor0"), TEXT("Floor1"), TEXT("Floor2"),
		TEXT("Roof0"), TEXT("Roof1"), TEXT("Roof2"), TEXT("Shelf0"), TEXT("Shelf1"),
		TEXT("Scroll0"), TEXT("Scroll1"), TEXT("Roll0"), TEXT("Roll1"), TEXT("Blind"), TEXT("Rod")})
	{
		const bool bWhole = FCString::Strcmp(Name, TEXT("Mesh")) == 0;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/%sTAI_B06_%s.TAI_B06_%s"),
			bWhole ? TEXT("") : TEXT("ScriptureHall/"), Name, Name);
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Mesh))
		{
			continue;
		}
		TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
		if (bWhole)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Four by four library with three eaves"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 850. && Bounds.Max.Z < 1100.
				&& Bounds.Min.X >= -400. && Bounds.Max.X <= 400. && Bounds.Min.Y >= -400. && Bounds.Max.Y <= 400.
				&& Bounds.GetSize().X > 750. && Bounds.GetSize().Y > 750.);
		}
		if (bWhole || FCString::Strcmp(Name, TEXT("Base")) == 0)
		{
			const auto* Lab = Mesh->FindSocket(TEXT("Lab"));
			TestTrue(TEXT("Study desk behind the blind"), Lab && Lab->RelativeLocation.Equals(FVector(0.,234.,151.), .1));
		}
	}
	return true;
}

#endif
