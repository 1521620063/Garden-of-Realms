#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/RealmResearchMatch.h"
#include "AI/RealmAIStrategyComponent.h"
#include "Core/RealmBlockout.h"
#include "UI/RealmAbilityBar.h"
#include "UI/RealmSelectionHUD.h"
#include "Civilizations/RealmFactionProfile.h"
#include "Commands/RealmPlayerController.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "Widgets/SViewport.h"
#include "HAL/IConsoleManager.h"

namespace
{
void CorrosionFixture(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	if (World->GetNetMode() == NM_Client && Args[0] == TEXT("Observe"))
	{
		if (const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController()))
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.Definition == TEXT("FED_B03") && Row.Owner == 0)
				{
					UE_LOG(LogTemp, Display, TEXT("Periodic guest health=%d steps=%d"), Row.Health, Row.CorrosionSteps);
				}
			}
		}
		return;
	}
	if (World->GetNetMode() == NM_ListenServer && Args[0] == TEXT("Spawn"))
	{
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("NGT_U08"))
			{
				auto* Site = World->SpawnActor<ARealmBuilding>(It->GetActorLocation() + FVector(900,0,0), FRotator::ZeroRotator);
				Site->Initialize(0, TEXT("FED_B03"));
				Site->SetMaxHealth(3000);
				return;
			}
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs CorrosionProbe(TEXT("Realm.TestCorrosion"), TEXT("Spawn or inspect a hostile barracks in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CorrosionFixture));

void FeatherFixture(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	if (World->GetNetMode() == NM_Client && Args[0] == TEXT("Observe"))
	{
		if (const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController()))
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.Definition == TEXT("FED_U10") && Row.Owner == 0)
				{
					UE_LOG(LogTemp, Display, TEXT("Feather guest health=%d"), Row.Health);
				}
			}
		}
		return;
	}
	if (World->GetNetMode() == NM_ListenServer && Args[0] == TEXT("Spawn"))
	{
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("EMR_U05"))
			{
				auto* Plane = World->SpawnActor<ARealmUnit>(It->GetActorLocation() + FVector(850,0,1200), FRotator::ZeroRotator);
				Plane->Initialize(0, TEXT("FED_U10"));
				Plane->SetMaxHealth(3000);
				return;
			}
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs FeatherProbe(TEXT("Realm.TestFeather"), TEXT("Spawn or inspect a hostile interceptor in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FeatherFixture));

TAutoConsoleVariable<int32> DashTargetHP(TEXT("Realm.TestDashTargetHP"), -1, TEXT("Last PIE dash target sample"));

void DashTargetFixture(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	if (Args[0] == TEXT("Spawn") && World->GetNetMode() == NM_ListenServer)
	{
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			const bool bNight = It->GetDefinitionId() == TEXT("NGT_U07");
			if (It->GetOwnerSeat() != 1 || (!bNight && It->GetDefinitionId() != TEXT("TAI_U07")))
			{
				continue;
			}
			auto Spawn = [&](const FVector& Offset, int32 Health)
			{
				if (auto* Target = World->SpawnActor<ARealmUnit>(It->GetActorLocation() + Offset, FRotator::ZeroRotator))
				{
					Target->Initialize(0, TEXT("FED_U01"));
					Target->SetMaxHealth(Health);
				}
			};
			// Spawn in reverse path order. Unique capacities identify the targets in both seat views.
			if (bNight)
			{
				Spawn(FVector(300, -80, 0), 3001);
			}
			Spawn(bNight ? FVector(150, 80, 0) : FVector(400, 0, 0), 3000);
			return;
		}
	}
	DashTargetHP.AsVariable()->Set(-1, ECVF_SetByCode);
	const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	if (!Player || (Args[0] != TEXT("First") && Args[0] != TEXT("Second")))
	{
		return;
	}
	const int32 Capacity = Args[0] == TEXT("First") ? 3000 : 3001;
	for (const auto& Row : Player->BattleView().Entities)
	{
		if (Row.Owner == 0 && Row.Definition == TEXT("FED_U01") && !Row.bRemembered && Row.MaxHealth == Capacity)
		{
			DashTargetHP.AsVariable()->Set(Row.Health, ECVF_SetByCode);
			return;
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs DashTargetProbe(TEXT("Realm.TestDashTarget"), TEXT("Spawn or sample charge targets in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DashTargetFixture));

void VolleyFixture(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("FED_U04"))
		{
			auto* Target = World->SpawnActor<ARealmUnit>(It->GetActorLocation() + FVector(900,0,0), FRotator::ZeroRotator);
			Target->Initialize(0, TEXT("NGT_U01"));
			Target->SetMaxHealth(3000);
			return;
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs VolleyProbe(TEXT("Realm.TestVolley"), TEXT("Spawn an unarmed target in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VolleyFixture));

void ShatterFixture(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	if (World->GetNetMode() == NM_Client && Args[0] == TEXT("Observe"))
	{
		if (const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController()))
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.Definition == TEXT("FED_U06") && Row.Owner == 0)
				{
					UE_LOG(LogTemp, Display, TEXT("Shatter guest steps=%d health=%d"), Row.ShatterSteps, Row.Health);
				}
			}
		}
		return;
	}
	if (World->GetNetMode() == NM_ListenServer && Args[0] == TEXT("Spawn"))
	{
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("NGT_U04"))
			{
				auto* Tank = World->SpawnActor<ARealmUnit>(It->GetActorLocation() + FVector(900,0,0), FRotator::ZeroRotator);
				Tank->Initialize(0, TEXT("FED_U06"));
				Tank->SetMaxHealth(3000);
				TArray<FString> Errors;
				FRealmBlockout::Dress(Tank, URealmCatalogAsset::LoadValidated(Errors));
				return;
			}
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs ShatterProbe(TEXT("Realm.TestShatter"), TEXT("Spawn or inspect an enemy heavy tank in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ShatterFixture));

void AirControlFixture(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	if (World->GetNetMode() == NM_Client && Args[0] == TEXT("Observe"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		if (Player)
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.Definition == TEXT("FED_U10"))
				{
					UE_LOG(LogTemp, Display, TEXT("Air control guest percent=%d steps=%d"), Row.AirSlowPercent, Row.AirSlowSteps);
				}
			}
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (Args[0] == TEXT("Spawn") && It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("TAI_U05"))
		{
			auto* Plane = World->SpawnActor<ARealmUnit>(It->GetActorLocation() + FVector(700,0,1200), FRotator::ZeroRotator);
			Plane->Initialize(0, TEXT("FED_U10"));
			Plane->SetMaxHealth(3000);
			return;
		}
		if (Args[0] == TEXT("Move") && It->GetOwnerSeat() == 0 && It->GetDefinitionId() == TEXT("FED_U10"))
		{
			FRealmOrder Move;
			Move.Sequence = 1;
			Move.UnitIds = {It->GetEntityId()};
			Move.Destination = It->GetActorLocation() + FVector(0,-3000,0);
			Move.Destination.Z = 0;
			const auto Result = World->GetSubsystem<URealmOrderRouter>()->Submit(0, Move);
			UE_LOG(LogTemp, Display, TEXT("Air control host move=%d percent=%d"), int32(Result), It->AirSlowPercent());
			return;
		}
	}
}

void PreviewDash(const TArray<FString>& Args, UWorld* World)
{
	auto* Player = World && World->WorldType == EWorldType::PIE ? World->GetFirstPlayerController() : nullptr;
	auto* HUD = Player ? Cast<ARealmSelectionHUD>(Player->GetHUD()) : nullptr;
	if (HUD)
	{
		HUD->TestDashAim.Reset();
		if (Args.Num() == 2)
		{
			HUD->TestDashAim = FVector2D(FCString::Atod(*Args[0]), FCString::Atod(*Args[1]));
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs DashAim(TEXT("Realm.TestDashAim"), TEXT("Set or clear a PIE dash preview pixel"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PreviewDash));

TAutoConsoleVariable<int32> CloakSample(TEXT("Realm.TestCloakSample"), -1, TEXT("PIE local scan target status"));

void ProbeDetection(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmScoutPIE")))
	{
		return;
	}
	CloakSample.AsVariable()->Set(-1, ECVF_SetByCode);
	if (FParse::Param(FCommandLine::Get(), TEXT("RealmScoutExitPIE")) && World->GetNetMode() == NM_ListenServer)
	{
		if (Args[0] == TEXT("Pair"))
		{
			TArray<FString> Errors;
			const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
			for (TActorIterator<ARealmUnit> It(World); Data && It; ++It)
			{
				if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("ARC_U02"))
				{
					for (int32 Index = 0; Index < 2; ++Index)
					{
						auto* Car = World->SpawnActor<ARealmUnit>(It->GetActorLocation() + FVector(1450., Index * 480., 0.), FRotator::ZeroRotator);
						const TCHAR* Type = FParse::Param(FCommandLine::Get(), TEXT("RealmLauncherExitPIE"))
							? (Index ? TEXT("FED_U05") : TEXT("FED_U04"))
							: FParse::Param(FCommandLine::Get(), TEXT("RealmRiflemanExitPIE")) ? TEXT("FED_U03") : TEXT("FED_U02");
						const bool bDrone = FParse::Param(FCommandLine::Get(), TEXT("RealmDroneExitPIE"));
						const bool bWing = FParse::Param(FCommandLine::Get(), TEXT("RealmWingExitPIE"));
						const bool bCarrier = FParse::Param(FCommandLine::Get(), TEXT("RealmSkyCarrierExitPIE"));
						if (bDrone || bWing || bCarrier)
						{
							Car->AddActorWorldOffset({0.,0.,1200.});
						}
						const bool bJammer = FParse::Param(FCommandLine::Get(), TEXT("RealmJammerExitPIE"));
						const bool bTaiyue = FParse::Param(FCommandLine::Get(), TEXT("RealmTaiyueExitPIE"));
						Car->Initialize(0, bCarrier ? TEXT("FED_U15") : bTaiyue ? TEXT("FED_U14") : bJammer ? TEXT("FED_U13")
							: FParse::Param(FCommandLine::Get(), TEXT("RealmOpticalExitPIE")) ? TEXT("FED_U12")
							: bWing ? (Index ? TEXT("FED_U11") : TEXT("FED_U10")) : bDrone ? TEXT("FED_U09")
							: FParse::Param(FCommandLine::Get(), TEXT("RealmEscortExitPIE")) ? TEXT("FED_U07") : Type);
						Car->SetMaxHealth(5000);
						Car->Tags.Add(Index ? TEXT("HiddenScoutTest") : TEXT("VisibleScoutTest"));
						FRealmBlockout::Dress(Car, Data);
						if ((bJammer || bTaiyue || bCarrier) && !Index)
						{
							auto* Orders = World->GetSubsystem<URealmOrderRouter>();
							FRealmOrder CastOrder;
							CastOrder.Sequence = Orders->LastConsumed(0) + 1;
							CastOrder.Kind = ERealmOrderKind::Ability;
							CastOrder.DefinitionId = bCarrier ? TEXT("FED_A15") : bTaiyue ? TEXT("FED_A14") : TEXT("FED_A13");
							CastOrder.UnitIds = {Car->GetEntityId()};
							if (Orders->Submit(0, CastOrder) != ERealmOrderResult::Accepted)
							{
								return;
							}
						}
						if (bCarrier)
						{
							// Keep the guest's 125 HP ground spotter alive during the visibility probe.
							Car->Stun(100);
						}
					}
					World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
					CloakSample.AsVariable()->Set(2, ECVF_SetByCode);
					return;
				}
			}
			return;
		}
		if (Args[0] == TEXT("Hide") || Args[0] == TEXT("Wreck"))
		{
			auto* Civ = World->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
			int32 Count = 0;
			for (TActorIterator<ARealmUnit> It(World); Civ && It; ++It)
			{
				const bool bHide = It->ActorHasTag(TEXT("HiddenScoutTest"));
				if (Args[0] == TEXT("Hide") && bHide)
				{
					It->SetActorLocation(FVector(0., -28000., It->GetActorLocation().Z));
					World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
					Count += !It->IsVisibleTo(1);
				}
				else if (Args[0] == TEXT("Wreck") && (bHide || It->ActorHasTag(TEXT("VisibleScoutTest"))))
				{
					Count += It->IsVisibleTo(1) != bHide && Civ->Combat->ScheduleImpact(1, It->GetEntityId(),
						9999, World->GetGameState<ARealmGameState>()->Step() + 1);
				}
			}
			CloakSample.AsVariable()->Set(Count, ECVF_SetByCode);
			return;
		}
	}
	if (Args[0] == TEXT("Setup") && World->GetNetMode() == NM_ListenServer)
	{
		const FName ScoutId = FParse::Param(FCommandLine::Get(), TEXT("RealmWraithScoutPIE")) ? TEXT("NGT_U02")
			: FParse::Param(FCommandLine::Get(), TEXT("RealmElfScoutPIE")) ? TEXT("EMR_U02")
			: FParse::Param(FCommandLine::Get(), TEXT("RealmDisciplePIE")) ? TEXT("TAI_U02") : TEXT("ARC_U02");
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == ScoutId)
			{
				// An unarmed test contact cannot break concealment by attacking.
				auto* Target = World->SpawnActor<ARealmUnit>(It->GetActorLocation() + FVector(0,-1100,0), FRotator::ZeroRotator);
				const uint32 Id = Target->Initialize(0, TEXT("FED_U01"));
				Target->SetMaxHealth(5000);
				auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
				Fog->SetConcealed(Id, true);
				Fog->RefreshCurrent();
				CloakSample.AsVariable()->Set(Fog->CanObserve(1, Id) ? -2 : 1, ECVF_SetByCode);
				return;
			}
		}
	}
	else if (Args[0] == TEXT("Read"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		if (!Player || !Player->IsLocalController())
		{
			return;
		}
		const uint8 Seat = Player->GetSeatId();
		int32 Count = 0;
		for (const auto& Row : Player->BattleView().Entities)
		{
			if (Row.Owner != 0 || Row.Definition != TEXT("FED_U01") || (!Seat && !Row.bConcealed))
			{
				continue;
			}
			const FString Expected = Seat ? TEXT("已探测") : TEXT("隐形");
			if (!Row.bConcealed || Row.ReconSteps || Row.AbilityCooldown || ARealmSelectionHUD::ReconCaption(Row, Seat) != Expected)
			{
				return;
			}
			++Count;
		}
		CloakSample.AsVariable()->Set(Seat * 100 + Count, ECVF_SetByCode);
	}
}

FAutoConsoleCommandWithWorldAndArgs DetectionProbe(TEXT("Realm.TestDetection"), TEXT("Check visibility of a concealed test contact in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ProbeDetection));

void ProbeOpticalCloak(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmOpticalCloakPIE")))
	{
		return;
	}
	auto Set = [](int32 Value) { CloakSample.AsVariable()->Set(Value, ECVF_SetByCode); };
	Set(-1);
	const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	if (!Player || !Player->IsLocalController())
	{
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const auto& View = Player->BattleView();
	const auto* Agent = View.Entities.FindByPredicate([](const auto& Row)
	{
		return Row.Owner == 0 && Row.Definition == TEXT("FED_U12");
	});
	const auto* Scout = View.Entities.FindByPredicate([](const auto& Row)
	{
		return Row.Owner == 1 && Row.Definition == TEXT("ARC_U02");
	});
	if (Args[0] == TEXT("Read"))
	{
		if (!Agent)
		{
			if (Seat == 1 && Scout && !Scout->ScanRadius && Scout->Health == 125)
			{
				Set(100);
			}
			return;
		}
		if (!Scout || Agent->bRemembered || Scout->bRemembered)
		{
			return;
		}
		const FString Caption = ARealmSelectionHUD::ReconCaption(*Agent, Seat);
		UE_LOG(LogTemp, Display, TEXT("GARDEN optical seat=%d id=%u concealed=%d left=%d cooldown=%d scan=%d hp=%d"),
			Seat, Agent->Id, Agent->bConcealed, Agent->ReconSteps, Agent->AbilityCooldown, Scout->ScanRadius, Scout->Health);
		if (Seat == 1 ? (Agent->ReconSteps || Agent->AbilityCooldown || Scout->ScanRadius != 1200)
			: (Agent->AbilityCooldown <= 600 || Scout->ScanRadius || Scout->ReconSteps))
		{
			return;
		}
		if (Agent->bConcealed && Scout->Health == 125
			&& (Seat ? Caption == TEXT("已探测") : Agent->ReconSteps > 0 && Caption.StartsWith(TEXT("隐形"))))
		{
			Set(100 * Seat + 1);
		}
		else if (!Agent->bConcealed && !Agent->ReconSteps && Caption.IsEmpty() && Scout->Health > 0 && Scout->Health < 125)
		{
			Set(100 * Seat + 2);
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer || Seat != 0)
	{
		return;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	uint32 Id = Agent ? Agent->Id : 0;
	auto Submit = [&](ERealmOrderKind Kind, FVector Destination, uint32 Target)
	{
		FRealmOrder Order;
		Order.Sequence = Router->LastConsumed(0) + 1;
		Order.Kind = Kind;
		Order.UnitIds = {Id};
		Order.TargetEntityId = Target;
		Order.Destination = Destination;
		if (Kind == ERealmOrderKind::Ability)
		{
			Order.DefinitionId = TEXT("FED_A12");
		}
		const auto Result = Router->Submit(0, Order);
		UE_LOG(LogTemp, Display, TEXT("GARDEN optical action=%s step=%lld id=%u target=%u result=%d"),
			*Args[0], World->GetGameState<ARealmGameState>()->Step(), Id, Target, int32(Result));
		return Result;
	};
	if (Args[0] == TEXT("March") && !Id)
	{
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("ARC_U02"))
			{
				continue;
			}
			// March past the scout outside passive detection and inside the 12 m scan.
			const FVector Start = It->GetActorLocation() + FVector(-650,-990,0);
			auto* Unit = World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
			Id = Unit->Initialize(0, TEXT("FED_U12"));
			const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
			Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("FED_U12")).Health);
			// Direct PIE spawns bypass the production callback that attaches the host mesh.
			FRealmBlockout::Dress(Unit, Data);
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			if (Submit(ERealmOrderKind::Move, FVector(Start.X + 2400, Start.Y, 0), 0) == ERealmOrderResult::Accepted
				&& Submit(ERealmOrderKind::Ability, FVector::ZeroVector, 0) == ERealmOrderResult::Accepted)
			{
				Set(1);
			}
			return;
		}
	}
	else if (Args[0] == TEXT("Attack") && Id && Scout)
	{
		Set(Submit(ERealmOrderKind::Attack, FVector::ZeroVector, Scout->Id) == ERealmOrderResult::Accepted ? 1 : 0);
	}
	else if (Args[0] == TEXT("Retry") && Id)
	{
		Set(Submit(ERealmOrderKind::Ability, FVector::ZeroVector, 0) == ERealmOrderResult::InvalidSource ? 1 : 0);
	}
}

FAutoConsoleCommandWithWorldAndArgs OpticalProbe(TEXT("Realm.TestCloak"), TEXT("Observe a moving cloaked unit before and after firing in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ProbeOpticalCloak));

void AbilityScreenshot(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	const bool bDash = Args[0] == TEXT("Ready") || Args[0] == TEXT("Far") || Args[0] == TEXT("Cooling") || Args[0] == TEXT("Occupied");
	const bool bAim = Args[0] == TEXT("Salvo") || Args[0] == TEXT("Retreat") || Args[0] == TEXT("Direction");
	const bool bOptical = Args[0] == TEXT("Cloak") || Args[0] == TEXT("Fired");
	const bool bTerrain = Args[0] == TEXT("Fog") || Args[0] == TEXT("Terrain") || Args[0] == TEXT("Cleared");
	if (bTerrain || bOptical || bDash || bAim || Args[0] == TEXT("Camp") || Args[0] == TEXT("Meteor") || Args[0] == TEXT("Shield")
		|| Args[0] == TEXT("Ward") || Args[0] == TEXT("Expired") || Args[0] == TEXT("Load")
		|| Args[0] == TEXT("Scan") || Args[0] == TEXT("ScanEnd")
		|| Args[0] == TEXT("Factory") || Args[0] == TEXT("Power"))
	{
		// The global screenshot command captures the first viewport in single-process PIE.
		auto* Client = World->GetGameViewport();
		const auto Viewport = Client ? Client->GetGameViewportWidget() : nullptr;
		TArray<FColor> Pixels;
		FIntVector Size = FIntVector::ZeroValue;
		if (Viewport && FSlateApplication::Get().TakeScreenshot(Viewport.ToSharedRef(), Pixels, Size)
			&& Size.X > 0 && Size.Y > 0 && Pixels.Num() == Size.X * Size.Y)
		{
			for (auto& Color : Pixels)
			{
				Color.A = 255;
			}
			const FString Role = World->GetNetMode() == NM_Client ? TEXT("Guest") : TEXT("Host");
			const FString Prefix = bAim ? TEXT("Aim") : bDash ? TEXT("Dash") : Args[0] == TEXT("Meteor") ? TEXT("Stars") : Args[0] == TEXT("Camp") ? TEXT("Workshop")
				: Args[0] == TEXT("Load") ? TEXT("Harvest")
				: bOptical ? TEXT("Optical")
				: bTerrain && FParse::Param(FCommandLine::Get(), TEXT("RealmBlockedExitPIE")) ? TEXT("BlockedExit")
				: bTerrain && FParse::Param(FCommandLine::Get(), TEXT("RealmConvoyPIE")) ? TEXT("Convoy")
				: bTerrain && FParse::Param(FCommandLine::Get(), TEXT("RealmTidePIE")) ? TEXT("Tide")
				: bTerrain && FParse::Param(FCommandLine::Get(), TEXT("RealmUnderpassPIE")) ? TEXT("Underpass")
				: bTerrain && FParse::Param(FCommandLine::Get(), TEXT("RealmBridgeTerrainPIE")) ? TEXT("Bridge")
				: bTerrain ? (FParse::Param(FCommandLine::Get(), TEXT("RealmDryFrostPIE")) ? TEXT("Dry") : TEXT("Mixed"))
				: Args[0] == TEXT("Scan") || Args[0] == TEXT("ScanEnd") ? TEXT("Recon")
				: Args[0] == TEXT("Factory") || Args[0] == TEXT("Power") ? TEXT("Grid") : TEXT("Eagle");
			const FString File = FPaths::ScreenShotDir() / (Prefix + Role + Args[0] + TEXT(".png"));
			if (FImageUtils::SaveImageByExtension(*File, FImageView(Pixels.GetData(), Size.X, Size.Y)))
			{
				UE_LOG(LogTemp, Display, TEXT("GARDEN ability image %s"), *File);
			}
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs AbilityCapture(TEXT("Realm.TestAbilityScreenshot"), TEXT("Capture the current PIE player viewport"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&AbilityScreenshot));

void RestorationFixture(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	if (Args[0] == TEXT("Observe"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		if (!Player)
		{
			return;
		}
		const auto& View = Player->BattleView();
		for (const auto& Row : View.Entities)
		{
			if (Row.Definition == TEXT("EMR_U10") && Row.Owner == 1 && !Row.bRemembered)
			{
				UE_LOG(LogTemp, Display, TEXT("GARDEN eagle seat=%d id=%u hp=%d shield=%d capacity=%d ward=%d areas=%d"),
					Player->GetSeatId(), Row.Id, Row.Health, Row.Shield, Row.ShieldCapacity, Row.bRestorationWard, View.Areas.Num());
			}
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("EMR_B01"))
		{
			continue;
		}
		const FVector Home = It->GetActorLocation();
		if (Args[0] == TEXT("Setup"))
		{
			auto* Site = World->SpawnActor<ARealmBuilding>(Home + FVector(-2800,-200,0), FRotator::ZeroRotator);
			Site->Initialize(1, TEXT("EMR_B12"));
			Site->SetMaxHealth(2500);
			World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
		}
		else if (Args[0] == TEXT("Flight"))
		{
			const FVector Ground = Home + FVector(0,-2100,0);
			auto* Rider = World->SpawnActor<ARealmUnit>(Ground + FVector(0,0,1200), FRotator::ZeroRotator);
			Rider->Initialize(1, TEXT("EMR_U10"));
			Rider->SetMaxHealth(331);
			auto* Production = World->GetSubsystem<URealmOrderRouter>()->Production.Get();
			Production->OnProduced.Broadcast(Rider);
			Rider->ApplyDamagePoints(240);
			auto* Observer = World->SpawnActor<ARealmUnit>(Ground + FVector(0,-750,0), FRotator::ZeroRotator);
			Observer->Initialize(0, TEXT("FED_U01"));
			Observer->SetMaxHealth(340);
			Production->OnProduced.Broadcast(Observer);
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs RestorationProbe(TEXT("Realm.TestRestoration"), TEXT("Check eagle shield and restoration in two-player PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RestorationFixture));

FRealmOrder SiegeOrder(UWorld* World, const URealmOrderRouter& Router, const ARealmBuilding* Core)
{
	const uint32 Target = Core->GetEntityId();
	FRealmOrder Attack;
	Attack.Kind = ERealmOrderKind::Attack;
	Attack.Sequence = Router.LastConsumed(4) + 1;
	Attack.TargetEntityId = Target;
	for (int32 Index = -3; Index <= 3; ++Index)
	{
		const FVector PointOfFire = Core->GetActorLocation() + FVector(220. * Index, -1300, 0);
		auto* Unit = World->SpawnActor<ARealmUnit>(PointOfFire, FRotator::ZeroRotator);
		Attack.UnitIds.Add(Unit->Initialize(4, TEXT("NGT_U08")));
		Unit->SetMaxHealth(268);
	}
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	return Attack;
}

// BAY preview. The five-seat case uses the workshop layout with the player as EMR.
// Orders still require normal vision, charging and server-side validation.
void WarningFixture(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	const bool bPeerSiege = World->GetNetMode() == NM_ListenServer
		&& FParse::Param(FCommandLine::Get(), TEXT("RealmMixedTerrainPIE"))
		&& FParse::Param(FCommandLine::Get(), TEXT("RealmFiveUltimatesPIE"))
		&& FParse::Param(FCommandLine::Get(), TEXT("RealmSiegeInterceptPIE"));
	if (World->GetNetMode() != NM_Standalone && !bPeerSiege)
	{
		return;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	const auto* Civ = Router->Civilization.Get();
	auto* Lines = Router->Production.Get();
	auto* State = World->GetGameState<ARealmGameState>();
	auto* Mode = World->GetAuthGameMode<ARealmGameMode>();
	if (!Civ || !Civ->Combat.IsValid() || !Lines || !State || !Mode)
	{
		return;
	}
	const bool bFive = FParse::Param(FCommandLine::Get(), TEXT("RealmFiveUltimatesPIE"));
	const bool bFinish = bFive && FParse::Param(FCommandLine::Get(), TEXT("RealmSiegeFinishPIE"));
	const bool bSiege = bFinish || (bFive && FParse::Param(FCommandLine::Get(), TEXT("RealmSiegeInterceptPIE")));
	if (bFinish && Args[0] == TEXT("Observer"))
	{
		const auto* Player = CastChecked<ARealmPlayerController>(World->GetFirstPlayerController());
		UE_LOG(LogTemp, Display, TEXT("GARDEN observer eliminated=%d alive=%d result=%d selected=%d"),
			Player->IsEliminated(), State->AliveCount(), Player->HasResult(), Player->GetSelectedIds().Num());
		return;
	}
	if (bFinish && (Args[0] == TEXT("Result") || Args[0] == TEXT("Frozen")))
	{
		UE_LOG(LogTemp, Display, TEXT("GARDEN outcome step=%lld winner=%d alive=%d active=%d"),
			State->Step(), State->Winner(), State->AliveCount(), Router->ActiveIds().Num());
		if (Args[0] == TEXT("Result"))
		{
			for (uint8 Seat = 0; Seat < 5; ++Seat)
			{
				if (const auto* Report = Civ->Combat->Report(Seat))
				{
					UE_LOG(LogTemp, Display, TEXT("GARDEN report seat=%d time=%lld drew=%d lost=%d destroyed=%d produced=%d"),
						Seat, State->TimePlayed(Seat), State->Drew(Seat), Report->BuildingsLost, Report->BuildingsDestroyed, Report->Produced);
				}
			}
		}
		return;
	}
	const bool bThirdParty = bSiege || (bFive && FParse::Param(FCommandLine::Get(), TEXT("RealmThirdPartyPIE")));
	const uint8 Count = bFive ? 5 : 4;
	FName Factions[] = {TEXT("FED"), TEXT("EMR"), TEXT("ARC"), TEXT("TAI"), TEXT("NGT")};
	if (bFive)
	{
		Swap(Factions[0], Factions[1]);
	}
	const ARealmEntity* Bases[5] = {};
	for (uint8 Seat = 0; Seat < Count; ++Seat)
	{
		for (uint32 Id : Registry->OwnedIds(Seat))
		{
			const auto* Site = Registry->Find(Id);
			if (Site && Site->GetDefinitionId() == FName(*(Factions[Seat].ToString() + TEXT("_B01"))))
			{
				Bases[Seat] = Site;
			}
		}
		if (bFinish && Args[0] == TEXT("Finish") && Seat == 2 && State->Eliminated(Seat))
		{
			continue;
		}
		if (bThirdParty && Args[0] == TEXT("Observe") && Seat == 2 && State->Eliminated(Seat))
		{
			UE_LOG(LogTemp, Display, TEXT("GARDEN eliminated step=%lld seat=2 lost=%lld remaining=%d alive=%d"),
				State->Step(), State->TimePlayed(Seat), Registry->OwnedIds(Seat).Num(), State->AliveCount());
			continue;
		}
		if (!Bases[Seat])
		{
			return;
		}
	}
	if (bFinish && Args[0] == TEXT("Finish"))
	{
		for (const uint8 Victim : {0, 1, 3})
		{
			const auto* Core = CastChecked<ARealmBuilding>(Bases[Victim]);
			const auto Attack = SiegeOrder(World, *Router, Core);
			const auto Accepted = Router->Submit(4, Attack);
			UE_LOG(LogTemp, Display, TEXT("GARDEN finish order step=%lld seat=4 victim=%d target=%u units=%d result=%d health=%d"),
				State->Step(), Victim, Core->GetEntityId(), Attack.UnitIds.Num(), int32(Accepted), Core->GetHealth());
		}
		return;
	}
	const FVector Home = Bases[0]->GetActorLocation();
	const FVector Grove = Home + FVector(0,-1900,0);
	if (bFive && Args[0] == TEXT("Setup"))
	{
		if (bPeerSiege)
		{
			// The script commands all five seats. Keep AI from spending the souls during charge.
			auto* Navigation = World->GetSubsystem<URealmNavigationSubsystem>();
			TInlineComponentArray<URealmAIStrategyComponent*> Strategies(Mode);
			for (auto* Strategy : Strategies)
			{
				Navigation->AfterVision.RemoveAll(Strategy);
			}
		}
		const FVector Library = Bases[4]->GetActorLocation() + FVector(1800,1200,0);
		auto* Tower = World->SpawnActor<ARealmBuilding>(Library, FRotator::ZeroRotator);
		Tower->Initialize(4, TEXT("NGT_B04"));
		Tower->SetMaxHealth(950);
		World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Tower);
		FRealmOrder Rally;
		Rally.Kind = ERealmOrderKind::Rally;
		Rally.Sequence = Router->LastConsumed(4) + 1;
		Rally.UnitIds = {Tower->GetEntityId()};
		Rally.Destination = Library + FVector(0,2200,0);
		const auto Accepted = Router->Submit(4, Rally);
		UE_LOG(LogTemp, Display, TEXT("GARDEN rally tower=%u result=%d"), Tower->GetEntityId(), int32(Accepted));
		for (int32 I = 0; I < 6; ++I)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Library + FVector(-500. + I * 200.,800,0), FRotator::ZeroRotator);
			Unit->Initialize(4, TEXT("NGT_U03"));
			Unit->SetMaxHealth(123);
			Civ->Combat->ScheduleImpact(0, Unit->GetEntityId(), 9999, State->Step() + 1);
		}
		Lines->OnProduced.AddWeakLambda(State, [State](ARealmUnit* Unit)
		{
			if (Unit->GetOwnerSeat() == 4 && Unit->GetDefinitionId() == TEXT("NGT_U03"))
			{
				UE_LOG(LogTemp, Display, TEXT("GARDEN reformed step=%lld new=%u"), State->Step() + 1, Unit->GetEntityId());
			}
		});
	}
	if (bFive && Args[0] == TEXT("Observe"))
	{
		for (uint8 Seat = 0; Seat < Count; ++Seat)
		{
			if (!Bases[Seat])
			{
				continue;
			}
			const auto View = Mode->BuildSeatView(Seat);
			const auto* Tower = View.Own(TEXT("NGT_B04"));
			const auto* Scout = View.Own(TEXT("EMR_U02"));
			const auto* Core = CastChecked<ARealmBuilding>(Bases[Seat]);
			const int32 Healing = View.Areas.FilterByPredicate([](const auto& Area) { return Area.Ability == TEXT("EMR_A17"); }).Num();
			const int32 Wards = View.Entities.FilterByPredicate([](const auto& Row) { return Row.bRestorationWard; }).Num();
			UE_LOG(LogTemp, Display, TEXT("GARDEN view step=%lld seat=%d attacks=%d healing=%d wards=%d scout=%d jobs=%d stored=%d core=%d funds=%d"),
				State->Step(), Seat, View.Areas.Num() - Healing, Healing, Wards, Scout ? Scout->Health : 0,
				Tower ? Tower->Jobs.Num() : 0, View.Souls.Num(), Core->GetHealth(), View.Balance);
		}
		return;
	}
	for (uint8 Seat = 0; Seat < Count; ++Seat)
	{
		if (!bFive && Seat == 1)
		{
			continue;
		}
		const FName Type(*(Factions[Seat].ToString() + TEXT("_B12")));
		uint32 Tower = 0;
		for (uint32 Id : Registry->OwnedIds(Seat))
		{
			if (Registry->Find(Id)->GetDefinitionId() == Type)
			{
				Tower = Id;
				break;
			}
		}
		const bool bNight = Seat == 4;
		const bool bGarden = Factions[Seat] == TEXT("EMR");
		const FVector Point = bNight ? FVector::ZeroVector : bGarden ? Grove
			: Home + FVector(Seat == 3 ? -500 : 450, Factions[Seat] == TEXT("FED") ? -450 : 400, 0);
		if (Args[0] == TEXT("Setup") && !Tower)
		{
			auto* Site = World->SpawnActor<ARealmBuilding>(Bases[Seat]->GetActorLocation() + FVector(-2100,0,0), FRotator::ZeroRotator);
			Site->Initialize(Seat, Type);
			Site->SetMaxHealth(2500);
			World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
			UE_LOG(LogTemp, Display, TEXT("GARDEN relay %s charging"), *Type.ToString());
		}
		else if (Args[0] == TEXT("Cast") && Tower)
		{
			if (bGarden)
			{
				for (uint32 Id : Registry->OwnedIds(Seat))
				{
					auto* Unit = Cast<ARealmUnit>(Registry->Find(Id));
					if (Unit && Unit->GetDefinitionId() == TEXT("EMR_U02"))
					{
						Unit->SetActorLocation(Grove);
						Unit->ApplyDamagePoints(70);
						UE_LOG(LogTemp, Display, TEXT("GARDEN patient id=%u health=%d max=%d"), Id, Unit->GetHealth(), Unit->GetMaxHealth());
					}
				}
				World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			}
			else if (Seat && !bNight)
			{
				auto* Scout = World->SpawnActor<ARealmUnit>(Point + FVector(0,-1700,0), FRotator::ZeroRotator);
				Scout->Initialize(Seat, FName(*(Factions[Seat].ToString() + TEXT("_U02"))));
				Scout->SetMaxHealth(200);
				World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			}
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = Router->LastConsumed(Seat) + 1;
			Order.UnitIds = {Tower};
			Order.DefinitionId = bNight ? FName(TEXT("NGT_A17")) : FRealmAbilityResolver::UltimateFor(Type);
			Order.Destination = Point;
			const auto Result = Router->Submit(Seat, Order);
			UE_LOG(LogTemp, Display, TEXT("GARDEN warning %s result=%d skill=%s step=%lld source=%u sequence=%u point=%s"),
				*Type.ToString(), int32(Result), *Order.DefinitionId.ToString(), State->Step(), Tower, Order.Sequence, *Point.ToString());
			if (bSiege && bNight)
			{
				const auto* Core = CastChecked<ARealmBuilding>(Bases[2]);
				const uint32 Target = Core->GetEntityId();
				const FRealmOrder Attack = SiegeOrder(World, *Router, Core);
				const auto Accepted = Router->Submit(Seat, Attack);
				UE_LOG(LogTemp, Display, TEXT("GARDEN siege order step=%lld seat=%d target=%u units=%d result=%d health=%d"),
					State->Step(), Seat, Target, Attack.UnitIds.Num(), int32(Accepted), Core->GetHealth());
				World->GetSubsystem<URealmNavigationSubsystem>()->AfterVision.AddWeakLambda(State,
					[Registry, Combat = Civ->Combat, Target, Engines = Attack.UnitIds](int64 Step)
				{
					if (!Combat.IsValid())
					{
						return;
					}
					TSet<uint32> Fired;
					for (const auto& Shot : Combat->RecentShots())
					{
						if (Shot.Step == Step && Shot.Target == Target && Engines.Contains(Shot.Source))
						{
							Fired.Add(Shot.Source);
						}
					}
					if (!Fired.IsEmpty())
					{
						const auto* Remaining = Cast<ARealmBuilding>(Registry->Find(Target));
						UE_LOG(LogTemp, Display, TEXT("GARDEN siege volley step=%lld target=%u hits=%d health=%d"),
							Step, Target, Fired.Num(), Remaining ? Remaining->GetHealth() : 0);
					}
				});
			}
			else if (bThirdParty && bNight)
			{
				const int64 Due = State->Step() + 160;
				const uint32 Target = Bases[2]->GetEntityId();
				const bool bQueued = Civ->Combat->ScheduleImpact(Seat, Target, 6500, Due);
				UE_LOG(LogTemp, Display, TEXT("GARDEN intercept seat=%d target=%u due=%lld queued=%d"), Seat, Target, Due, bQueued);
			}
			if (bNight)
			{
				const auto View = Mode->BuildSeatView(Seat);
				if (const auto* Library = View.Own(TEXT("NGT_B04")))
				{
					for (const auto& Job : Library->Jobs)
					{
						UE_LOG(LogTemp, Display, TEXT("GARDEN reform death=%u cost=%d duration=%d accelerated=%d"),
							Job.DeathId, Job.Cost, Job.Duration, Job.bAccelerated);
					}
				}
			}
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs WarningProbe(TEXT("Realm.TestWarnings"), TEXT("Set up or launch overlapping ultimate warnings in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WarningFixture));

FAutoConsoleCommandWithWorldAndArgs AirControlProbe(TEXT("Realm.TestAirControl"), TEXT("Spawn, move or inspect the interceptor in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&AirControlFixture));
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMixedSurfaceTest, "GardenOfRealms.Abilities.MixedSurfaceElimination",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmMixedSurfaceTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (bool bCore : {false, true})
	{
		FResearchMatch M(Data, TEXT("ARC"), TEXT("NGT"));
		const FString Case = bCore ? TEXT("Core") : TEXT("Relay");
		const uint32 Relay = M.Building(TEXT("_B12"), FVector(-3400,0,0));
		auto* Site = CastChecked<ARealmBuilding>(M.Registry->Find(Relay));
		Site->SetMaxHealth(2500);
		M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
		auto Advance = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Civ->AdvanceOneStep();
				M.Lines->AdvanceOneStep();
				M.Combat->ResolveStep(M.State->Step() + 1);
			}
		};
		Advance(3601);
		const FVector Center(7000,8000,0);
		const FVector Ice = Center - FVector(700,0,0);
		const FVector Fire = Center + FVector(700,0,0);
		uint32 Sequence[2] = {};
		auto Hold = [&](uint8 Seat, FName Type, FVector Point)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
			FRealmOrder Order;
			Order.Sequence = ++Sequence[Seat];
			Order.Kind = ERealmOrderKind::Move;
			Order.Destination = Center + FVector(0,3000,0);
			Order.UnitIds = {Unit->GetEntityId()};
			TestTrue(Case + TEXT(" hold"), M.Router->Submit(Seat, Order) == ERealmOrderResult::Accepted);
			return Unit;
		};
		auto* Target = CastChecked<ARealmBuilding>(M.Registry->Find(M.Harvest->GetCore(1)));
		Hold(0, TEXT("ARC_U01"), Target->GetActorLocation() + FVector(0,700,0));
		auto* Rain = Hold(0, TEXT("ARC_U03"), Ice + FVector(-200,900,0));
		auto* Frost = Hold(0, TEXT("ARC_U04"), Ice + FVector(200,900,0));
		auto* Mage = Hold(0, TEXT("ARC_U08"), Fire + FVector(0,900,0));
		auto* Slow = Hold(1, TEXT("FED_U06"), Ice);
		auto* Burn = Hold(1, TEXT("FED_U06"), Fire);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Advance();
		auto CastAt = [&](uint32 Id, FName Skill, FVector Point)
		{
			FRealmOrder Order;
			Order.Sequence = ++Sequence[0];
			Order.Kind = ERealmOrderKind::Ability;
			Order.UnitIds = {Id};
			Order.DefinitionId = Skill;
			Order.Destination = Point;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		const uint32 RainId = Rain->GetEntityId();
		const uint32 FrostId = Frost->GetEntityId();
		const uint32 MageId = Mage->GetEntityId();
		const int64 Start = M.State->Step();
		const uint32 Victim = bCore ? M.Harvest->GetCore(0) : Relay;
		TestTrue(Case + TEXT(" meteor"), CastAt(Relay, TEXT("ARC_A17"), Target->GetActorLocation()));
		TestTrue(Case + TEXT(" third party"), M.Combat->ScheduleImpact(2, Victim, 6500, Start + 160));
		Advance(140);
		auto& Field = M.Civ->Elements;
		const int32 Energy = Field.Energy(0);
		TestTrue(Case + TEXT(" rain"), CastAt(Rain->GetEntityId(), TEXT("ARC_A03"), Ice));
		TestEqual(Case + TEXT(" rain cost"), Energy - Field.Energy(0), 4);
		TestTrue(Case + TEXT(" freeze"), CastAt(Frost->GetEntityId(), TEXT("ARC_A04"), Ice));
		TestTrue(Case + TEXT(" burn"), CastAt(Mage->GetEntityId(), TEXT("ARC_A08"), Fire));
		const int32 Paid = Energy - Field.Energy(0);
		TestEqual(Case + TEXT(" surface cost"), Paid, 9);
		auto View = [&](uint8 Seat) { return FRealmSeatView::Build(Seat, *M.Harvest, *M.Lines); };
		Advance(19);
		const auto Before = View(1);
		const auto Remote = View(2);
		TestTrue(Case + TEXT(" visible mix"), Before.Areas.Num() == 1 && Before.Surfaces.Num() == 2
			&& Before.Surfaces.ContainsByPredicate([](const auto& S) { return S.bFrozen && S.Effect == TEXT("ARC_A04"); })
			&& Before.Surfaces.ContainsByPredicate([](const auto& S) { return S.Effect == TEXT("ARC_A08"); }));
		TestTrue(Case + TEXT(" public warning but no hidden terrain"), Remote.Areas.Num() == 1 && Remote.Surfaces.IsEmpty());
		TestEqual(Case + TEXT(" before burn"), Burn->GetHealth(), 620);
		TestEqual(Case + TEXT(" active ice"), Field.MovementRate(*Slow), .65);
		Advance(1);
		TestEqual(Case + TEXT(" simultaneous burn"), Burn->GetHealth(), 595);
		TestEqual(Case + TEXT(" simultaneous meteor"), Target->GetHealth(), 6180);
		TestEqual(Case + TEXT(" elimination"), M.State->Eliminated(0), bCore);
		const auto After = View(1);
		TestEqual(Case + TEXT(" warning count"), After.Areas.Num(), bCore ? 0 : 1);
		TestEqual(Case + TEXT(" surface count"), After.Surfaces.Num(), bCore ? 0 : 2);
		TestEqual(Case + TEXT(" ice after strike"), Field.MovementRate(*Slow), bCore ? 1. : .65);
		Advance(20);
		TestEqual(Case + TEXT(" second burn"), Burn->GetHealth(), bCore ? 595 : 570);
		TestEqual(Case + TEXT(" second meteor"), Target->GetHealth(), bCore ? 6180 : 5860);
		Advance(80);
		const auto End = View(1);
		TestTrue(Case + TEXT(" no stale effects"), End.Surfaces.IsEmpty() && End.Areas.IsEmpty() && Field.Zones().IsEmpty());
		TestEqual(Case + TEXT(" final burn"), Burn->GetHealth(), bCore ? 595 : 470);
		TestEqual(Case + TEXT(" final meteor"), Target->GetHealth(), bCore ? 6180 : 4900);
		AddInfo(FString::Printf(TEXT("%s ARC_A17@%lld %u->%u ARC_A03/04/08@%lld sources=%u,%u,%u targets=%u,%u ")
			TEXT("elements=9/%d NGT->%u surfaces=%d areas=%d burn=%d FEDcore=%d"), *Case, Start, Relay,
			Target->GetEntityId(), Start + 140, RainId, FrostId, MageId,
			Slow->GetEntityId(), Burn->GetEntityId(), Paid, Victim, After.Surfaces.Num(), After.Areas.Num(),
			620 - Burn->GetHealth(), 6500 - Target->GetHealth()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmInterruptionTest, "GardenOfRealms.Abilities.ThirdPartyElimination",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmInterruptionTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	// A third army can destroy the relay, or eliminate the caster just before or during the first impact.
	for (const int32 LossAfter : {0, 159, 160})
	{
		FResearchMatch M(Data, TEXT("ARC"), TEXT("NGT"));
		const uint32 CasterCore = M.Harvest->GetCore(0);
		const uint32 TargetCore = M.Harvest->GetCore(1);
		const uint32 ThirdCore = M.Harvest->GetCore(2);
		auto* Core = CastChecked<ARealmBuilding>(M.Registry->Find(TargetCore));
		const uint32 Relay = M.Building(TEXT("_B12"), FVector(-3400,0,0));
		auto* Site = CastChecked<ARealmBuilding>(M.Registry->Find(Relay));
		Site->SetMaxHealth(2500);
		M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
		auto Advance = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Civ->AdvanceOneStep();
				M.Combat->ResolveStep(M.State->Step() + 1);
			}
		};
		Advance(3601);
		auto* Scout = M.World->SpawnActor<ARealmUnit>(Core->GetActorLocation() + FVector(0,700,0), FRotator::ZeroRotator);
		Scout->Initialize(0, TEXT("ARC_U01"));
		Scout->SetMaxHealth(250);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.Sequence = 1;
		Order.DefinitionId = TEXT("ARC_A17");
		Order.Destination = Core->GetActorLocation();
		Order.UnitIds = {Relay};
		if (!TestTrue(TEXT("Meteor launch"), M.Router->Submit(0, Order) == ERealmOrderResult::Accepted))
		{
			return false;
		}
		auto Areas = [&](uint8 Seat) { return FRealmSeatView::Build(Seat, *M.Harvest, *M.Lines).Areas.Num(); };
		const int64 Start = M.State->Step();
		const int32 At = LossAfter ? LossAfter : 159;
		TestTrue(TEXT("Third party strike"), M.Combat->ScheduleImpact(2, LossAfter ? CasterCore : Relay, 6500, Start + At));
		Advance(At - 1);
		TestTrue(TEXT("Both opponents see incoming meteors"), Areas(1) == 1 && Areas(2) == 1 && Core->GetHealth() == 6500);
		Advance(1);
		TestTrue(TEXT("Same step hits survive elimination"), Core->GetHealth() == (At == 160 ? 6180 : 6500));
		if (!LossAfter)
		{
			TestTrue(TEXT("Relay loss preserves locked cast"), !M.Registry->Find(Relay) && Areas(1) == 1);
			Advance(81);
			TestTrue(TEXT("All five batches after relay loss"), Core->GetHealth() == 4900 && Areas(1) == 0);
			continue;
		}
		TestTrue(TEXT("Third party leaves two opponents"), M.State->AliveCount() == 2 && M.State->Eliminated(0)
			&& M.Registry->OwnedIds(0).IsEmpty() && !M.Combat->Report(2));
		TestTrue(TEXT("No stale meteor warnings on elimination step"), Areas(1) == 0 && Areas(2) == 0);
		Advance(20);
		TestTrue(TEXT("No phantom second pulse"), Core->GetHealth() == (At == 160 ? 6180 : 6500) && Areas(1) == 0);
		const int64 End = M.State->Step() + 1;
		TestTrue(TEXT("Finish defender"), M.Combat->ScheduleImpact(2, TargetCore, 6500, End));
		if (At == 160)
		{
			TestTrue(TEXT("Counterstrike"), M.Combat->ScheduleImpact(1, ThirdCore, 6500, End));
		}
		Advance(1);
		const auto* Third = M.Combat->Report(2);
		const auto* Caster = M.Combat->Report(0);
		TestTrue(TEXT("Two core kills, no credit for cleanup"), Third && Third->BuildingsDestroyed == 2
			&& !Third->UnitsDestroyed && Caster && Caster->BuildingsLost == 1 && !Caster->UnitsLost);
		TestTrue(TEXT("First casualty excluded from final draw"), M.State->TimePlayed(0) == Start + At && !M.State->Drew(0)
			&& (At == 160 ? M.State->Drew(1) && M.State->Drew(2) : M.State->Winner() == 2));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCoreDamageCap, "GardenOfRealms.Abilities.CoreDamageCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCoreDamageCap::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED"), TEXT("ARC"), TEXT("TAI"), TEXT("EMR")})
	{
		for (bool bStudy : {false, true})
		{
			FResearchMatch M(Data, Code);
			const bool bHeal = M.Code == TEXT("EMR");
			const bool bOrbit = M.Code == TEXT("FED");
			const bool bStars = M.Code == TEXT("ARC");
			if (bStudy)
			{
				auto Study = [&](FName Id, int32 Steps)
				{
					TestTrue(*Id.ToString(), M.Queue(Id) != 0);
					M.Work(Steps);
				};
				Study(M.Type(TEXT("_T10")), 400);
				Study(TEXT("Age2"), 1200);
				Study(M.Type(TEXT("_T11")), 700);
				Study(TEXT("Age3"), 1800);
				Study(M.Type(TEXT("_T12")), 1100);
			}
			auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
			auto Advance = [&](int32 Count)
			{
				for (int32 I = 0; I < Count; ++I)
				{
					M.Civ->AdvanceOneStep();
					M.Combat->ResolveStep(M.State->Step() + 1);
				}
			};
			auto Build = [&]()
			{
				auto* Tower = CastChecked<ARealmBuilding>(M.Registry->Find(M.Building(TEXT("_B12"), FVector(-3400,0,0))));
				Tower->SetMaxHealth(2500);
				M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Tower);
				Advance(1);
				Fog->Advance();
				return Tower->GetEntityId();
			};
			uint32 Site = Build();
			auto* Core = CastChecked<ARealmBuilding>(M.Registry->Find(M.Harvest->GetCore(bHeal ? 0 : 1)));
			const FVector Center = Core->GetActorLocation();
			auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
			{
				auto* Actor = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
				Actor->Initialize(Seat, Type);
				Actor->SetMaxHealth(3000);
				return Actor;
			};
			uint32 Sequence = 0;
			auto Launch = [&](FVector Point, uint8 Layer = 0)
			{
				FRealmOrder Order;
				Order.Kind = ERealmOrderKind::Ability;
				Order.Sequence = ++Sequence;
				Order.DefinitionId = M.Type(TEXT("_A17"));
				Order.Destination = Point;
				Order.UnitIds = {Site};
				Order.RoadLayer = Layer;
				return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
			};
			auto* Local = M.World->SpawnActor<ARealmPlayerController>();
			Local->AssignSeat(0);
			auto* Observer = M.World->SpawnActor<ARealmPlayerController>();
			Observer->AssignSeat(1);
			const int32 Charge = bOrbit && bStudy ? 3300 : 3600;
			if (!bHeal)
			{
				const auto& Skill = Data->GetCatalog().GetAbilities().FindChecked(M.Type(TEXT("_A17")));
				const auto Card = FRealmAbilityCard::Describe(Skill, *M.Lines, 0, Charge, 0);
				const int32 ExpectedBatches = bOrbit ? 1 : bStars ? (bStudy ? 6 : 5) : 4;
				const int32 ExpectedDamage = bOrbit ? 1800 : bStars ? 320 : 380;
				const FString Effect = FString::Printf(TEXT("%d 批，每批 %d"), ExpectedBatches, ExpectedDamage);
				TestTrue(M.Code + TEXT(" ultimate charge and warning"), Card.Detail.Contains(TEXT("敌方预警 8 秒"))
					&& Card.Detail.Contains(FString::Printf(TEXT("充能 %d 秒"), Charge / 20)));
				TestTrue(M.Code + TEXT(" ultimate target and damage"), Card.Detail.Contains(Effect)
					&& Card.Detail.Contains(bStars ? TEXT("半径 12 米") : TEXT("半径 10 米"))
					&& Card.Detail.Contains(bOrbit || bStars ? TEXT("地面和建筑") : TEXT("地面、空中和建筑"))
					&& Card.Detail.Contains(TEXT("每座核心上限 25%")));
			}
			if (!bStudy)
			{
				TestTrue(TEXT("Destroy relay"), M.Combat->ScheduleImpact(1, Site, 2500, M.State->Step() + Charge - 1));
				Advance(Charge - 1);
				TestNull(TEXT("Original relay gone"), M.Registry->Find(Site));
				TestFalse(TEXT("Destroyed facility cannot launch"), Launch(Center));
				Site = Build();
			}
			TestEqual(TEXT("Full interval at completion"), M.Civ->Abilities.Remaining(Site), Charge);
			Advance(Charge - 1);
			TestEqual(TEXT("Final charging step"), M.Civ->Abilities.Remaining(Site), 1);
			TestFalse(TEXT("Charging"), Launch(FVector::ZeroVector));
			Advance(1);
			TestFalse(TEXT("Invalid layer"), Launch(Center, 1));
			if (!bHeal)
			{
				TestFalse(TEXT("Blind launch"), Launch(Center));
			}
			auto* Scout = Spawn(0, TEXT("FED_U01"), Center + FVector(0,500,0));
			const int32 Radius = bHeal ? 1500 : bStars ? 1200 : 1000;
			auto* Edge = Spawn(bHeal ? 0 : 1, TEXT("FED_U01"), Center + FVector(Radius,0,0));
			auto* Outside = Spawn(bHeal ? 0 : 1, TEXT("FED_U01"), Center + FVector(Radius + 1,0,0));
			auto* Escaping = Spawn(1, TEXT("FED_U01"), Center - FVector(500,0,0));
			auto* Air = Spawn(1, TEXT("FED_U10"), Center + FVector(0,600,1200));
			if (bHeal)
			{
				Edge->ApplyDamagePoints(1200);
				Outside->ApplyDamagePoints(1200);
				Core->ApplyDamagePoints(200);
			}
			Fog->Advance();
			TestTrue(*FString::Printf(TEXT("%s charged"), Code), Launch(Center));
			TestFalse(TEXT("No replay"), Launch(Center));
			const auto Own = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
			const auto* Relay = Own.Own(M.Type(TEXT("_B12")));
			const auto Other = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
			TestTrue(TEXT("Owner sees area"), Own.Areas.Num() == 1);
			TestTrue(TEXT("Public warning excludes support"), bHeal ? Other.Areas.IsEmpty()
				: Other.Areas.Num() == 1 && Other.Areas[0].Steps == 160 && Other.Areas[0].Center.Equals(Center));
			TestFalse(TEXT("No caster disclosure"), Other.Entities.ContainsByPredicate([Site](const auto& E) { return E.Id == Site; }));
			TestTrue(TEXT("Full recharge"), Relay && Relay->AbilityCooldown == Charge);
			M.Nav->AfterVision.Broadcast(M.State->Step());
			TestEqual(TEXT("Standalone caster HUD receives area"), Local->ObservedAreas(), 1);
			TestEqual(TEXT("Standalone defender sees attacks only"), Observer->ObservedAreas(), bHeal ? 0 : 1);
			if (bHeal)
			{
				const int32 Duration = bStudy ? 300 : 240;
				const auto& Ability = Data->GetCatalog().GetAbilities().FindChecked(TEXT("EMR_A17"));
				const auto Card = FRealmAbilityCard::Describe(Ability, *M.Lines, 0, Charge, 0);
				TestTrue(TEXT("Restoration card reflects actual duration and reduction"),
					Card.Detail.Contains(bStudy ? TEXT("持续 15 秒") : TEXT("持续 12 秒"))
					&& Card.Detail.Contains(TEXT("减伤 20%")) && Card.Detail.Contains(TEXT("每秒恢复 60")));
				TestTrue(TEXT("Strike during restoration"), M.Combat->ScheduleImpact(1, Edge->GetEntityId(), 100, M.State->Step() + Duration));
				Advance(19);
				TestEqual(TEXT("No premature healing"), Edge->GetHealth(), 1800);
				auto CheckWard = [&](uint8 Seat, const ARealmEntity* Target, bool bExpected)
				{
					const auto View = FRealmSeatView::Build(Seat, *M.Harvest, *M.Lines);
					const auto* Item = View.Entities.FindByPredicate([Target](const auto& Row) { return Row.Id == Target->GetEntityId(); });
					TestTrue(FString::Printf(TEXT("Restoration badge seat=%d target=%u active=%d"), Seat, Target->GetEntityId(), bExpected),
						Item && !Item->bRemembered && Item->bRestorationWard == bExpected);
				};
				CheckWard(0, Edge, true);
				CheckWard(0, Outside, false);
				CheckWard(0, Core, false);
				CheckWard(1, Scout, false);
				Advance(Duration - 19);
				TestEqual(TEXT("Heal pulses and last protected step"), Edge->GetHealth(), 1800 + Duration * 3 - 80);
				AddInfo(TEXT("AbilityEffect: EMR_A17"));
				TestEqual(TEXT("Outside restoration"), Outside->GetHealth(), 1800);
				TestEqual(TEXT("No building healing"), Core->GetHealth(), 6300);
				TestTrue(TEXT("After restoration"), M.Combat->ScheduleImpact(1, Edge->GetEntityId(), 100, M.State->Step() + 1));
				Advance(20);
				TestEqual(TEXT("Protection expires"), Edge->GetHealth(), 1800 + Duration * 3 - 180);
				CheckWard(0, Edge, false);
				M.Nav->AfterVision.Broadcast(M.State->Step());
				TestEqual(TEXT("Restoration removed from local map"), Local->ObservedAreas(), 0);
				continue;
			}
			Escaping->SetActorLocation(Center - FVector(2500,0,0));
			Scout->SetActorLocation(FVector::ZeroVector);
			Fog->Advance();
			Advance(159);
			TestEqual(TEXT("Eight second warning"), Core->GetHealth(), 6500);
			M.Nav->AfterVision.Broadcast(M.State->Step());
			const auto& Warnings = Observer->BattleView().Areas;
			TestTrue(TEXT("Final warning step before impact"), Warnings.Num() == 1 && Warnings[0].Steps == 1);
			Advance(1);
			const int32 PerBatch = bOrbit ? 1800 : bStars ? 320 : 380;
			const int32 Batches = bOrbit ? 1 : bStars ? (bStudy ? 6 : 5) : 4;
			TestEqual(TEXT("First impact"), Edge->GetHealth(), 3000 - PerBatch);
			M.Nav->AfterVision.Broadcast(M.State->Step());
			TestTrue(TEXT("Local map tracks remaining batches"), bOrbit ? Warnings.IsEmpty()
				: Warnings.Num() == 1 && Warnings[0].Pulses == Batches - 1 && Warnings[0].Steps == 20);
			Advance(Batches * 20);
			TestTrue(TEXT("Warning removed"), FRealmSeatView::Build(1, *M.Harvest, *M.Lines).Areas.IsEmpty());
			M.Nav->AfterVision.Broadcast(M.State->Step());
			TestTrue(TEXT("Local map clears after final impact"), Warnings.IsEmpty() && !Local->ObservedAreas());
			const int32 Total = PerBatch * Batches;
			TestEqual(TEXT("Cap per cast"), Core->GetHealth(), 6500 - FMath::Min(1625, Total));
			TestEqual(TEXT("All batches hit ordinary targets"), Edge->GetHealth(), 3000 - Total);
			TestEqual(TEXT("Beyond radius"), Outside->GetHealth(), 3000);
			TestEqual(TEXT("No tracking"), Escaping->GetHealth(), 3000);
			TestEqual(TEXT("Lightning also hits air"), Air->GetHealth(), bOrbit || bStars ? 3000 : 1480);
			if (!bStars)
			{
				AddInfo(FString::Printf(TEXT("AbilityEffect: %s_A17"), Code));
			}
			if (bStars && bStudy)
			{
				Advance(Charge - 160 - Batches * 20);
				Scout->SetActorLocation(Center + FVector(0,500,0));
				Fog->Advance();
				TestTrue(TEXT("Second cast"), Launch(Center));
				Advance(260);
				TestEqual(TEXT("Next cast has an independent budget"), Core->GetHealth(), 3250);
				AddInfo(TEXT("AbilityEffect: ARC_A17"));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDetectionTest, "GardenOfRealms.Abilities.ScoutDetection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmDetectionTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Code;
		int32 Radius;
		int32 Seconds;
		int32 Cooldown;
	};
	const FCase Cases[] = {{TEXT("FED"),1400,6,24}, {TEXT("ARC"),1200,8,26}, {TEXT("TAI"),1300,7,24},
		{TEXT("EMR"),1300,8,28}, {TEXT("NGT"),1200,9,28}};
	for (const auto& Spec : Cases)
	{
		FResearchMatch M(Data, Spec.Code);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto Own = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Scout = Own.Own(M.Type(TEXT("_U02")));
		if (!TestNotNull(TEXT("Starting scout"), Scout))
		{
			return false;
		}
		const FVector Center(0,-7500,0);
		auto* Actor = M.Registry->Find(Scout->Id);
		Actor->SetActorLocation(Center);
		auto Conceal = [&](double Distance)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Center + FVector(Distance,0,0), FRotator::ZeroRotator);
			Unit->Initialize(1, TEXT("FED_U01"));
			Unit->SetMaxHealth(340);
			Fog->SetConcealed(Unit->GetEntityId(), true);
			return Unit->GetEntityId();
		};
		const uint32 Edge = Conceal(Spec.Radius);
		const uint32 Beyond = Conceal(Spec.Radius + 1);
		const uint32 Base = Conceal(-800.);
		Fog->Advance();
		TestTrue(TEXT("Passive detection"), Fog->CanObserve(0, Base));
		TestFalse(TEXT("Outside passive range"), Fog->CanObserve(0, Edge));
		uint32 Seq = 0;
		auto Scan = [&](uint8 Layer = 0, uint32 Target = 0)
		{
			FRealmOrder Order;
			Order.Sequence = ++Seq;
			Order.UnitIds = {Scout->Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = M.Type(TEXT("_A02"));
			Order.TargetEntityId = Target;
			Order.RoadLayer = Layer;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		auto Step = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Civ->AdvanceOneStep();
				M.Combat->ResolveStep(M.State->Step() + 1);
			}
			Fog->Advance();
		};
		TestFalse(TEXT("Invalid scan layer"), Scan(1));
		TestFalse(TEXT("No target accepted"), Scan(0, Edge));
		TestTrue(*FString::Printf(TEXT("%s scan"), Spec.Code), Scan());
		TestFalse(TEXT("No overlapping scan"), Scan());
		const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Pulse = View.Own(M.Type(TEXT("_U02")));
		TestTrue(TEXT("Private range and cooldown"), Pulse && Pulse->ScanRadius == Spec.Radius
			&& Pulse->ReconSteps == Spec.Seconds * 20 && Pulse->AbilityCooldown == Spec.Cooldown * 20);
		const auto Enemy = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
		const auto* Seen = Enemy.Entities.FindByPredicate([Scout](const auto& Row) { return Row.Id == Scout->Id; });
		TestTrue(TEXT("Observer cannot inspect scan"), Seen && !Seen->ScanRadius && !Seen->ReconSteps && !Seen->AbilityCooldown);
		const bool bPose = M.Type(TEXT("_U02")) == TEXT("ARC_U02") || M.Type(TEXT("_U02")) == TEXT("TAI_U02")
			|| M.Type(TEXT("_U02")) == TEXT("EMR_U02") || M.Type(TEXT("_U02")) == TEXT("NGT_U02");
		TestTrue(TEXT("Visible scouts broadcast only supported scanning postures"),
			Pulse && Seen && Pulse->bIlluminating == bPose && Seen->bIlluminating == bPose);
		if (!Pulse)
		{
			return false;
		}
		const FString Range = FString::Printf(TEXT("反隐 %d 米"), Spec.Radius / 100);
		TestTrue(TEXT("Owner sees actual scan range"), ARealmSelectionHUD::ReconCaption(*Pulse, 0).Contains(Range));
		TestTrue(TEXT("Other seat cannot draw owner data"), ARealmSelectionHUD::ReconCaption(*Pulse, 1).IsEmpty());
		FRealmObservedEntity Memory = *Pulse;
		Memory.bRemembered = true;
		TestTrue(TEXT("No remembered scan cue"), ARealmSelectionHUD::ReconCaption(Memory, 0).IsEmpty());
		TestTrue(TEXT("At radius"), Fog->CanObserve(0, Edge));
		TestFalse(TEXT("One centimetre outside"), Fog->CanObserve(0, Beyond));
		Actor->SetActorLocation(Center + FVector(100,0,0));
		Step(1);
		TestTrue(TEXT("Detection follows scout"), Fog->CanObserve(0, Beyond));
		Actor->SetActorLocation(Center);
		Step(Spec.Seconds * 20 - 2);
		TestTrue(TEXT("Last active step"), Fog->CanObserve(0, Edge));
		auto Caption = [&]()
		{
			const auto Snapshot = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
			const auto* Current = Snapshot.Own(M.Type(TEXT("_U02")));
			return Current ? ARealmSelectionHUD::ReconCaption(*Current, 0) : FString();
		};
		TestTrue(TEXT("Last step still shows positive time"), Caption().EndsWith(TEXT("0.1 秒")));
		Step(1);
		TestFalse(TEXT("Detection expires"), Fog->CanObserve(0, Edge));
		TestTrue(TEXT("Scan cue clears at expiry"), Caption().IsEmpty());
		TestFalse(TEXT("No remembered unit"), Fog->Contacts(0).Contains(Edge));
		Step((Spec.Cooldown - Spec.Seconds) * 20 - 1);
		TestFalse(TEXT("Cooldown penultimate step"), Scan());
		Step(1);
		TestTrue(TEXT("Ready on exact step"), Scan());
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *M.Type(TEXT("_A02")).ToString()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCloakTest, "GardenOfRealms.Abilities.ActiveCloak",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCloakTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED"), TEXT("TAI"), TEXT("NGT")})
	{
		FResearchMatch M(Data, Code);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		const int32 Duration = M.Code == TEXT("FED") ? 160 : M.Code == TEXT("TAI") ? 200 : 180;
		const int32 Cooldown = M.Code == TEXT("TAI") ? 760 : 700;
		const FVector Camp(0,-7500,0);
		auto* Agent = M.World->SpawnActor<ARealmUnit>(Camp, FRotator::ZeroRotator);
		const uint32 Id = Agent->Initialize(0, M.Type(TEXT("_U12")));
		Agent->SetMaxHealth(800);
		auto* Watch = M.World->SpawnActor<ARealmUnit>(Camp + FVector(1000,0,0), FRotator::ZeroRotator);
		Watch->Initialize(1, TEXT("FED_U01"));
		Watch->SetMaxHealth(3000);
		Fog->Advance();
		TestTrue(TEXT("Initially observed"), Fog->CanObserve(1, Id));
		uint32 Seq = 0;
		auto Hide = [&]()
		{
			FRealmOrder Skill;
			Skill.Sequence = ++Seq;
			Skill.UnitIds = {Id};
			Skill.Kind = ERealmOrderKind::Ability;
			Skill.DefinitionId = M.Type(TEXT("_A12"));
			return M.Router->Submit(0, Skill) == ERealmOrderResult::Accepted;
		};
		auto Step = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Civ->AdvanceOneStep();
				M.Combat->ResolveStep(M.State->Step() + 1);
			}
			Fog->Advance();
		};
		FRealmOrder Move;
		Move.Sequence = ++Seq;
		Move.UnitIds = {Id};
		Move.Destination = Camp + FVector(0,2500,0);
		TestTrue(TEXT("Hold fire while marching"), M.Router->Submit(0, Move) == ERealmOrderResult::Accepted);
		TestTrue(*FString::Printf(TEXT("%s cloak"), Code), Hide());
		TestFalse(TEXT("Immediate concealment"), Fog->CanObserve(1, Id));
		auto Cue = [&](uint8 Seat)
		{
			const auto View = FRealmSeatView::Build(Seat, *M.Harvest, *M.Lines);
			const auto* Row = View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
			if (Seat && Row)
			{
				TestTrue(TEXT("No private cloak timers on opponent"), !Row->ReconSteps && !Row->AbilityCooldown);
			}
			return Row ? ARealmSelectionHUD::ReconCaption(*Row, Seat) : FString();
		};
		TestTrue(TEXT("Owner sees cloak timer"), Cue(0).Contains(TEXT("隐形")));
		TestTrue(TEXT("No cue before detection"), Cue(1).IsEmpty());
		auto* Detector = M.World->SpawnActor<ARealmUnit>(Camp + FVector(800,0,0), FRotator::ZeroRotator);
		Detector->Initialize(1, TEXT("FED_U02"));
		Detector->SetMaxHealth(125);
		Fog->Advance();
		TestTrue(TEXT("Countered by detection"), Fog->CanObserve(1, Id));
		TestEqual(TEXT("Detected enemy shows cloak without duration"), Cue(1), FString(TEXT("已探测")));
		Detector->SetActorLocation(Camp + FVector(801,0,0));
		Fog->Advance();
		TestFalse(TEXT("Hidden on leaving detection"), Fog->CanObserve(1, Id));
		TestTrue(TEXT("No marker outside detection"), Cue(1).IsEmpty());
		// Leave the cart as the sole target when the agent resumes firing.
		Detector->SetActorLocation(Camp + FVector(3500,0,0));
		Fog->Advance();
		Step(Duration - 1);
		TestTrue(TEXT("Owner retains selection"), Fog->CanObserve(0, Id));
		TestFalse(TEXT("Cloaked before expiry"), Fog->CanObserve(1, Id));
		Step(1);
		TestTrue(TEXT("Visible on expiry"), Fog->CanObserve(1, Id));
		TestTrue(TEXT("No cloak marker on expiry"), Cue(0).IsEmpty() && Cue(1).IsEmpty());
		Step(Cooldown - Duration - 1);
		TestFalse(TEXT("No early recloak"), Hide());
		Step(1);
		TestTrue(TEXT("Recloak"), Hide());
		Fog->Advance();
		TestFalse(TEXT("Hidden again"), Fog->CanObserve(1, Id));
		M.Router->Retire(Id);
		const int32 HP = Watch->GetHealth();
		Step(1);
		TestTrue(TEXT("Agent opens fire"), Watch->GetHealth() < HP);
		TestTrue(TEXT("Revealed after attack"), Fog->CanObserve(1, Id));
		TestTrue(TEXT("Firing clears cloak cue"), Cue(0).IsEmpty() && Cue(1).IsEmpty());
		TestFalse(TEXT("Firing does not refund cooldown"), Hide());
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *M.Type(TEXT("_A12")).ToString()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmMobileDefenses, "GardenOfRealms.Abilities.MobileDefenses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmMobileDefenses::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Code;
		const TCHAR* Number;
		int32 Duration;
		int32 Cooldown;
		double Rate;
		int32 Shield;
	};
	const FCase Cases[] = {
		{TEXT("FED"), TEXT("07"), 100, 400, 1.35, 0},
		{TEXT("FED"), TEXT("10"), 120, 440, 1.3, 0},
		{TEXT("NGT"), TEXT("10"), 100, 440, 1.35, 0},
		{TEXT("FED"), TEXT("14"), 160, 800, 1., 350},
		{TEXT("TAI"), TEXT("06"), 120, 480, 1., 180},
		{TEXT("EMR"), TEXT("10"), 80, 360, 1., 100},
		{TEXT("TAI"), TEXT("10"), 80, 480, 1., 0}
	};
	for (const auto& Spec : Cases)
	{
		FResearchMatch M(Data, Spec.Code);
		const FName Type(*(M.Code + TEXT("_U") + Spec.Number));
		const FName Ability(*(M.Code + TEXT("_A") + Spec.Number));
		const auto* UnitSpec = Data->GetCatalog().FindUnit(Type);
		const bool bAir = UnitSpec->Movement == TEXT("空");
		const FVector Start(0,-8000,bAir ? 1200 : 0);
		auto* Actor = M.World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
		const uint32 Id = Actor->Initialize(0, Type);
		Actor->SetMaxHealth(UnitSpec->Health);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		M.Nav->CombatPhase.AddUObject(M.Combat, &URealmCombatComponent::ResolveStep);
		auto Step = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Nav->Step();
			}
		};
		uint32 Seq = 0;
		auto Activate = [&](uint32 Target = 0, uint8 Layer = 0)
		{
			FRealmOrder Order;
			Order.Sequence = ++Seq;
			Order.UnitIds = {Id};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = Ability;
			Order.TargetEntityId = Target;
			Order.RoadLayer = Layer;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		FRealmOrder Route;
		Route.Sequence = ++Seq;
		Route.UnitIds = {Id};
		Route.Destination = FVector(13500,-8000,0);
		TestTrue(TEXT("Queue march"), M.Router->Submit(0, Route) == ERealmOrderResult::Accepted);
		TestFalse(TEXT("No target allowed"), Activate(Id));
		TestFalse(TEXT("Cannot spoof layer"), Activate(0, 1));
		TestTrue(*Ability.ToString(), Activate());
		TestFalse(TEXT("No stacking"), Activate());
		const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Row = View.Own(Type);
		TestTrue(TEXT("Full cooldown and shield"), Row && Row->AbilityCooldown == Spec.Cooldown
			&& Row->Shield == Spec.Shield && Row->MobileSteps == Spec.Duration);
		TestEqual(TEXT("Active rate"), M.Civ->MovementRate(*Actor), Spec.Rate);
		const int32 HP = Actor->GetHealth();
		if (Spec.Shield)
		{
			TestTrue(TEXT("Schedule absorbed hit"), M.Combat->ScheduleImpact(1, Id, 40, 1));
		}
		if (Ability == TEXT("TAI_A10"))
		{
			TestTrue(TEXT("Last reduced hit"), M.Combat->ScheduleImpact(1, Id, 100, Spec.Duration));
		}
		Step(1);
		TestTrue(TEXT("Actual travel during skill"), FMath::IsNearlyEqual(FVector::Dist2D(Start, Actor->GetActorLocation()),
			UnitSpec->SpeedCmPerSec * Spec.Rate / 20., .05));
		Step(Spec.Duration - 2);
		TestEqual(TEXT("Rate before expiration"), M.Civ->MovementRate(*Actor), Spec.Rate);
		TestEqual(TEXT("Remaining shield"), Actor->GetShield(), FMath::Max(0, Spec.Shield - 40));
		TestEqual(TEXT("No damage through shield"), Actor->GetHealth(), HP);
		Step(1);
		TestEqual(TEXT("Speed restored"), M.Civ->MovementRate(*Actor), 1.);
		TestEqual(TEXT("Expired shield"), Actor->GetShieldCapacity(), 0);
		const int32 After = Ability == TEXT("TAI_A10") ? HP - 70 : HP;
		TestEqual(TEXT("Last step still protected"), Actor->GetHealth(), After);
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Ability.ToString()));
		TestTrue(TEXT("Unprotected hit"), M.Combat->ScheduleImpact(1, Id, 100, Spec.Duration + 1));
		Step(1);
		TestEqual(TEXT("Normal damage after end"), Actor->GetHealth(), After - 100);
		Step(Spec.Cooldown - Spec.Duration - 2);
		TestFalse(TEXT("One step early"), Activate());
		Step(1);
		TestTrue(TEXT("Ready again"), Activate());
		if (Spec.Shield)
		{
			const int32 Before = Actor->GetHealth();
			TestTrue(TEXT("Shield overflow hit"), M.Combat->ScheduleImpact(1, Id, Spec.Shield + 15, M.State->Step() + 1));
			Step(1);
			TestEqual(TEXT("Overflow hits health"), Actor->GetHealth(), Before - 15);
			TestEqual(TEXT("Shield removed immediately"), Actor->GetShieldCapacity(), 0);
			TestFalse(TEXT("Shield break does not refund"), Activate());
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAttackTempo, "GardenOfRealms.Abilities.AttackTempo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmAttackTempo::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (bool bFederation : {true, false})
	{
		FResearchMatch M(Data, bFederation ? TEXT("FED") : TEXT("TAI"));
		const FVector Start(0,-8000,0);
		auto* Actor = M.World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
		const uint32 Id = Actor->Initialize(0, M.Type(bFederation ? TEXT("_U03") : TEXT("_U14")));
		Actor->SetMaxHealth(3000);
		auto* Target = M.World->SpawnActor<ARealmUnit>(Start + FVector(700,0,0), FRotator::ZeroRotator);
		Target->Initialize(1, bFederation ? TEXT("ARC_U01") : TEXT("FED_U01"));
		Target->SetMaxHealth(10000);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		FRealmOrder Order;
		Order.UnitIds = {Id};
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = M.Type(bFederation ? TEXT("_A03") : TEXT("_A14"));
		uint32 Seq = 0;
		auto CastSkill = [&]()
		{
			Order.Sequence = ++Seq;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		Order.TargetEntityId = Target->GetEntityId();
		TestFalse(TEXT("No target allowed"), CastSkill());
		Order.TargetEntityId = 0;
		TestTrue(*Order.DefinitionId.ToString(), CastSkill());
		TestFalse(TEXT("No stacking"), CastSkill());
		TestEqual(TEXT("Speed while active"), M.Civ->MovementRate(*Actor), bFederation ? 1. : 1.15);
		const int32 Duration = bFederation ? 120 : 160;
		const int32 Cooldown = bFederation ? 500 : 840;
		const int32 Fast = bFederation ? 16 : 39;
		const int32 Normal = bFederation ? 20 : 52;
		int32 NextShot = 1;
		for (int32 Step = 1; Step <= Cooldown; ++Step)
		{
			M.Combat->ResolveStep(Step);
			const bool bFired = M.Combat->RecentShots().ContainsByPredicate([&](const auto& Shot)
			{
				return Shot.Source == Id && Shot.Step == Step && Shot.Target == Target->GetEntityId();
			});
			if (!TestEqual(*FString::Printf(TEXT("Fire at step %d"), Step), bFired, Step == NextShot))
			{
				break;
			}
			if (bFired)
			{
				NextShot += Step <= Duration ? Fast : Normal;
			}
			if (Step == Duration)
			{
				TestEqual(TEXT("Speed restored"), M.Civ->MovementRate(*Actor), 1.);
				TestEqual(TEXT("Skill expired"), int32(Actor->MobileSteps()), 0);
			}
			if (Step == Cooldown - 1)
			{
				TestFalse(TEXT("One step early"), CastSkill());
			}
		}
		TestTrue(TEXT("Ready on cooldown boundary"), CastSkill());
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Order.DefinitionId.ToString()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAirControl, "GardenOfRealms.Abilities.AirControl",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmAirControl::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("TAI"), TEXT("NGT"), TEXT("ARC")})
	{
		FResearchMatch M(Data, Code);
		const bool bPassive = M.Code == TEXT("ARC");
		const bool bThunder = M.Code == TEXT("TAI");
		const auto Type = M.Type(bPassive ? TEXT("_U10") : TEXT("_U05"));
		const auto Skill = M.Type(bPassive ? TEXT("_A10") : TEXT("_A05"));
		auto Spawn = [&](uint8 Seat, FName Name, FVector Point)
		{
			auto* Actor = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
			Actor->Initialize(Seat, Name);
			Actor->SetMaxHealth(10000);
			return Actor;
		};
		auto* Source = Spawn(0, Type, FVector(0,-8000,bPassive ? 1200 : 0));
		const FVector Start(800,-8000,1200);
		auto* Plane = Spawn(1, TEXT("FED_U10"), Start);
		const uint32 Target = Plane->GetEntityId();
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Advance();
		M.Nav->CombatPhase.AddUObject(M.Combat, &URealmCombatComponent::ResolveStep);
		uint32 Seq = 0;
		auto Activate = [&](uint32 Victim, uint8 Layer = 0)
		{
			FRealmOrder Order;
			Order.UnitIds = {Source->GetEntityId()};
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = ++Seq;
			Order.TargetEntityId = Victim;
			Order.DefinitionId = Skill;
			Order.RoadLayer = Layer;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		auto Advance = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Nav->Step();
			}
		};
		const int32 Duration = bPassive ? 40 : bThunder ? 80 : 100;
		const int32 Cooldown = bPassive ? 120 : bThunder ? 360 : 320;
		const double Rate = bPassive ? .85 : bThunder ? .6 : .75;
		if (bPassive)
		{
			TestFalse(TEXT("Cannot cast a passive"), Activate(Target));
			TestEqual(TEXT("No slow before impact"), M.Civ->MovementRate(*Plane), 1.);
			Advance(1);
			TestTrue(TEXT("Confirmed hit"), Plane->GetHealth() < 10000);
		}
		else
		{
			auto* Friend = Spawn(0, M.Type(TEXT("_U10")), FVector(-800,-8000,1200));
			auto* Ground = Spawn(1, TEXT("FED_U03"), FVector(500,-8500,0));
			auto* Distant = Spawn(1, TEXT("FED_U10"), FVector(2000,-8000,1200));
			Spawn(0, M.Type(TEXT("_U02")), FVector(2500,-8200,0));
			Fog->Advance();
			TestFalse(TEXT("Missing target"), Activate(0));
			TestFalse(TEXT("Own aircraft"), Activate(Friend->GetEntityId()));
			TestFalse(TEXT("Ground target"), Activate(Ground->GetEntityId()));
			TestTrue(TEXT("Spotted by scout"), Fog->CanObserve(0, Distant->GetEntityId()));
			TestFalse(TEXT("Beyond weapon range"), Activate(Distant->GetEntityId()));
			TestFalse(TEXT("Wrong layer"), Activate(Target, 1));
			TestTrue(*Skill.ToString(), Activate(Target));
			TestFalse(TEXT("Cannot repeat"), Activate(Target));
		}
		const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Row = View.Own(Type);
		TestTrue(TEXT("Owner sees cooldown"), Row && Row->AbilityCooldown == Cooldown);
		TestEqual(TEXT("Initial slow"), M.Civ->MovementRate(*Plane), Rate);
		const auto TargetView = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
		const auto* Flight = TargetView.Own(TEXT("FED_U10"));
		TestTrue(TEXT("Plane owner sees slow and duration"), Flight && Flight->AirSlowSteps == Duration
			&& Flight->AirSlowPercent == (bPassive ? 15 : bThunder ? 40 : 25));
		const auto* Enemy = TargetView.Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Source->GetEntityId(); });
		TestTrue(TEXT("Enemy cannot read caster cooldown"), Enemy && !Enemy->AbilityCooldown);
		FRealmOrder Move;
		Move.Sequence = 1;
		Move.UnitIds = {Target};
		Move.Destination = FVector(13000,-8000,0);
		TestTrue(TEXT("Aircraft moves"), M.Router->Submit(1, Move) == ERealmOrderResult::Accepted);
		Advance(1);
		TestTrue(TEXT("Actual first step"), FMath::IsNearlyEqual(FVector::Dist2D(Plane->GetActorLocation(), Start), 60. * Rate, .05));
		Advance(Duration - 2);
		TestEqual(TEXT("Last slowed step"), M.Civ->MovementRate(*Plane), Rate);
		Advance(1);
		TestEqual(TEXT("Slow expires"), M.Civ->MovementRate(*Plane), 1.);
		Advance(Cooldown - Duration - 1);
		Plane->SetActorLocation(Start);
		Fog->Advance();
		if (!bPassive)
		{
			TestFalse(TEXT("One step early"), Activate(Target));
			Advance(1);
			TestTrue(TEXT("Recast at boundary"), Activate(Target));
			Advance(Duration - 10);
			Plane->ApplyStarSlow();
			TestEqual(TEXT("Strongest wins"), M.Civ->MovementRate(*Plane), Rate);
			Advance(10);
			TestEqual(TEXT("Weaker slow resumes"), M.Civ->MovementRate(*Plane), .85);
			Advance(30);
			TestEqual(TEXT("All effects expired"), M.Civ->MovementRate(*Plane), 1.);
		}
		else
		{
			Advance(1);
			TestEqual(TEXT("Passive triggers again"), M.Civ->MovementRate(*Plane), .85);
		}
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Skill.ToString()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmShatterArmor, "GardenOfRealms.Abilities.ShatterArmor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmShatterArmor::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"));
	auto Spawn = [&](uint8 Seat, FName Name, int32 X, int32 Y)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(FVector(X,Y,0), FRotator::ZeroRotator);
		Unit->Initialize(Seat, Name);
		Unit->SetMaxHealth(10000);
		return Unit;
	};
	auto* Guard = Spawn(0, TEXT("NGT_U04"), 0,-8000);
	auto* Tank = Spawn(1, TEXT("FED_U06"), 1200,-8000);
	auto* Friend = Spawn(0, TEXT("NGT_U06"), -1100,-8000);
	auto* Light = Spawn(1, TEXT("FED_U07"), 1400,-8500);
	auto* Distant = Spawn(1, TEXT("FED_U06"), 1700,-8000);
	Spawn(0, TEXT("NGT_U02"), 2400,-8500);
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	uint32 Seq = 0;
	auto CastSkill = [&](ARealmUnit* Target, uint8 Layer = 0)
	{
		FRealmOrder Order;
		Order.UnitIds = {Guard->GetEntityId()};
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = TEXT("NGT_A04");
		Order.Sequence = ++Seq;
		Order.TargetEntityId = Target ? Target->GetEntityId() : 0;
		Order.RoadLayer = Layer;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	TestFalse(TEXT("No target"), CastSkill(nullptr));
	TestFalse(TEXT("Light armor"), CastSkill(Light));
	TestFalse(TEXT("Friendly"), CastSkill(Friend));
	Friend->SetActorLocation(FVector(-3000,-8000,0));
	TestTrue(TEXT("Spotter reveals distant tank"), Fog->CanObserve(0, Distant->GetEntityId()));
	TestFalse(TEXT("Beyond sixteen metres"), CastSkill(Distant));
	TestFalse(TEXT("Forged layer"), CastSkill(Tank, 1));
	TestTrue(TEXT("Shatter armor"), CastSkill(Tank));
	TestFalse(TEXT("No immediate repeat"), CastSkill(Tank));
	const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Row = View.Own(TEXT("NGT_U04"));
	TestTrue(TEXT("Twenty second cooldown"), Row && Row->AbilityCooldown == 400);
	const auto EnemyView = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Marked = EnemyView.Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Tank->GetEntityId(); });
	const auto* Other = EnemyView.Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Distant->GetEntityId(); });
	TestTrue(TEXT("Only the selected tank is marked"), Marked && Marked->ShatterSteps == 100 && !Marked->ArmorBreakSteps
		&& Other && !Other->ShatterSteps);
	auto Advance = [&](int32 Count)
	{
		const int32 Before = Tank->GetHealth();
		for (int32 I = 0; I < Count; ++I)
		{
			M.Combat->ResolveStep(M.State->Step() + 1);
		}
		return Before - Tank->GetHealth();
	};
	TestEqual(TEXT("Piercing on marked target"), Advance(1), 99);
	AddInfo(TEXT("AbilityEffect: NGT_A04"));
	TestTrue(TEXT("Nonweapon damage"), M.Combat->ScheduleImpact(0, Tank->GetEntityId(), 100, 2));
	TestEqual(TEXT("Fixed damage unchanged"), Advance(1), 100);
	Spawn(0, TEXT("NGT_U03"), 400,-8000);
	Fog->Advance();
	TestEqual(TEXT("Light weapon unchanged"), Advance(1), 5);
	Advance(96);
	Spawn(0, TEXT("NGT_U04"), 500,-8500);
	Fog->Advance();
	TestEqual(TEXT("Other piercing shooter on last step"), Advance(1), 99);
	Spawn(0, TEXT("NGT_U04"), 500,-7500);
	Fog->Advance();
	TestEqual(TEXT("Normal shot after expiration"), Advance(1), 82);
	Advance(298);
	TestFalse(TEXT("One step early"), CastSkill(Tank));
	Advance(1);
	TestTrue(TEXT("Ready at twenty seconds"), CastSkill(Tank));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWeaponSkills, "GardenOfRealms.Abilities.WeaponSkills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmWeaponSkills::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED_U05"), TEXT("FED_U06"), TEXT("EMR_U05"), TEXT("EMR_U08")})
	{
		const FName Type(Code);
		const auto* Spec = Data->GetCatalog().FindUnit(Type);
		FResearchMatch M(Data, FString(Code).StartsWith(TEXT("FED")) ? TEXT("FED") : TEXT("EMR"));
		const FVector Origin(0,-8000,0);
		auto Spawn = [&](uint8 Seat, FName Name, FVector Offset)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Origin + Offset, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Name);
			Unit->SetMaxHealth(30000);
			return Unit;
		};
		auto* Shooter = Spawn(0, Type, FVector::ZeroVector);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		auto Advance = [&](int32 Steps)
		{
			Fog->Advance();
			for (int32 I = 0; I < Steps; ++I)
			{
				M.Combat->ResolveStep(M.State->Step() + 1);
			}
		};
		auto Cooldown = [&]()
		{
			const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
			const auto* Row = View.Own(Type);
			return Row ? Row->AbilityCooldown : -1;
		};
		const int32 Interval = FMath::RoundToInt(Spec->IntervalS * 20.f);
		Advance(1);
		FRealmOrder Order;
		Order.Sequence = 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Shooter->GetEntityId()};
		Order.DefinitionId = Spec->AbilityId;
		TestFalse(TEXT("Cannot manually activate a weapon passive"), M.Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		TestEqual(TEXT("No target does not spend cooldown"), Cooldown(), 0);
		if (Type == TEXT("FED_U05"))
		{
			auto* First = Spawn(1, TEXT("ARC_U10"), FVector(800,0,1200));
			Advance(1);
			TestEqual(TEXT("Single aircraft hit once"), First->GetHealth(), 29940);
			TestEqual(TEXT("No secondary no cooldown"), Cooldown(), 0);
			auto* Hidden = Spawn(1, TEXT("ARC_U10"), FVector(950,0,1200));
			Fog->SetConcealed(Hidden->GetEntityId(), true);
			auto* Second = Spawn(1, TEXT("ARC_U10"), FVector(1100,0,1200));
			auto* Third = Spawn(1, TEXT("ARC_U10"), FVector(-1100,0,1200));
			auto* Ally = Spawn(0, TEXT("FED_U11"), FVector(500,0,1200));
			Advance(Interval);
			TestEqual(TEXT("Primary takes full damage"), First->GetHealth(), 29880);
			TestEqual(TEXT("Secondary takes half damage"), Second->GetHealth(), 29970);
			TestEqual(TEXT("No third hit"), Third->GetHealth(), 30000);
			TestEqual(TEXT("Hidden aircraft excluded"), Hidden->GetHealth(), 30000);
			TestFalse(TEXT("Ally excluded"), M.Combat->RecentShots().ContainsByPredicate([&](const auto& Shot)
			{
				return Shot.Source == Shooter->GetEntityId() && Shot.Target == Ally->GetEntityId();
			}));
			TestEqual(TEXT("Dual cooldown"), Cooldown(), 160);
			Advance(Interval);
			TestEqual(TEXT("No follow-up during cooldown"), Second->GetHealth(), 29970);
			Advance(160 - Interval);
			TestEqual(TEXT("Dual rearmed"), Second->GetHealth(), 29940);
			FRealmOrder Attack;
			Attack.Kind = ERealmOrderKind::Attack;
			Attack.Sequence = 2;
			Attack.UnitIds = Order.UnitIds;
			Attack.TargetEntityId = Third->GetEntityId();
			TestTrue(TEXT("Order distant primary"), M.Router->Submit(0, Attack) == ERealmOrderResult::Accepted);
			const int32 Before = First->GetHealth();
			Advance(160);
			TestEqual(TEXT("Explicit target takes full shots"), Third->GetHealth(), 29700);
			TestEqual(TEXT("Nearest other aircraft takes half"), Before - First->GetHealth(), 30);
		}
		else if (Type == TEXT("EMR_U05"))
		{
			auto* First = Spawn(1, TEXT("FED_U10"), FVector(900,0,1200));
			Advance(1);
			TestEqual(TEXT("No bonus on first hit"), First->GetHealth(), 29945);
			auto* Second = Spawn(1, TEXT("FED_U10"), FVector(600,0,1200));
			Advance(Interval);
			TestEqual(TEXT("Switch target resets streak"), Second->GetHealth(), 29945);
			Advance(Interval);
			TestEqual(TEXT("Second consecutive hit adds 24"), Second->GetHealth(), 29866);
			TestEqual(TEXT("Feather cooldown"), Cooldown(), 160);
			Advance(Interval);
			TestEqual(TEXT("Ordinary attack while cooling"), Second->GetHealth(), 29811);
		}
		else if (Type == TEXT("FED_U06"))
		{
			Advance(59);
			Shooter->SetActorLocation(Origin + FVector(100,0,0));
			Advance(1);
			auto* Enemy = Spawn(1, TEXT("ARC_U03"), FVector(900,0,0));
			Advance(59);
			TestEqual(TEXT("Movement interrupts charge"), Enemy->GetHealth(), 29910);
			TestEqual(TEXT("Not ready before three seconds"), Cooldown(), 0);
			const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
			const auto* Tank = View.Own(Type);
			TestTrue(TEXT("One step short of charge"), Tank && Tank->ChargeSteps == 59);
			Advance(22);
			TestEqual(TEXT("Charged shot adds 25 percent"), Enemy->GetHealth(), 29854);
			TestEqual(TEXT("Capacitor cooldown"), Cooldown(), 160);
			Advance(Interval);
			TestEqual(TEXT("Next shot ordinary"), Enemy->GetHealth(), 29809);
		}
		else
		{
			auto* Infantry = Spawn(1, TEXT("FED_U03"), FVector(900,0,0));
			Advance(1);
			TestEqual(TEXT("Siege versus infantry"), Infantry->GetHealth(), 29864);
			TestEqual(TEXT("No building no cooldown"), Cooldown(), 0);
			Infantry->SetActorLocation(Origin + FVector(8000,0,0));
			auto* Site = M.World->SpawnActor<ARealmBuilding>(Origin + FVector(1000,0,0), FRotator::ZeroRotator);
			Site->Initialize(1, TEXT("FED_B03"));
			Site->SetMaxHealth(30000);
			Advance(Interval);
			TestEqual(TEXT("Siege building hit adds 95"), Site->GetHealth(), 29607);
			TestEqual(TEXT("Splinter cooldown"), Cooldown(), 360);
			Advance(Interval);
			TestEqual(TEXT("Normal siege damage"), Site->GetHealth(), 29309);
		}
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Spec->AbilityId.ToString()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFieldSkills, "GardenOfRealms.Abilities.FieldSkills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmFieldSkills::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Unit;
		int32 Radius;
		int32 Duration;
		int32 Cooldown;
	};
	{
		FResearchMatch M(Data, TEXT("FED"));
		const FVector Origin(0.,-8000.,1200.);
		auto Spawn = [&](uint8 Seat, FName Name, FVector Point)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Name);
			Unit->SetMaxHealth(30000);
			return Unit;
		};
		auto* Ship = Spawn(0, TEXT("FED_U15"), Origin);
		auto* Edge = Spawn(1, TEXT("FED_U09"), Origin + FVector(1200.,0.,0.));
		auto* Outside = Spawn(1, TEXT("FED_U09"), Origin - FVector(1201.,0.,0.));
		auto* Ground = Spawn(1, TEXT("FED_U01"), Origin - FVector(0.,500.,1200.));
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		FRealmOrder Order;
		Order.Sequence = 1;
		Order.UnitIds = {Ship->GetEntityId()};
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = TEXT("FED_A15");
		TestTrue(TEXT("Launch escort"), M.Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		const auto Owner = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Own = Owner.Own(TEXT("FED_U15"));
		const auto Visitor = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
		const auto* Seen = Visitor.Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Ship->GetEntityId(); });
		TestTrue(TEXT("Owner sees escort and timers"), Own && Own->bEscorting && Own->FieldSteps == 200 && Own->AbilityCooldown == 1100);
		TestTrue(TEXT("Enemy sees escort only"), Seen && Seen->bEscorting && !Seen->FieldSteps && !Seen->AbilityCooldown);
		TestTrue(TEXT("Air target inside field"), M.Civ->Abilities.FieldEffects(*Edge) != 0);
		TestEqual(TEXT("Air target outside radius unmarked"), int32(M.Civ->Abilities.FieldEffects(*Outside)), 0);
		TestEqual(TEXT("Ground target unmarked"), int32(M.Civ->Abilities.FieldEffects(*Ground)), 0);
		// Keep the deck guns silent so only the already deployed escorts can hit these targets.
		Ship->Stun(205);
		const auto* Registry = M.World->GetSubsystem<URealmEntityRegistry>();
		const int32 Count = Registry->OwnedIds(0).Num();
		for (int32 Step = 1; Step <= 201; ++Step)
		{
			M.Combat->ResolveStep(M.State->Step() + 1);
			if (Step % 20 == 0)
			{
				TestEqual(TEXT("Exactly one escort hit per second at twelve metres"), Edge->GetHealth(), 30000 - 45 * (Step / 20));
				TestEqual(TEXT("No new controllable fighters"), Registry->OwnedIds(0).Num(), Count);
			}
		}
		const auto End = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Returned = End.Own(TEXT("FED_U15"));
		TestTrue(TEXT("Escorts retire during cooldown"), Returned && !Returned->bEscorting && !Returned->FieldSteps && Returned->AbilityCooldown > 0);
		TestEqual(TEXT("No eleventh escort hit"), Edge->GetHealth(), 29550);
		TestEqual(TEXT("Air target one centimetre outside unharmed"), Outside->GetHealth(), 30000);
		TestEqual(TEXT("Ground target unharmed"), Ground->GetHealth(), 30000);
	}
	const FCase Cases[] = {
		{TEXT("FED_U13"), 800, 120, 640}, {TEXT("NGT_U13"), 700, 160, 700},
		{TEXT("ARC_U14"), 800, 160, 700}, {TEXT("EMR_U06"), 600, 120, 480},
		{TEXT("ARC_U15"), 1000, 200, 1000}, {TEXT("EMR_U13"), 700, 120, 600}
	};
	for (const auto& Case : Cases)
	{
		const FName Type(Case.Unit);
		const FString Code = FString(Case.Unit).Left(3);
		FResearchMatch M(Data, *Code);
		const bool bRoar = Type == TEXT("EMR_U06");
		const bool bWard = Type == TEXT("ARC_U14");
		const bool bFriendly = bRoar || bWard;
		const bool bVines = Type == TEXT("EMR_U13");
		const bool bSlow = bVines || Type == TEXT("ARC_U15");
		const bool bJam = Type == TEXT("FED_U13");
		const FVector Center(0,-8000,0);
		auto Spawn = [&](uint8 Seat, FName Name, FVector Offset)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Center + Offset, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Name);
			Unit->SetMaxHealth(30000);
			return Unit;
		};
		auto* Source = Spawn(0, Type, FVector::ZeroVector);
		const FName VictimType = bFriendly ? M.Type(TEXT("_U01")) : bJam ? TEXT("ARC_U03") : TEXT("FED_U03");
		const uint8 Seat = bFriendly ? 0 : 1;
		auto* Edge = Spawn(Seat, VictimType, FVector(Case.Radius,0,0));
		auto* Outside = Spawn(Seat, VictimType, FVector(-Case.Radius-1,0,0));
		auto* Air = bSlow ? Spawn(1, TEXT("FED_U10"), FVector(0,450,1200)) : nullptr;
		if (bWard)
		{
			Spawn(1, TEXT("FED_U02"), FVector(0,500,0));
		}
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Advance();
		uint32 Seq = 0;
		auto Activate = [&](ARealmUnit* Caster, uint32 Target = 0, uint8 Layer = 0)
		{
			FRealmOrder Order;
			Order.Sequence = ++Seq;
			Order.UnitIds = {Caster->GetEntityId()};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = Data->GetCatalog().FindUnit(Type)->AbilityId;
			Order.TargetEntityId = Target;
			Order.RoadLayer = Layer;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		auto Advance = [&](int32 Count)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				M.Combat->ResolveStep(M.State->Step() + 1);
			}
		};
		TestFalse(TEXT("Cannot supply a target"), Activate(Source, Edge->GetEntityId()));
		TestFalse(TEXT("Cannot spoof road layer"), Activate(Source, 0, 1));
		TestTrue(Case.Unit, Activate(Source));
		TestFalse(TEXT("Reject duplicate"), Activate(Source));
		const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Row = View.Own(Type);
		TestTrue(TEXT("Full cooldown"), Row && Row->AbilityCooldown == Case.Cooldown);
		if (bWard || Type == TEXT("ARC_U15"))
		{
			const auto Seen = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
			const auto* Caster = Seen.Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Source->GetEntityId(); });
			TestTrue(TEXT("Owner sees field and time"), Row && Row->bColossusField && Row->FieldSteps == Case.Duration);
			TestTrue(TEXT("Observer sees field pose without timers"), Caster && Caster->bColossusField
				&& !Caster->FieldSteps && !Caster->AbilityCooldown);
			TestFalse(TEXT("Recipients never inherit the caster pose"), Seen.Entities.ContainsByPredicate([&](const auto& Item)
			{
				return Item.Id != Source->GetEntityId() && Item.bColossusField;
			}));
		}
		if (bJam)
		{
			const auto Seen = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
			const auto* Caster = Seen.Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Source->GetEntityId(); });
			TestTrue(TEXT("Owner sees dish and remaining field time"), Row && Row->bJamming && Row->FieldSteps == Case.Duration);
			TestTrue(TEXT("Observer sees dish without private timers"), Caster && Caster->bJamming
				&& !Caster->FieldSteps && !Caster->AbilityCooldown);
			TestFalse(TEXT("Victim does not broadcast jammer pose"), Seen.Entities.ContainsByPredicate([&](const auto& Item)
			{
				return Item.Id == Edge->GetEntityId() && Item.bJamming;
			}));
		}
		if (bRoar)
		{
			Spawn(1, TEXT("FED_U02"), FVector(0,500,0));
			auto* Recipient = Spawn(0, Type, FVector(0,250,0));
			auto* AllyCaster = Spawn(0, Type, FVector(0,100,0));
			Fog->Advance();
			TestTrue(TEXT("Mark another bear"), Activate(AllyCaster));
			const auto Seen = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
			const auto* Caster = Seen.Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Source->GetEntityId(); });
			const auto* Ally = Seen.Entities.FindByPredicate([&](const auto& Item) { return Item.Id == Recipient->GetEntityId(); });
			TestTrue(TEXT("Owner sees roar and time"), Row && Row->bRoaring && Row->FieldSteps == Case.Duration);
			TestTrue(TEXT("Observer sees casting pose without private timers"), Caster && Caster->bRoaring
				&& !Caster->FieldSteps && !Caster->AbilityCooldown);
			TestTrue(TEXT("Protected bear does not echo roar"), Ally && Ally->FieldEffects && !Ally->bRoaring);
		}
		if (bFriendly)
		{
			auto* Second = Spawn(0, Type, FVector(100,0,0));
			Fog->Advance();
			TestTrue(TEXT("Overlap"), Activate(Second));
			auto Hit = [&](ARealmUnit* Target)
			{
				const int32 HP = Target->GetHealth();
				TestTrue(TEXT("Hit scheduled"), M.Combat->ScheduleImpact(1, Target->GetEntityId(), 100, M.State->Step()+1));
				Advance(1);
				return HP - Target->GetHealth();
			};
			TestEqual(TEXT("Overlapping protection applied once"), Hit(Edge), bWard ? 88 : 85);
			TestEqual(TEXT("One cm outside"), Hit(Outside), 100);
			Edge->SetActorLocation(Center + FVector(1800,0,0));
			TestEqual(TEXT("Roar persists, law ends on exit"), Hit(Edge), bWard ? 100 : 85);
			Edge->SetActorLocation(Center + FVector(Case.Radius,0,0));
			Advance(Case.Duration - 4);
			TestEqual(TEXT("Last protected step"), Hit(Edge), bWard ? 88 : 85);
			TestEqual(TEXT("Protection expired"), Hit(Edge), 100);
		}
		else if (bSlow)
		{
			TestEqual(TEXT("Slow at edge"), M.Civ->MovementRate(*Edge), bVines ? .5 : .7);
			TestEqual(TEXT("Outside is free"), M.Civ->MovementRate(*Outside), 1.);
			TestEqual(TEXT("Air eligibility"), M.Civ->MovementRate(*Air), bVines ? 1. : .7);
			TestEqual(TEXT("Caster unaffected"), M.Civ->MovementRate(*Source), 1.);
			Outside->SetActorLocation(Center + FVector(0,350,0));
			TestEqual(TEXT("Enter after cast"), M.Civ->MovementRate(*Outside), bVines ? .5 : .7);
			Advance(Case.Duration-1);
			TestEqual(TEXT("Slow before expiry"), M.Civ->MovementRate(*Edge), bVines ? .5 : .7);
			Advance(1);
			TestEqual(TEXT("No permanent obstacle"), M.Civ->MovementRate(*Edge), 1.);
		}
		else
		{
			const int32 HP = Source->GetHealth();
			Advance(1);
			TestEqual(TEXT("Only one attacker weakened"), HP - Source->GetHealth(), bJam ? 26 : 25);
			auto Fired = [&](ARealmUnit* Unit)
			{
				return M.Combat->RecentShots().ContainsByPredicate([&](const auto& Shot)
				{
					return Shot.Step == M.State->Step() && Shot.Source == Unit->GetEntityId();
				});
			};
			Advance(20);
			TestTrue(TEXT("Unaffected shooter fires normally"), Fired(Outside));
			TestEqual(TEXT("Delayed shot"), Fired(Edge), !bJam);
			Advance(5);
			TestEqual(TEXT("Twenty five step interval"), Fired(Edge), bJam);
			if (bJam)
			{
				Advance(Case.Duration - 26);
				const auto End = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
				const auto* Caster = End.Own(Type);
				TestTrue(TEXT("Dish resets before cooldown ends"), Caster && !Caster->bJamming
					&& !Caster->FieldSteps && Caster->AbilityCooldown > 0);
			}
		}
		Advance(Case.Cooldown - int32(M.State->Step()) - 1);
		TestFalse(TEXT("One step early"), Activate(Source));
		Advance(1);
		TestTrue(TEXT("Ready at boundary"), Activate(Source));
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Data->GetCatalog().FindUnit(Type)->AbilityId.ToString()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmPeriodicSkills, "GardenOfRealms.Abilities.PeriodicSkills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmPeriodicSkills::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED"), TEXT("EMR"), TEXT("NGT")})
	{
		FResearchMatch M(Data, Code);
		const bool bHeal = M.Code == TEXT("EMR");
		const bool bCorrode = M.Code == TEXT("NGT");
		const FName Type = M.Type(bCorrode ? TEXT("_U08") : TEXT("_U15"));
		const FVector Origin(0,-8000,0);
		auto Spawn = [&](uint8 Seat, FName Name, FVector Offset)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Origin + Offset, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Name);
			Unit->SetMaxHealth(10000);
			return Unit;
		};
		auto* Source = Spawn(0, Type, FVector(0,0,M.Code == TEXT("FED") ? 1200 : 0));
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		auto Advance = [&](int32 Count)
		{
			Fog->Advance();
			for (int32 I = 0; I < Count; ++I)
			{
				M.Combat->ResolveStep(M.State->Step() + 1);
			}
		};
		auto Cooldown = [&]()
		{
			const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
			const auto* Row = View.Own(Type);
			return Row ? Row->AbilityCooldown : -1;
		};
		uint32 Seq = 0;
		auto CastSkill = [&](uint32 Target)
		{
			FRealmOrder Order;
			Order.Sequence = ++Seq;
			Order.UnitIds = {Source->GetEntityId()};
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = Data->GetCatalog().FindUnit(Type)->AbilityId;
			Order.TargetEntityId = Target;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		auto HoldFire = [&]()
		{
			FRealmOrder Move;
			Move.UnitIds = {Source->GetEntityId()};
			Move.Sequence = ++Seq;
			Move.Destination = Origin + FVector(4000,0,0);
			TestTrue(TEXT("Suppress ordinary shots during combat-only steps"), M.Router->Submit(0, Move) == ERealmOrderResult::Accepted);
		};
		if (bCorrode)
		{
			auto* Trooper = Spawn(1, TEXT("FED_U03"), FVector(800,0,0));
			Advance(1);
			TestEqual(TEXT("No corrosion against troops"), Cooldown(), 0);
			Trooper->SetActorLocation(Origin + FVector(9000,0,0));
			auto* Site = M.World->SpawnActor<ARealmBuilding>(Origin + FVector(800,0,0), FRotator::ZeroRotator);
			Site->Initialize(1, TEXT("FED_B03"));
			Site->SetMaxHealth(3000);
			Fog->Advance();
			TestFalse(TEXT("Cannot cast corrosion manually"), CastSkill(Site->GetEntityId()));
			Advance(84);
			TestEqual(TEXT("Direct siege hit"), Site->GetHealth(), 2695);
			TestEqual(TEXT("Corrosion cooldown"), Cooldown(), 400);
			const auto View = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
			const auto* Record = View.Own(TEXT("FED_B03"));
			TestTrue(TEXT("Owner sees corrosion"), Record && Record->CorrosionSteps == 120);
			Advance(19);
			TestEqual(TEXT("No early tick"), Site->GetHealth(), 2695);
			Advance(1);
			TestEqual(TEXT("First tick"), Site->GetHealth(), 2673);
			Advance(64);
			TestEqual(TEXT("Second shot while cooling"), Site->GetHealth(), 2302);
			HoldFire();
			Advance(36);
			TestEqual(TEXT("Sixth tick"), Site->GetHealth(), 2258);
			AddInfo(TEXT("AbilityEffect: NGT_A08"));
			Advance(20);
			TestEqual(TEXT("No seventh tick"), Site->GetHealth(), 2258);

			// Two fresh catapults hit half a second apart. Refresh the duration without a second damage stream.
			Source = Spawn(0, Type, FVector(0,200,0));
			Advance(1);
			HoldFire();
			Advance(9);
			Source = Spawn(0, Type, FVector(0,-200,0));
			Advance(1);
			HoldFire();
			Advance(110);
			TestEqual(TEXT("Two hits, only six corrosion ticks"), Site->GetHealth(), 1516);
			const auto Refresh = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
			const auto* Refreshed = Refresh.Own(TEXT("FED_B03"));
			TestTrue(TEXT("Half a second left after last tick"), Refreshed && Refreshed->CorrosionSteps == 10);
			Advance(10);
			const auto Expired = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
			const auto* Finished = Expired.Own(TEXT("FED_B03"));
			TestTrue(TEXT("Expires at refreshed deadline"), Finished && !Finished->CorrosionSteps);
			Advance(10);
			TestEqual(TEXT("No extra tick after refresh"), Site->GetHealth(), 1516);
			continue;
		}
		const uint8 Seat = bHeal ? 0 : 1;
		const auto AirType = bHeal ? TEXT("EMR_U11") : TEXT("ARC_U11");
		auto* Edge = Spawn(Seat, AirType, FVector(1200,0,1200));
		auto* Outside = Spawn(Seat, AirType, FVector(1201,0,1200));
		auto* WrongSeat = Spawn(1-Seat, TEXT("FED_U11"), FVector(0,850,1200));
		auto* Ground = Spawn(Seat, bHeal ? TEXT("EMR_U01") : TEXT("ARC_U01"), FVector(-700,0,0));
		for (auto* Unit : {Edge, Outside, WrongSeat, Ground})
		{
			Unit->ApplyDamagePoints(500);
		}
		Fog->Advance();
		for (auto* Unit : {Edge, Outside, WrongSeat})
		{
			FRealmOrder Move;
			Move.UnitIds = {Unit->GetEntityId()};
			Move.Sequence = ++Seq;
			Move.Destination = Origin + FVector(4500,0,0);
			TestTrue(TEXT("Keep aircraft from auto firing"), M.Router->Submit(Unit->GetOwnerSeat(), Move) == ERealmOrderResult::Accepted);
		}
		const int32 Roster = M.Registry->OwnedIds(0).Num();
		HoldFire();
		TestFalse(TEXT("Cannot pass a target"), CastSkill(Edge->GetEntityId()));
		TestTrue(TEXT("Activate"), CastSkill(0));
		TestFalse(TEXT("No duplicate"), CastSkill(0));
		TestEqual(TEXT("Cast cooldown"), Cooldown(), bHeal ? 1000 : 1100);
		Advance(19);
		TestEqual(TEXT("No early pulse"), Edge->GetHealth(), 9500);
		const int32 Delta = bHeal ? 22 : -45;
		Advance(1);
		TestEqual(TEXT("One second at boundary"), Edge->GetHealth(), 9500 + Delta);
		TestEqual(TEXT("One cm outside"), Outside->GetHealth(), 9500);
		TestEqual(TEXT("Ground eligibility"), Ground->GetHealth(), bHeal ? 9522 : 9500);
		TestEqual(TEXT("Faction filter"), WrongSeat->GetHealth(), 9500);
		Outside->SetActorLocation(Origin + FVector(900,0,1200));
		Advance(180);
		TestEqual(TEXT("Ten pulses"), Edge->GetHealth(), 9500 + 10 * Delta);
		TestEqual(TEXT("Late entry"), Outside->GetHealth(), 9500 + 9 * Delta);
		Advance(20);
		TestEqual(TEXT("No eleventh pulse"), Edge->GetHealth(), 9500 + 10 * Delta);
		TestEqual(TEXT("No extra controllable entities"), M.Registry->OwnedIds(0).Num(), Roster);
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Data->GetCatalog().FindUnit(Type)->AbilityId.ToString()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmGroundBursts, "GardenOfRealms.Abilities.GroundBursts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmGroundBursts::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("NGT"), TEXT("EMR")})
	{
		FResearchMatch M(Data, Code);
		const bool bGiant = M.Code == TEXT("NGT");
		const int32 Radius = bGiant ? 300 : 500;
		const FVector Origin(0,-8000,0);
		auto Spawn = [&](uint8 Seat, FName Name, FVector Offset)
		{
			auto* Actor = M.World->SpawnActor<ARealmUnit>(Origin + Offset, FRotator::ZeroRotator);
			Actor->Initialize(Seat, Name);
			Actor->SetMaxHealth(2000);
			return Actor;
		};
		auto* Source = Spawn(0, M.Type(bGiant ? TEXT("_U14") : TEXT("_U11")), FVector(0,0,bGiant ? 0 : 1200));
		auto* Edge = Spawn(1, TEXT("FED_U01"), FVector(Radius,0,0));
		auto* Outside = Spawn(1, TEXT("FED_U01"), FVector(-Radius-1,0,0));
		auto* Friendly = Spawn(0, M.Type(TEXT("_U01")), FVector(0,Radius,0));
		auto* Air = Spawn(1, TEXT("FED_U11"), FVector(0,0,1200));
		FRealmOrder Fly;
		Fly.Sequence = 1;
		Fly.UnitIds = {Air->GetEntityId()};
		Fly.Destination = Origin + FVector(4000,0,0);
		TestTrue(TEXT("Hold aircraft fire"), M.Router->Submit(1, Fly) == ERealmOrderResult::Accepted);
		auto* Site = M.World->SpawnActor<ARealmBuilding>(Origin - FVector(0,Radius,0), FRotator::ZeroRotator);
		Site->Initialize(1, TEXT("FED_B03"));
		Site->SetMaxHealth(2000);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		FRealmOrder Order;
		Order.UnitIds = {Source->GetEntityId()};
		Order.Destination = Origin + FVector(4000,0,0);
		auto Submit = [&]()
		{
			++Order.Sequence;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		TestTrue(TEXT("Hold ordinary fire while moving"), Submit());
		Order.Destination = FVector::ZeroVector;
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = M.Type(bGiant ? TEXT("_A14") : TEXT("_A11"));
		Order.TargetEntityId = Edge->GetEntityId();
		TestFalse(TEXT("Reject explicit target"), Submit());
		Order.TargetEntityId = 0;
		Order.RoadLayer = 1;
		TestFalse(TEXT("Reject wrong layer"), Submit());
		Order.RoadLayer = 0;
		TestTrue(*FString::Printf(TEXT("%s burst accepted"), Code), Submit());
		TestFalse(TEXT("Reject duplicate"), Submit());
		const int32 Cooldown = bGiant ? 640 : 600;
		TestEqual(TEXT("Full cooldown"), Source->CombatSkillCooldown(), Cooldown);
		const auto View = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
		const auto* Record = View.Entities.FindByPredicate([Edge](const auto& Row) { return Row.Id == Edge->GetEntityId(); });
		TestTrue(TEXT("Defending seat sees stun"), Record && Record->StunSteps == (bGiant ? 30 : 0));
		TestEqual(TEXT("Damage deferred until step"), Edge->GetHealth(), 2000);
		auto Advance = [&](int32 End)
		{
			for (int64 Step = M.State->Step() + 1; Step <= End; ++Step)
			{
				M.Combat->ResolveStep(Step);
			}
		};
		Advance(1);
		TestEqual(TEXT("Edge hit only once"), Edge->GetHealth(), bGiant ? 1915 : 1870);
		TestEqual(TEXT("Only dive hits buildings"), Site->GetHealth(), bGiant ? 2000 : 1870);
		for (auto* Safe : {Air, Outside, Friendly})
		{
			TestEqual(TEXT("Outside, air and friendly spared"), Safe->GetHealth(), 2000);
			TestFalse(TEXT("No stray stun"), Safe->StunSteps() != 0);
		}
		Advance(29);
		TestEqual(TEXT("Last stun step"), int32(Edge->StunSteps()), bGiant ? 1 : 0);
		Advance(30);
		TestEqual(TEXT("Stun expired"), int32(Edge->StunSteps()), 0);
		Advance(Cooldown - 1);
		TestFalse(TEXT("One step early"), Submit());
		Advance(Cooldown);
		TestTrue(TEXT("Ready at deadline"), Submit());
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Order.DefinitionId.ToString()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDirectionalSkills, "GardenOfRealms.Abilities.DirectionalSkills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmDirectionalSkills::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("ARC"), TEXT("TAI")})
	{
		FResearchMatch M(Data, Code);
		const bool bCone = M.Code == TEXT("ARC");
		const FVector Origin(0,-8000,0);
		auto Spawn = [&](uint8 Seat, FName Name, FVector Offset)
		{
			auto* Actor = M.World->SpawnActor<ARealmUnit>(Origin + Offset, FRotator::ZeroRotator);
			Actor->Initialize(Seat, Name);
			Actor->SetMaxHealth(2000);
			return Actor;
		};
		auto* Source = Spawn(0, M.Type(TEXT("_U11")), FVector(0,0,1200));
		auto* Tip = Spawn(1, TEXT("FED_U01"), FVector(0,1000,0));
		auto* Far = Spawn(1, TEXT("FED_U01"), FVector(0,1001,0));
		auto* Behind = Spawn(1, TEXT("FED_U01"), FVector(0,-50,0));
		auto* Friendly = Spawn(0, M.Type(TEXT("_U01")), FVector(0,500,0));
		auto* Air = Spawn(1, TEXT("FED_U10"), FVector(0,400,1200));
		const int32 Width = bCone ? 600 : 100;
		auto* Edge = Spawn(1, TEXT("FED_U01"), FVector(Width,600,0));
		auto* Outside = Spawn(1, TEXT("FED_U01"), FVector(-Width-1,600,0));
		auto* Side = Spawn(1, TEXT("FED_U01"), FVector(400,0,0));
		auto* Building = M.World->SpawnActor<ARealmBuilding>(Origin + FVector(0,800,0), FRotator::ZeroRotator);
		Building->Initialize(1, TEXT("FED_B03"));
		Building->SetMaxHealth(2000);
		M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		// Pause navigation to isolate spell damage from ordinary shots.
		FRealmOrder Order;
		Order.Sequence = 1;
		Order.Destination = Origin + FVector(4500,0,0);
		for (auto* Plane : {Source, Air})
		{
			Order.UnitIds = {Plane->GetEntityId()};
			TestTrue(TEXT("Hold fire"), M.Router->Submit(Plane->GetOwnerSeat(), Order) == ERealmOrderResult::Accepted);
		}
		Order.UnitIds = {Source->GetEntityId()};
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = M.Type(TEXT("_A11"));
		auto CastAt = [&](FVector Point)
		{
			Order.Destination = Point;
			++Order.Sequence;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		const FVector Aim = Origin + FVector(0,300,0);
		TestFalse(TEXT("Reject zero heading"), CastAt(Origin));
		TestFalse(TEXT("Reject altitude"), CastAt(Aim + FVector(0,0,500)));
		const FVector Unseen = Origin - FVector(0,10000,0);
		const auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		TestFalse(TEXT("Unseen point outside all allied vision"), Fog->Visible(0, Unseen, 0));
		TestTrue(TEXT("Aim visible to caster"), Fog->Visible(0, Aim, 0));
		TestFalse(TEXT("Reject unseen ground"), CastAt(Unseen));
		Order.RoadLayer = 1;
		TestFalse(TEXT("Reject different layer"), CastAt(Aim));
		Order.RoadLayer = 0;
		Order.TargetEntityId = Tip->GetEntityId();
		TestFalse(TEXT("Reject unit target"), CastAt(Aim));
		Order.TargetEntityId = 0;
		TestTrue(*FString::Printf(TEXT("%s directional cast"), Code), CastAt(Aim));
		TestFalse(TEXT("Reject duplicate"), CastAt(Aim));
		const int32 Cooldown = bCone ? 600 : 580;
		const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Row = View.Own(M.Type(TEXT("_U11")));
		TestTrue(TEXT("Caster sees cooldown"), Row && Row->AbilityCooldown == Cooldown);
		M.Combat->ResolveStep(1);
		const int32 Health = bCone ? 1880 : 1860;
		TestEqual(TEXT("Fixed reach independent of click distance"), Tip->GetHealth(), Health);
		TestEqual(TEXT("Included angular or lateral edge"), Edge->GetHealth(), Health);
		TestEqual(TEXT("Building takes one hit"), Building->GetHealth(), Health);
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Order.DefinitionId.ToString()));
		for (auto* Safe : {Far, Behind, Friendly, Air, Outside, Side})
		{
			TestEqual(TEXT("No collateral damage"), Safe->GetHealth(), 2000);
		}
		for (int32 Step = 2; Step < Cooldown; ++Step)
		{
			M.Combat->ResolveStep(Step);
		}
		TestFalse(TEXT("Reject one step early"), CastAt(Side->GetActorLocation()));
		M.Combat->ResolveStep(Cooldown);
		TestTrue(TEXT("Re-aim along X"), CastAt(Side->GetActorLocation()));
		M.Combat->ResolveStep(Cooldown + 1);
		TestEqual(TEXT("Second cast follows new direction"), Side->GetHealth(), Health);
		TestEqual(TEXT("No repeated hit on old axis"), Tip->GetHealth(), Health);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmGroundSalvos, "GardenOfRealms.Abilities.GroundSalvos",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmGroundSalvos::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED"), TEXT("TAI")})
	{
		FResearchMatch M(Data, Code);
		const bool bBombs = M.Code == TEXT("FED");
		const FVector Origin(0,-8000,0);
		const FVector First = Origin + FVector(0,bBombs ? 200 : 600,0);
		const FVector Last = Origin + FVector(0,bBombs ? 1000 : 600,0);
		const FVector Aim = Origin + FVector(0,600,0);
		auto Spawn = [&](uint8 Seat, FName Name, FVector Location)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Location, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Name);
			Unit->SetMaxHealth(2000);
			return Unit;
		};
		auto* Source = Spawn(0, M.Type(bBombs ? TEXT("_U11") : TEXT("_U08")), Origin + FVector(0,0,bBombs ? 1200 : 0));
		const int32 Radius = bBombs ? 200 : 500;
		auto* Edge = Spawn(1, TEXT("ARC_U01"), First + FVector(Radius,0,0));
		auto* Outside = Spawn(1, TEXT("ARC_U01"), First + FVector(-Radius-1,0,0));
		auto* Moving = Spawn(1, TEXT("ARC_U01"), First);
		auto* Friend = Spawn(0, M.Type(TEXT("_U01")), First);
		auto* Plane = Spawn(1, TEXT("ARC_U10"), First + FVector(0,0,1200));
		auto* Site = M.World->SpawnActor<ARealmBuilding>(Aim, FRotator::ZeroRotator);
		Site->Initialize(1, TEXT("ARC_B03"));
		Site->SetMaxHealth(2000);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Advance();
		FRealmOrder Order;
		Order.Sequence = 1;
		Order.Destination = Origin + FVector(4500,0,0);
		for (auto* Shooter : {Source, Plane})
		{
			Order.UnitIds = {Shooter->GetEntityId()};
			TestTrue(TEXT("Hold shots in combat-only test"), M.Router->Submit(Shooter->GetOwnerSeat(), Order) == ERealmOrderResult::Accepted);
		}
		Order.UnitIds = {Source->GetEntityId()};
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = M.Type(bBombs ? TEXT("_A11") : TEXT("_A08"));
		auto CastAt = [&](FVector Point)
		{
			Order.Destination = Point;
			++Order.Sequence;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		Order.TargetEntityId = Moving->GetEntityId();
		TestFalse(TEXT("Ground only"), CastAt(Aim));
		Order.TargetEntityId = 0;
		Order.RoadLayer = 1;
		TestFalse(TEXT("Same layer only"), CastAt(Aim));
		Order.RoadLayer = 0;
		TestFalse(TEXT("No blind cast"), CastAt(Origin - FVector(10000,0,0)));
		if (bBombs)
		{
			TestFalse(TEXT("No zero-length run"), CastAt(Origin));
		}
		else
		{
			auto* Scout = Spawn(0, TEXT("TAI_U01"), Origin + FVector(3201,0,0));
			Fog->Advance();
			TestTrue(TEXT("Spotter exposes distant point"), Fog->Visible(0, Scout->GetActorLocation(), 0));
			const auto* Cannon = Data->GetCatalog().FindUnit(Source->GetDefinitionId());
			if (!TestNotNull(TEXT("Sword cannon definition"), Cannon))
			{
				return false;
			}
			TestTrue(TEXT("Sword rain reaches the exact horizontal limit"), FRealmGroundBurst::InRainRange(
				Origin + FVector(0,0,800), Origin + FVector(3200,0,0), Cannon->RangeCm));
			TestFalse(TEXT("Preview rejects a visible point one centimetre over"), FRealmGroundBurst::InRainRange(
				Origin, Scout->GetActorLocation(), Cannon->RangeCm));
			TestFalse(TEXT("Visible but one cm beyond cannon reach"), CastAt(Scout->GetActorLocation()));
		}
		TestTrue(*FString::Printf(TEXT("%s salvo"), Code), CastAt(Aim));
		TestFalse(TEXT("No overlapping request"), CastAt(Aim));
		TestEqual(TEXT("Cooldown starts once"), Source->CombatSkillCooldown(), bBombs ? 700 : 600);
		auto CheckCue = [&](FVector Center, int32 Count)
		{
			const auto View = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
			TestTrue(TEXT("Next impact and remaining count"), View.Areas.Num() == 1
				&& View.Areas[0].Center.Equals(Center) && View.Areas[0].Radius == Radius && View.Areas[0].Pulses == Count);
		};
		CheckCue(First, 3);
		TestTrue(TEXT("Visible opposing seat sees impact"), FRealmSeatView::Build(1, *M.Harvest, *M.Lines).Areas.Num() == 1);
		auto Advance = [&](int32 End)
		{
			Fog->Advance();
			for (int64 Step = M.State->Step() + 1; Step <= End; ++Step)
			{
				M.Combat->ResolveStep(Step);
			}
		};
		Advance(1);
		const int32 Damage = bBombs ? 60 : 55;
		TestEqual(TEXT("First impact includes boundary"), Edge->GetHealth(), 2000 - Damage);
		TestEqual(TEXT("First impact misses outside"), Outside->GetHealth(), 2000);
		TestEqual(TEXT("First hit before withdrawal"), Moving->GetHealth(), 2000 - Damage);
		TestEqual(TEXT("Middle bomb not early"), Site->GetHealth(), bBombs ? 2000 : 1945);
		CheckCue(Aim, 2);
		Moving->SetActorLocation(Origin + FVector(3500,0,0));
		Source->SetActorLocation(Origin + FVector(-3500,0,0));
		Advance(10);
		TestEqual(TEXT("No early second hit"), Site->GetHealth(), bBombs ? 2000 : 1945);
		Advance(11);
		TestEqual(TEXT("Second impact stays on original path"), Site->GetHealth(), bBombs ? 1940 : 1890);
		TestEqual(TEXT("No damage after withdrawal"), Moving->GetHealth(), 2000 - Damage);
		CheckCue(Last, 1);
		Outside->SetActorLocation(Last);
		Advance(21);
		TestEqual(TEXT("Late entrant receives final hit"), Outside->GetHealth(), 2000 - Damage);
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Order.DefinitionId.ToString()));
		TestTrue(TEXT("No stale marker"), FRealmSeatView::Build(0, *M.Harvest, *M.Lines).Areas.IsEmpty());
		Advance(40);
		TestEqual(TEXT("No fourth hit"), Site->GetHealth(), bBombs ? 1940 : 1835);
		Advance((bBombs ? 700 : 600) - 1);
		TestFalse(TEXT("Cannot cast a step early"), CastAt(Origin + FVector(-3500,600,0)));
		Advance(bBombs ? 700 : 600);
		TestTrue(TEXT("Can cast at cooldown deadline"), CastAt(Origin + FVector(-3500,600,0)));
		TestTrue(TEXT("No cue beyond enemy vision"), FRealmSeatView::Build(1, *M.Harvest, *M.Lines).Areas.IsEmpty());
		TestEqual(TEXT("Friendly safe"), Friend->GetHealth(), 2000);
		TestEqual(TEXT("Aircraft safe"), Plane->GetHealth(), 2000);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDragonBreath, "GardenOfRealms.Abilities.DragonBreath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmDragonBreath::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("TAI"), TEXT("NGT")})
	{
		FResearchMatch M(Data, Code);
		const bool bAsh = M.Code == TEXT("NGT");
		const FVector Base(0,-8000,0);
		const int32 Range = bAsh ? 1400 : 1600;
		auto Spawn = [&](uint8 Seat, FName Type, FVector Delta)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Base + Delta, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(2000);
			return Unit;
		};
		auto* Source = Spawn(0, M.Type(TEXT("_U15")), FVector(0,0,1200));
		auto* Tip = Spawn(1, TEXT("FED_U01"), FVector(Range,0,0));
		auto* Edge = Spawn(1, TEXT("FED_U01"), FVector(800,800,0));
		auto* Out = Spawn(1, TEXT("FED_U01"), FVector(800,-801,0));
		auto* Far = Spawn(1, TEXT("FED_U01"), FVector(Range + 1,0,0));
		auto* Behind = Spawn(1, TEXT("FED_U01"), FVector(-200,0,0));
		auto* Ally = Spawn(0, M.Type(TEXT("_U01")), FVector(700,0,0));
		auto* Plane = Spawn(1, TEXT("FED_U10"), FVector(500,0,1200));
		auto* Site = M.World->SpawnActor<ARealmBuilding>(Base + FVector(900,0,0), FRotator::ZeroRotator);
		Site->Initialize(1, TEXT("FED_B03"));
		Site->SetMaxHealth(2000);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Advance();
		FRealmOrder Order;
		Order.Sequence = 1;
		Order.Destination = Base + FVector(4500,0,0);
		for (auto* Actor : {Source, Plane})
		{
			Order.UnitIds = {Actor->GetEntityId()};
			TestTrue(TEXT("Hold ordinary fire"), M.Router->Submit(Actor->GetOwnerSeat(), Order) == ERealmOrderResult::Accepted);
		}
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Source->GetEntityId()};
		Order.DefinitionId = M.Type(TEXT("_A15"));
		auto CastAt = [&](FVector Point)
		{
			++Order.Sequence;
			Order.Destination = Point;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		const FVector Aim = Base + FVector(500,0,0);
		TestFalse(TEXT("No zero heading"), CastAt(Base));
		TestFalse(TEXT("No blind cast"), CastAt(Base - FVector(0,5000,0)));
		Order.TargetEntityId = Edge->GetEntityId();
		TestFalse(TEXT("No unit target"), CastAt(Aim));
		Order.TargetEntityId = 0;
		Order.RoadLayer = 1;
		TestFalse(TEXT("Same layer only"), CastAt(Aim));
		Order.RoadLayer = 0;
		TestTrue(*FString::Printf(TEXT("%s dragon cast"), Code), CastAt(Aim));
		TestFalse(TEXT("Cannot double cast"), CastAt(Aim));
		TestEqual(TEXT("45 second cooldown"), Source->CombatSkillCooldown(), 900);
		auto Advance = [&](int32 End)
		{
			Fog->Advance();
			for (int64 Step = M.State->Step() + 1; Step <= End; ++Step)
			{
				M.Combat->ResolveStep(Step);
			}
		};
		Advance(1);
		const int32 Hit = bAsh ? 1815 : 1760;
		for (auto* Target : {Edge, Plane, Tip})
		{
			TestEqual(TEXT("Single initial hit"), Target->GetHealth(), Hit);
			TestTrue(TEXT("Matched slow"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Target), bAsh ? 1. : .8));
		}
		TestEqual(TEXT("Structure hit"), Site->GetHealth(), Hit);
		for (auto* Safe : {Out, Far, Behind, Ally})
		{
			TestEqual(TEXT("Excluded from initial cone"), Safe->GetHealth(), 2000);
			TestTrue(TEXT("No stray slow"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Safe), 1.));
		}
		const auto View = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
		TestTrue(TEXT("Visible ash only"), bAsh ? View.Areas.Num() == 1 && View.Areas[0].Pulses == 5 : View.Areas.IsEmpty());
		const auto* Seen = View.Entities.FindByPredicate([Tip](const auto& Row) { return Row.Id == Tip->GetEntityId(); });
		TestTrue(TEXT("Receiver sees cloud timer"), Seen && Seen->CloudSteps == (bAsh ? 0 : 99));
		if (bAsh && !View.Areas.IsEmpty())
		{
			const auto& Cue = View.Areas[0];
			TestTrue(TEXT("Fixed cone outline"), Cue.Outline(0, 24).Equals(Base) && Cue.Outline(24, 24).Equals(Base)
				&& Cue.Outline(12, 24).Equals(Base + FVector(1400,0,0)) && Cue.Steps == 99);
		}
		Source->SetActorLocation(Base + FVector(-4000,0,1200));
		Edge->SetActorLocation(Base - FVector(300,0,0));
		Advance(19);
		TestEqual(TEXT("No early ash"), Tip->GetHealth(), Hit);
		Advance(20);
		TestEqual(TEXT("First ash remains at cast origin"), Tip->GetHealth(), bAsh ? 1795 : Hit);
		Out->SetActorLocation(Aim);
		Advance(99);
		TestTrue(TEXT("Slow follows leaver"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Edge), bAsh ? 1. : .8));
		TestTrue(TEXT("Late arrival not slowed"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Out), 1.));
		Advance(100);
		TestTrue(TEXT("Slow expires after five seconds"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Edge), 1.));
		TestTrue(TEXT("Ash clears at deadline"), FRealmSeatView::Build(1, *M.Harvest, *M.Lines).Areas.IsEmpty());
		Advance(120);
		TestEqual(TEXT("Exactly five ground ticks"), Tip->GetHealth(), bAsh ? 1715 : Hit);
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Order.DefinitionId.ToString()));
		TestEqual(TEXT("Structure remains inside"), Site->GetHealth(), bAsh ? 1715 : Hit);
		TestEqual(TEXT("Four ticks after late entry"), Out->GetHealth(), bAsh ? 1920 : 2000);
		TestEqual(TEXT("Leaver not burned"), Edge->GetHealth(), Hit);
		TestEqual(TEXT("Aircraft not burned"), Plane->GetHealth(), Hit);
		for (auto* Safe : {Far, Behind, Ally})
		{
			TestEqual(TEXT("Ash respects cone and ownership"), Safe->GetHealth(), 2000);
		}
		Advance(899);
		TestFalse(TEXT("Reject before deadline"), CastAt(Base - FVector(3500,0,0)));
		Advance(900);
		TestTrue(TEXT("Cast again at deadline"), CastAt(Base - FVector(3500,0,0)));
		TestTrue(TEXT("No distant ash leak"), FRealmSeatView::Build(1, *M.Harvest, *M.Lines).Areas.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSiegeDeploy, "GardenOfRealms.Abilities.SiegeDeploy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmSiegeDeploy::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("FED"));
	const FVector Base(0,-9000,0);
	auto* Gun = M.World->SpawnActor<ARealmUnit>(Base, FRotator::ZeroRotator);
	const uint32 Id = Gun->Initialize(0, TEXT("FED_U08"));
	Gun->SetMaxHealth(Data->GetCatalog().FindUnit(TEXT("FED_U08"))->Health);
	auto* Spotter = M.World->SpawnActor<ARealmUnit>(Base + FVector(3850,0,0), FRotator::ZeroRotator);
	const uint32 Scout = Spotter->Initialize(0, TEXT("FED_U01"));
	Spotter->SetMaxHealth(Data->GetCatalog().FindUnit(TEXT("FED_U01"))->Health);
	auto* Site = M.World->SpawnActor<ARealmBuilding>(Base + FVector(4001,0,0), FRotator::ZeroRotator);
	Site->Initialize(1, TEXT("ARC_B03"));
	Site->SetMaxHealth(3000);
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	TestTrue(TEXT("Spotter sees beyond deployed reach"), Fog->CanObserve(0, Site->GetEntityId()));
	using K = ERealmOrderKind;
	uint32 Sequence = 0;
	auto Send = [&](K Kind, uint32 Target = 0, bool bGroup = false, bool bAppend = false)
	{
		FRealmOrder Order;
		Order.Sequence = ++Sequence;
		Order.Kind = Kind;
		Order.UnitIds = {Id};
		if (bGroup)
		{
			Order.UnitIds.Add(Scout);
		}
		Order.TargetEntityId = Target;
		Order.bAppend = bAppend;
		if (Kind == K::Ability)
		{
			Order.DefinitionId = TEXT("FED_A08");
		}
		if (Kind == K::Move || Kind == K::AttackMove)
		{
			Order.Destination = Base + FVector(0,2500,0);
		}
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	auto Advance = [&](int32 End)
	{
		Fog->Advance();
		for (int64 Step = M.State->Step() + 1; Step <= End; ++Step)
		{
			M.Combat->ResolveStep(Step);
		}
	};
	TestTrue(TEXT("March before deploying"), Send(K::Move));
	TestFalse(TEXT("No direct target"), Send(K::Ability, Site->GetEntityId()));
	TestTrue(TEXT("Rejected deployment keeps march"), !M.Router->GetQueue(Id).IsEmpty());
	TestTrue(TEXT("Deploy gun"), Send(K::Ability));
	TestFalse(TEXT("Cannot toggle twice"), Send(K::Ability));
	TestTrue(TEXT("Old route cleared"), M.Router->GetQueue(Id).IsEmpty());
	TestEqual(TEXT("Lock starts when legs open"), M.Civ->MovementRate(*Gun), 0.);
	TestEqual(TEXT("Start cooldown"), Gun->CombatSkillCooldown(), 100);
	TestFalse(TEXT("No moving while unfolding"), Send(K::Move));
	TestFalse(TEXT("No queued advance"), Send(K::AttackMove, 0, false, true));
	TestTrue(TEXT("Other group members can still move"), Send(K::Move, 0, true));
	TestTrue(TEXT("Only mobile recipient moves"), M.Router->GetQueue(Id).IsEmpty() && !M.Router->GetQueue(Scout).IsEmpty());
	Site->SetActorLocation(Base + FVector(4000,0,0));
	Advance(59);
	TestEqual(TEXT("No early range bonus"), Site->GetHealth(), 3000);
	const auto Opening = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Legs = Opening.Own(TEXT("FED_U08"));
	TestTrue(TEXT("Final deployment step replicated"), Legs && Legs->bSiegeLocked && Legs->DeploySteps == 1 && Legs->AbilityCooldown == 41);
	Site->SetActorLocation(Base + FVector(4001,0,0));
	Advance(60);
	TestEqual(TEXT("One cm out of range"), Site->GetHealth(), 3000);
	TestTrue(TEXT("Braced at step sixty"), Gun->Braced());
	TestFalse(TEXT("No move when braced"), Send(K::Move));
	Site->SetActorLocation(Base + FVector(4000,0,0));
	Fog->Advance();
	TestTrue(TEXT("Can focus fire when braced"), Send(K::Attack, Site->GetEntityId()));
	Advance(61);
	TestTrue(TEXT("Fire at forty metres"), Site->GetHealth() < 3000);
	AddInfo(TEXT("AbilityEffect: FED_A08"));
	const int32 AfterShot = Site->GetHealth();
	Advance(99);
	TestFalse(TEXT("Cannot release early"), Send(K::Ability));
	Advance(100);
	TestTrue(TEXT("Release on deadline"), Send(K::Ability));
	TestTrue(TEXT("Movement restored"), FMath::IsNearlyEqual(M.Civ->MovementRate(*Gun), 1.));
	const auto Released = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto* Wheels = Released.Own(TEXT("FED_U08"));
	TestTrue(TEXT("Released state replicated"), Wheels && !Wheels->bSiegeLocked && !Wheels->DeploySteps && Wheels->AbilityCooldown == 100);
	TestTrue(TEXT("Move after release"), Send(K::Move));
	TestTrue(TEXT("Stop for base range check"), Send(K::Stop));
	TestFalse(TEXT("No immediate redeploy"), Send(K::Ability));
	Site->SetActorLocation(Base + FVector(3201,0,0));
	Advance(199);
	TestEqual(TEXT("No lingering bonus"), Site->GetHealth(), AfterShot);
	Site->SetActorLocation(Base + FVector(3200,0,0));
	Advance(200);
	TestTrue(TEXT("Mobile weapon fires at thirty-two metres"), Site->GetHealth() < AfterShot);
	TestTrue(TEXT("Deploy again after cooldown"), Send(K::Ability));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBridgeDash, "GardenOfRealms.Abilities.BridgeDash",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmBridgeDash::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("ARC"));
	M.Nav->ConfigureBay(2);
	M.Nav->Bay()->SetOldRoad(true);
	const FVector Start(-240, -1200, 800);
	const FVector Lower(-720, -1200, 0);
	const FVector Deck(240, -1200, 0);
	auto* Walker = M.World->SpawnActor<ARealmUnit>(Start, FRotator::ZeroRotator);
	const uint32 Id = Walker->Initialize(0, TEXT("ARC_U07"));
	Walker->SetMaxHealth(500);
	M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	const auto Hit = M.Nav->Bay()->TraceLayer(FRay(Lower + FVector(0,0,2000), FVector::DownVector), 0);
	TestTrue(TEXT("Only the lower road is under the first click"), Hit.bHit && Hit.Layer == 1);
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Ability;
	Order.DefinitionId = TEXT("ARC_A07");
	Order.UnitIds = {Id};
	Order.Sequence = 1;
	Order.Destination = Lower;
	TestTrue(TEXT("Reject a lower road inside the dash radius"), M.Router->Submit(0, Order) == ERealmOrderResult::InvalidDestination);
	TestTrue(TEXT("Stayed on deck with skill ready"), Walker->GetActorLocation().Equals(Start, .01)
		&& !Walker->CombatSkillCooldown());
	++Order.Sequence;
	Order.Destination = Deck;
	TestTrue(TEXT("Immediate retry across the deck"), M.Router->Submit(0, Order) == ERealmOrderResult::Accepted);
	TestTrue(TEXT("Landing keeps deck elevation"), Walker->GetActorLocation().Equals(FVector(240,-1200,800), .01)
		&& M.Nav->GetLayer(Id) == 0);
	TestEqual(TEXT("Only the successful dash starts cooldown"), Walker->CombatSkillCooldown(), 300);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmDashSkills, "GardenOfRealms.Abilities.DashSkills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmDashSkills::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("ARC"), TEXT("TAI"), TEXT("NGT")})
	{
		FResearchMatch M(Data, Code);
		const bool bSword = M.Code == TEXT("TAI");
		const bool bNight = M.Code == TEXT("NGT");
		const int32 Range = bSword ? 800 : bNight ? 700 : 600;
		const int32 Cooldown = bSword ? 400 : bNight ? 380 : 300;
		const FVector Base(0,-9000,0);
		const FVector End = Base + FVector(Range,0,0);
		auto Spawn = [&](uint8 Seat, FName Name, FVector Point)
		{
			auto* Actor = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
			Actor->Initialize(Seat, Name);
			Actor->SetMaxHealth(2000);
			return Actor;
		};
		auto* Source = Spawn(0, M.Type(TEXT("_U07")), Base);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Advance();
		FRealmOrder Order;
		Order.Sequence = 1;
		Order.UnitIds = {Source->GetEntityId()};
		Order.Destination = Base + FVector(0,3000,0);
		TestTrue(TEXT("Queue march"), M.Router->Submit(0, Order) == ERealmOrderResult::Accepted);
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = M.Type(TEXT("_A07"));
		auto CastAt = [&](FVector Point)
		{
			Order.Destination = Point;
			++Order.Sequence;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		TestFalse(TEXT("Cannot dash in place"), CastAt(Base));
		TestFalse(TEXT("Over by one cm"), CastAt(End + FVector(1,0,0)));
		Order.RoadLayer = 1;
		TestFalse(TEXT("No layer change"), CastAt(End));
		Order.RoadLayer = 0;
		Order.TargetEntityId = Source->GetEntityId();
		TestFalse(TEXT("Reject entity target"), CastAt(End));
		Order.TargetEntityId = 0;
		auto* Blocker = M.World->SpawnActor<ARealmBuilding>(Base + FVector(0,-Range,0), FRotator::ZeroRotator);
		Blocker->Initialize(0, M.Type(TEXT("_B03")));
		Blocker->SetMaxHealth(2000);
		TestFalse(TEXT("No landing inside a building"), CastAt(Blocker->GetActorLocation()));
		TestFalse(TEXT("No forged elevation"), CastAt(End + FVector(0,0,100)));
		M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.BlockSurface(FRealmPlacement::Snap(Base + FVector(0,400,0)));
		TestFalse(TEXT("No crossing blocked ground"), CastAt(Base + FVector(0,Range,0)));
		TestTrue(TEXT("Rejected actions preserve march"), !M.Router->GetQueue(Source->GetEntityId()).IsEmpty());
		TestEqual(TEXT("Rejections cost nothing"), Source->CombatSkillCooldown(), 0);
		auto* Later = Spawn(1, TEXT("FED_U01"), Base + FVector(370,110,0));
		auto* First = Spawn(1, TEXT("FED_U01"), Base + FVector(230,-110,0));
		Fog->Advance();
		auto Occupied = [&](FVector Point) { return FRealmPlacement::VisibleUnitAtLanding(*Source, Point); };
		TestFalse(TEXT("The rider does not block itself"), Occupied(Base + FVector(-100,0,0)));
		TestTrue(TEXT("A visible enemy blocks the landing"), Occupied(First->GetActorLocation()));
		First->SetVisibleTo(0, false);
		TestFalse(TEXT("The preview cannot reveal a hidden enemy"), Occupied(First->GetActorLocation()));
		TestFalse(TEXT("Authority still rejects the hidden overlap"), CastAt(First->GetActorLocation()));
		First->SetVisibleTo(0, true);
		const FVector Edge = Later->GetActorLocation() + FVector(Source->GetPickRadius() + Later->GetPickRadius(),0,0);
		TestTrue(TEXT("Touching unit radii count as occupied"), Occupied(Edge));
		TestFalse(TEXT("One centimetre clear"), Occupied(Edge + FVector(1,0,0)));
		TestFalse(TEXT("Crossing targets does not block the endpoint"), Occupied(End));
		TestFalse(TEXT("No landing on a unit"), CastAt(First->GetActorLocation()));
		TestTrue(*FString::Printf(TEXT("%s dash"), Code), CastAt(End));
		TestEqual(TEXT("Only the swordsman arms a strike"), Source->SwordArmed(), bSword);
		TestTrue(TEXT("Reached legal endpoint"), Source->GetActorLocation().Equals(End, .01));
		TestTrue(TEXT("Previous route retired"), M.Router->GetQueue(Source->GetEntityId()).IsEmpty());
		TestEqual(TEXT("Full cooldown"), Source->CombatSkillCooldown(), Cooldown);
		TestFalse(TEXT("Duplicate rejected"), CastAt(Base));
		auto Advance = [&](int32 Until)
		{
			Fog->Advance();
			for (int64 Step = M.State->Step() + 1; Step <= Until; ++Step)
			{
				M.Combat->ResolveStep(Step);
			}
		};
		if (!bSword)
		{
			Order.Kind = ERealmOrderKind::Move;
			Order.DefinitionId = NAME_None;
			TestTrue(TEXT("Hold automatic fire"), CastAt(Base + FVector(0,3000,0)));
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = M.Type(TEXT("_A07"));
		}
		Advance(1);
		TestEqual(TEXT("First contact by travel order"), First->GetHealth(), bNight ? 1955 : 2000);
		const int32 FirstShot = 2000 - Later->GetHealth();
		if (bSword)
		{
			TestTrue(TEXT("First weapon shot"), FirstShot > 0);
			TestFalse(TEXT("Weapon fired, bonus spent"), Source->SwordArmed());
			Advance(16);
			const int32 SecondShot = 2000 - FirstShot - Later->GetHealth();
			TestTrue(TEXT("Only first weapon shot doubled"), SecondShot > 0 && FMath::Abs(FirstShot - SecondShot * 2) <= 1);
		}
		else
		{
			TestEqual(TEXT("No second collision"), FirstShot, 0);
		}
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Order.DefinitionId.ToString()));
		Advance(Cooldown - 1);
		TestFalse(TEXT("One step early"), CastAt(Base));
		Advance(Cooldown);
		Source->BindGround();
		TestFalse(TEXT("Cannot dash while rooted"), CastAt(Base));
		TestEqual(TEXT("Root rejection preserved readiness"), Source->CombatSkillCooldown(), 0);
		Advance(Cooldown + 40);
		TestTrue(TEXT("Refresh after root expires"), CastAt(Base));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTargetedVolleys, "GardenOfRealms.Abilities.TargetedVolleys",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTargetedVolleys::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("FED"), TEXT("EMR")})
	{
		FResearchMatch M(Data, Code);
		const bool bLock = M.Code == TEXT("FED");
		const int32 Range = bLock ? 1600 : 1200;
		const int32 Cooldown = bLock ? 400 : 360;
		const FVector Origin(0,-9000,0);
		auto Spawn = [&](uint8 Seat, FName Def, int32 X, int32 Y)
		{
			auto* Unit = M.World->SpawnActor<ARealmUnit>(Origin + FVector(X,Y,0), FRotator::ZeroRotator);
			Unit->Initialize(Seat, Def);
			Unit->SetMaxHealth(10000);
			return Unit;
		};
		auto* Source = Spawn(0, M.Type(bLock ? TEXT("_U04") : TEXT("_U03")), 0, 0);
		const uint32 Id = Source->GetEntityId();
		auto* Spotter = Spawn(0, M.Type(TEXT("_U01")), Range, 600);
		auto* Main = Spawn(1, TEXT("FED_U01"), Range, 0);
		auto* Far = Spawn(1, TEXT("FED_U01"), Range + 1, 0);
		auto* Air = Spawn(1, TEXT("FED_U10"), Range - 100, 0);
		auto* Edge = Spawn(1, TEXT("FED_U01"), Range - 300, 0);
		auto* Near = Spawn(1, TEXT("FED_U01"), Range - 180, 120);
		auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
		Fog->Advance();
		FRealmOrder Order;
		Order.UnitIds = {Id};
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = M.Type(bLock ? TEXT("_A04") : TEXT("_A03"));
		auto CastAt = [&](ARealmUnit* Target)
		{
			Order.TargetEntityId = Target ? Target->GetEntityId() : 0;
			++Order.Sequence;
			return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
		};
		auto Advance = [&](int32 Step)
		{
			Fog->RefreshCurrent();
			while (M.State->Step() < Step)
			{
				M.Combat->ResolveStep(M.State->Step() + 1);
			}
		};
		TestFalse(TEXT("Requires target"), CastAt(nullptr));
		TestFalse(TEXT("Friendly"), CastAt(Spotter));
		TestFalse(TEXT("Air"), CastAt(Air));
		TestTrue(TEXT("Spotter covers far target"), Fog->CanObserve(0, Far->GetEntityId()));
		TestFalse(TEXT("Over by one centimetre"), CastAt(Far));
		Order.RoadLayer = 1;
		TestFalse(TEXT("Cross-layer shot"), CastAt(Main));
		Order.RoadLayer = 0;
		TestEqual(TEXT("Invalid requests do not consume cooldown"), Source->CombatSkillCooldown(), 0);
		TestTrue(*FString::Printf(TEXT("%s volley at range limit"), Code), CastAt(Main));
		TestFalse(TEXT("Reject immediate repeat"), CastAt(Main));
		TestEqual(TEXT("Cooldown begins on acceptance"), Source->CombatSkillCooldown(), Cooldown);
		const auto OwnerView = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
		const auto* Row = OwnerView.Own(Source->GetDefinitionId());
		TestTrue(TEXT("Owner sees volley timer"), Row && Row->AbilityCooldown == Cooldown && Row->LockSteps == (bLock ? 40 : 0));
		Advance(1);
		// Edge is closest to the shooter and receives the ordinary attack.
		TestEqual(TEXT("Primary damage at step one"), Main->GetHealth(), bLock ? 10000 : 9980);
		TestEqual(TEXT("Closest valid neighbour"), Near->GetHealth(), bLock ? 10000 : 9980);
		TestEqual(TEXT("No third hit"), Edge->GetHealth(), bLock ? 9935 : 9987);
		TestEqual(TEXT("Skip neighbour outside weapon range"), Far->GetHealth(), 10000);
		TestEqual(TEXT("Skip airborne neighbour"), Air->GetHealth(), 10000);
		if (bLock)
		{
			Advance(39);
			TestEqual(TEXT("Still aiming"), Main->GetHealth(), 10000);
			TestEqual(TEXT("Last step of lock"), int32(Source->LockSteps()), 1);
			Advance(40);
			TestEqual(TEXT("One piercing round on step 40"), Main->GetHealth(), 9935);
			Advance(48);
			TestEqual(TEXT("No extra round"), Main->GetHealth(), 9935);
		}
		AddInfo(FString::Printf(TEXT("AbilityEffect: %s"), *Order.DefinitionId.ToString()));
		Advance(Cooldown - 1);
		TestFalse(TEXT("One step early"), CastAt(Main));
		Advance(Cooldown);
		Near->SetActorLocation(Origin + FVector(Range - 301,400,0));
		Fog->RefreshCurrent();
		TestTrue(TEXT("Ready at deadline"), CastAt(Main));
		if (bLock)
		{
			Advance(Cooldown + 20);
			Source->SetActorLocation(Origin + FVector(10,0,0));
			Advance(Cooldown + 21);
			Source->SetActorLocation(Origin);
			Advance(Cooldown + 40);
			TestEqual(TEXT("Moving away and back interrupts lock"), Main->GetHealth(), 9935);
			Advance(Cooldown * 2);
			TestTrue(TEXT("Lock again"), CastAt(Main));
			Main->SetActorLocation(Origin + FVector(Range + 1,0,0));
			Advance(Cooldown * 2 + 1);
			Main->SetActorLocation(Origin + FVector(Range,0,0));
			Advance(Cooldown * 2 + 40);
			TestEqual(TEXT("Leaving range breaks lock permanently"), Main->GetHealth(), 9935);
			Advance(Cooldown * 3);
			TestTrue(TEXT("Lock before stop"), CastAt(Main));
			Order.Kind = ERealmOrderKind::Stop;
			Order.DefinitionId = NAME_None;
			TestTrue(TEXT("Stop accepted"), CastAt(nullptr));
			TestEqual(TEXT("Stop cancels immediately"), int32(Source->LockSteps()), 0);
			TestEqual(TEXT("No cooldown refund"), Source->CombatSkillCooldown(), Cooldown);
		}
		else
		{
			const int32 Before = Edge->GetHealth();
			Advance(Cooldown + 1);
			TestEqual(TEXT("Three metre boundary plus ordinary attack"), Before - Edge->GetHealth(), 33);
			Advance(Cooldown * 2);
			Edge->SetActorLocation(Origin + FVector(Range - 301,0,0));
			Fog->RefreshCurrent();
			const int32 Alone = Edge->GetHealth();
			TestTrue(TEXT("No second target required"), CastAt(Main));
			Advance(Cooldown * 2 + 1);
			TestEqual(TEXT("Outside three metres only ordinary damage"), Alone - Edge->GetHealth(), 13);
			TestEqual(TEXT("Each volley hits primary once"), Main->GetHealth(), 9940);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightfallTest, "GardenOfRealms.Abilities.Nightfall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightfallTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"));
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	const FVector Center(0,-10000,0);
	auto Spawn = [&](uint8 Seat, FName Name, FVector Offset)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(Center + Offset, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Name);
		Unit->SetMaxHealth(2000);
		return Unit;
	};
	auto* Plane = Spawn(0, TEXT("NGT_U11"), FVector(-1300,0,1200));
	auto* Observer = Spawn(1, TEXT("FED_U01"), FVector(600,0,0));
	auto* Marker = Spawn(0, TEXT("NGT_U01"), FVector(1371,0,0));
	Fog->Advance();
	const uint32 Id = Plane->GetEntityId();
	const uint32 Contact = Marker->GetEntityId();
	TestTrue(TEXT("Enemy worker sees 7.71 m away before cast"), Fog->CanObserve(1, Contact));
	FRealmOrder Order;
	Order.UnitIds = {Id};
	Order.Sequence = 1;
	Order.Destination = Center + FVector(-3000,0,0);
	TestTrue(TEXT("Keep automatic fire off"), M.Router->Submit(0, Order) == ERealmOrderResult::Accepted);
	Order.DefinitionId = TEXT("NGT_A11");
	Order.Kind = ERealmOrderKind::Ability;
	auto CastAt = [&](FVector Point)
	{
		Order.Destination = Point;
		++Order.Sequence;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	TestFalse(TEXT("Beyond 13 m"), CastAt(Center + FVector(1,0,0)));
	TestFalse(TEXT("Forged height"), CastAt(Center + FVector(0,0,10)));
	Order.RoadLayer = 1;
	TestFalse(TEXT("Different layer"), CastAt(Center));
	Order.RoadLayer = 0;
	Order.TargetEntityId = Observer->GetEntityId();
	TestFalse(TEXT("Not an entity cast"), CastAt(Center));
	Order.TargetEntityId = 0;
	TestEqual(TEXT("Invalid casts leave cooldown ready"), Plane->CombatSkillCooldown(), 0);
	TestTrue(TEXT("Nightfall at 13 m"), CastAt(Center));
	TestEqual(TEXT("Thirty seconds"), Plane->CombatSkillCooldown(), 600);
	TestFalse(TEXT("No repeat"), CastAt(Center));
	TestFalse(TEXT("Immediate fog update at 6 m boundary"), Fog->CanObserve(1, Contact));
	TestTrue(TEXT("Retain explored terrain"), Fog->Explored(1, Marker->GetActorLocation(), 0));
	TestTrue(TEXT("Exactly 70 percent sight"), Fog->Visible(1, Center + FVector(1370,0,0), 0));
	AddInfo(TEXT("AbilityEffect: NGT_A11"));
	TestFalse(TEXT("One centimetre farther is hidden"), Fog->Visible(1, Center + FVector(1371,0,0), 0));
	const auto Initial = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Affected = Initial.Entities.FindByPredicate([Observer](const auto& Item) { return Item.Id == Observer->GetEntityId(); });
	TestTrue(TEXT("Client receives reduced sight"), Affected && Affected->bInNightfall);
	TestTrue(TEXT("Visible area, no leaked contact"), Initial.Areas.Num() == 1 && Initial.Areas[0].Steps == 120
		&& Initial.Areas[0].Radius == 600 && Initial.Areas[0].Ability == TEXT("NGT_A11")
		&& !Initial.Entities.ContainsByPredicate([Contact](const auto& Item) { return Item.Id == Contact; }));
	Observer->SetActorLocation(Center + FVector(601,0,0));
	Fog->RefreshCurrent();
	TestTrue(TEXT("Exiting restores normal sight"), Fog->CanObserve(1, Contact));
	Observer->SetActorLocation(Center + FVector(4000,0,0));
	Fog->RefreshCurrent();
	TestTrue(TEXT("No area cue out of sight"), FRealmSeatView::Build(1, *M.Harvest, *M.Lines).Areas.IsEmpty());
	Observer->SetActorLocation(Center + FVector(600,0,0));
	Fog->RefreshCurrent();
	TestFalse(TEXT("Reentry reapplies"), Fog->CanObserve(1, Contact));
	auto* Second = Spawn(0, TEXT("NGT_U11"), FVector(-1200,0,1200));
	Order.UnitIds = {Second->GetEntityId()};
	TestTrue(TEXT("Second caster overlaps"), CastAt(Center));
	TestTrue(TEXT("Sight does not stack"), Fog->Visible(1, Center + FVector(1370,0,0), 0));
	auto* Ally = Spawn(0, TEXT("NGT_U01"), FVector(0,600,0));
	Fog->RefreshCurrent();
	TestTrue(TEXT("Friendly worker keeps its sight"), Fog->Visible(0, Ally->GetActorLocation() + FVector(0,1100,0), 0));
	auto Advance = [&](int32 Until)
	{
		for (int64 Step = M.State->Step() + 1; Step <= Until; ++Step)
		{
			M.Combat->ResolveStep(Step);
		}
	};
	Advance(119);
	TestFalse(TEXT("Active through step 119"), Fog->CanObserve(1, Contact));
	Advance(120);
	TestTrue(TEXT("Contacts restored on expiry"), Fog->CanObserve(1, Contact));
	TestTrue(TEXT("Area removed"), FRealmSeatView::Build(0, *M.Harvest, *M.Lines).Areas.IsEmpty());
	const auto Restored = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	TestFalse(TEXT("No stale client status"), Restored.Entities.ContainsByPredicate([](const auto& Item) { return Item.bInNightfall; }));
	Order.UnitIds = {Id};
	Advance(599);
	TestFalse(TEXT("One step early"), CastAt(Center));
	Advance(600);
	TestTrue(TEXT("Ready at deadline"), CastAt(Center));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmFactoryCards, "GardenOfRealms.Abilities.FactoryCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmFactoryCards::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("FED"));
	auto& Grid = M.Civ->Power;
	const auto& Skills = Data->GetCatalog().GetAbilities();
	const uint32 Station = M.Building(TEXT("_B04"), FVector(4500,0,0));
	const uint32 Factory = M.Building(TEXT("_B07"), FVector(-4500,0,0));
	auto Card = [&](FName Ability, uint8 Seat = 0)
	{
		return FRealmAbilityCard::Describe(Skills.FindChecked(Ability), *M.Lines, Seat, 0, 0).Detail;
	};
	const FString BasePower = Card(TEXT("FED_A16"));
	const FString BaseLine = Card(TEXT("FED_A18"));
	TestTrue(TEXT("Power explains defense and repair limits"), BasePower.Contains(TEXT("冷却 5 秒"))
		&& BasePower.Contains(TEXT("生产加速 25%")) && BasePower.Contains(TEXT("射击间隔缩短 20%"))
		&& BasePower.Contains(TEXT("非核心")) && BasePower.Contains(TEXT("每站一条回路")));
	TestTrue(TEXT("Factory previews both lines and held jobs"), BaseLine.Contains(TEXT("停产 5 秒"))
		&& BaseLine.Contains(TEXT("磁轨战车")) && BaseLine.Contains(TEXT("轮式护卫车"))
		&& BaseLine.Contains(TEXT("攻城炮车")) && BaseLine.Contains(TEXT("工程无人机"))
		&& BaseLine.Contains(TEXT("10%")) && BaseLine.Contains(TEXT("保留队列")));
	for (FName Id : {FName("FED_T10"), FName("Age2"), FName("FED_T11")})
	{
		const FString Before = Card(TEXT("FED_A16")) + Card(TEXT("FED_A18"));
		if (!TestTrue(*Id.ToString(), M.Queue(Id) != 0))
		{
			return false;
		}
		M.Work(M.Lines->GetJobs(M.Lab)[0].Duration - 1);
		TestEqual(TEXT("Research takes effect on completion"), Card(TEXT("FED_A16")) + Card(TEXT("FED_A18")), Before);
		M.Work(1);
		TestTrue(TEXT("Rectified grid"), Card(TEXT("FED_A16")).Contains(TEXT("冷却 4 秒")));
		TestTrue(TEXT("Only dual line research shortens switch"),
			Card(TEXT("FED_A18")).Contains(Id == TEXT("FED_T11") ? TEXT("停产 3 秒") : TEXT("停产 5 秒")));
	}
	TestEqual(TEXT("Other seat keeps power rules"), Card(TEXT("FED_A16"), 1), BasePower);
	TestEqual(TEXT("Other seat keeps line rules"), Card(TEXT("FED_A18"), 1), BaseLine);
	const uint32 Job = M.Lines->Queue(0, Factory, TEXT("FED_U08"));
	if (!TestTrue(TEXT("Queue, connect and switch"), Job && Grid.Assign(Station, Factory) && Grid.Switch(Factory)))
	{
		return false;
	}
	auto Advance = [&](int32 Steps)
	{
		for (int32 I = 0; I < Steps; ++I)
		{
			M.Civ->AdvanceOneStep();
			M.Lines->AdvanceOneStep();
		}
	};
	const int32 Balance = M.Wallet->GetBalance();
	Advance(59);
	TestTrue(TEXT("Last stopped step pending"), Grid.Switching(Factory) == 1 && !Grid.IsHeavy(Factory) && !Grid.Switch(Factory));
	Advance(1);
	auto First = [&]() -> const FRealmProductionJob*
	{
		return M.Lines->GetJobs(Factory).FindByPredicate([Job](const auto& Item) { return Item.Id == Job; });
	};
	TestTrue(TEXT("Switch holds queue and payment for three seconds"), Grid.IsHeavy(Factory) && !Grid.Switching(Factory)
		&& First() && !First()->Steps && M.Wallet->GetBalance() == Balance);
	Advance(19);
	TestTrue(TEXT("Cannot divert power one step early"), Grid.Cooldown(Station) == 1 && !Grid.Assign(Station, M.Harvest->GetStation(0)));
	Advance(1);
	TestTrue(TEXT("Four second cooldown, powered matching line earns 27.5 steps"),
		First() && First()->Steps == 27 && First()->Fraction == 500 && Grid.Assign(Station, M.Harvest->GetStation(0)));
	Advance(20);
	TestTrue(TEXT("Disconnect leaves only line bonus"), First() && First()->Steps == 49 && First()->Fraction == 500);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmHarvestCards, "GardenOfRealms.Abilities.HarvestCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmHarvestCards::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Code;
		int32 Capacity;
		const TCHAR* First;
		const TCHAR* Second;
		const TCHAR* Final;
	};
	const FCase Cases[] = {
		{TEXT("FED"), 120, TEXT("空载加速 15%"), TEXT("上限 120"), TEXT("卸货 1 秒")},
		{TEXT("ARC"), 100, TEXT("装载 5 秒"), TEXT("满载加速 20%"), TEXT("整批交付额外获得 10 庭晶")},
		{TEXT("TAI"), 125, TEXT("返程加速 20%"), TEXT("上限 125"), TEXT("返程加速 20%")},
		{TEXT("EMR"), 115, TEXT("林道加速 25%"), TEXT("卸货 1.5 秒"), TEXT("泉内矿点 4.2 秒")},
		{TEXT("NGT"), 130, TEXT("满载减伤 20%"), TEXT("上限 130"), TEXT("满载减伤 20%")}
	};
	for (const auto& Case : Cases)
	{
		FResearchMatch M(Data, Case.Code);
		const auto& Skill = Data->GetCatalog().GetAbilities().FindChecked(M.Type(TEXT("_A01")));
		auto Describe = [&]() { return FRealmAbilityCard::Describe(Skill, *M.Lines, 0, 0, 0).Detail; };
		const FString Initial = Describe();
		TestTrue(M.Code + TEXT(" base capacity and work time"), Initial.Contains(TEXT("上限 100 庭晶"))
			&& Initial.Contains(TEXT("装载 6 秒")) && !Initial.Contains(Case.First));
		for (const FName Id : {M.Type(TEXT("_T01")), FName("Age2"), M.Type(TEXT("_T02")), FName("Age3"), M.Type(TEXT("_T03"))})
		{
			const auto Before = Describe();
			if (!TestTrue(*Id.ToString(), M.Queue(Id) != 0))
			{
				return false;
			}
			M.Work(M.Lines->GetJobs(M.Lab)[0].Duration - 1);
			TestEqual(TEXT("Pending research keeps old rates"), Describe(), Before);
			M.Work(1);
			if (Id == M.Type(TEXT("_T01")))
			{
				TestTrue(M.Code + TEXT(" first economy effect"), Describe().Contains(Case.First));
			}
			else if (Id == M.Type(TEXT("_T02")))
			{
				TestTrue(M.Code + TEXT(" second economy effect"), Describe().Contains(Case.Second)
					&& Describe().Contains(FString::Printf(TEXT("上限 %d 庭晶"), Case.Capacity)));
			}
			else if (Id == M.Type(TEXT("_T03")))
			{
				TestTrue(M.Code + TEXT(" final economy effect"), Describe().Contains(Case.Final));
			}
			else
			{
				TestEqual(TEXT("Aging alone does not change harvest rules"), Describe(), Before);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmTowerCards, "GardenOfRealms.Abilities.TowerCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmTowerCards::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("ARC"), TEXT("TAI")})
	{
		FResearchMatch M(Data, Code);
		const auto& Skill = Data->GetCatalog().GetAbilities().FindChecked(M.Type(TEXT("_A16")));
		auto Check = [&](bool bFirst, bool bSecond)
		{
			const auto Card = FRealmAbilityCard::Describe(Skill, *M.Lines, 0, 0, 0);
			if (M.Code == TEXT("ARC"))
			{
				TestTrue(TEXT("Tower accrual tracks research"), Card.Detail.Contains(bFirst ? TEXT("每 2.5 秒") : TEXT("每 3 秒"))
					&& Card.Detail.Contains(TEXT("30 点")) && Card.Direct.IsNone());
			}
			else
			{
				TestTrue(TEXT("Retreat and formation upgrades are independent"),
					Card.Detail.Contains(bFirst ? TEXT("闭关 17 秒") : TEXT("闭关 20 秒"))
					&& Card.Detail.Contains(bSecond ? TEXT("12 米") : TEXT("10 米"))
					&& Card.Detail.Contains(TEXT("3 人")) && Card.Detail.Contains(TEXT("中断")));
			}
		};
		Check(false, false);
		for (const FName Id : {M.Type(TEXT("_T10")), FName("Age2"), M.Type(TEXT("_T11"))})
		{
			if (!TestTrue(*Id.ToString(), M.Queue(Id) != 0))
			{
				return false;
			}
			M.Work(M.Lines->GetJobs(M.Lab)[0].Duration);
			Check(true, Id == M.Type(TEXT("_T11")));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCampCards, "GardenOfRealms.Abilities.CampCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCampCards::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("EMR"));
	const auto& Skills = Data->GetCatalog().GetAbilities();
	auto Check = [&](int32 Radius, int32 Duration)
	{
		const auto Spring = FRealmAbilityCard::Describe(Skills.FindChecked(TEXT("EMR_A16")), *M.Lines, 0, 0, 0);
		const auto Camp = FRealmAbilityCard::Describe(Skills.FindChecked(TEXT("EMR_A09")), *M.Lines, 0, 0, 0);
		TestTrue(TEXT("Spring shows researched healing range and stacking rule"),
			Spring.Detail.Contains(FString::Printf(TEXT("半径 %d 米"), Radius)) && Spring.Detail.Contains(TEXT("重叠")));
		TestTrue(TEXT("Mobile workshop shows current packing interval"),
			Camp.Detail.Contains(FString::Printf(TEXT("装卸各 %d 秒"), Duration)) && Camp.Detail.Contains(TEXT("停产"))
			&& Camp.Detail.Contains(TEXT("减速 20%")) && Camp.Action.Contains(TEXT("9 米")));
	};
	Check(10, 6);
	for (const FName Id : {FName("EMR_T10"), FName("Age2"), FName("EMR_T11")})
	{
		if (!TestTrue(*Id.ToString(), M.Queue(Id) != 0))
		{
			return false;
		}
		const int32 Steps = M.Lines->GetJobs(M.Lab)[0].Duration;
		M.Work(Steps - 1);
		Check(Id == TEXT("EMR_T10") ? 10 : 12, 6);
		M.Work(1);
		Check(12, Id == TEXT("EMR_T11") ? 4 : 6);
	}
	const auto EnemySpring = FRealmAbilityCard::Describe(Skills.FindChecked(TEXT("EMR_A16")), *M.Lines, 1, 0, 0);
	const auto EnemyCamp = FRealmAbilityCard::Describe(Skills.FindChecked(TEXT("EMR_A09")), *M.Lines, 1, 0, 0);
	TestTrue(TEXT("Research belongs to the active seat"), EnemySpring.Detail.Contains(TEXT("半径 10 米"))
		&& EnemyCamp.Detail.Contains(TEXT("装卸各 6 秒")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSoulCards, "GardenOfRealms.Abilities.SoulCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmSoulCards::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"));
	auto CheckCards = [&](bool bStudied)
	{
		const auto& Skills = Data->GetCatalog().GetAbilities();
		const auto Tower = FRealmAbilityCard::Describe(Skills.FindChecked(TEXT("NGT_A16")), *M.Lines, 0, 40, 0);
		const auto Palace = FRealmAbilityCard::Describe(Skills.FindChecked(TEXT("NGT_A17")), *M.Lines, 0, 3600, 0);
		const TCHAR* Price = bStudied ? TEXT("原价 55%") : TEXT("原价 60%");
		TestTrue(TEXT("Both soul cards reflect current cost"), Tower.Detail.Contains(Price) && Palace.Detail.Contains(Price));
		TestTrue(TEXT("Collection radius and reform time"), !Tower.bWaiting && Tower.Detail.Contains(bStudied ? TEXT("18 米") : TEXT("15 米"))
			&& Tower.Detail.Contains(TEXT("工时 75%")));
		TestTrue(TEXT("Palace describes admission and reservation"), Palace.bWaiting && Palace.Detail.Contains(TEXT("充能 180 秒"))
			&& Palace.Detail.Contains(TEXT("至多 5 盏")) && Palace.Detail.Contains(TEXT("重塑时间减半"))
			&& Palace.Detail.Contains(TEXT("人口")) && Palace.Detail.Contains(TEXT("队列")));
	};
	CheckCards(false);
	for (const FName Id : {FName("NGT_T10"), FName("Age2"), FName("NGT_T11"), FName("Age3"), FName("NGT_T12")})
	{
		if (!TestTrue(*Id.ToString(), M.Queue(Id) != 0))
		{
			return false;
		}
		M.Work(M.Lines->GetJobs(M.Lab)[0].Duration);
	}
	TestTrue(TEXT("Transfer and cost studies complete"), M.Lines->HasTechnology(0, TEXT("NGT_T11"))
		&& M.Lines->HasTechnology(0, TEXT("NGT_T12")));
	CheckCards(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmUnitCards, "GardenOfRealms.Abilities.UnitCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmUnitCards::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Code;
		const TCHAR* Skill;
		const TCHAR* Study;
		const TCHAR* Base;
		const TCHAR* Improved;
	};
	const FCase Cases[] = {
		{TEXT("ARC"), TEXT("_A03"), TEXT("_T04"), TEXT("8 米"), TEXT("10 米")},
		{TEXT("ARC"), TEXT("_A05"), TEXT("_T11"), TEXT("3 个不同目标"), TEXT("4 个不同目标")},
		{TEXT("ARC"), TEXT("_A06"), TEXT("_T05"), TEXT("5 秒内"), TEXT("7 秒内")},
		{TEXT("ARC"), TEXT("_A13"), TEXT("_T06"), TEXT("6 米"), TEXT("8 米")},
		{TEXT("TAI"), TEXT("_A03"), TEXT("_T04"), TEXT("3 名敌人"), TEXT("4 名敌人")},
		{TEXT("TAI"), TEXT("_A04"), TEXT("_T05"), TEXT("持续 5 秒"), TEXT("持续 7 秒")},
		{TEXT("EMR"), TEXT("_A04"), TEXT("_T07"), TEXT("35%"), TEXT("45%")},
		{TEXT("EMR"), TEXT("_A14"), TEXT("_T06"), TEXT("6 米"), TEXT("8 米")},
		{TEXT("NGT"), TEXT("_A06"), TEXT("_T05"), TEXT("160 点护盾"), TEXT("225 点护盾")}
	};
	for (const FCase& Entry : Cases)
	{
		FResearchMatch M(Data, Entry.Code);
		const auto& Skill = Data->GetCatalog().GetAbilities().FindChecked(M.Type(Entry.Skill));
		auto Detail = [&](uint8 Seat)
		{
			return FRealmAbilityCard::Describe(Skill, *M.Lines, Seat, 0, 30).Detail;
		};
		const FString Label = Skill.Id.ToString();
		const FString Before = Detail(0);
		TestTrue(Label + TEXT(" baseline effect"), Before.Contains(Entry.Base) && !Before.Contains(Entry.Improved));
		const FName Study = M.Type(Entry.Study);
		TArray<FName> Jobs;
		if (Study == TEXT("ARC_T11"))
		{
			Jobs = {M.Type(TEXT("_T10")), TEXT("Age2")};
		}
		else if (Study == M.Type(TEXT("_T05")) || Study == M.Type(TEXT("_T06")))
		{
			Jobs = {M.Type(TEXT("_T04")), TEXT("Age2")};
			if (Study == M.Type(TEXT("_T06")))
			{
				Jobs.Append({M.Type(TEXT("_T05")), TEXT("Age3")});
			}
		}
		Jobs.Add(Study);
		for (FName Job : Jobs)
		{
			if (!TestTrue(Job.ToString(), M.Queue(Job) != 0))
			{
				return false;
			}
			M.Work(M.Lines->GetJobs(M.Lab)[0].Duration);
		}
		const FString After = Detail(0);
		TestTrue(Label + TEXT(" upgraded effect"), After.Contains(Entry.Improved) && !After.Contains(Entry.Base));
		TestEqual(Label + TEXT(" other seat still uses base values"), Detail(1), Before);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmAbilityOrders, "GardenOfRealms.Abilities.OrderCoverage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmAbilityOrders::RunTest(const FString& Parameters)
{
	using R = ERealmOrderResult;
	TArray<FString> Errors;
	const auto* Asset = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Asset))
	{
		return false;
	}
	const auto& Catalog = Asset->GetCatalog();
	const TSet<FName> Automatic = {
		TEXT("FED_A01"), TEXT("ARC_A01"), TEXT("TAI_A01"), TEXT("EMR_A01"), TEXT("NGT_A01"),
		TEXT("FED_A05"), TEXT("FED_A06"), TEXT("ARC_A10"), TEXT("ARC_A16"), TEXT("EMR_A05"),
		TEXT("EMR_A08"), TEXT("EMR_A12"), TEXT("EMR_A16"), TEXT("NGT_A03"), TEXT("NGT_A08")
	};
	TSet<FName> Checked;
	TSet<FName> Owners;
	int32 Manual = 0;
	for (const TCHAR* Path : {
		TEXT("/Game/Civilizations/Federation/DA_FED.DA_FED"),
		TEXT("/Game/Civilizations/Arcane/DA_ARC.DA_ARC"),
		TEXT("/Game/Civilizations/Taixu/DA_TAI.DA_TAI"),
		TEXT("/Game/Civilizations/Emerald/DA_EMR.DA_EMR"),
		TEXT("/Game/Civilizations/EternalNight/DA_NGT.DA_NGT")})
	{
		const auto* Profile = LoadObject<URealmFactionProfile>(nullptr, Path);
		if (!TestNotNull(Path, Profile))
		{
			continue;
		}
		const FString Code = Profile->CivilizationId.ToString();
		FResearchMatch M(Asset, *Code);
		uint32 Sequence = 0;
		int32 Registered = 0;
		for (const auto& Pair : Catalog.GetAbilities())
		{
			const FName Skill = Pair.Key;
			const FString Label = Skill.ToString();
			if (!Label.StartsWith(Code + TEXT("_")))
			{
				continue;
			}
			const FName Owner = Pair.Value.OwnerId;
			const bool bAutomatic = Automatic.Contains(Skill);
			TestFalse(Label + TEXT(" one card per owner"), Owners.Contains(Owner));
			Owners.Add(Owner);
			const auto Card = FRealmAbilityCard::Describe(Pair.Value, *M.Lines, 0, 0, 0);
			TestTrue(Label + TEXT(" named ability and effect"), Card.Title.Contains(Pair.Value.NameZh) && !Card.Detail.IsEmpty());
			if (!bAutomatic && Catalog.FindUnit(Owner) && Skill != TEXT("EMR_A09"))
			{
				TestTrue(Label + TEXT(" shows unit effect below cost and cooldown"), Card.Detail.Contains(TEXT("\n")));
			}
			TestTrue(Label + TEXT(" actual command type"), bAutomatic
				? Card.Title.Contains(TEXT("自动")) && Card.Action.IsEmpty() && Card.Direct.IsNone()
				: Card.Title.Contains(TEXT("主动")) && !Card.Action.IsEmpty() && Card.Detail.Contains(TEXT("秒")));
			if (Skill == TEXT("FED_A11") || Skill == TEXT("TAI_A08"))
			{
				TestTrue(Label + TEXT(" distinguishes immediate fire from follow-up hits"),
					Card.Detail.Contains(TEXT("无预警")) && Card.Detail.Contains(TEXT("每隔 0.5 秒")));
				TestTrue(Label + TEXT(" distinguishes advancing from repeated strikes"),
					Card.Detail.Contains(Skill == TEXT("FED_A11") ? TEXT("沿直线") : TEXT("同一落区")));
			}
			if (!bAutomatic)
			{
				// Base prices and interrupt windows are design expectations independent of the widget.
				static const TMap<FName, FString> Prices = {
					{TEXT("ARC_A03"), TEXT("4 元素")}, {TEXT("ARC_A04"), TEXT("5 元素")}, {TEXT("ARC_A05"), TEXT("6 元素")},
					{TEXT("FED_A09"), TEXT("每秒 2 庭晶")}, {TEXT("FED_A16"), TEXT("供电免费，维修每秒至多 2 庭晶")},
					{TEXT("TAI_A16"), TEXT("切阵免费，闭关完成消耗 100 修为")},
					{TEXT("NGT_A16"), TEXT("原价 60% 庭晶")}, {TEXT("NGT_A17"), TEXT("原价 60% 庭晶")}
				};
				static const TMap<FName, FString> Windows = {
					{TEXT("FED_A04"), TEXT("引导 2 秒可打断")}, {TEXT("FED_A08"), TEXT("展开 3 秒")},
					{TEXT("TAI_A16"), TEXT("闭关 20 秒可中断")}, {TEXT("EMR_A09"), TEXT("装卸各 6 秒")}
				};
				const auto* Price = Prices.Find(Skill);
				const auto* Window = Windows.Find(Skill);
				const bool bWarning = Skill == TEXT("FED_A17") || Skill == TEXT("ARC_A17") || Skill == TEXT("TAI_A17");
				const TCHAR* Clock = Skill == TEXT("NGT_A16") ? TEXT("收灯") : Skill == TEXT("FED_A18") ? TEXT("停产")
					: Pair.Value.Kind == TEXT("终极能力") ? TEXT("充能") : TEXT("冷却");
				const FString Timer = FString::Printf(TEXT("%s %.0f 秒"), Clock, double(Pair.Value.CooldownS));
				const TCHAR* Response = Window ? **Window : bWarning ? TEXT("敌方预警 8 秒") : TEXT("无预警");
				TestTrue(Label + TEXT(" base price"), Card.Detail.StartsWith(Price ? **Price : TEXT("无消耗")));
				TestTrue(Label + TEXT(" base timer"), Card.Detail.Contains(Timer));
				TestTrue(Label + TEXT(" response window"), Card.Detail.Contains(Response));
				if (Skill == TEXT("TAI_A16"))
				{
					TestTrue(TEXT("Retreat cancellation retains progress"), Card.Detail.Contains(TEXT("中断闭关保留修为")));
				}
				TestTrue(Label + TEXT(" action shown in title"), !Card.Action.IsEmpty() && Card.Title.Contains(Card.Action));
				static const TMap<FName, FString> Targets = {
					{TEXT("FED_A04"), TEXT("敌军")}, {TEXT("FED_A09"), TEXT("己方机械或建筑")},
					{TEXT("FED_A11"), TEXT("指定方向")}, {TEXT("FED_A16"), TEXT("供电")}, {TEXT("FED_A17"), TEXT("可见地面")},
					{TEXT("FED_A18"), TEXT("本厂产线")}, {TEXT("ARC_A03"), TEXT("可见地面")}, {TEXT("ARC_A04"), TEXT("可见地面")},
					{TEXT("ARC_A05"), TEXT("敌军")}, {TEXT("ARC_A07"), TEXT("同层落点")}, {TEXT("ARC_A08"), TEXT("可见地面")},
					{TEXT("ARC_A09"), TEXT("己方受伤单位")}, {TEXT("ARC_A11"), TEXT("指定方向")}, {TEXT("ARC_A12"), TEXT("同层落点")},
					{TEXT("ARC_A13"), TEXT("可见地面")}, {TEXT("ARC_A17"), TEXT("可见地面")},
					{TEXT("TAI_A03"), TEXT("指定方向")}, {TEXT("TAI_A04"), TEXT("敌方重甲")}, {TEXT("TAI_A05"), TEXT("敌方空军")},
					{TEXT("TAI_A07"), TEXT("同层落点")}, {TEXT("TAI_A08"), TEXT("指定落区")}, {TEXT("TAI_A09"), TEXT("己方受伤单位")},
					{TEXT("TAI_A11"), TEXT("指定方向")}, {TEXT("TAI_A13"), TEXT("剑阵内")}, {TEXT("TAI_A15"), TEXT("指定方向")},
					{TEXT("TAI_A16"), TEXT("阵眼")}, {TEXT("TAI_A17"), TEXT("可见地面")}, {TEXT("EMR_A03"), TEXT("敌军")},
					{TEXT("EMR_A09"), TEXT("工坊装载")}, {TEXT("EMR_A17"), TEXT("可见地面")},
					{TEXT("NGT_A04"), TEXT("敌方重甲")}, {TEXT("NGT_A05"), TEXT("敌方空军")}, {TEXT("NGT_A07"), TEXT("同层落点")},
					{TEXT("NGT_A09"), TEXT("己方魂灯")}, {TEXT("NGT_A11"), TEXT("可见地面")}, {TEXT("NGT_A15"), TEXT("指定方向")},
					{TEXT("NGT_A16"), TEXT("入库魂灯")}, {TEXT("NGT_A17"), TEXT("生产栏")}
				};
				const auto* Target = Targets.Find(Skill);
				TestTrue(Label + TEXT(" shows intended target"), Target ? Card.Action.Contains(*Target)
					: Card.Action.Contains(TEXT("自身")) && Card.Direct == Skill);
				TestEqual(Label + TEXT(" public warning seconds"), double(Pair.Value.TelegraphS), bWarning ? 8. : 0.);
			}
			if (Skill == TEXT("ARC_A05"))
			{
				TestTrue(TEXT("Bolt needs elements and target"), Card.bWaiting && Card.Detail.Contains(TEXT("6 元素"))
					&& Card.Action.Contains(TEXT("敌军")) && Card.Direct.IsNone());
			}
			if (Skill == TEXT("ARC_A02"))
			{
				const auto Busy = FRealmAbilityCard::Describe(Pair.Value, *M.Lines, 0, 31, 0);
				TestTrue(TEXT("Scout button cooldown"), Card.Direct == Skill && !Card.bWaiting && Busy.bWaiting
					&& Busy.Title.Contains(TEXT("1.6 秒")));
			}
			TestTrue(Label + TEXT(" profile membership"), Profile->Orders.Contains(Skill) == !bAutomatic);
			if (!bAutomatic)
			{
				++Registered;
			}
			uint32 Source = 0;
			for (uint32 Candidate : M.Registry->OwnedIds(0))
			{
				if (M.Registry->Find(Candidate)->GetDefinitionId() == Owner)
				{
					Source = Candidate;
					break;
				}
			}
			if (!Source)
			{
				const FVector Point(0,-6000 - Checked.Num() * 100,0);
				if (const auto* Spec = Catalog.FindUnit(Owner))
				{
					TestTrue(Label + TEXT(" owner binds skill"), Spec->AbilityId == Skill);
					auto* Unit = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
					Source = Unit->Initialize(0, Owner);
					Unit->SetMaxHealth(1000);
				}
				else
				{
					if (!TestTrue(Label + TEXT(" building owner"), Catalog.GetBuildings().Contains(Owner)))
					{
						continue;
					}
					auto* Site = M.World->SpawnActor<ARealmBuilding>(Point, FRotator::ZeroRotator);
					Source = Site->Initialize(0, Owner);
					Site->SetMaxHealth(1000);
					M.World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
				}
			}
			M.World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.DefinitionId = Skill;
			Order.UnitIds = {Source};
			Order.Sequence = ++Sequence;
			TestTrue(Label + TEXT(" wrong seat"), M.Router->Submit(1, Order) == R::InvalidSource);
			TestTrue(Label + TEXT(" rejected sequence consumed"), M.Router->Submit(1, Order) == R::Replay);
			Order.bAppend = true;
			TestTrue(Label + TEXT(" no append"), M.Router->Submit(0, Order) == R::InvalidKind);
			Order.bAppend = false;
			TestTrue(Label + TEXT(" changed replay"), M.Router->Submit(0, Order) == R::Replay);
			Order.Sequence = ++Sequence;
			Order.UnitIds = {M.Harvest->GetCore(0)};
			TestTrue(Label + TEXT(" core cannot cast"), M.Router->Submit(0, Order) != R::Accepted);
			Order.Sequence = ++Sequence;
			Order.UnitIds = {Source};
			if (bAutomatic)
			{
				TestTrue(Label + TEXT(" automatic only"), M.Router->Submit(0, Order) != R::Accepted);
			}
			else
			{
				++Manual;
				Order.JobId = 1;
				TestTrue(Label + TEXT(" no production job"), M.Router->Submit(0, Order) == R::InvalidKind);
			}
			if (Skill == TEXT("FED_A16") || Skill == TEXT("FED_A18"))
			{
				const bool bGrid = Skill == TEXT("FED_A16");
				Order.JobId = 0;
				Order.TargetEntityId = bGrid ? M.Harvest->GetStation(0) : 0;
				Order.Destination = FVector(100,0,0);
				Order.Sequence = ++Sequence;
				TestTrue(Label + TEXT(" reject stray coordinates"), M.Router->Submit(0, Order) == R::InvalidDestination);
				Order.Destination = FVector::ZeroVector;
				Order.RoadLayer = 1;
				Order.Sequence = ++Sequence;
				TestTrue(Label + TEXT(" reject stray layer"), M.Router->Submit(0, Order) == R::InvalidDestination);
				TestTrue(Label + TEXT(" no work started"), bGrid ? !M.Civ->Power.Cooldown(Source) : !M.Civ->Power.Switching(Source));
				Order.RoadLayer = 0;
				Order.Sequence = ++Sequence;
				TestTrue(Label + TEXT(" valid facility order"), M.Router->Submit(0, Order) == R::Accepted);
				TestTrue(Label + TEXT(" accepted replay"), M.Router->Submit(0, Order) == R::Replay);
				TestTrue(Label + TEXT(" applied once"), bGrid ? M.Civ->Power.Links().FindRef(Source) == Order.TargetEntityId
					: M.Civ->Power.Switching(Source) == 100);
				const auto OwnView = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
				const auto* OwnSite = OwnView.Entities.FindByPredicate([Source](const auto& Row) { return Row.Id == Source; });
				TestTrue(Label + TEXT(" owner sees full facility timer"), OwnSite && OwnSite->AbilityCooldown == 100);
				const FVector NearSite = M.Registry->Find(Source)->GetActorLocation() + FVector(450,0,0);
				auto* Scout = M.World->SpawnActor<ARealmUnit>(NearSite, FRotator::ZeroRotator);
				Scout->Initialize(1, TEXT("ARC_U02"));
				Scout->SetMaxHealth(1000);
				M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
				const auto OtherView = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
				const auto* OtherSite = OtherView.Entities.FindByPredicate([Source](const auto& Row) { return Row.Id == Source; });
				TestTrue(Label + TEXT(" visible facility state stays private"), OtherSite && !OtherSite->bRemembered
					&& !OtherSite->AbilityCooldown && !OtherSite->PowerTarget && !OtherSite->bPowered
					&& !OtherSite->bHeavyLine && !OtherSite->bPowerRepair);
				if (bGrid)
				{
					const auto* Powered = OwnView.Entities.FindByPredicate([&](const auto& Row) { return Row.Id == Order.TargetEntityId; });
					TestTrue(TEXT("Owner sees connected target"), OwnSite && OwnSite->PowerTarget == Order.TargetEntityId
						&& !OwnSite->bPowerRepair && Powered && Powered->bPowered);
				}
			}
			TestFalse(Label + TEXT(" duplicate faction binding"), Checked.Contains(Skill));
			Checked.Add(Skill);
			AddInfo(FString::Printf(TEXT("AbilityOrder: %s"), *Label));
		}
		TestEqual(Code + TEXT(" no extra or duplicate order ids"), Profile->Orders.Num(), Registered);
	}
	TestEqual(TEXT("All catalog rows checked"), Checked.Num(), Catalog.GetAbilities().Num());
	TestEqual(TEXT("Ability count"), Checked.Num(), 86);
	TestEqual(TEXT("Command count"), Manual, 71);
	TestNotNull(TEXT("Ability bar widget"), LoadClass<URealmAbilityBar>(nullptr, TEXT("/Game/UI/WBP_AbilityBar.WBP_AbilityBar_C")));
	return true;
}

#endif
