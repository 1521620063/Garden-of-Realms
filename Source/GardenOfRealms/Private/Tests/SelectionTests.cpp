#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Commands/RealmSelection.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSelectionTest, "GardenOfRealms.Selection.SelectOwnedUnits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmSelectionTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (!TestNotNull(TEXT("World registry"), Registry))
	{
		World->DestroyWorld(false);
		return false;
	}
	FRealmSelection Selected(Registry);
	TArray<uint32> Owned;
	for (int32 Index = 0; Index < 19; ++Index)
	{
		Owned.Add(World->SpawnActor<ARealmUnit>()->Initialize(0, TEXT("FED_U03")));
	}
	Owned.Add(World->SpawnActor<ARealmBuilding>()->Initialize(0, TEXT("FED_B03")));
	ARealmUnit* Enemy = World->SpawnActor<ARealmUnit>();
	const uint32 Foreign = Enemy->Initialize(1, TEXT("EMR_U03"));
	Enemy->SetVisibleTo(0, true);
	const uint32 Fog = World->SpawnActor<ARealmUnit>()->Initialize(1, TEXT("EMR_U03"));
	ARealmUnit* Hidden = World->SpawnActor<ARealmUnit>();
	const uint32 HiddenId = Hidden->Initialize(0, TEXT("FED_U03"));
	Hidden->SetVisibleTo(0, false);
	ARealmUnit* Dead = World->SpawnActor<ARealmUnit>();
	const uint32 DeadId = Dead->Initialize(0, TEXT("FED_U03"));
	Dead->Destroy();
	TestNull(TEXT("Retired"), Registry->Find(DeadId));
	TestTrue(TEXT("Visible enemy"), Registry->VisibleIds(0).Contains(Foreign));
	TestFalse(TEXT("Fog"), Registry->VisibleIds(0).Contains(Fog));
	TArray<uint32> Candidates{Foreign, Fog, DeadId, 0, MAX_uint32, Owned[0], HiddenId};
	for (int32 Index = Owned.Num() - 1; Index >= 0; --Index)
	{
		Candidates.Add(Owned[Index]);
	}
	Selected.Replace(0, Candidates);
	TestEqual(TEXT("LiveOwned"), Selected.GetLiveIds().Num(), 20);
	TestTrue(TEXT("Stable mixed selection"), Selected.GetLiveIds() == Owned);
	Selected.StoreGroup(3);
	Selected.Toggle({Owned[0], Owned[0], Foreign});
	TestEqual(TEXT("Toggle once per distinct ID"), Selected.GetLiveIds().Num(), 19);
	Selected.Replace(0, {});
	TestTrue(TEXT("Deselect"), Selected.GetLiveIds().IsEmpty());
	Registry->Find(Owned[1])->Destroy();
	Registry->Find(Owned[2])->SetVisibleTo(0, false);
	Selected.RecallGroup(3);
	TestEqual(TEXT("Prune on recall"), Selected.GetLiveIds().Num(), 18);
	Registry->Find(Owned[0])->Destroy();
	TestEqual(TEXT("Prune before sending"), Selected.GetLiveIds().Num(), 17);
	const uint32 Fresh = World->SpawnActor<ARealmUnit>()->Initialize(0, TEXT("FED_U03"));
	TestTrue(TEXT("No reuse"), Fresh > DeadId);
	Selected.Toggle({Fresh});
	TestTrue(TEXT("Add to group selection"), Selected.GetLiveIds().Contains(Fresh));
	Selected.Replace(1, {Foreign});
	Selected.RecallGroup(3);
	TestTrue(TEXT("Control groups cannot cross seats"), Selected.GetLiveIds().IsEmpty());
	World->DestroyWorld(false);
	return true;
}

#endif
