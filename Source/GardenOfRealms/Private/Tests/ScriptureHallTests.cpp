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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmScriptureHallRig, "GardenOfRealms.Art.ScriptureHallRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmScriptureHallRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	const FVector Center(4300.,-7100.,0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("TAI_B06"));
	Site->SetMaxHealth(1350);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	auto Find = [&](FName Tag) -> UStaticMeshComponent*
	{
		const auto Parts = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(*Tag.ToString(), Parts.Num(), 1))
		{
			return nullptr;
		}
		auto* Part = CastChecked<UStaticMeshComponent>(Parts[0]);
		TestTrue(TEXT("Visual only"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
		return Part;
	};
	const auto* Base = Find(TEXT("HallBase"));
	if (!Base)
	{
		return false;
	}
	const int32 Stripe = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Seat color"), Stripe != INDEX_NONE && Base->GetMaterial(Stripe)
		&& Base->GetMaterial(Stripe) != Base->GetStaticMesh()->GetMaterial(Stripe));
	TestTrue(TEXT("Desk faces default camera"), Base->GetSocketLocation(TEXT("Lab")).Equals(Center + FVector(-234.,0.,151.), .1));
	const double FloorZ[] = {56.,370.,643.};
	const double RoofZ[] = {318.,591.,835.};
	for (int32 I = 0; I < 3; ++I)
	{
		const auto* Floor = Find(*FString::Printf(TEXT("HallFloor%d"), I));
		const auto* Roof = Find(*FString::Printf(TEXT("HallRoof%d"), I));
		TestTrue(TEXT("Eaves rest above the matching floor"), Floor && Roof && Roof->GetAttachParent() == Floor
			&& Floor->GetComponentLocation().Equals(Center + FVector(0.,0.,FloorZ[I]), .1)
			&& Roof->GetComponentLocation().Equals(Center + FVector(0.,0.,RoofZ[I]), .1));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const auto* Scroll = Find(*FString::Printf(TEXT("HallScroll%d"), I));
		const auto* Roll = Find(*FString::Printf(TEXT("HallRoll%d"), I));
		const auto* Shelf = Find(*FString::Printf(TEXT("HallShelf%d"), I));
		const double Side = I ? 1. : -1.;
		TestTrue(TEXT("Hanging silk and independent rollers"), Scroll && Roll && Shelf
			&& Scroll->GetComponentLocation().Equals(Center + FVector(-268.,Side * 152.,581.),.1)
			&& Roll->GetComponentLocation().Equals(Center + FVector(-268.,Side * 152.,345.),.1)
			&& Shelf->GetComponentLocation().Equals(Center + FVector(-242.,Side * 202.,74.),.1));
	}
	const auto* Blind = Find(TEXT("HallBlind"));
	const auto* Rod = Find(TEXT("HallRod"));
	TestTrue(TEXT("Closed blind covers entrance"), Blind && Rod
		&& Blind->GetComponentLocation().Equals(Center + FVector(-284.,0.,299.),.1)
		&& Rod->GetComponentLocation().Equals(Center + FVector(-284.,0.,85.),.1));
	return true;
}

#endif
