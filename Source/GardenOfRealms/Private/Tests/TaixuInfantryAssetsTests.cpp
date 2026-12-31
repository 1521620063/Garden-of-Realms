#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshResources.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTaixuInfantryAssets, "GardenOfRealms.Art.TaixuInfantryAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmTaixuInfantryAssets::RunTest(const FString& Parameters)
{
	struct FOutfit
	{
		const TCHAR* Code;
		const TCHAR* Folder;
		const TCHAR* Weapon;
		FVector Grip;
		FVector Tip;
	};
	const FOutfit Outfits[] = {
		{TEXT("TAI_U03"), TEXT("OuterDisciple"), TEXT("Blade"), {52., 55., 125.}, {228., 55., 92.}},
		{TEXT("TAI_U04"), TEXT("GreatSword"), TEXT("Blade"), {48., 12., 162.}, {114., 144., 327.}},
		{TEXT("TAI_U05"), TEXT("ThunderDisciple"), TEXT("Seal"), {49., 87., 246.}, {49., 87., 292.}}
	};
	for (const auto& Outfit : Outfits)
	{
		const FString Code = Outfit.Code;
		auto LoadPart = [&](const FString& Part)
		{
			const FString Key = Code + TEXT("_") + Part;
			const FString Path = TEXT("/Game/Civilizations/Taixu/") +
				(Part == TEXT("Mesh") ? FString() : FString(Outfit.Folder) + TEXT("/")) + Key + TEXT(".") + Key;
			auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
			if (TestNotNull(Key, Mesh))
			{
				TestEqual(Key + TEXT(" detail levels"), Mesh->GetNumLODs(), 3);
			}
			return Mesh;
		};
		const auto* Whole = LoadPart(TEXT("Mesh"));
		if (!Whole)
		{
			continue;
		}
		const auto Box = Whole->GetBoundingBox();
		TestTrue(Code + TEXT(" boots grounded, human scale"), FMath::Abs(Box.Min.Z) < .5
			&& Box.Max.Z > 275. && Box.Max.Z < 340.);
		const auto* Body = LoadPart(TEXT("Body"));
		TestTrue(Code + TEXT(" team color"), Body && Body->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
		for (const TCHAR* Part : {TEXT("Head"), TEXT("Thigh"), TEXT("Boot"), TEXT("Sleeve"),
			TEXT("SleeveFar"), TEXT("Palm"), TEXT("PalmFar")})
		{
			LoadPart(Part);
		}
		const bool bThunder = Code == TEXT("TAI_U05");
		const FName Socket = bThunder ? TEXT("Focus") : TEXT("SwordTip");
		const auto* Weapon = LoadPart(Outfit.Weapon);
		const auto* Tip = Whole->FindSocket(Socket);
		const auto* Local = Weapon ? Weapon->FindSocket(Socket) : nullptr;
		TestTrue(Code + TEXT(" moving tip matches full mesh"), Tip && Local
			&& Tip->RelativeLocation.Equals(Outfit.Tip, .1)
			&& (Local->RelativeLocation + Outfit.Grip).Equals(Outfit.Tip, .1));
		if (bThunder)
		{
			const auto* Second = Whole->FindSocket(TEXT("FocusFar"));
			TestTrue(TEXT("Separate high seals with dark border and bright strike"), Second && Weapon
				&& Second->RelativeLocation.Equals(FVector(49., -87., 292.), .1)
				&& Weapon->GetMaterialIndex(TEXT("glass")) != INDEX_NONE
				&& Weapon->GetMaterialIndex(TEXT("amber")) != INDEX_NONE
				&& Weapon->GetBoundingBox().GetSize().Y > 36.);
		}
		else if (Weapon && Local && TestNotNull(Code + TEXT(" render data"), Weapon->GetRenderData()))
		{
			// Measure across the blade past the guard, independent of its angle in the hand.
			const auto& Positions = Weapon->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
			const FVector Axis = Local->RelativeLocation.GetSafeNormal();
			double Radius = 0.;
			for (uint32 I = 0; I < Positions.GetNumVertices(); ++I)
			{
				const FVector Point(Positions.VertexPosition(I));
				const double Along = FVector::DotProduct(Point, Axis);
				if (Along > 35.)
				{
					Radius = FMath::Max(Radius, (Point - Axis * Along).Size());
				}
			}
			if (Code == TEXT("TAI_U03"))
			{
				LoadPart(TEXT("Sheath"));
				TestTrue(TEXT("Long low straight sword"), Weapon->GetBoundingBox().GetSize().X > 190.
					&& Radius > 6. && Radius < 9.);
			}
			else
			{
				TestTrue(TEXT("Wide blade rises beyond shoulder"), Radius > 25. && Radius < 32.
					&& Weapon->GetBoundingBox().GetSize().Z > 190.);
			}
		}
	}
	return true;
}

#endif
