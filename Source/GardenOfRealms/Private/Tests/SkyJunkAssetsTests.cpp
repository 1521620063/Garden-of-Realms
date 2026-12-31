#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshResources.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSkyJunkAssets, "GardenOfRealms.Art.SkyJunkAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSkyJunkAssets::RunTest(const FString& Parameters)
{
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_U11_") + Part;
		const FString Folder = Part == TEXT("Mesh") ? TEXT("") : TEXT("SkyJunk/");
		const FString Path = TEXT("/Game/Civilizations/Taixu/") + Folder + Key + TEXT(".") + Key;
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (TestNotNull(Key, Mesh))
		{
			TestEqual(Key + TEXT(" LOD count"), Mesh->GetNumLODs(), 3);
		}
		return Mesh;
	};
	const auto* Whole = Load(TEXT("Mesh"));
	if (!Whole)
	{
		return false;
	}
	const auto* Hull = Load(TEXT("Hull"));
	const auto* Rudder = Load(TEXT("Rudder"));
	const auto* Sail = Load(TEXT("Sail"));
	const auto* Top = Load(TEXT("Top"));
	const auto* Pennant = Load(TEXT("Pennant"));
	const auto* Bow = Load(TEXT("Bow"));
	const auto* Side = Load(TEXT("Side"));
	const auto* Lid = Load(TEXT("Lid"));
	if (!Hull || !Rudder || !Sail || !Top || !Pennant || !Bow || !Side || !Lid)
	{
		return false;
	}
	const auto Bounds = Whole->GetBoundingBox();
	TestTrue(TEXT("Slender hull, keel origin and upright sail"), FMath::Abs(Bounds.Min.Z) < 1.
		&& Bounds.GetSize().X > 2. * Bounds.GetSize().Y && Bounds.Max.Z > 515.
		&& Hull->GetBoundingBox().GetSize().X > 720.);
	TestTrue(TEXT("Separate upper and lower canvas"), Top->GetBoundingBox().GetSize().Z > 110.
		&& Sail->GetBoundingBox().GetSize().Z > 135. && Sail->GetBoundingBox().GetSize().X > 240.);
	TestTrue(TEXT("Seat color across hull and canvas"), Hull->GetMaterialIndex(TEXT("lamp")) >= 0
		&& Top->GetMaterialIndex(TEXT("lamp")) >= 0);
	TestTrue(TEXT("Hinged stern and bow covers"), Rudder->GetBoundingBox().Min.X < -95.
		&& Lid->GetBoundingBox().Min.Z < -24.);
	auto CheckMuzzle = [&](const UStaticMesh* Gun, FName Socket, FVector Pivot, FVector Direction)
	{
		const auto* Local = Gun->FindSocket(Socket);
		const auto* Fixed = Whole->FindSocket(Socket);
		TestTrue(Socket.ToString() + TEXT(" bore clears pivot and matches hull"),
			Fixed && Local && (Local->RelativeLocation + Pivot).Equals(Fixed->RelativeLocation, .1)
			&& FVector::DotProduct(Direction, Local->RelativeLocation) > 85.
			&& Local->RelativeLocation.GetSafeNormal().Equals(Direction, .001));
	};
	CheckMuzzle(Bow, TEXT("GunBow"), {214.,0.,215.}, FVector::ForwardVector);
	const auto* Muzzle = Whole->FindSocket(TEXT("GunBow"));
	if (!Muzzle || !Hull->GetRenderData())
	{
		return false;
	}
	const auto& Verts = Hull->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
	double Highest = 0.;
	for (uint32 I = 0; I < Verts.GetNumVertices(); ++I)
	{
		const FVector P = FVector(Verts.VertexPosition(I)) + FVector(0.,0.,92.);
		if (P.X > Muzzle->RelativeLocation.X)
		{
			Highest = FMath::Max(Highest, P.Z);
		}
	}
	TestTrue(TEXT("Open bow battery clears raised prow by one bore radius"), Highest + 11. < Muzzle->RelativeLocation.Z);
	TestTrue(TEXT("Jade insignia on lower canvas"), Sail->GetMaterialIndex(TEXT("gold")) >= 0
		&& Sail->GetMaterialIndex(TEXT("glass")) >= 0 && Sail->GetMaterialIndex(TEXT("mint")) >= 0);
	CheckMuzzle(Side, TEXT("GunSide"), {16.,99.,131.}, FVector::RightVector);
	return true;
}

#endif
