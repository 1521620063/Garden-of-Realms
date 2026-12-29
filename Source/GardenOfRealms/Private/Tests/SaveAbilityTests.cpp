#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/RealmResearchMatch.h"
#include "Core/RealmMatchTravel.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "SaveGame/RealmSaveGame.h"

namespace
{
bool ReloadEffects(FResearchMatch& Live, FResearchMatch& Other, const FRealmMatchConfig& Config)
{
	const FString Slot = TEXT("RealmOffline_") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot, 0); };
	FRealmOfflineSnapshot Save, Read;
	Save.Match = Config;
	Save.Step = Live.State->Step();
	FText Error;
	auto& Source = Live.Civ->Abilities;
	auto& Target = Other.Civ->Abilities;
	TArray<uint8> Combat, Vision, Again;
	if (!Source.CaptureAbilities(Config, Save.Simulation) || !Live.Combat->CaptureCombat(Combat)
		|| !Live.World->GetSubsystem<URealmFogOfWarSubsystem>()->CaptureVision(Vision)
		|| !FRealmSaveGame::Write(Slot, Save, Error) || !FRealmSaveGame::Read(Slot, Read, Error)
		|| !Other.Combat->RestoreCombat(Read.Step, Combat) || !Target.RestoreAbilities(Read.Match, Read.Step, Read.Simulation)
		|| !Other.World->GetSubsystem<URealmFogOfWarSubsystem>()->RestoreVision(Vision))
	{
		return false;
	}
	auto Wrong = Read.Match;
	Swap(Wrong.Seats[0].CivilizationId, Wrong.Seats[1].CivilizationId);
	auto Short = Read.Simulation;
	Short.Pop();
	auto Extra = Read.Simulation;
	Extra.Add(0);
	return Target.RestoreAbilities(Read.Match, Read.Step, Read.Simulation)
		&& !Target.RestoreAbilities(Wrong, Read.Step, Read.Simulation)
		&& !Target.RestoreAbilities(Read.Match, Read.Step + 1, Read.Simulation)
		&& !Target.RestoreAbilities(Read.Match, Read.Step, Short)
		&& !Target.RestoreAbilities(Read.Match, Read.Step, Extra)
		&& Target.CaptureAbilities(Config, Again) && Again == Save.Simulation;
}

ARealmUnit* EffectUnit(FResearchMatch& Match, uint8 Seat, FName Type, FVector Point)
{
	auto* Unit = Match.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
	Unit->Initialize(Seat, Type);
	Unit->SetMaxHealth(3000);
	return Unit;
}

bool ActivateEffect(FResearchMatch& Match, const ARealmUnit* Unit, FName Skill, FVector Aim = FVector::ZeroVector)
{
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Ability;
	Order.UnitIds = {Unit->GetEntityId()};
	Order.DefinitionId = Skill;
	Order.Destination = Aim;
	return Match.Civ->Abilities.TryActivate(Skill, Order) == ERealmOrderResult::Accepted;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveAreaAbilities, "GardenOfRealms.Save.AreaAbilities",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveAreaAbilities::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Live(Data, TEXT("FED"), NAME_None, TEXT("NGT"));
	FResearchMatch Other(Data, TEXT("FED"), NAME_None, TEXT("NGT"));
	auto Config = URealmMatchTravel::Duel(false, 0, 61);
	Config.Seats[1].CivilizationId = TEXT("NGT");
	const FVector Origin(0,-8000,0);
	const FVector Aim = Origin + FVector(600,0,0);
	uint32 Scanner = 0, Agent = 0, Jammer = 0, Victim = 0, Site = 0;
	for (auto* M : {&Live, &Other})
	{
		auto* Scout = EffectUnit(*M, 0, TEXT("FED_U02"), Origin);
		auto* Spy = EffectUnit(*M, 1, TEXT("NGT_U12"), Aim);
		auto* Plane = EffectUnit(*M, 0, TEXT("FED_U11"), Origin + FVector(0,0,1200));
		auto* Pulse = EffectUnit(*M, 0, TEXT("FED_U13"), Origin);
		auto* Beast = EffectUnit(*M, 1, TEXT("NGT_U11"), Aim + FVector(0,0,1200));
		auto* Worker = EffectUnit(*M, 1, TEXT("NGT_U01"), Aim);
		Scanner = Scout->GetEntityId();
		Agent = Spy->GetEntityId();
		Jammer = Pulse->GetEntityId();
		Victim = Worker->GetEntityId();
		Site = M->Harvest->GetStation(0);
		M->World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		if (M == &Live)
		{
			if (!TestTrue(TEXT("Overlapping scan, cloak, EMP, bombing and nightfall"),
				ActivateEffect(*M, Scout, TEXT("FED_A02")) && ActivateEffect(*M, Spy, TEXT("NGT_A12"))
				&& ActivateEffect(*M, Pulse, TEXT("FED_A13")) && ActivateEffect(*M, Plane, TEXT("FED_A11"), Aim)
				&& ActivateEffect(*M, Beast, TEXT("NGT_A11"), Aim)))
			{
				return false;
			}
			M->Civ->Abilities.Corrode(Site, 1);
		}
		M->Civ->Abilities.Remove(Jammer);
		Pulse->Destroy();
		for (auto* Unit : {Scout, Spy, Plane, Beast})
		{
			Unit->SetActorLocation(FVector(Unit->GetOwnerSeat() ? 13500 : -13500, -8000, 0));
		}
	}
	auto* Station = CastChecked<ARealmBuilding>(Other.Registry->Find(Site));
	auto* Target = CastChecked<ARealmUnit>(Other.Registry->Find(Victim));
	const int32 Full = Station->GetHealth();
	for (int32 Step = 1; Step <= 181; ++Step)
	{
		Live.Combat->ResolveStep(Step);
		if (Step == 10)
		{
			Live.Civ->Abilities.Corrode(Site, 1);
			if (!TestTrue(TEXT("Restore locked path and marked units after caster death"), ReloadEffects(Live, Other, Config)))
			{
				return false;
			}
		}
		else if (Step < 10)
		{
			continue;
		}
		else
		{
			Other.Combat->ResolveStep(Step);
		}
		auto& Loaded = Other.Civ->Abilities;
		TArray<uint8> A, B;
		if (!TestTrue(TEXT("Identical effects, locked hits, refreshed corrosion and original expiry"),
			Live.Civ->Abilities.CaptureAbilities(Config, A) && Loaded.CaptureAbilities(Config, B) && A == B
			&& Loaded.ReconSteps(Agent) == FMath::Max(0, 180 - Step) && Loaded.ReconCooldown(Agent) == 700 - Step
			&& Loaded.DetectionRadius(Scanner) == (Step < 120 ? 1400 : 0)
			&& Loaded.InNightfall(0, Aim, 0) == (Step < 120) && !Loaded.InNightfall(1, Aim, 0)
			&& Loaded.FieldSteps(Jammer) == FMath::Max(0, 120 - Step)
			&& bool(Loaded.FieldEffects(*Target) & FRealmAbilityResolver::Jam) == (Step < 120)
			&& Target->GetHealth() == (Step < 11 ? 3000 : 2940)
			&& Station->GetHealth() == Full - 22 * FMath::Min(6, Step / 20)
			&& Loaded.CorrosionSteps(Site) == FMath::Max(0, 130 - Step)))
		{
			AddError(FString::Printf(TEXT("Area mismatch at step %d"), Step));
			return false;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSaveUltimate, "GardenOfRealms.Save.Ultimate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSaveUltimate::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	for (const TCHAR* Code : {TEXT("ARC"), TEXT("EMR")})
	{
		FResearchMatch Live(Data, Code, NAME_None, TEXT("FED"));
		FResearchMatch Other(Data, Code, NAME_None, TEXT("FED"));
		auto Config = URealmMatchTravel::Skirmish(TEXT("BAY"), 2, FName(Code), 0, 79);
		Config.Seats[1].CivilizationId = TEXT("FED");
		const bool bHeal = Live.Code == TEXT("EMR");
		const FVector Center(bHeal ? 0 : 14000,0,0);
		uint32 Building = 0, Patient = 0;
		for (auto* M : {&Live, &Other})
		{
			for (FName Study : {M->Type(TEXT("_T10")), FName(TEXT("Age2")), M->Type(TEXT("_T11")),
				FName(TEXT("Age3")), M->Type(TEXT("_T12"))})
			{
				if (!TestTrue(TEXT("Queue research"), M->Queue(Study) != 0))
				{
					return false;
				}
				M->Work(1800);
			}
			Building = M->Building(TEXT("_B12"), FVector(-5000,0,0));
			auto* Relay = CastChecked<ARealmBuilding>(M->Registry->Find(Building));
			Relay->SetMaxHealth(2000);
			M->Civ->Abilities.Register(Relay, false);
			auto* Unit = EffectUnit(*M, 0, M->Type(TEXT("_U01")), Center);
			Unit->ApplyDamagePoints(1200);
			Patient = Unit->GetEntityId();
			M->World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
		}
		for (int32 I = 1; I <= 3600; ++I)
		{
			Live.Combat->ResolveStep(I);
		}
		FRealmOrder Order;
		Order.DefinitionId = Live.Type(TEXT("_A17"));
		Order.Destination = Center;
		auto* Tower = CastChecked<ARealmBuilding>(Live.Registry->Find(Building));
		if (!TestTrue(TEXT("Launch upgraded ultimate"), Live.Civ->Abilities.Launch(Order, *Tower) == ERealmOrderResult::Accepted))
		{
			return false;
		}
		auto* Core = CastChecked<ARealmBuilding>(Other.Registry->Find(Other.Harvest->GetCore(1)));
		auto* Unit = CastChecked<ARealmUnit>(Other.Registry->Find(Patient));
		for (int32 Tick = 1; Tick <= 301; ++Tick)
		{
			Live.Combat->ResolveStep(3600 + Tick);
			if (Tick == 19 || Tick == 239)
			{
				if (Tick == 239)
				{
					Other.Combat->ResolveStep(3600 + Tick);
				}
				if (!TestTrue(TEXT("Restore warning, charge, protection and spent damage"), ReloadEffects(Live, Other, Config)))
				{
					return false;
				}
			}
			else if (Tick < 19)
			{
				continue;
			}
			else
			{
				Other.Combat->ResolveStep(3600 + Tick);
			}
			auto& Effects = Other.Civ->Abilities;
			TArray<FRealmAreaCue> Cues;
			Effects.AppendCues(1, Cues);
			const int32 Hits = FMath::Clamp(Tick / 20 - 7, 0, 6);
			const int32 Remaining = Hits ? 160 + Hits * 20 - Tick : 160 - Tick;
			if (!TestTrue(TEXT("Last protected step, private heal and shared damage cap"),
				Effects.Remaining(Building) == 3600 - Tick
				&& (bHeal || Tick >= 260 ? Cues.IsEmpty() : Cues.Num() == 1 && Cues[0].Steps == Remaining)
				&& Effects.Protected(Patient) == (bHeal && Tick <= 300)
				&& Unit->GetHealth() == 1800 + (bHeal ? 60 * FMath::Min(Tick / 20, 15) : 0)
				&& Core->GetHealth() == 6500 - (bHeal ? 0 : FMath::Min(1625, Hits * 320))))
			{
				AddError(FString::Printf(TEXT("%s ultimate mismatch at %d"), Code, Tick));
				return false;
			}
		}
	}
	return true;
}

#endif
