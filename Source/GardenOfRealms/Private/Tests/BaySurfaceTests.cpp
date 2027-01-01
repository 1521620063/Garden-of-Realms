#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBaySurfacePalette, "GardenOfRealms.Art.BaySurfacePalette",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBaySurfacePalette::RunTest(const FString& Parameters)
{
	const auto* Base = LoadObject<UMaterial>(nullptr, TEXT("/Game/Environment/Bay/Surface/M_BaySurface.M_BaySurface"));
	const auto* Paint = LoadObject<UMaterial>(nullptr, TEXT("/Game/Environment/RealmPalette/M_RealmSample.M_RealmSample"));
	if (!TestNotNull(TEXT("BAY surface material"), Base) || !TestNotNull(TEXT("Unit paint"), Paint))
	{
		return false;
	}

	auto Load = [](const TCHAR* Folder, const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Environment/Bay/%s/MI_%s.MI_%s"), Folder, Name, Name);
		return LoadObject<UMaterialInstanceConstant>(nullptr, *Path);
	};
	struct FFinish
	{
		const TCHAR* Name;
		const TCHAR* Pattern;
	};
	for (const FFinish& Finish : TArray<FFinish>{
		{TEXT("Grass"), TEXT("Meadow")}, {TEXT("Moss"), TEXT("Meadow")}, {TEXT("Pine"), TEXT("Meadow")},
		{TEXT("Jade"), TEXT("Meadow")}, {TEXT("Fern"), TEXT("Meadow")},
		{TEXT("Pond"), TEXT("Ripple")}, {TEXT("Aqua"), TEXT("Ripple")},
		{TEXT("Road"), TEXT("Paving")}, {TEXT("Tile"), TEXT("Paving")},
		{TEXT("Rock"), TEXT("Shingle")}, {TEXT("Clay"), TEXT("Shingle")},
		{TEXT("Iron"), TEXT("Shingle")}, {TEXT("Gold"), TEXT("Shingle")}})
	{
		const auto* Material = Load(TEXT("Surface"), Finish.Name);
		if (!TestTrue(Finish.Name, Material && Material->GetMaterial() == Base))
		{
			continue;
		}
		UTexture* Pattern = nullptr;
		const FString Path = FString::Printf(TEXT("/Game/Environment/Bay/Surface/T_Bay_%s.T_Bay_%s"), Finish.Pattern, Finish.Pattern);
		const bool bBound = Material->GetTextureParameterValue(FName(TEXT("Pattern")), Pattern);
		const auto* Map = Cast<UTexture2D>(Pattern);
		if (!TestTrue(Path + TEXT(" bound"), bBound && Map && Map->GetPathName() == Path))
		{
			continue;
		}
		// NullRHI need not create platform mip data. Check the imported source independently.
		TestTrue(Path + TEXT(" linear mask"), !Map->SRGB && Map->CompressionSettings == TC_Masks);
		TestTrue(Path + TEXT(" source resolution"), Map->Source.GetSizeX() == 1024 && Map->Source.GetSizeY() == 1024);
		float Scale = 0.f;
		FLinearColor Shade, Tint;
		TestTrue(FString(Finish.Name) + TEXT(" tiled and shaded"),
			Material->GetScalarParameterValue(FName(TEXT("TilesPerCm")), Scale) && Scale > 0.f && Scale <= .002f
			&& Material->GetVectorParameterValue(FName(TEXT("Shade")), Shade)
			&& Material->GetVectorParameterValue(FName(TEXT("Tint")), Tint)
			&& Shade.GetLuminance() < Tint.GetLuminance());
	}

	// Keep moving team markers and bridge signals independent of world-space tiling.
	struct FMarker
	{
		const TCHAR* Name;
		FLinearColor Tint;
	};
	for (const FMarker& Marker : TArray<FMarker>{
		{TEXT("Aqua"), {.106156f,.737205f,.851252f}}, {TEXT("Clay"), {.625345f,.098689f,.035614f}},
		{TEXT("Gold"), {.851252f,.436813f,.056374f}}, {TEXT("Jade"), {.037029f,.238828f,.166872f}},
		{TEXT("Tile"), {.796917f,.701169f,.476177f}}, {TEXT("Iron"), {.034230f,.063815f,.069727f}}})
	{
		const auto* Material = Load(TEXT("Signals"), Marker.Name);
		FLinearColor Color;
		TestTrue(FString(Marker.Name) + TEXT(" original marker color"), Material && Material->GetMaterial() == Paint
			&& Material->GetVectorParameterValue(FName(TEXT("Tint")), Color) && Color.Equals(Marker.Tint, .00001f));
	}
	return true;
}

#endif
