#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RealmLayout.h"
#include "Core/RealmMatchTravel.h"
#include "Core/RealmMatchRules.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenMapGeometryTest, "GardenOfRealms.OpenMap.Geometry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOpenMapGeometryTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Large land level exists"), FPackageName::DoesPackageExist(TEXT("/Game/Maps/L_OPEN")));
	for (const int32 Count : {2, 3, 4, 5, 8})
	{
		FRealmLayoutData Sites;
		const FString Path = FString::Printf(TEXT("/Game/Data/Maps/DA_OPEN_%d.DA_OPEN_%d"), Count, Count);
		auto* Asset = LoadObject<URealmLayout>(nullptr, *Path, nullptr, LOAD_NoWarn);
		if (!TestTrue(*Path, Asset && Asset->Resolve(TEXT("OPEN"), Count, Sites)))
		{
			continue;
		}
		TestEqual(TEXT("Equal map size"), Sites.HalfExtent, 60000.);
		TestEqual(TEXT("Active bases only"), Sites.Starts.Num(), Count);
		TestEqual(TEXT("Near fields"), Sites.NearMines.Num(), Count);
		TestEqual(TEXT("Flank fields"), Sites.Expansions.Num(), Count);
		TestEqual(TEXT("Shared fields"), Sites.RichMines.Num(), Count);
		for (int32 I = 0; I < Count; ++I)
		{
			const FVector Home = Sites.Starts[I];
			const FVector Next = Sites.Starts[(I + 1) % Count];
			const FVector Rich = Sites.RichMines[I];
			TestTrue(TEXT("Start radius"), FMath::IsNearlyEqual(Home.Size2D(), 48000., 1.));
			TestTrue(TEXT("Even spacing"), FMath::IsNearlyEqual(FVector::Dist2D(Home, Next), 96000. * FMath::Sin(UE_DOUBLE_PI / Count), 1.));
			TestTrue(TEXT("Short hauls"), FMath::IsNearlyEqual(FVector::Dist2D(Home, Sites.NearMines[I]), 3600., 1.));
			TestTrue(TEXT("Flank expansion"), FMath::IsNearlyEqual(FVector::Dist2D(Home, Sites.Expansions[I]), 15000., 1.));
			TestTrue(TEXT("Contested, equidistant"), FMath::IsNearlyEqual(FVector::Dist2D(Home, Rich), FVector::Dist2D(Next, Rich), 1.));
			TestTrue(TEXT("Open centre"), FMath::IsNearlyEqual(Rich.Size2D(), 16500., 1.));
		}
	}
	return true;
}
#endif
