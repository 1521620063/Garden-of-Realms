#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshResources.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHerbalistAssets, "GardenOfRealms.Art.TaixuHerbalistAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmHerbalistAssets::RunTest(const FString& Parameters)
{
	auto Load = [&](const FString& Part)
	{
		const FString Key = TEXT("TAI_U09_") + Part;
		const FString Folder = Part == TEXT("Mesh") ? TEXT("") : TEXT("Herbalist/");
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
	TestTrue(TEXT("Standing on road"), FMath::Abs(Whole->GetBoundingBox().Min.Z) < .5);
	for (const TCHAR* Name : {TEXT("Head"), TEXT("Thigh"), TEXT("Boot"), TEXT("Sleeve"),
		TEXT("SleeveFar"), TEXT("Palm"), TEXT("PalmFar"), TEXT("Bag"), TEXT("Pill")})
	{
		Load(Name);
	}
	const auto* Body = Load(TEXT("Body"));
	TestTrue(TEXT("Team shoulder inlay"), Body && Body->GetMaterialIndex(TEXT("lamp")) >= 0);
	const auto* Bottle = Load(TEXT("Gourd"));
	const auto* Cork = Load(TEXT("Stopper"));
	const auto* Socket = Whole->FindSocket(TEXT("Flask"));
	const auto* Lip = Bottle ? Bottle->FindSocket(TEXT("Flask")) : nullptr;
	if (!TestTrue(TEXT("Removable cork aligned to pouring socket"), Bottle && Cork && Socket && Lip
		&& Socket->RelativeLocation.Equals(FVector(38., 76., 242.), .1)
		&& Lip->RelativeLocation.Equals(FVector(0., 0., 52.), .1)
		&& FMath::Abs(Cork->GetBoundingBox().Min.Z) < .2 && Bottle->GetRenderData()))
	{
		return false;
	}
	const auto& Verts = Bottle->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
	double Lower = 0., Upper = 0., Waist = 0.;
	for (uint32 I = 0; I < Verts.GetNumVertices(); ++I)
	{
		const FVector P(Verts.VertexPosition(I));
		double& Radius = P.Z < -9. ? Lower : P.Z > 9. ? Upper : Waist;
		Radius = FMath::Max(Radius, P.Size2D());
	}
	TestTrue(TEXT("Two distinct lobes with narrow cord waist"), Lower > 31. && Upper > 22.
		&& Lower > Upper && Waist > 9. && Waist < Upper * .65);
	return true;
}

#endif
