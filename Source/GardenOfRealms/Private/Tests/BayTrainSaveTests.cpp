#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmBayTrainVisual.h"
#include "Commands/RealmPlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/RealmMatchTravel.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "SaveGame/RealmSaveGame.h"
#include "Tests/RealmOfflineWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBayTrainSave, "GardenOfRealms.Art.BayTrainSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBayTrainSave::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	const auto Config = URealmMatchTravel::Duel(false, 0, 802);
	FOfflineWorld Live(*Data);
	if (!TestTrue(TEXT("Start BAY"), Live.Start(Config)))
	{
		return false;
	}

	for (int64 Step : {115, 230, 260})
	{
		for (int64 I = Live.Nav->SimulationStep(); I < Step; ++I)
		{
			Live.Nav->Step();
		}
		const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
		ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
		FRealmOfflineSnapshot Saved, Read;
		FText Error;
		FOfflineWorld Loaded(*Data);
		if (!TestTrue(TEXT("Capture battle at departure"), Live.Match.Capture(Config, Saved))
			|| !TestTrue(TEXT("Write offline slot"), FRealmSaveGame::Write(Slot, Saved, Error))
			|| !TestTrue(TEXT("Read offline slot"), FRealmSaveGame::Read(Slot, Read, Error))
			|| !TestTrue(TEXT("Restore BAY in a fresh world"), Read.Step == Step && Loaded.Match.RestoreFresh(Read))
			|| !TestEqual(TEXT("Clock restored before presentation"), Loaded.Nav->SimulationStep(), Step))
		{
			return false;
		}
		auto* Player = Loaded.World->SpawnActor<ARealmPlayerController>();
		if (!TestNotNull(TEXT("Local commander"), Player))
		{
			return false;
		}
		// No game mode or local viewport exists in this standalone fixture.
		Player->SetAsLocalPlayerController();
		Loaded.World->AddController(Player);
		Player->AssignSeat(0);
		TActorIterator<ARealmBayTrainVisual> It(Loaded.World);
		if (!TestTrue(TEXT("One local controller and a train"), Player->IsLocalController()
			&& Loaded.World->GetFirstPlayerController() == Player && It))
		{
			return false;
		}
		auto* Train = *It;
		++It;
		TestFalse(TEXT("No duplicate departure after loading"), static_cast<bool>(It));

		// This offline fixture does not dispatch BeginPlay. Register the actor's regular
		// tick as BeginPlay would, then present the first frame without advancing the match.
		Train->RegisterAllActorTickFunctions(true, false);
		if (!TestTrue(TEXT("Departure starts with ticking enabled"), Train->IsActorTickEnabled()))
		{
			return false;
		}
		Train->Tick(.05f);
		const bool bDeparting = Step < 240;
		TestEqual(TEXT("Tick stops after departure"), Train->IsActorTickEnabled(), bDeparting);
		const auto* Rails = Train->FindComponentByClass<UInstancedStaticMeshComponent>();
		TestTrue(TEXT("Track persists after loading"), Rails && Rails->IsVisible() && Rails->GetInstanceCount() == 14);
		int32 Index = 0;
		for (const TCHAR* Name : {TEXT("Cab"), TEXT("Coach"), TEXT("Tail")})
		{
			const auto Parts = Train->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Name);
			if (!TestEqual(Name, Parts.Num(), 1))
			{
				return false;
			}
			const auto* Car = CastChecked<UStaticMeshComponent>(Parts[0]);
			TestEqual(TEXT("First frame visibility"), Car->IsVisible(), bDeparting);
			if (bDeparting)
			{
				const FVector Expected(-10500., 1000. + 43.75 * Step - 1000. * Index, 22.);
				TestTrue(TEXT("No restart at the platform"), Car->GetComponentLocation().Equals(Expected, .1));
				const auto& Values = Car->GetCustomPrimitiveData().Data;
				const float Fade = Values.IsEmpty() ? 0.f : Values[0];
				TestTrue(TEXT("Exit fade resumes immediately"), FMath::IsNearlyEqual(Fade, Step == 230 ? .5f : 0.f, .001f));
			}
			++Index;
		}
		AddInfo(FString::Printf(TEXT("BAY train restored at step %lld"), Step));
	}
	return true;
}

#endif
