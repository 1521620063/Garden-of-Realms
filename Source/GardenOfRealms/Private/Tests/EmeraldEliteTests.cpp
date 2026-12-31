#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Tests/RealmResearchMatch.h"
#include "Units/RealmUnit.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldEliteAssets, "GardenOfRealms.Art.EmeraldEliteAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmEmeraldEliteAssets::RunTest(const FString& Parameters)
{
	const TCHAR* Folders[] = {TEXT("LeafHunter"), TEXT("ForestPriest"), TEXT("AncientMammoth"), TEXT("WorldTree")};
	for (int32 Kind = 12; Kind <= 15; ++Kind)
	{
		const FString Prefix = FString::Printf(TEXT("EMR_U%d_"), Kind);
		const FString Folder = Folders[Kind - 12];
		auto Load = [&](FString Name)
		{
			const FString Key = Prefix + Name;
			const FString Base = Name == TEXT("Mesh") ? FString() : Folder + TEXT("/");
			const FString Path = TEXT("/Game/Civilizations/Emerald/") + Base + Key + TEXT(".") + Key;
			const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
			if (TestNotNull(Key, Mesh))
			{
				TestEqual(Key + TEXT(" three LODs"), Mesh->GetNumLODs(), 3);
			}
			return Mesh;
		};
		const auto* Hull = Load(TEXT("Mesh"));
		if (!Hull)
		{
			continue;
		}
		const auto Box = Hull->GetBoundingBox();
		TestTrue(Prefix + TEXT(" ground pivot"), FMath::Abs(Box.Min.Z) < 1.);
		const auto* Body = Load(TEXT("Body"));
		TestTrue(Prefix + TEXT(" seat trim"), Body && Body->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE);
		const auto* Head = Load(TEXT("Head"));
		auto Socket = [&](const UStaticMesh* Part, FName Name, FVector Pivot, FVector Point)
		{
			const auto* Whole = Hull->FindSocket(Name);
			const auto* Local = Part ? Part->FindSocket(Name) : nullptr;
			TestTrue(Prefix + Name.ToString(), Whole && Local && Whole->RelativeLocation.Equals(Point, .2)
				&& (Pivot + Local->RelativeLocation).Equals(Point, .2));
		};
		if (Kind <= 13)
		{
			for (FString Side : {TEXT("L"), TEXT("R")})
			{
				Load(TEXT("Arm") + Side);
				Load(TEXT("Bracer") + Side);
				Load(TEXT("Thigh") + Side);
				Load(TEXT("Boot") + Side);
				Load((Kind == 12 ? TEXT("Cape") : TEXT("Vine")) + Side);
			}
			if (Kind == 12)
			{
				const auto* Bow = Load(TEXT("Bow"));
				Load(TEXT("Arrow"));
				Load(TEXT("StringA"));
				Load(TEXT("StringB"));
				Socket(Bow, TEXT("Arrow"), {58., -24., 149.}, {58., -24., 149.});
				TestTrue(TEXT("Compact bow below longbow span"), Bow && Bow->GetBoundingBox().GetSize().Y > 130.
					&& Bow->GetBoundingBox().GetSize().Y < 200. && Box.Max.Z < 270.);
			}
			else
			{
				const auto* Staff = Load(TEXT("Staff"));
				Load(TEXT("Pod"));
				Socket(Staff, TEXT("StaffTip"), {52., 42., 151.}, {72., 42., 334.});
				TestTrue(TEXT("Raised forked staff"), Staff && Staff->GetBoundingBox().GetSize().Y > 75. && Box.Max.Z > 340.);
			}
		}
		else if (Kind == 14)
		{
			for (FString Side : {TEXT("L"), TEXT("R")})
			{
				Load(TEXT("Ear") + Side);
				Load(TEXT("Tusk") + Side);
				Load(TEXT("Fore") + Side);
				Load(TEXT("Hind") + Side);
				Load(TEXT("HindFoot") + Side);
			}
			Load(TEXT("Trunk"));
			Load(TEXT("TrunkTip"));
			Load(TEXT("ForeFootR"));
			Socket(Head, TEXT("Tusk"), {151., 0., 282.}, {244., 0., 213.});
			Socket(Load(TEXT("ForeFootL")), TEXT("Paw"), {121., -68., 118.}, {143., -68., 0.});
			TestTrue(TEXT("Long forward tusks"), Box.Max.X > 390. && Box.Max.Z > 395.);
		}
		else
		{
			for (FString Side : {TEXT("L"), TEXT("R")})
			{
				Load(TEXT("Arm") + Side);
				Load(TEXT("Root") + Side);
				Load(TEXT("Bough") + Side);
			}
			Load(TEXT("HandL"));
			Load(TEXT("Seed"));
			Socket(Load(TEXT("HandR")), TEXT("Hand_R"), {102., 246., 186.}, {157., 246., 145.});
			Socket(Load(TEXT("Crown")), TEXT("Canopy"), {0., 0., 545.}, {0., 0., 690.});
			TestTrue(TEXT("High canopy and broad reach"), Box.Max.Z > 740. && Box.GetSize().Y > 640.);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmEmeraldEliteRig, "GardenOfRealms.Art.EmeraldEliteRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmEmeraldEliteRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("EMR"));
	for (int32 Kind : {12, 13, 14, 15})
	{
		const FName Id(*FString::Printf(TEXT("EMR_U%02d"), Kind));
		auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector(0., -7000., 0.), FRotator::ZeroRotator);
		Unit->Initialize(0, Id);
		Unit->SetMaxHealth(326);
		FRealmBlockout::Dress(Unit, Data);
		FRealmBlockout::Dress(Unit, Data);
		auto Part = [&](FString Name) -> UStaticMeshComponent*
		{
			const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), FName(*(TEXT("Elite") + Name)));
			if (!TestEqual(Id.ToString() + Name, Pieces.Num(), 1))
			{
				return nullptr;
			}
			auto* Mesh = CastChecked<UStaticMeshComponent>(Pieces[0]);
			TestTrue(Name + TEXT(" visual only"), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision
				&& !Mesh->CanEverAffectNavigation() && Mesh->GetStaticMesh()->GetNumLODs() == 3);
			return Mesh;
		};
		const auto* Body = Part(TEXT("Body"));
		if (!Body)
		{
			continue;
		}
		const int32 Slot = Body->GetMaterialIndex(TEXT("lamp"));
		TestTrue(TEXT("Seat trim"), Slot >= 0 && Body->GetMaterial(Slot)
			&& Body->GetMaterial(Slot) != Body->GetStaticMesh()->GetMaterial(Slot));
		Part(TEXT("Head"));

		TArray<FString> Pairs;
		if (Kind <= 13)
		{
			Pairs = {TEXT("Arm"), TEXT("Bracer"), TEXT("Thigh"), TEXT("Boot"), Kind == 12 ? TEXT("Cape") : TEXT("Vine")};
			if (Kind == 12)
			{
				Part(TEXT("StringA"));
				Part(TEXT("StringB"));
			}
		}
		else if (Kind == 14)
		{
			Pairs = {TEXT("Ear"), TEXT("Tusk"), TEXT("Fore"), TEXT("ForeFoot"), TEXT("Hind"), TEXT("HindFoot")};
			Part(TEXT("Trunk"));
			Part(TEXT("TrunkTip"));
		}
		else
		{
			Pairs = {TEXT("Arm"), TEXT("Hand"), TEXT("Root"), TEXT("Bough")};
			Part(TEXT("Crown"));
		}
		for (const auto& Pair : Pairs)
		{
			for (FString Side : {TEXT("L"), TEXT("R")})
			{
				const auto* Joint = Part(Pair + Side);
				if (Pair == TEXT("Root") || Pair == TEXT("Boot") || Pair.EndsWith(TEXT("Foot")))
				{
					TestTrue(Pair + Side + TEXT(" rests on ground"), Joint
						&& FMath::Abs(Joint->Bounds.Origin.Z - Joint->Bounds.BoxExtent.Z) < 1.);
				}
			}
		}
		if (Kind != 14)
		{
			const auto* Anchor = Part(Kind == 12 ? TEXT("Bow") : Kind == 13 ? TEXT("Staff") : TEXT("HandR"));
			const auto* Payload = Part(Kind == 12 ? TEXT("Arrow") : Kind == 13 ? TEXT("Pod") : TEXT("Seed"));
			const FName SlotName(Kind == 12 ? TEXT("Arrow") : Kind == 13 ? TEXT("StaffTip") : TEXT("Hand_R"));
			TestTrue(TEXT("Payload at socket"), Anchor && Payload
				&& Anchor->GetSocketLocation(SlotName).Equals(Payload->GetComponentLocation(), .1));
		}
	}
	return true;
}

#endif
