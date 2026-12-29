#if WITH_DEV_AUTOMATION_TESTS

#include "Buildings/RealmBuilding.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmCatalogAsset.h"
#include "Engine/World.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Units/RealmUnit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmVisionTest, "GardenOfRealms.Vision.HiddenAfterExit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmVisionTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Catalog = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Catalog))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	Router->Start(2, 26000.);
	Fog->Configure(Catalog, 2);
	auto Spawn = [&](FVector Location, uint8 Seat, FName Definition)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Location, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Definition);
		return Unit;
	};
	auto* Scout = Spawn({0,0,800}, 0, TEXT("FED_U02"));
	auto* High = Spawn({400,0,800}, 1, TEXT("EMR_U03"));
	auto* Low = Spawn({400,0,0}, 1, TEXT("EMR_U03"));
	auto* Hidden = Spawn({1000,0,800}, 1, TEXT("EMR_U12"));
	auto* Base = World->SpawnActor<ARealmBuilding>(FVector(1800,0,800), FRotator::ZeroRotator);
	const uint32 Building = Base->Initialize(1, TEXT("EMR_B03"));
	const uint32 Lower = Low->GetEntityId(), Upper = High->GetEntityId();
	Fog->SetConcealed(Hidden->GetEntityId(), true);
	Fog->Refresh(1, {{Lower, 1}});
	TestTrue(TEXT("Deck"), Fog->CanObserve(0, Upper));
	TestFalse(TEXT("UnderBridge"), Fog->CanObserve(0, Lower));
	TestTrue(TEXT("Owner views own lower unit"), Fog->CanObserve(1, Lower));
	TestFalse(TEXT("Unknown seat"), Fog->CanObserve(2, Upper));
	TestFalse(TEXT("Beyond detection radius"), Fog->CanObserve(0, Hidden->GetEntityId()));
	TestTrue(TEXT("Visible building"), Fog->CanObserve(0, Building));
	const auto* Friendly = Fog->Contacts(0).Find(Scout->GetEntityId());
	const auto* Enemy = Fog->Contacts(0).Find(Upper);
	const auto* Site = Fog->Contacts(0).Find(Building);
	TestTrue(TEXT("Minimap distinguishes visible seats"), Friendly && Friendly->Owner == 0
		&& Enemy && Enemy->Owner == 1 && Site && Site->Owner == 1);
	TestTrue(TEXT("Audible visible source"), Fog->CuePosition(0, Building).IsSet());
	TestFalse(TEXT("Layered exploration"), Fog->Explored(0, Low->GetActorLocation(), 1));
	TestFalse(TEXT("Unexplored"), Fog->Explored(0, FVector(16000,0,0), 0));
	FRealmOrder Attack;
	Attack.Kind = ERealmOrderKind::Attack;
	Attack.UnitIds = {Scout->GetEntityId()};
	Attack.TargetEntityId = Lower;
	Attack.Sequence = 1;
	TestTrue(TEXT("Hidden attack blocked"), Router->Submit(0, Attack) == ERealmOrderResult::InvalidTarget);
	Attack.TargetEntityId = Upper;
	Attack.Sequence++;
	TestTrue(TEXT("Visible attack"), Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
	Hidden->SetActorLocation({750,0,800});
	Fog->Refresh(2, {{Lower, 1}});
	TestTrue(TEXT("Within detection radius"), Fog->CanObserve(0, Hidden->GetEntityId()));
	const FVector Last = Base->GetActorLocation();
	Scout->SetActorLocation({9000,0,0});
	Fog->Refresh(3, {{Lower, 1}});
	TestFalse(TEXT("Lost contact"), Fog->CanObserve(0, Upper));
	TestFalse(TEXT("No unit marker"), Fog->Contacts(0).Contains(Upper));
	TestTrue(TEXT("Explored persists"), Fog->Explored(0, Last, 0));
	TestFalse(TEXT("Placement requires live vision"), Fog->Visible(0, Last, 0));
	Base->SetActorLocation({-8000,0,0});
	High->SetActorLocation({-7500,0,0});
	Fog->Refresh(4, {{Lower, 1}});
	const auto* Memory = Fog->Contacts(0).Find(Building);
	TestFalse(TEXT("No sound or preview from an old footprint"), Fog->CuePosition(0, Building).IsSet());
	TestFalse(TEXT("Cannot localize a hidden unit"), Fog->CuePosition(0, Upper).IsSet());
	TestTrue(TEXT("Stale building snapshot"), Memory && Memory->bRemembered && Memory->Position == Last && Memory->Step == 2);
	TestTrue(TEXT("No active seat badge on old footprint"), Memory && Memory->Owner == MAX_uint8);
	Attack.Sequence++;
	TestTrue(TEXT("No tracking outside vision"), Router->Submit(0, Attack) == ERealmOrderResult::InvalidTarget);
	Scout->SetActorLocation(FVector::ZeroVector);
	Fog->Refresh(5, {{Lower, 1}});
	TestFalse(TEXT("Clear old footprint on revisit"), Fog->Contacts(0).Contains(Building));
	World->DestroyWorld(false);
	return true;
}

#endif
