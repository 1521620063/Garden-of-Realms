#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmYardAssets, "GardenOfRealms.Art.DiscipleYardAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmYardAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B03")) : nullptr;
	if (!TestNotNull(TEXT("Yard definition"), Spec))
	{
		return false;
	}
	for (const TCHAR* Name : {TEXT("Mesh"), TEXT("Base"), TEXT("WingL"), TEXT("WingR"), TEXT("Gallery"),
		TEXT("DoorL"), TEXT("DoorR"), TEXT("Dummy"), TEXT("Rack"), TEXT("Swords")})
	{
		const bool bWhole = FCString::Strcmp(Name, TEXT("Mesh")) == 0;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/%sTAI_B03_%s.TAI_B03_%s"),
			bWhole ? TEXT("") : TEXT("DiscipleYard/"), Name, Name);
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Mesh))
		{
			continue;
		}
		TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
		if (bWhole)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Full four by three foundation and raised roof"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 440.
				&& Bounds.Min.X >= -400. && Bounds.Max.X <= 400. && Bounds.Min.Y >= -300. && Bounds.Max.Y <= 300.
				&& Bounds.GetSize().X > 750. && Bounds.GetSize().Y > 560.);
		}
		if (bWhole || FCString::Strcmp(Name, TEXT("Base")) == 0)
		{
			const auto* Socket = Mesh->FindSocket(TEXT("Exit"));
			const FVector Point = FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector);
			TestTrue(TEXT("Front courtyard exit"), Socket && Socket->RelativeLocation.Equals(Point, .1)
				&& Point.Equals(FVector(0.,550.,0.), .1));
		}
	}
	return true;
}

#endif
