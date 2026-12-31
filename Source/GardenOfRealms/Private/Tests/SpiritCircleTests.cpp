#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSpiritCircleAssets, "GardenOfRealms.Art.SpiritCircleAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSpiritCircleAssets::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("TAI_B04")) : nullptr;
	if (!TestNotNull(TEXT("SpiritCircle definition"), Spec))
	{
		return false;
	}
	for (const TCHAR* Name : {TEXT("Mesh"), TEXT("Base"), TEXT("Stele0"), TEXT("Stele1"), TEXT("Stele2"),
		TEXT("Screen0"), TEXT("Screen1"), TEXT("Screen2"), TEXT("Jade0"), TEXT("Jade1"), TEXT("Jade2"),
		TEXT("Light0"), TEXT("Light1"), TEXT("Light2")})
	{
		const bool bWhole = FCString::Strcmp(Name, TEXT("Mesh")) == 0;
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/%sTAI_B04_%s.TAI_B04_%s"),
			bWhole ? TEXT("") : TEXT("SpiritCircle/"), Name, Name);
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!TestNotNull(Name, Mesh))
		{
			continue;
		}
		TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
		if (bWhole)
		{
			const auto Bounds = Mesh->GetBoundingBox();
			TestTrue(TEXT("Three by three platform and three elevated steles"), Bounds.Min.Z >= -.1 && Bounds.Max.Z > 360.
				&& Bounds.Min.X >= -300. && Bounds.Max.X <= 300. && Bounds.Min.Y >= -300. && Bounds.Max.Y <= 300.
				&& Bounds.GetSize().X > 560. && Bounds.GetSize().Y > 560.);
		}
		if (bWhole || FCString::Strcmp(Name, TEXT("Base")) == 0)
		{
			const auto* Retreat = Mesh->FindSocket(TEXT("Retreat"));
			const auto* Formation = Mesh->FindSocket(TEXT("Formation"));
			TestTrue(TEXT("Meditation mat and formation axis"), Retreat && Formation
				&& Retreat->RelativeLocation.Equals(FVector(0.,0.,58.), .1)
				&& Formation->RelativeLocation.Equals(FVector(0.,0.,102.), .1));
		}
	}
	return true;
}

#endif
