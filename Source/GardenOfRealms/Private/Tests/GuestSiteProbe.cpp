#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Combat/RealmAbilityResolver.h"
#include "Core/RealmGameState.h"
#include "Commands/RealmPlayerController.h"
#include "Commands/RealmOrderRouter.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Core/RealmGameMode.h"
#include "Economy/RealmEconomyComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Core/RealmBlockout.h"
#include "Tests/SpiritCircleScenario.h"
#include "Tests/SpiritForgeScenario.h"
#include "Tests/TaixuProductionScenario.h"
#include "Core/RealmCatalogAsset.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Units/RealmUnit.h"

namespace
{
TAutoConsoleVariable<int32> GuestSiteX(TEXT("Realm.GuestSiteX"), -1, TEXT("PIE build point X in cm"));
TAutoConsoleVariable<int32> GuestSiteY(TEXT("Realm.GuestSiteY"), -1, TEXT("PIE build point Y in cm"));

void TribulationAltarProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || !FParse::Param(FCommandLine::Get(),TEXT("RealmTribulationAltarPIE")))
	{
		return;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		uint32 Altar = 0;
		uint32 Guard = 0;
		if (TaixuProductionScenario::Stage(World,1,Altar,Guard,true,true))
		{
			Registry->Find(Altar)->Tags.Add(TEXT("AltarSiteProbe"));
			Registry->Find(Guard)->Tags.Add(TEXT("AltarBlockerProbe"));
		}
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	if (!Lines)
	{
		return;
	}
	for (uint32 Id : Registry->OwnedIds(1))
	{
		auto* Entity = Registry->Find(Id);
		if (Entity && Entity->ActorHasTag(TEXT("AltarBlockerProbe")) && Args[0] == TEXT("Clear"))
		{
			Entity->SetActorLocation(TaixuProductionScenario::Center + FVector(0.,1810.,1200.));
			return;
		}
		if (!Entity || !Entity->ActorHasTag(TEXT("AltarSiteProbe")))
		{
			continue;
		}
		if (Args[0] == TEXT("Queue") || Args[0] == TEXT("Ground"))
		{
			TaixuProductionScenario::PrepareRecruit(Lines, 1, Id, Args[0] == TEXT("Queue") ? TEXT("TAI_U15") : TEXT("TAI_U13"));
		}
		else if (Args[0] == TEXT("Pause") || Args[0] == TEXT("Resume"))
		{
			Lines->SetPaused(1,Id,Args[0] == TEXT("Pause"));
		}
		else if (Args[0] == TEXT("Destroy"))
		{
			auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
			Combat->ScheduleImpact(0,Id,3000,World->GetGameState<ARealmGameState>()->Step()+1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs TribulationAltarCommand(TEXT("Realm.TribulationAltarProbe"),TEXT("PIE test of hidden altar production"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TribulationAltarProbe));

void SwordPeakProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || !FParse::Param(FCommandLine::Get(),TEXT("RealmSwordPeakPIE")))
	{
		return;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		uint32 Peak = 0;
		uint32 Guard = 0;
		if (TaixuProductionScenario::Stage(World,1,Peak,Guard,true))
		{
			Registry->Find(Peak)->Tags.Add(TEXT("PeakSiteProbe"));
			Registry->Find(Guard)->Tags.Add(TEXT("PeakBlockerProbe"));
		}
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	if (!Lines)
	{
		return;
	}
	for (uint32 Id : Registry->OwnedIds(1))
	{
		auto* Entity = Registry->Find(Id);
		if (Entity && Entity->ActorHasTag(TEXT("PeakBlockerProbe")) && Args[0] == TEXT("Clear"))
		{
			Entity->SetActorLocation(TaixuProductionScenario::Center + FVector(0.,1810.,1200.));
			return;
		}
		if (!Entity || !Entity->ActorHasTag(TEXT("PeakSiteProbe")))
		{
			continue;
		}
		if (Args[0] == TEXT("Queue"))
		{
			Lines->Queue(1,Id,TEXT("TAI_U10"));
		}
		else if (Args[0] == TEXT("Pause") || Args[0] == TEXT("Resume"))
		{
			Lines->SetPaused(1,Id,Args[0] == TEXT("Pause"));
		}
		else if (Args[0] == TEXT("Destroy"))
		{
			auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
			Combat->ScheduleImpact(0,Id,3000,World->GetGameState<ARealmGameState>()->Step()+1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs SwordPeakCommand(TEXT("Realm.SwordPeakProbe"),TEXT("PIE test of hidden peak production"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SwordPeakProbe));

void EagleNestProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || !FParse::Param(FCommandLine::Get(),TEXT("RealmEagleNestPIE")))
	{
		return;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		uint32 Nest = 0;
		uint32 Guard = 0;
		if (TaixuProductionScenario::StageSite(World,1,Nest,Guard,TEXT("EMR_B08"),true))
		{
			Registry->Find(Nest)->Tags.Add(TEXT("NestSiteProbe"));
			Registry->Find(Guard)->Tags.Add(TEXT("NestBlockerProbe"));
		}
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	if (!Lines)
	{
		return;
	}
	for (uint32 Id : Registry->OwnedIds(1))
	{
		auto* Entity = Registry->Find(Id);
		if (Entity && Entity->ActorHasTag(TEXT("NestBlockerProbe")) && Args[0] == TEXT("Clear"))
		{
			Entity->SetActorLocation(TaixuProductionScenario::Center + FVector(0.,1810.,1200.));
			return;
		}
		if (!Entity || !Entity->ActorHasTag(TEXT("NestSiteProbe")))
		{
			continue;
		}
		if (Args[0] == TEXT("Queue"))
		{
			Lines->Queue(1,Id,TEXT("EMR_U10"));
		}
		else if (Args[0] == TEXT("Pause") || Args[0] == TEXT("Resume"))
		{
			Lines->SetPaused(1,Id,Args[0] == TEXT("Pause"));
		}
		else if (Args[0] == TEXT("Destroy"))
		{
			auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
			Combat->ScheduleImpact(0,Id,3000,World->GetGameState<ARealmGameState>()->Step()+1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs EagleNestCommand(TEXT("Realm.EagleNestProbe"),TEXT("PIE test of hidden nest production"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EagleNestProbe));

void SpiritForgeProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || !FParse::Param(FCommandLine::Get(),TEXT("RealmSpiritForgePIE")))
	{
		return;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		uint32 Forge = 0;
		uint32 Guard = 0;
		if (SpiritForgeScenario::Stage(World,1,Forge,Guard))
		{
			Registry->Find(Forge)->Tags.Add(TEXT("ForgeSiteProbe"));
			Registry->Find(Guard)->Tags.Add(TEXT("ForgeBlockerProbe"));
		}
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	if (!Lines)
	{
		return;
	}
	for (uint32 Id : Registry->OwnedIds(1))
	{
		auto* Entity = Registry->Find(Id);
		if (Entity && Entity->ActorHasTag(TEXT("ForgeBlockerProbe")) && Args[0] == TEXT("Clear"))
		{
			Entity->SetActorLocation(SpiritForgeScenario::Center + FVector(0.,1520.,0.));
			return;
		}
		if (!Entity || !Entity->ActorHasTag(TEXT("ForgeSiteProbe")))
		{
			continue;
		}
		if (Args[0] == TEXT("Queue"))
		{
			Lines->Queue(1,Id,TEXT("TAI_U07"));
		}
		else if (Args[0] == TEXT("Pause") || Args[0] == TEXT("Resume"))
		{
			Lines->SetPaused(1,Id,Args[0] == TEXT("Pause"));
		}
		else if (Args[0] == TEXT("Destroy"))
		{
			auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
			Combat->ScheduleImpact(0,Id,3000,World->GetGameState<ARealmGameState>()->Step()+1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs SpiritForgeCommand(TEXT("Realm.SpiritForgeProbe"),TEXT("PIE test of hidden forge production"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SpiritForgeProbe));

TAutoConsoleVariable<int32> GroveRemaining(TEXT("Realm.GroveRemaining"), -2, TEXT("PIE observed steps remaining, -1 idle, -2 absent"));
TAutoConsoleVariable<int32> GrovePaused(TEXT("Realm.GrovePaused"), 0, TEXT("PIE observed grove queue pause"));

void ReadGroveQueue(const ARealmPlayerController* Player)
{
	int32 Remaining = -2;
	bool bPaused = false;
	if (Player)
	{
		for (const auto& Row : Player->BattleView().Entities)
		{
			if (Row.bRemembered || Row.Owner != 1 || Row.Definition != TEXT("EMR_B11")
				|| FVector::Dist2D(Row.Location, TaixuProductionScenario::Center) > 5.)
			{
				continue;
			}
			if (Row.Jobs.IsEmpty() && Row.Producing.IsNone() && !Row.Unpaid && !Row.bPaused)
			{
				Remaining = -1;
			}
			else if (Row.Jobs.Num() == 1)
			{
				const auto& Job = Row.Jobs[0];
				if (Job.Definition == TEXT("EMR_U12") && Job.Duration > 0 && Job.Steps <= Job.Duration
					&& Job.Paid == int64(Job.Cost) * Job.Steps / Job.Duration)
				{
					Remaining = Job.Duration - Job.Steps;
					bPaused = Job.bPaused;
				}
			}
			break;
		}
	}
	GroveRemaining.AsVariable()->Set(Remaining, ECVF_SetByCode);
	GrovePaused.AsVariable()->Set(int32(bPaused), ECVF_SetByCode);
}

void EmeraldGroundProductionProbe(const TArray<FString>& Args, UWorld* World, bool bGrove)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), bGrove ? TEXT("RealmAncientGrovePIE") : TEXT("RealmBeastPenPIE")))
	{
		return;
	}
	if (bGrove && Args[0] == TEXT("Read"))
	{
		ReadGroveQueue(Cast<ARealmPlayerController>(World->GetFirstPlayerController()));
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	const FName SiteTag = bGrove ? TEXT("GroveSiteProbe") : TEXT("PenSiteProbe");
	const FName BlockerTag = bGrove ? TEXT("GroveBlockerProbe") : TEXT("PenBlockerProbe");
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		uint32 Site = 0;
		uint32 Guard = 0;
		const FName Definition = bGrove ? TEXT("EMR_B11") : TEXT("EMR_B07");
		if (TaixuProductionScenario::StageSite(World, 1, Site, Guard, Definition, false))
		{
			Registry->Find(Site)->Tags.Add(SiteTag);
			Registry->Find(Guard)->Tags.Add(BlockerTag);
		}
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	if (!Lines)
	{
		return;
	}
	for (uint32 Id : Registry->OwnedIds(1))
	{
		auto* Entity = Registry->Find(Id);
		if (Entity && Entity->ActorHasTag(BlockerTag) && Args[0] == TEXT("Clear"))
		{
			Entity->SetActorLocation(TaixuProductionScenario::Center + FVector(0.,1520.,0.));
			return;
		}
		if (!Entity || !Entity->ActorHasTag(SiteTag))
		{
			continue;
		}
		if (Args[0] == TEXT("Queue"))
		{
			if (bGrove)
			{
				TaixuProductionScenario::PrepareRecruit(Lines, 1, Id, TEXT("EMR_U12"));
			}
			else
			{
				Lines->Queue(1, Id, TEXT("EMR_U07"));
			}
		}
		else if (Args[0] == TEXT("Pause") || Args[0] == TEXT("Resume"))
		{
			Lines->SetPaused(1, Id, Args[0] == TEXT("Pause"));
		}
		else if (Args[0] == TEXT("Destroy") || (bGrove && Args[0] == TEXT("Hit")))
		{
			auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
			const int32 Damage = Args[0] == TEXT("Hit") ? 800 : 3000;
			Combat->ScheduleImpact(0, Id, Damage, World->GetGameState<ARealmGameState>()->Step() + 1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs BeastPenCommand(TEXT("Realm.BeastPenProbe"),TEXT("PIE test of hidden beast pen production"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EmeraldGroundProductionProbe, false));
FAutoConsoleCommandWithWorldAndArgs AncientGroveCommand(TEXT("Realm.AncientGroveProbe"), TEXT("PIE test of private grove production"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EmeraldGroundProductionProbe, true));

void ScriptureHallProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || (!FParse::Param(FCommandLine::Get(), TEXT("RealmScriptureHallPIE"))
			&& !FParse::Param(FCommandLine::Get(), TEXT("RealmElderCouncilPIE"))))
	{
		return;
	}
	const bool bElders = FParse::Param(FCommandLine::Get(), TEXT("RealmElderCouncilPIE"));
	const FName Definition = bElders ? TEXT("EMR_B06") : TEXT("TAI_B06");
	const FName Tech = bElders ? TEXT("EMR_T01") : TEXT("TAI_T01");
	const FVector Center(0.,-11500.,0.);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Site = World->SpawnActor<ARealmBuilding>(Center,FRotator::ZeroRotator);
		Site->Initialize(1,Definition);
		Site->SetMaxHealth(1350);
		FRealmBlockout::Dress(Site,Data);
		auto* Observer = World->SpawnActor<ARealmUnit>(Center + FVector(0.,850.,0.),FRotator::ZeroRotator);
		Observer->Initialize(0,TEXT("FED_U01"));
		Observer->SetMaxHealth(5000);
		FRealmBlockout::Dress(Observer,Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
	auto* Lines = Player ? Player->GetProduction() : nullptr;
	if (!Lines)
	{
		return;
	}
	for (uint32 Id : Registry->OwnedIds(1))
	{
		const auto* Site = Registry->Find(Id);
		if (!Site || Site->GetDefinitionId() != Definition || !Site->GetActorLocation().Equals(Center,1.))
		{
			continue;
		}
		if (Args[0] == TEXT("Destroy"))
		{
			auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
			Combat->ScheduleImpact(0,Id,2000,World->GetGameState<ARealmGameState>()->Step()+1);
			return;
		}
		const bool bQueued = Args[0] == TEXT("Study") && Lines->Queue(1,Id,Tech) != 0;
		const bool bPaused = Args[0] == TEXT("Pause") && Lines->SetPaused(1,Id,true);
		const bool bResumed = Args[0] == TEXT("Resume") && Lines->SetPaused(1,Id,false);
		UE_LOG(LogTemp, Display, TEXT("Research probe %s accepted %d"),*Args[0],int32(bQueued || bPaused || bResumed));
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs ScriptureHallCommand(TEXT("Realm.ScriptureHallProbe"),TEXT("PIE test of private research"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ScriptureHallProbe));

void ThunderArrayProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || !FParse::Param(FCommandLine::Get(), TEXT("RealmThunderArrayPIE")))
	{
		return;
	}
	const FVector Center(0.,-11500.,0.);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Site = World->SpawnActor<ARealmBuilding>(Center,FRotator::ZeroRotator);
		Site->Initialize(1,TEXT("TAI_B09"));
		Site->SetMaxHealth(1000);
		FRealmBlockout::Dress(Site,Data);
		auto* Observer = World->SpawnActor<ARealmUnit>(Center + FVector(0.,1050.,1200.),FRotator::ZeroRotator);
		Observer->Initialize(0,TEXT("FED_U10"));
		Observer->SetMaxHealth(5000);
		FRealmBlockout::Dress(Observer,Data);
		auto* Scout = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-850.,0.),FRotator::ZeroRotator);
		Scout->Initialize(0,TEXT("FED_U01"));
		Scout->SetMaxHealth(5000);
		FRealmBlockout::Dress(Scout,Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	if (Args[0] == TEXT("Withdraw"))
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Plane = Registry->Find(Id);
			if (Plane && Plane->GetDefinitionId() == TEXT("FED_U10") && FVector::Dist2D(Plane->GetActorLocation(),Center) < 1200.)
			{
				Plane->SetActorLocation(Center + FVector(0.,2600.,1200.));
				World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
				return;
			}
		}
	}
	if (Args[0] == TEXT("Destroy"))
	{
		for (uint32 Id : Registry->OwnedIds(1))
		{
			const auto* Site = Registry->Find(Id);
			if (Site && Site->GetDefinitionId() == TEXT("TAI_B09") && Site->GetActorLocation().Equals(Center,1.))
			{
				auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
				Combat->ScheduleImpact(0,Id,1250,World->GetGameState<ARealmGameState>()->Step()+1);
				return;
			}
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs ThunderArrayCommand(TEXT("Realm.ThunderArrayProbe"),TEXT("PIE test of anti-air tracking"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ThunderArrayProbe));

void WindTreeProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || !FParse::Param(FCommandLine::Get(), TEXT("RealmWindTreePIE")))
	{
		return;
	}
	const FVector Center(0.,-11500.,0.);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Site = World->SpawnActor<ARealmBuilding>(Center,FRotator::ZeroRotator);
		Site->Initialize(1,TEXT("EMR_B09"));
		Site->SetMaxHealth(1000);
		FRealmBlockout::Dress(Site,Data);
		auto* Observer = World->SpawnActor<ARealmUnit>(Center + FVector(0.,1050.,1200.),FRotator::ZeroRotator);
		Observer->Initialize(0,TEXT("FED_U10"));
		Observer->SetMaxHealth(5000);
		FRealmBlockout::Dress(Observer,Data);
		auto* Scout = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-850.,0.),FRotator::ZeroRotator);
		Scout->Initialize(0,TEXT("FED_U01"));
		Scout->SetMaxHealth(5000);
		FRealmBlockout::Dress(Scout,Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	if (Args[0] == TEXT("Withdraw"))
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Plane = Registry->Find(Id);
			if (Plane && Plane->GetDefinitionId() == TEXT("FED_U10") && FVector::Dist2D(Plane->GetActorLocation(),Center) < 1200.)
			{
				Plane->SetActorLocation(Center + FVector(0.,2600.,1200.));
				World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
				return;
			}
		}
	}
	if (Args[0] == TEXT("Destroy"))
	{
		for (uint32 Id : Registry->OwnedIds(1))
		{
			const auto* Site = Registry->Find(Id);
			if (Site && Site->GetDefinitionId() == TEXT("EMR_B09") && Site->GetActorLocation().Equals(Center,1.))
			{
				auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
				Combat->ScheduleImpact(0,Id,1250,World->GetGameState<ARealmGameState>()->Step()+1);
				return;
			}
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs WindTreeCommand(TEXT("Realm.WindTreeProbe"),TEXT("PIE test of anti-air tracking"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WindTreeProbe));

namespace SoulSpirePIE
{
TAutoConsoleVariable<int32> Health(TEXT("Realm.SoulSpireHP"), 0, TEXT("PIE spire HP, -1 for remembered position"));
TAutoConsoleVariable<int32> DroneHP(TEXT("Realm.SoulSpireDrone"), 0, TEXT("PIE visible test drone health"));
TAutoConsoleVariable<int32> TruckHP(TEXT("Realm.SoulSpireTruck"), 0, TEXT("PIE visible ground observer health"));
TAutoConsoleVariable<int32> Canopy(TEXT("Realm.SoulSpireCanopy"), 0, TEXT("PIE local canopy timer"));
TAutoConsoleVariable<int32> Shot(TEXT("Realm.SoulSpireShot"), 0, TEXT("PIE visible shot target"));
TAutoConsoleVariable<int32> Result(TEXT("Realm.SoulSpireResult"), 0, TEXT("PIE spire probe result"));

const FVector Center(0., -11500., 0.);
const FVector Observer(0., -850., 0.);
const FVector Scout(400., 1800., 0.);
const FVector Outside(0., 2301., 1200.);

ARealmUnit* PlaceUnit(UWorld* World, uint8 Seat, FName Type, FVector Offset, FName Tag)
{
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset, FRotator::ZeroRotator);
	if (!Unit || !Unit->Initialize(Seat, Type))
	{
		return nullptr;
	}
	Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
	Unit->Tags.Add(Tag);
	FRealmBlockout::Dress(Unit, Data);
	return Unit;
}

bool Stage(UWorld* World)
{
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode->FindComponentByClass<URealmProductionComponent>();
	auto* Harvest = Mode->FindComponentByClass<URealmHarvestComponent>();
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	if (!Data || !Lines || !Harvest || !Harvest->GetEconomy(1))
	{
		return false;
	}
	auto Place = [&](FName Type, FVector Offset) -> ARealmBuilding*
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Center + Offset, FRotator::ZeroRotator);
		if (!Site || !Site->Initialize(1, Type))
		{
			return nullptr;
		}
		Site->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(Type).Health);
		FRealmBlockout::Dress(Site, Data);
		return Site;
	};
	// Advance prerequisite research only. The actual kill and the five-second timer use live steps.
	auto* Lab = Place(TEXT("NGT_B06"), {4400., 0., 0.});
	if (!Lab || !Place(TEXT("NGT_B07"), {4400., -1500., 0.}))
	{
		return false;
	}
	Harvest->GetEconomy(1)->Refund(4450);
	for (const auto* Key : {TEXT("NGT_T07"), TEXT("Age2"), TEXT("NGT_T08"), TEXT("Age3"), TEXT("NGT_T09")})
	{
		if (!Lines->Queue(1, Lab->GetEntityId(), FName(Key)))
		{
			return false;
		}
		for (int32 I = 0; I < 1800 && !Lines->GetJobs(Lab->GetEntityId()).IsEmpty(); ++I)
		{
			Lines->AdvanceOneStep();
		}
	}
	if (!Lines->HasTechnology(1, TEXT("NGT_T09")) || !Place(TEXT("NGT_B09"), FVector::ZeroVector)
		|| !PlaceUnit(World, 1, TEXT("NGT_U01"), Scout, TEXT("SpireSpotter"))
		|| !PlaceUnit(World, 0, TEXT("FED_U01"), Observer, TEXT("SpireObserver"))
		|| !PlaceUnit(World, 0, TEXT("FED_U09"), Outside, TEXT("SpireDrone")))
	{
		return false;
	}
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	return true;
}

bool Move(UWorld* World, FName Tag, FVector Offset)
{
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (It->ActorHasTag(Tag))
		{
			return It->SetActorLocation(Center + Offset);
		}
	}
	return false;
}

bool Act(UWorld* World, const FString& Action)
{
	if (Action == TEXT("Stage"))
	{
		return Stage(World);
	}
	if (Action == TEXT("Edge"))
	{
		return Move(World, TEXT("SpireDrone"), {0., 2300., 1200.});
	}
	if (Action == TEXT("Turn"))
	{
		return Move(World, TEXT("SpireDrone"), {900., 1750., 1200.});
	}
	if (Action == TEXT("LoseSight") || Action == TEXT("Spot"))
	{
		return Move(World, TEXT("SpireSpotter"), Action == TEXT("Spot") ? Scout : FVector(-4100., 500., 0.));
	}
	if (Action == TEXT("Outside"))
	{
		return Move(World, TEXT("SpireDrone"), Outside);
	}
	if (Action == TEXT("Blind"))
	{
		return Move(World, TEXT("SpireObserver"), {0., -3800., 0.});
	}
	if (Action == TEXT("Return"))
	{
		return Move(World, TEXT("SpireObserver"), Observer)
			&& PlaceUnit(World, 0, TEXT("FED_U09"), {0., 950., 1200.}, TEXT("SpireDrone"));
	}
	if (Action == TEXT("Hit") || Action == TEXT("Destroy"))
	{
		auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
		for (uint32 Id : Registry->OwnedIds(1))
		{
			const auto* Site = Registry->Find(Id);
			if (Site && Site->GetDefinitionId() == TEXT("NGT_B09") && Site->GetActorLocation().Equals(Center, 1.))
			{
				auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
				const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
				return Combat && Combat->ScheduleImpact(0, Id, Action == TEXT("Hit") ? 400 : 600, Due);
			}
		}
	}
	return false;
}

bool Read(const FRealmSeatView& View)
{
	int32 Tower = 0, Air = 0, Ground = 0, Timer = 0;
	uint32 Target = 0, Drone = 0;
	bool bValid = View.Seat == 1 || !View.Technologies.Contains(TEXT("NGT_T09"));
	for (const auto& Row : View.Entities)
	{
		if (Row.Location.Equals(Center, 1.) && Row.bBuilding)
		{
			if (Row.bRemembered)
			{
				bValid &= View.Seat == 0 && !Row.Health && !Row.CanopySteps && Row.ShotTargets.IsEmpty()
					&& Row.Definition.IsNone() && Row.Owner == MAX_uint8;
				Tower = -1;
				continue;
			}
			bValid &= Row.Owner == 1 && Row.Definition == TEXT("NGT_B09") && Row.MaxHealth == 1000
				&& Row.ShotTargets.Num() <= 1 && (View.Seat == 1 ? View.Technologies.Contains(TEXT("NGT_T09")) : !Row.CanopySteps);
			Tower = Row.Health;
			Timer = Row.CanopySteps;
			Target = Row.ShotTargets.IsEmpty() ? 0 : Row.ShotTargets[0];
		}
		if (Row.Owner == 0 && !Row.bRemembered && FVector::Dist2D(Row.Location, Center) < 4000.)
		{
			if (Row.Definition == TEXT("FED_U09"))
			{
				bValid &= !Drone && Row.MaxHealth == 255 && FMath::IsNearlyEqual(Row.Location.Z, 1200., 1.);
				Drone = Row.Id;
				Air = Row.Health;
			}
			else if (Row.Definition == TEXT("FED_U01"))
			{
				bValid &= !Ground && Row.Health == 340;
				Ground = Row.Health;
			}
		}
	}
	Health.AsVariable()->Set(Tower, ECVF_SetByCode);
	DroneHP.AsVariable()->Set(Air, ECVF_SetByCode);
	TruckHP.AsVariable()->Set(Ground, ECVF_SetByCode);
	Canopy.AsVariable()->Set(Timer, ECVF_SetByCode);
	Shot.AsVariable()->Set(int32(Target), ECVF_SetByCode);
	return bValid && (!Target || Target == Drone);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmSoulSpirePIE")))
	{
		return;
	}
	bool bOk = false;
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>();
		bOk = Player && Read(Player->BattleView());
	}
	else if (World->GetNetMode() == NM_ListenServer)
	{
		bOk = Act(World, Args[0]);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	}
	Result.AsVariable()->Set(bOk ? 1 : -1, ECVF_SetByCode);
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.SoulSpireProbe"), TEXT("PIE visible spire anti-air and canopy"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

TAutoConsoleVariable<int32> BoneWatchHP(TEXT("Realm.BoneWatchHP"), 0, TEXT("PIE visible watch health"));
TAutoConsoleVariable<int32> BoneTruckHP(TEXT("Realm.BoneTruckHP"), 0, TEXT("PIE visible target health"));
TAutoConsoleVariable<int32> BoneDroneHP(TEXT("Realm.BoneDroneHP"), 0, TEXT("PIE visible spotter health"));

void SwordWardProbe(const TArray<FString>& Args, UWorld* World)
{
	const bool bBoneWatch = FParse::Param(FCommandLine::Get(), TEXT("RealmBoneWatchPIE"));
	const bool bVines = FParse::Param(FCommandLine::Get(), TEXT("RealmVineTowerPIE"));
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| (!bBoneWatch && !bVines && !FParse::Param(FCommandLine::Get(), TEXT("RealmSwordWardPIE"))))
	{
		return;
	}
	const FVector Center(0.,-11500.,0.);
	const FName Definition = bBoneWatch ? TEXT("NGT_B05") : (bVines ? TEXT("EMR_B05") : TEXT("TAI_B05"));
	if (bBoneWatch && Args[0] == TEXT("Read"))
	{
		int32 Tower = 0, Truck = 0, Drone = 0;
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.bRemembered || FVector::Dist2D(Row.Location, Center) > 2400.)
				{
					continue;
				}
				if (Row.Owner == 1 && Row.Definition == Definition)
				{
					Tower = Row.Health;
				}
				else if (Row.Owner == 0 && Row.Definition == TEXT("FED_U01"))
				{
					Truck = Row.Health;
				}
				else if (Row.Owner == 0 && Row.Definition == TEXT("FED_U09"))
				{
					Drone = Row.Health;
				}
			}
		}
		BoneWatchHP.AsVariable()->Set(Tower, ECVF_SetByCode);
		BoneTruckHP.AsVariable()->Set(Truck, ECVF_SetByCode);
		BoneDroneHP.AsVariable()->Set(Drone, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Site = World->SpawnActor<ARealmBuilding>(Center,FRotator::ZeroRotator);
		Site->Initialize(1,Definition);
		Site->SetMaxHealth(820);
		FRealmBlockout::Dress(Site,Data);
		auto* Observer = World->SpawnActor<ARealmUnit>(Center + FVector(0.,850.,0.),FRotator::ZeroRotator);
		Observer->Initialize(0,TEXT("FED_U01"));
		Observer->SetMaxHealth(5000);
		FRealmBlockout::Dress(Observer,Data);
		if (bBoneWatch)
		{
			Observer->Tags.Add(TEXT("BoneWatchTestTarget"));
			// This unarmed aircraft keeps the enemy site in sight when the truck withdraws.
			auto* Drone = World->SpawnActor<ARealmUnit>(Center + FVector(0., -650., 1200.), FRotator::ZeroRotator);
			Drone->Initialize(0, TEXT("FED_U09"));
			Drone->SetMaxHealth(255);
			FRealmBlockout::Dress(Drone, Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	if (bBoneWatch && Args[0] == TEXT("Withdraw"))
	{
		for (uint32 Id : Registry->OwnedIds(0))
		{
			auto* Truck = Registry->Find(Id);
			if (Truck && Truck->ActorHasTag(TEXT("BoneWatchTestTarget")))
			{
				Truck->SetActorLocation(Center + FVector(0., 2250., 0.));
				World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
				return;
			}
		}
		return;
	}
	const bool bHit = bBoneWatch && Args[0] == TEXT("Hit");
	if (bHit || Args[0] == TEXT("Destroy"))
	{
		for (uint32 Id : Registry->OwnedIds(1))
		{
			const auto* Site = Registry->Find(Id);
			if (Site && Site->GetDefinitionId() == Definition && Site->GetActorLocation().Equals(Center,1.))
			{
				auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
				Combat->ScheduleImpact(0, Id, bHit ? 400 : 1250, World->GetGameState<ARealmGameState>()->Step() + 1);
				return;
			}
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs SwordWardCommand(TEXT("Realm.SwordWardProbe"),TEXT("PIE test of ground tower volleys"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SwordWardProbe));

void BranchSanctumProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || !FParse::Param(FCommandLine::Get(), TEXT("RealmBranchSanctumPIE")))
	{
		return;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		uint32 Anchor = 0;
		uint32 Pupil = 0;
		if (!SpiritCircleScenario::Stage(World,1,Anchor,Pupil,true))
		{
			return;
		}
		Registry->Find(Anchor)->Tags.Add(TEXT("BranchAnchorProbe"));
		Registry->Find(Pupil)->Tags.Add(TEXT("BranchPupilProbe"));
		auto* Observer = World->SpawnActor<ARealmUnit>(SpiritCircleScenario::Center + FVector(0.,840.,0.),FRotator::ZeroRotator);
		Observer->Initialize(0,TEXT("FED_U01"));
		Observer->SetMaxHealth(50000);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	uint32 Anchor = 0;
	uint32 Pupil = 0;
	for (uint32 Id : Registry->OwnedIds(1))
	{
		const auto* Entity = Registry->Find(Id);
		if (Entity && Entity->ActorHasTag(TEXT("BranchAnchorProbe")))
		{
			Anchor = Id;
		}
		if (Entity && Entity->ActorHasTag(TEXT("BranchPupilProbe")))
		{
			Pupil = Id;
		}
	}
	if (!Anchor || !Pupil)
	{
		return;
	}
	if (Args[0] == TEXT("Destroy"))
	{
		auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
		Combat->ScheduleImpact(0,Anchor,1850,World->GetGameState<ARealmGameState>()->Step()+1);
		return;
	}
	const bool bAccepted = Args[0] == TEXT("Start") ? SpiritCircleScenario::Submit(World,1,Anchor)
		: Args[0] == TEXT("Retreat") ? SpiritCircleScenario::Submit(World,1,Pupil,Anchor)
		: Args[0] == TEXT("Interrupt") && SpiritCircleScenario::Submit(World,1,Pupil,0,true);
	UE_LOG(LogTemp, Display, TEXT("Spirit branch probe %s accepted %d"),*Args[0],int32(bAccepted));
}

FAutoConsoleCommandWithWorldAndArgs BranchSanctumCommand(TEXT("Realm.BranchSanctumProbe"),TEXT("PIE test of cultivation privacy"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BranchSanctumProbe));

void SpiritCircleProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || !FParse::Param(FCommandLine::Get(), TEXT("RealmSpiritCirclePIE")))
	{
		return;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Args[0] == TEXT("Stage"))
	{
		uint32 Anchor = 0;
		uint32 Pupil = 0;
		if (!SpiritCircleScenario::Stage(World,1,Anchor,Pupil))
		{
			return;
		}
		Registry->Find(Anchor)->Tags.Add(TEXT("CircleAnchorProbe"));
		Registry->Find(Pupil)->Tags.Add(TEXT("CirclePupilProbe"));
		auto* Observer = World->SpawnActor<ARealmUnit>(SpiritCircleScenario::Center + FVector(0.,840.,0.),FRotator::ZeroRotator);
		Observer->Initialize(0,TEXT("FED_U01"));
		Observer->SetMaxHealth(50000);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	uint32 Anchor = 0;
	uint32 Pupil = 0;
	for (uint32 Id : Registry->OwnedIds(1))
	{
		const auto* Entity = Registry->Find(Id);
		if (Entity && Entity->ActorHasTag(TEXT("CircleAnchorProbe")))
		{
			Anchor = Id;
		}
		if (Entity && Entity->ActorHasTag(TEXT("CirclePupilProbe")))
		{
			Pupil = Id;
		}
	}
	if (!Anchor || !Pupil)
	{
		return;
	}
	if (Args[0] == TEXT("Destroy"))
	{
		auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
		Combat->ScheduleImpact(0,Anchor,1250,World->GetGameState<ARealmGameState>()->Step()+1);
		return;
	}
	const bool bAccepted = Args[0] == TEXT("Start") ? SpiritCircleScenario::Submit(World,1,Anchor)
		: Args[0] == TEXT("Retreat") ? SpiritCircleScenario::Submit(World,1,Pupil,Anchor)
		: Args[0] == TEXT("Interrupt") && SpiritCircleScenario::Submit(World,1,Pupil,0,true);
	UE_LOG(LogTemp, Display, TEXT("Spirit circle probe %s accepted %d"),*Args[0],int32(bAccepted));
}

FAutoConsoleCommandWithWorldAndArgs SpiritCircleCommand(TEXT("Realm.SpiritCircleProbe"),TEXT("PIE test of cultivation privacy"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SpiritCircleProbe));

void FindGuestSite(const TArray<FString>& Args, UWorld* World)
{
	GuestSiteX.AsVariable()->Set(-1, ECVF_SetByCode);
	GuestSiteY.AsVariable()->Set(-1, ECVF_SetByCode);
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || (Args[0] != TEXT("FED_B03") && Args[0] != TEXT("FED_B04")
			&& Args[0] != TEXT("FED_B05") && Args[0] != TEXT("FED_B06")
			&& Args[0] != TEXT("FED_B08") && Args[0] != TEXT("FED_B09") && Args[0] != TEXT("FED_B10")))
	{
		return;
	}
	const auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	const FName Kind(*Args[0]);
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("FED_B01"))
		{
			continue;
		}
		const FIntPoint Home = FRealmPlacement::Snap(It->GetActorLocation());
		if (Kind == TEXT("FED_B10"))
		{
			TArray<FIntPoint> Sites;
			Rules.ExpansionSites().GetKeys(Sites);
			Sites.Sort([Home](FIntPoint A, FIntPoint B)
			{
				return (A - Home).SizeSquared() < (B - Home).SizeSquared();
			});
			for (TActorIterator<ARealmUnit> Unit(World); Unit; ++Unit)
			{
				if (Unit->GetOwnerSeat() != 1 || Unit->GetDefinitionId() != TEXT("FED_U02"))
				{
					continue;
				}
				auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
				const auto Start = Unit->GetActorLocation();
				for (const auto Cell : Sites)
				{
					const auto Point = FRealmPlacement::Center(Cell);
					Unit->SetActorLocation(Point + FVector(0.,800.,0.));
					Fog->RefreshCurrent();
					if (Rules.Check(1, Kind, Cell) == ERealmPlacementResult::Allowed)
					{
						GuestSiteX.AsVariable()->Set(static_cast<int32>(Point.X), ECVF_SetByCode);
						GuestSiteY.AsVariable()->Set(static_cast<int32>(Point.Y), ECVF_SetByCode);
						return;
					}
				}
				Unit->SetActorLocation(Start);
				Fog->RefreshCurrent();
				return;
			}
			return;
		}
		const int32 Side = Kind == TEXT("FED_B03") ? -1 : 1;
		for (int32 X : {7, 8, 9, 6, 10, 11, 12, 5, 4, -7, -8, -9, -6, -10})
		{
			for (int32 Y : {-7, 6, -5, 4, -3, 2, 0, -9, 8, -10, 10, -11, 11})
			{
				const auto Cell = Home + FIntPoint(Side * X, Y);
				if (Rules.Check(1, Kind, Cell) == ERealmPlacementResult::Allowed)
				{
					const auto Point = FRealmPlacement::Center(Cell);
					GuestSiteX.AsVariable()->Set(static_cast<int32>(Point.X), ECVF_SetByCode);
					GuestSiteY.AsVariable()->Set(static_cast<int32>(Point.Y), ECVF_SetByCode);
					return;
				}
			}
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs GuestSiteProbe(TEXT("Realm.TestGuestSite"), TEXT("Find a legal guest construction cell in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FindGuestSite));

void StageOutpostContact(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || (Args[0] != TEXT("1200") && Args[0] != TEXT("1201")))
	{
		return;
	}
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("FED_B10"))
		{
			continue;
		}
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		bool bPlaced = false;
		for (TActorIterator<ARealmUnit> Unit(World); Unit; ++Unit)
		{
			if (Unit->GetOwnerSeat() == 1 && Unit->GetDefinitionId() == TEXT("FED_U02"))
			{
				Unit->SetActorLocation(It->GetActorLocation() + FVector(0.,3500.,0.));
			}
			if (!bPlaced && Unit->GetOwnerSeat() == 0 && Unit->GetDefinitionId() == TEXT("NGT_U01"))
			{
				Unit->SetActorLocation(It->GetActorLocation() + FVector(FCString::Atoi(*Args[0]),0.,0.));
				Fog->SetConcealed(Unit->GetEntityId(), true);
				bPlaced = true;
			}
		}
		Fog->RefreshCurrent();
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs OutpostContactProbe(TEXT("Realm.TestOutpostContact"), TEXT("Stage a concealed host worker near a guest outpost in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StageOutpostContact));

namespace NetherStelePIE
{
TAutoConsoleVariable<int32> Health(TEXT("Realm.NetherSteleHP"), 0, TEXT("PIE visible stele health, -1 for remembered"));
TAutoConsoleVariable<int32> Contact(TEXT("Realm.NetherSteleContact"), 0, TEXT("PIE detected vehicle distance in cm"));
TAutoConsoleVariable<int32> Result(TEXT("Realm.NetherSteleResult"), 0, TEXT("PIE stele probe result"));
const FVector Center(-100., -11400., 0.);

bool Stage(UWorld* World)
{
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	auto* Site = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	auto* Truck = World->SpawnActor<ARealmUnit>(Center + FVector(1200., 0., 0.), FRotator::ZeroRotator);
	auto* Witness = World->SpawnActor<ARealmUnit>(Center + FVector(0., -850., 0.), FRotator::ZeroRotator);
	if (!Data || !Site || !Truck || !Witness || !Site->Initialize(1, TEXT("NGT_B10"))
		|| !Truck->Initialize(0, TEXT("FED_U01")) || !Witness->Initialize(0, TEXT("FED_U01")))
	{
		return false;
	}
	Site->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B10")).Health);
	FRealmBlockout::Dress(Site, Data);
	for (auto* Unit : {Truck, Witness})
	{
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("FED_U01")).Health);
		FRealmBlockout::Dress(Unit, Data);
	}
	Truck->Tags.Add(TEXT("SteleContact"));
	Witness->Tags.Add(TEXT("SteleObserver"));
	World->GetSubsystem<URealmFogOfWarSubsystem>()->SetConcealed(Truck->GetEntityId(), true);
	return true;
}

bool Act(UWorld* World, const FString& Action)
{
	if (Action == TEXT("Stage"))
	{
		return Stage(World);
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	if (Action == TEXT("Hit") || Action == TEXT("Destroy"))
	{
		for (uint32 Id : Registry->OwnedIds(1))
		{
			const auto* Site = Registry->Find(Id);
			if (Site && Site->GetDefinitionId() == TEXT("NGT_B10") && Site->GetActorLocation().Equals(Center, 1.))
			{
				auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
				const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
				return Combat && Combat->ScheduleImpact(0, Id, Action == TEXT("Hit") ? 400 : 1050, Due);
			}
		}
		return false;
	}
	for (uint32 Id : Registry->OwnedIds(0))
	{
		auto* Unit = Registry->Find(Id);
		if (Unit && Unit->ActorHasTag(TEXT("SteleContact")) && (Action == TEXT("Withdraw") || Action == TEXT("Return")))
		{
			return Unit->SetActorLocation(Center + FVector(Action == TEXT("Withdraw") ? 1201. : 1200., 0., 0.));
		}
		if (Unit && Unit->ActorHasTag(TEXT("SteleObserver")) && (Action == TEXT("Blind") || Action == TEXT("Observe")))
		{
			return Unit->SetActorLocation(Center + FVector(0., Action == TEXT("Blind") ? -3400. : -850., 0.));
		}
	}
	return false;
}

bool Read(const FRealmSeatView& View)
{
	int32 Tower = 0, Distance = 0;
	bool bValid = true;
	for (const auto& Row : View.Entities)
	{
		if (Row.bBuilding && Row.Location.Equals(Center, 1.))
		{
			if (Row.bRemembered)
			{
				bValid &= View.Seat == 0 && !Row.Health && Row.Definition.IsNone() && Row.Owner == MAX_uint8;
				Tower = -1;
			}
			else
			{
				bValid &= Row.Owner == 1 && Row.Definition == TEXT("NGT_B10") && Row.MaxHealth == 1450;
				Tower = Row.Health;
			}
		}
		if (Row.Owner == 0 && Row.Definition == TEXT("FED_U01") && Row.Location.Equals(Center + FVector(1200., 0., 0.), 2.))
		{
			bValid &= !Distance && !Row.bRemembered && Row.bConcealed && Row.Health == 340;
			Distance = FMath::RoundToInt(Row.Location.X - Center.X);
		}
	}
	Health.AsVariable()->Set(Tower, ECVF_SetByCode);
	Contact.AsVariable()->Set(Distance, ECVF_SetByCode);
	return bValid;
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNetherStelePIE")))
	{
		return;
	}
	bool bOk = false;
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>();
		bOk = Player && Read(Player->BattleView());
	}
	else if (World->GetNetMode() == NM_ListenServer)
	{
		bOk = Act(World, Args[0]);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	}
	Result.AsVariable()->Set(bOk ? 1 : -1, ECVF_SetByCode);
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.NetherSteleProbe"), TEXT("PIE stele detection and selection privacy"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

void MigrationCampProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| Args.Num() != 1 || !FParse::Param(FCommandLine::Get(), TEXT("RealmMigrationCampPIE")))
	{
		return;
	}
	const FVector Center(-100., -11400., 0.);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		auto* Site = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		Site->Initialize(1, TEXT("EMR_B10"));
		Site->SetMaxHealth(1450);
		FRealmBlockout::Dress(Site, Data);
		// Keep host vision independent of the concealed worker crossing the detection boundary.
		auto SpawnWorker = [&](FVector Offset)
		{
			auto* Worker = World->SpawnActor<ARealmUnit>(Center + Offset, FRotator::ZeroRotator);
			Worker->Initialize(0, TEXT("FED_U01"));
			Worker->SetMaxHealth(5000);
			FRealmBlockout::Dress(Worker, Data);
			return Worker;
		};
		SpawnWorker({0., -850., 0.});
		auto* Contact = SpawnWorker({1200., 0., 0.});
		Contact->Tags.Add(TEXT("MigrationCampContact"));
		Fog->SetConcealed(Contact->GetEntityId(), true);
		Fog->RefreshCurrent();
		return;
	}
	if (Args[0] == TEXT("Withdraw"))
	{
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("MigrationCampContact")))
			{
				It->SetActorLocation(Center + FVector(1201., 0., 0.));
				Fog->RefreshCurrent();
				return;
			}
		}
	}
	if (Args[0] == TEXT("Hit") || Args[0] == TEXT("Destroy"))
	{
		for (TActorIterator<ARealmBuilding> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("EMR_B10") && It->GetActorLocation().Equals(Center, 1.))
			{
				auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
				Combat->ScheduleImpact(0, It->GetEntityId(), Args[0] == TEXT("Hit") ? 800 : 1800,
					World->GetGameState<ARealmGameState>()->Step() + 1);
				return;
			}
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs MigrationCampCommand(TEXT("Realm.MigrationCampProbe"), TEXT("PIE test of camp detection and selection privacy"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MigrationCampProbe));

void StageQuantumWorks(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Data || !Lines || !Harvest || !Harvest->GetEconomy(1) || Lines->Age(1) != 1)
	{
		return;
	}
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("FED_B01"))
		{
			continue;
		}
		const auto Home = It->GetActorLocation();
		auto Build = [&](FName Type, FVector Offset)
		{
			auto* Facility = World->SpawnActor<ARealmBuilding>(Home + Offset, FRotator::ZeroRotator);
			const auto Id = Facility->Initialize(1, Type);
			Facility->SetMaxHealth(Data->GetCatalog().FindBuilding(Type)->Health);
			FRealmBlockout::Dress(Facility, Data);
			if (Type == TEXT("FED_B12") && Lines->Civilization.IsValid())
			{
				Lines->Civilization->Abilities.Register(Facility, false);
			}
			return Id;
		};
		Harvest->GetEconomy(1)->Refund(20000);
		const auto Lab = Build(TEXT("FED_B06"), {-1400.,-1400.,0.});
		Build(TEXT("FED_B07"), {1400.,-1400.,0.});
		for (FName Research : {FName(TEXT("Age2")), FName(TEXT("Age3"))})
		{
			if (!Lines->Queue(1, Lab, Research))
			{
				return;
			}
			for (int32 I = 0; I < 1900 && !Lines->GetJobs(Lab).IsEmpty(); ++I)
			{
				Lines->AdvanceOneStep();
			}
		}
		Build(TEXT("FED_B11"), {1700.,900.,0.});
		Build(TEXT("FED_B12"), {-1700.,900.,0.});
		// Keep the observed facility in sight without moving a harvesting unit.
		const double WatchX = FParse::Param(FCommandLine::Get(), TEXT("RealmRelayPIE")) ? -3700. : 3700.;
		auto* Watch = World->SpawnActor<ARealmBuilding>(Home + FVector(WatchX,900.,0.), FRotator::ZeroRotator);
		Watch->Initialize(0, TEXT("NGT_B10"));
		Watch->SetMaxHealth(Data->GetCatalog().FindBuilding(TEXT("NGT_B10"))->Health);
		FRealmBlockout::Dress(Watch, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
}

FAutoConsoleCommandWithWorld QuantumProbe(TEXT("Realm.TestQuantumWorks"), TEXT("Stage third age guest production under observation in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageQuantumWorks));

TAutoConsoleVariable<int32> SpecialistHealth(TEXT("Realm.SpecialistHP"), -1, TEXT("Visible walker's health in this PIE view"));

void ObserveWalker(UWorld* World)
{
	SpecialistHealth.AsVariable()->Set(-1, ECVF_SetByCode);
	if (!World || World->WorldType != EWorldType::PIE)
	{
		return;
	}
	if (const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController()))
	{
		for (const auto& Row : Player->BattleView().Entities)
		{
			if (Row.Definition == TEXT("ARC_U07") && Row.Owner == 1 && !Row.bRemembered)
			{
				SpecialistHealth.AsVariable()->Set(Row.Health, ECVF_SetByCode);
				break;
			}
		}
	}
}

FAutoConsoleCommandWithWorld WalkerProbe(TEXT("Realm.ObserveWalker"), TEXT("Sample visible walker health for PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&ObserveWalker));

TAutoConsoleVariable<int32> ObservatorySample(TEXT("Realm.ObservatorySample"), -1,
	TEXT("PIE meteor count verified against both seat views and target health"));

void StageObservatory(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Lines || !Harvest || !Harvest->GetEconomy(1) || !Data || !Lines->Civilization.IsValid())
	{
		return;
	}
	ObservatorySample.AsVariable()->Set(-1, ECVF_SetByCode);
	const FVector Center(-100.,-11400.,0.);
	auto Place = [&](uint8 Seat, FName Type, FVector Offset, int32 Health)
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Center + Offset, FRotator::ZeroRotator);
		Site->Initialize(Seat, Type);
		Site->SetMaxHealth(Health);
		FRealmBlockout::Dress(Site, Data);
		return Site;
	};
	Harvest->GetEconomy(1)->Refund(24000);
	const uint32 Lab = Place(1, TEXT("ARC_B06"), {4400.,0.,0.}, 1350)->GetEntityId();
	Place(1, TEXT("ARC_B07"), {4400.,-1500.,0.}, 1800);
	for (const TCHAR* Key : {TEXT("Age2"),TEXT("Age3"),TEXT("ARC_T10"),TEXT("ARC_T11"),TEXT("ARC_T12")})
	{
		if (!Lines->Queue(1, Lab, FName(Key)))
		{
			UE_LOG(LogTemp, Error, TEXT("Observatory research rejected %s"), Key);
			return;
		}
		for (int32 I = 0; I < 2000 && !Lines->GetJobs(Lab).IsEmpty(); ++I)
		{
			Lines->AdvanceOneStep();
		}
	}
	if (!Lines->HasTechnology(1, TEXT("ARC_T12")))
	{
		UE_LOG(LogTemp, Error, TEXT("Observatory research incomplete"));
		return;
	}
	auto* Site = Place(1, TEXT("ARC_B12"), {0.,-930.,0.}, 2500);
	Site->Tags.Add(TEXT("ObservatoryTestSite"));
	World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	for (int32 I = 0; I < 3601; ++I)
	{
		Nav->Step();
	}
	auto* Target = Place(0, TEXT("FED_B10"), {0.,790.,0.}, 5000);
	Target->Tags.Add(TEXT("ObservatoryTestTarget"));
	Place(1, TEXT("ARC_B10"), {0.,1600.,0.}, 1450);
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	UE_LOG(LogTemp, Display, TEXT("Observatory research complete, cooldown %d"), Lines->Civilization->AbilityCooldown(*Site));
}

ARealmBuilding* FindProbeBuilding(UWorld* World, FName Tag)
{
	if (World && World->WorldType == EWorldType::PIE && World->GetNetMode() == NM_ListenServer)
	{
		for (TActorIterator<ARealmBuilding> It(World); It; ++It)
		{
			if (It->ActorHasTag(Tag))
			{
				return *It;
			}
		}
	}
	return nullptr;
}

void CastObservatory(UWorld* World)
{
	auto* Site = FindProbeBuilding(World, TEXT("ObservatoryTestSite"));
	auto* Target = FindProbeBuilding(World, TEXT("ObservatoryTestTarget"));
	if (!Site || !Target)
	{
		return;
	}
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Ability;
	Order.Sequence = 1;
	Order.DefinitionId = TEXT("ARC_A17");
	Order.Destination = Target->GetActorLocation();
	Order.UnitIds = {Site->GetEntityId()};
	const auto Result = World->GetSubsystem<URealmOrderRouter>()->Submit(1, Order);
	UE_LOG(LogTemp, Display, TEXT("Observatory guest cast result %d"), int32(Result));
}

void CheckObservatory(const TArray<FString>& Args, UWorld* World)
{
	ObservatorySample.AsVariable()->Set(-1, ECVF_SetByCode);
	auto* Target = FindProbeBuilding(World, TEXT("ObservatoryTestTarget"));
	auto* Site = FindProbeBuilding(World, TEXT("ObservatoryTestSite"));
	if (!Site || !Target || Args.Num() != 1)
	{
		return;
	}
	const int32 Left = FCString::Atoi(*Args[0]);
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode->FindComponentByClass<URealmProductionComponent>();
	auto* Harvest = Mode->FindComponentByClass<URealmHarvestComponent>();
	if (Left < 0 || Left > 6 || !Lines || !Harvest || Target->GetHealth() != 5000 - (6 - Left) * 320)
	{
		return;
	}
	for (uint8 Seat : {0,1})
	{
		const auto View = FRealmSeatView::Build(Seat, *Harvest, *Lines);
		const auto* Cue = View.Areas.FindByPredicate([](const auto& Area) { return Area.Ability == TEXT("ARC_A17"); });
		const auto* Row = View.Entities.FindByPredicate([Site](const auto& Item) { return Item.Id == Site->GetEntityId(); });
		if (!Row || Row->bRemembered || (Row->AbilityCooldown > 0) != (Seat == 1)
			|| (Left ? !Cue || Cue->Pulses != Left || Cue->Radius != 1200
				|| !Cue->Center.Equals(Target->GetActorLocation(),1.) : Cue != nullptr))
		{
			return;
		}
	}
	ObservatorySample.AsVariable()->Set(Left, ECVF_SetByCode);
}

void DestroyObservatory(UWorld* World)
{
	if (auto* Site = FindProbeBuilding(World, TEXT("ObservatoryTestSite")))
	{
		auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
		Combat->ScheduleImpact(0,Site->GetEntityId(),5000,World->GetGameState<ARealmGameState>()->Step()+1);
	}
}

FAutoConsoleCommandWithWorld ObservatoryStage(TEXT("Realm.StageObservatory"), TEXT("Set up researched telescope in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageObservatory));
FAutoConsoleCommandWithWorld ObservatoryCast(TEXT("Realm.CastObservatory"), TEXT("Submit the guest meteor order in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&CastObservatory));
FAutoConsoleCommandWithWorldAndArgs ObservatoryCheck(TEXT("Realm.CheckObservatory"), TEXT("Check public meteor state in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CheckObservatory));
FAutoConsoleCommandWithWorld ObservatoryDestroy(TEXT("Realm.DestroyObservatory"), TEXT("Destroy the telescope in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&DestroyObservatory));

TAutoConsoleVariable<int32> HeavenShrineSample(TEXT("Realm.HeavenShrineSample"), -1,
	TEXT("PIE lightning count verified against both seat views and target health"));

void StageHeavenShrine(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmHeavenShrinePIE")))
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Lines || !Harvest || !Harvest->GetEconomy(1) || !Data || !Lines->Civilization.IsValid())
	{
		return;
	}
	HeavenShrineSample.AsVariable()->Set(-1, ECVF_SetByCode);
	const FVector Center(-100.,-11400.,0.);
	auto Place = [&](uint8 Seat, FName Type, FVector Offset, int32 Health)
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Center + Offset, FRotator::ZeroRotator);
		Site->Initialize(Seat, Type);
		Site->SetMaxHealth(Health);
		FRealmBlockout::Dress(Site, Data);
		return Site;
	};
	auto* Site = Place(1, TEXT("TAI_B12"), {0.,-930.,0.}, 2500);
	Site->Tags.Add(TEXT("HeavenShrineTestSite"));
	World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
	auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
	for (int32 I = 0; I < 3601; ++I)
	{
		Nav->Step();
	}
	auto* Target = Place(0, TEXT("FED_B10"), {0.,790.,0.}, 5000);
	Target->Tags.Add(TEXT("HeavenShrineTestTarget"));
	Place(1, TEXT("TAI_B10"), {0.,1600.,0.}, 1450);
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	UE_LOG(LogTemp, Display, TEXT("HeavenShrine cooldown %d"), Lines->Civilization->AbilityCooldown(*Site));
}

void CastHeavenShrine(UWorld* World)
{
	auto* Site = FindProbeBuilding(World, TEXT("HeavenShrineTestSite"));
	auto* Target = FindProbeBuilding(World, TEXT("HeavenShrineTestTarget"));
	if (!Site || !Target)
	{
		return;
	}
	FRealmOrder Order;
	Order.Kind = ERealmOrderKind::Ability;
	Order.Sequence = 1;
	Order.DefinitionId = TEXT("TAI_A17");
	Order.Destination = Target->GetActorLocation();
	Order.UnitIds = {Site->GetEntityId()};
	const auto Result = World->GetSubsystem<URealmOrderRouter>()->Submit(1, Order);
	UE_LOG(LogTemp, Display, TEXT("HeavenShrine guest cast result %d"), int32(Result));
}

void CheckHeavenShrine(const TArray<FString>& Args, UWorld* World)
{
	HeavenShrineSample.AsVariable()->Set(-1, ECVF_SetByCode);
	auto* Target = FindProbeBuilding(World, TEXT("HeavenShrineTestTarget"));
	auto* Site = FindProbeBuilding(World, TEXT("HeavenShrineTestSite"));
	if (!Site || !Target || Args.Num() != 1)
	{
		return;
	}
	const int32 Left = FCString::Atoi(*Args[0]);
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode->FindComponentByClass<URealmProductionComponent>();
	auto* Harvest = Mode->FindComponentByClass<URealmHarvestComponent>();
	if (Left < 0 || Left > 4 || !Lines || !Harvest || Target->GetHealth() != 5000 - (4 - Left) * 380)
	{
		return;
	}
	for (uint8 Seat : {0,1})
	{
		const auto View = FRealmSeatView::Build(Seat, *Harvest, *Lines);
		const auto* Cue = View.Areas.FindByPredicate([](const auto& Area) { return Area.Ability == TEXT("TAI_A17"); });
		const auto* Row = View.Entities.FindByPredicate([Site](const auto& Item) { return Item.Id == Site->GetEntityId(); });
		if (!Row || Row->bRemembered || (Row->AbilityCooldown > 0) != (Seat == 1)
			|| (Left ? !Cue || Cue->Pulses != Left || Cue->Radius != 1000
				|| !Cue->Center.Equals(Target->GetActorLocation(),1.) : Cue != nullptr))
		{
			return;
		}
	}
	HeavenShrineSample.AsVariable()->Set(Left, ECVF_SetByCode);
}

void DestroyHeavenShrine(UWorld* World)
{
	if (auto* Site = FindProbeBuilding(World, TEXT("HeavenShrineTestSite")))
	{
		auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
		Combat->ScheduleImpact(0,Site->GetEntityId(),5000,World->GetGameState<ARealmGameState>()->Step()+1);
	}
}

FAutoConsoleCommandWithWorld HeavenShrineStage(TEXT("Realm.StageHeavenShrine"), TEXT("Set up heaven shrine in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageHeavenShrine));
FAutoConsoleCommandWithWorld HeavenShrineCast(TEXT("Realm.CastHeavenShrine"), TEXT("Submit the guest lightning order in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&CastHeavenShrine));
FAutoConsoleCommandWithWorldAndArgs HeavenShrineCheck(TEXT("Realm.CheckHeavenShrine"), TEXT("Check public lightning state in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CheckHeavenShrine));
FAutoConsoleCommandWithWorld HeavenShrineDestroy(TEXT("Realm.DestroyHeavenShrine"), TEXT("Destroy the heaven shrine in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&DestroyHeavenShrine));

const FVector BloomCenter(-100., -11400., 0.);
const FVector BloomTarget = BloomCenter + FVector(0., 790., 0.);
TAutoConsoleVariable<int32> BloomCooldown(TEXT("Realm.BloomCooldown"), -1, TEXT("PIE world tree cooldown visible to this seat"));
TAutoConsoleVariable<int32> BloomHealth(TEXT("Realm.BloomHealth"), -1, TEXT("PIE patient health visible to this seat"));
TAutoConsoleVariable<int32> BloomArea(TEXT("Realm.BloomArea"), -1, TEXT("PIE remaining valid restoration area steps"));
TAutoConsoleVariable<int32> BloomWard(TEXT("Realm.BloomWard"), -1, TEXT("PIE restoration badge visible to this seat"));

void ReadWorldBloom(const ARealmPlayerController* Player)
{
	// Read each controller's actual snapshot, including the remote client's replicated fields.
	int32 Cooldown = -1;
	int32 Health = -1;
	int32 Ward = -1;
	int32 Steps = 0;
	if (Player)
	{
		const auto& View = Player->BattleView();
		for (const auto& Row : View.Entities)
		{
			if (Row.bRemembered || Row.Owner != 1)
			{
				continue;
			}
			if (Row.Definition == TEXT("EMR_B12") && Row.Location.Equals(BloomCenter, 1.))
			{
				Cooldown = Row.AbilityCooldown;
			}
			if (Row.Definition == TEXT("EMR_U09") && Row.Location.Equals(BloomTarget, 1.))
			{
				Health = Row.Health;
				Ward = int32(Row.bRestorationWard);
			}
		}
		for (const auto& Cue : View.Areas)
		{
			if (Cue.Ability == TEXT("EMR_A17"))
			{
				Steps = Steps == 0 && Cue.Center.Equals(BloomTarget, 1.) && Cue.Radius == 1500
					&& Cue.Steps > 0 && Cue.Pulses == (Cue.Steps + 19) / 20 ? Cue.Steps : -1;
			}
		}
	}
	BloomCooldown.AsVariable()->Set(Cooldown, ECVF_SetByCode);
	BloomHealth.AsVariable()->Set(Health, ECVF_SetByCode);
	BloomArea.AsVariable()->Set(Steps, ECVF_SetByCode);
	BloomWard.AsVariable()->Set(Ward, ECVF_SetByCode);
}

void WorldBloomProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmWorldBloomPIE")))
	{
		return;
	}
	if (Args[0] == TEXT("Read"))
	{
		ReadWorldBloom(Cast<ARealmPlayerController>(World->GetFirstPlayerController()));
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	if (!Lines || !Lines->Civilization.IsValid())
	{
		return;
	}
	auto* Site = FindProbeBuilding(World, TEXT("WorldBloomTestSite"));
	if (!Site && Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		Site = World->SpawnActor<ARealmBuilding>(BloomCenter, FRotator::ZeroRotator);
		Site->Initialize(1, TEXT("EMR_B12"));
		Site->SetMaxHealth(2500);
		Site->Tags.Add(TEXT("WorldBloomTestSite"));
		World->GetSubsystem<URealmConstructionSubsystem>()->Rules.OnBuilt.Broadcast(Site);
		auto* Patient = World->SpawnActor<ARealmUnit>(BloomTarget, FRotator::ZeroRotator);
		Patient->Initialize(1, TEXT("EMR_U09"));
		Patient->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("EMR_U09")).Health);
		Patient->ApplyDamagePoints(780);
		FRealmBlockout::Dress(Patient, Data);
		auto* Observer = World->SpawnActor<ARealmUnit>(BloomCenter + FVector(750., 360., 0.), FRotator::ZeroRotator);
		Observer->Initialize(0, TEXT("FED_U01"));
		Observer->SetMaxHealth(340);
		FRealmBlockout::Dress(Observer, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	if (!Site)
	{
		return;
	}
	if (Args[0] == TEXT("Charge"))
	{
		// Fast-forward only the initial three-minute charge, leaving all healing and expiry on the live clock.
		auto* Nav = World->GetSubsystem<URealmNavigationSubsystem>();
		for (int32 I = 0; I < 3601 && Lines->Civilization->AbilityCooldown(*Site) > 0; ++I)
		{
			Nav->Step();
		}
	}
	else if (Args[0] == TEXT("Cast"))
	{
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.Sequence = Router->LastConsumed(1) + 1;
		Order.DefinitionId = TEXT("EMR_A17");
		Order.Destination = BloomTarget;
		Order.UnitIds = {Site->GetEntityId()};
		const auto Result = Router->Submit(1, Order);
		UE_LOG(LogTemp, Display, TEXT("WorldBloom guest cast result %d"), int32(Result));
	}
	else if (Args[0] == TEXT("Hit") || Args[0] == TEXT("Destroy"))
	{
		auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
		const int32 Damage = Args[0] == TEXT("Hit") ? 1500 : 3000;
		Combat->ScheduleImpact(0, Site->GetEntityId(), Damage, World->GetGameState<ARealmGameState>()->Step() + 1);
	}
}

FAutoConsoleCommandWithWorldAndArgs WorldBloomCommand(TEXT("Realm.WorldBloomProbe"), TEXT("Observe private world tree restoration in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WorldBloomProbe));

void StageArcGate(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Lines || !Harvest || !Harvest->GetEconomy(1) || !Data)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	auto Place = [&](uint8 Seat, FName Type, FVector Offset, int32 Health)
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Center + Offset, FRotator::ZeroRotator);
		Site->Initialize(Seat, Type);
		Site->SetMaxHealth(Health);
		FRealmBlockout::Dress(Site, Data);
		return Site->GetEntityId();
	};
	Harvest->GetEconomy(1)->Refund(15000);
	const uint32 Lab = Place(1, TEXT("ARC_B06"), {4400.,0.,0.}, 1350);
	if (!Lines->Queue(1, Lab, TEXT("Age2")))
	{
		return;
	}
	for (int32 I = 0; I < 1500 && Lines->Age(1) < 2; ++I)
	{
		Lines->AdvanceOneStep();
	}
	Place(1, TEXT("ARC_B07"), {4400.,-1500.,0.}, 1800);
	if (!Lines->Queue(1, Lab, TEXT("Age3")))
	{
		return;
	}
	for (int32 I = 0; I < 1900 && Lines->Age(1) < 3; ++I)
	{
		Lines->AdvanceOneStep();
	}
	const uint32 College = Place(1, TEXT("ARC_B11"), {-495.,0.,0.}, 2300);
	Place(1, TEXT("ARC_B10"), {655.,0.,0.}, 1450);
	// Supply shared sight outside the sentinel's attack range.
	Place(0, TEXT("FED_B10"), {0.,-1500.,0.}, 1450);
	if (!Lines->Queue(1, College, TEXT("ARC_U14")))
	{
		return;
	}
	for (int32 I = 0; I < 900; ++I)
	{
		const auto& Jobs = Lines->GetJobs(College);
		if (Jobs.IsEmpty() || Jobs[0].Duration - Jobs[0].Steps <= 106)
		{
			break;
		}
		Lines->AdvanceOneStep();
	}
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
}

FAutoConsoleCommandWithWorld ArcGateProbe(TEXT("Realm.TestArcGate"), TEXT("Stage a guest college and visible beacon in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageArcGate));

void StageArcSky(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Lines || !Harvest || !Harvest->GetEconomy(1) || !Data)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	auto Place = [&](uint8 Seat, FName Type, FVector Offset, int32 Health)
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Center + Offset, FRotator::ZeroRotator);
		Site->Initialize(Seat, Type);
		Site->SetMaxHealth(Health);
		FRealmBlockout::Dress(Site, Data);
		return Site->GetEntityId();
	};
	Harvest->GetEconomy(1)->Refund(15000);
	const uint32 Lab = Place(1, TEXT("ARC_B06"), {4400.,0.,0.}, 1350);
	if (!Lines->Queue(1, Lab, TEXT("Age2")))
	{
		return;
	}
	for (int32 I = 0; I < 1500 && Lines->Age(1) < 2; ++I)
	{
		Lines->AdvanceOneStep();
	}
	const uint32 Altar = Place(1, TEXT("ARC_B08"), {-495.,0.,0.}, 1700);
	Place(1, TEXT("ARC_B09"), {655.,0.,0.}, 1000);
	Place(0, TEXT("FED_B10"), {0.,1700.,0.}, 1450);
	if (!Lines->Queue(1, Altar, TEXT("ARC_U10")))
	{
		return;
	}
	for (int32 I = 0; I < 600; ++I)
	{
		const auto& Jobs = Lines->GetJobs(Altar);
		if (Jobs.IsEmpty() || Jobs[0].Duration - Jobs[0].Steps <= 104)
		{
			break;
		}
		Lines->AdvanceOneStep();
	}
	auto* Plane = World->SpawnActor<ARealmUnit>(Center + FVector(655.,-1120.,1200.), FRotator::ZeroRotator);
	Plane->Initialize(0, TEXT("FED_U10"));
	Plane->SetMaxHealth(6000);
	FRealmBlockout::Dress(Plane, Data);
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
}

FAutoConsoleCommandWithWorld ArcSkyProbe(TEXT("Realm.TestArcSky"), TEXT("Stage a guest altar and visible spire in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageArcSky));

void StageIndustry(UWorld* World, bool bProduce)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Lines || !Harvest || !Harvest->GetEconomy(1) || !Data)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	uint32 Id = 0;
	if (bProduce)
	{
		for (TActorIterator<ARealmBuilding> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("ARC_B07"))
			{
				Id = It->GetEntityId();
				break;
			}
		}
	}
	else
	{
		auto Place = [&](uint8 Seat, FName Type, FVector Offset, int32 Health)
		{
			auto* Site = World->SpawnActor<ARealmBuilding>(Center + Offset, FRotator::ZeroRotator);
			Site->Initialize(Seat, Type);
			Site->SetMaxHealth(Health);
			FRealmBlockout::Dress(Site, Data);
			return Site->GetEntityId();
		};
		Id = Place(1, TEXT("ARC_B06"), {-585.,0.,0.}, 1350);
		Place(1, TEXT("ARC_B07"), {585.,0.,0.}, 2100);
		Place(0, TEXT("FED_B10"), {0.,1700.,0.}, 1450);
		Harvest->GetEconomy(1)->Refund(20000);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	}
	if (Id && Lines->Queue(1, Id, bProduce ? TEXT("ARC_U06") : TEXT("Age2")))
	{
		for (int32 I = 0; I < 2000; ++I)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			if (Jobs.IsEmpty() || Jobs[0].Duration - Jobs[0].Steps <= 93)
			{
				break;
			}
			Lines->AdvanceOneStep();
		}
	}
}

FAutoConsoleCommandWithWorld IndustryProbe(TEXT("Realm.TestIndustry"), TEXT("Stage visible guest industry in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageIndustry, false));

FAutoConsoleCommandWithWorld IndustryProduction(TEXT("Realm.TestIndustryOrder"), TEXT("Queue a guest golem in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageIndustry, true));

void StageArcTowers(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Lines || !Lines->Civilization.IsValid() || !Data)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	auto Building = [&](uint8 Seat,FName Type,FVector Offset,int32 Health)
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Center+Offset,FRotator::ZeroRotator);
		Site->Initialize(Seat,Type);
		Site->SetMaxHealth(Health);
		Lines->Civilization->Elements.RegisterTower(Site);
		FRealmBlockout::Dress(Site,Data);
	};
	Building(1,TEXT("ARC_B04"),{-490.,0.,0.},950);
	Building(1,TEXT("ARC_B05"),{490.,0.,0.},820);
	Building(0,TEXT("FED_B10"),{0.,2000.,0.},1450);
	auto* Target = World->SpawnActor<ARealmUnit>(Center + FVector(490.,1050.,0.),FRotator::ZeroRotator);
	Target->Initialize(0,TEXT("FED_U01"));
	Target->SetMaxHealth(6000);
	FRealmBlockout::Dress(Target,Data);
	auto* Mage = World->SpawnActor<ARealmUnit>(Center + FVector(-980.,450.,0.),FRotator::ZeroRotator);
	Mage->Initialize(1,TEXT("ARC_U03"));
	Mage->SetMaxHealth(122);
	FRealmBlockout::Dress(Mage,Data);
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
}

FAutoConsoleCommandWithWorld ArcTowersProbe(TEXT("Realm.TestArcTowers"), TEXT("Place visible guest towers in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageArcTowers));

void ObserveCampus(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Harvest = World->GetAuthGameMode()->FindComponentByClass<URealmHarvestComponent>();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	const auto* Station = Harvest ? Registry->Find(Harvest->GetStation(1)) : nullptr;
	if (!Station || Station->GetDefinitionId() != TEXT("ARC_B02"))
	{
		return;
	}
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Data)
	{
		return;
	}
	auto* Watch = World->SpawnActor<ARealmBuilding>(Station->GetActorLocation() + FVector(-1400.,-1100.,0.), FRotator::ZeroRotator);
	Watch->Initialize(0,TEXT("FED_B10"));
	Watch->SetMaxHealth(1450);
	FRealmBlockout::Dress(Watch,Data);
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
}

FAutoConsoleCommandWithWorld CampusWatchProbe(TEXT("Realm.ObserveCampus"), TEXT("Reveal the guest's campus to the host in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&ObserveCampus));

void FinishGuestSites(UWorld* World, FName First, FName Second)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	auto* State = World->GetGameState<ARealmGameState>();
	if (Combat && State)
	{
		for (TActorIterator<ARealmBuilding> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1 && (It->GetDefinitionId() == First || It->GetDefinitionId() == Second))
			{
				Combat->ScheduleImpact(0,It->GetEntityId(),5000,State->Step()+1);
			}
		}
	}
}

FAutoConsoleCommandWithWorld CampusFinishProbe(TEXT("Realm.FinishCampus"), TEXT("Destroy both visible guest sites in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&FinishGuestSites, FName(TEXT("ARC_B02")), FName(TEXT("ARC_B03"))));

FAutoConsoleCommandWithWorld ArcGateFinishProbe(TEXT("Realm.FinishArcGate"), TEXT("Destroy the college and beacon in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&FinishGuestSites, FName(TEXT("ARC_B11")), FName(TEXT("ARC_B10"))));

FAutoConsoleCommandWithWorld ArcSkyFinishProbe(TEXT("Realm.FinishArcSky"), TEXT("Destroy the altar and spire in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&FinishGuestSites, FName(TEXT("ARC_B08")), FName(TEXT("ARC_B09"))));

FAutoConsoleCommandWithWorld IndustryFinishProbe(TEXT("Realm.FinishIndustry"), TEXT("Destroy the archive and workshop in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&FinishGuestSites, FName(TEXT("ARC_B06")), FName(TEXT("ARC_B07"))));

FAutoConsoleCommandWithWorld ArcTowersFinishProbe(TEXT("Realm.FinishArcTowers"), TEXT("Destroy both visible towers in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&FinishGuestSites, FName(TEXT("ARC_B04")), FName(TEXT("ARC_B05"))));

void StageColossi(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Data)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	auto Spawn = [&](uint8 Seat, FName Code, FVector Offset)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset,FRotator::ZeroRotator);
		Unit->Initialize(Seat,Code);
		Unit->SetMaxHealth(Seat ? Data->GetCatalog().GetUnits().FindChecked(Code).Health : 5000);
		FRealmBlockout::Dress(Unit,Data);
	};
	Spawn(1,TEXT("ARC_U14"),{-390.,0.,0.});
	Spawn(1,TEXT("ARC_U15"),{390.,0.,0.});
	Spawn(0,TEXT("FED_U01"),{390.,810.,0.});
	auto* Watch = World->SpawnActor<ARealmBuilding>(Center + FVector(0.,2000.,0.),FRotator::ZeroRotator);
	Watch->Initialize(0,TEXT("FED_B10"));
	Watch->SetMaxHealth(1450);
	FRealmBlockout::Dress(Watch,Data);
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
}

FAutoConsoleCommandWithWorld ColossusProbe(TEXT("Realm.TestColossi"),TEXT("Stage two stone bipeds near a Federation harvester"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageColossi));

TAutoConsoleVariable<int32> ColossusState(TEXT("Realm.ColossusState"),-1,TEXT("Visible field effects and private caster timers"));

void ReadColossi(UWorld* World)
{
	ColossusState.AsVariable()->Set(-1,ECVF_SetByCode);
	if (!World || World->WorldType != EWorldType::PIE)
	{
		return;
	}
	if (const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController()))
	{
		int32 State = 0;
		for (const auto& Row : Player->BattleView().Entities)
		{
			if (Row.bRemembered || FVector::Dist2D(Row.Location,FVector(-100.,-11400.,0.)) > 1400.)
			{
				continue;
			}
			if (Row.Definition == TEXT("FED_U01"))
			{
				State |= 1 | ((Row.FieldEffects & FRealmAbilityResolver::Rebuild) ? 2 : 0);
			}
			if (Row.Definition == TEXT("ARC_U14") || Row.Definition == TEXT("ARC_U15"))
			{
				const bool bTitan = Row.Definition == TEXT("ARC_U15");
				State |= bTitan ? 4 : 8;
				State |= Row.FieldSteps ? (bTitan ? 16 : 32) : 0;
				State |= Row.AbilityCooldown ? (bTitan ? 64 : 128) : 0;
				State |= (Row.FieldEffects & FRealmAbilityResolver::Law) ? (bTitan ? 256 : 512) : 0;
			}
		}
		ColossusState.AsVariable()->Set(State,ECVF_SetByCode);
	}
}

FAutoConsoleCommandWithWorld ColossusViewProbe(TEXT("Realm.ReadColossi"),TEXT("Read visible colossus status for PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&ReadColossi));

void CastColossusField(const TArray<FString>& Args, UWorld* World)
{
	if (World && World->WorldType == EWorldType::PIE && World->GetNetMode() == NM_Client
		&& Args.Num() == 1 && (Args[0] == TEXT("ARC_A14") || Args[0] == TEXT("ARC_A15")))
	{
		if (auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController()))
		{
			Player->UseAbility(FName(*Args[0]));
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs ColossusCastProbe(TEXT("Realm.CastColossusField"), TEXT("Cast the selected colossus field in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CastColossusField));

void FinishColossi(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* State = World->GetGameState<ARealmGameState>();
	if (Combat && State)
	{
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1 && (It->GetDefinitionId() == TEXT("ARC_U14") || It->GetDefinitionId() == TEXT("ARC_U15"))
				&& FVector::Dist2D(It->GetActorLocation(),FVector(-100.,-11400.,0.)) < 800.)
			{
				Combat->ScheduleImpact(0,It->GetEntityId(),5000,State->Step()+1);
			}
		}
	}
}

FAutoConsoleCommandWithWorld ColossiFinishProbe(TEXT("Realm.FinishColossi"), TEXT("Destroy the staged bipeds in sight of both seats"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&FinishColossi));

void StageArchmages(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Data)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	auto Spawn = [&](uint8 Seat, FName Code, FVector Offset)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset,FRotator::ZeroRotator);
		Unit->Initialize(Seat,Code);
		Unit->SetMaxHealth(Seat ? Data->GetCatalog().GetUnits().FindChecked(Code).Health : 5000);
		FRealmBlockout::Dress(Unit,Data);
	};
	Spawn(1,TEXT("ARC_U12"),{-350.,0.,0.});
	Spawn(1,TEXT("ARC_U13"),{350.,0.,0.});
	Spawn(0,TEXT("FED_U01"),{350.,850.,0.});
	auto* Watch = World->SpawnActor<ARealmBuilding>(Center + FVector(0.,2000.,0.),FRotator::ZeroRotator);
	Watch->Initialize(0,TEXT("FED_B10"));
	Watch->SetMaxHealth(1450);
	FRealmBlockout::Dress(Watch,Data);
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
}

FAutoConsoleCommandWithWorld ArchmageProbe(TEXT("Realm.TestArchmages"),TEXT("Stage two Arcane casters near a Federation harvester"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageArchmages));

TAutoConsoleVariable<int32> ArchmageState(TEXT("Realm.ArchmageState"),-1,TEXT("Visible bind steps and own spell cooldowns"));

void ReadArchmages(UWorld* World)
{
	ArchmageState.AsVariable()->Set(-1,ECVF_SetByCode);
	if (!World || World->WorldType != EWorldType::PIE)
	{
		return;
	}
	if (const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController()))
	{
		int32 State = 0;
		for (const auto& Row : Player->BattleView().Entities)
		{
			if (Row.bRemembered || FVector::Dist2D(Row.Location,FVector(-100.,-11400.,0.)) > 1400.)
			{
				continue;
			}
			if (Row.Definition == TEXT("FED_U01"))
			{
				State |= 256 | Row.BindSteps;
			}
			if (Row.AbilityCooldown && Row.Definition == TEXT("ARC_U12"))
			{
				State |= 512;
			}
			if (Row.AbilityCooldown && Row.Definition == TEXT("ARC_U13"))
			{
				State |= 1024;
			}
		}
		ArchmageState.AsVariable()->Set(State,ECVF_SetByCode);
	}
}

FAutoConsoleCommandWithWorld ArchmageViewProbe(TEXT("Realm.ReadArchmages"),TEXT("Read visible archmage status for PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&ReadArchmages));

TAutoConsoleVariable<int32> TaixuSample(TEXT("Realm.TaixuSample"), -1, TEXT("Per-seat Taixu cast and status flags"));

TAutoConsoleVariable<int32> EliteSample(TEXT("Realm.EliteSample"), 0, TEXT("Observed Emerald elite state in PIE"));

void EmeraldEliteProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmEmeraldElitePIE")))
	{
		return;
	}
	const FVector Center(-100., -11400., 0.);
	const FName Types[] = {TEXT("EMR_U12"), TEXT("EMR_U13"), TEXT("EMR_U14"), TEXT("EMR_U15")};
	const FName Skills[] = {NAME_None, TEXT("EMR_A13"), TEXT("EMR_A14"), TEXT("EMR_A15")};
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (Player)
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.bRemembered || Row.Owner != 1 || FVector::Dist2D(Row.Location, Center) > 1500.)
				{
					continue;
				}
				for (int32 I = 0; I < 4; ++I)
				{
					if (Row.Definition == Types[I])
					{
						Flags |= 1 << I;
						Flags |= I && Row.AbilityCooldown ? 16 << I : 0;
						Flags |= !I && Row.bConcealed ? 256 : 0;
						Flags |= I == 1 && Row.bFieldPose ? 512 : 0;
						Flags |= I == 2 && Row.CastHeading ? 1024 : 0;
						Flags |= I == 3 && Row.bFieldPose ? 2048 : 0;
						Flags |= I == 1 && Row.FieldSteps ? 4096 : 0;
						Flags |= I == 3 && Row.FieldSteps ? 8192 : 0;
					}
				}
			}
		}
		EliteSample.AsVariable()->Set(Flags, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	if (Args[0] == TEXT("Stage") || Args[0] == TEXT("Reveal"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Lines = World->GetAuthGameMode()->FindComponentByClass<URealmProductionComponent>();
		if (!Data || !Lines || !Router->Civilization.IsValid())
		{
			return;
		}
		auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(5000);
			Unit->Tags.Add(TEXT("EliteProbe"));
			FRealmBlockout::Dress(Unit, Data);
			if (Type == Types[0])
			{
				Router->Civilization->AddWoodland(Point, FVector::ForwardVector);
				Lines->OnProduced.Broadcast(Unit);
			}
		};
		if (Args[0] == TEXT("Stage"))
		{
			Spawn(1, Types[0], Center + FVector(-1275., 0., 0.));
			Spawn(0, TEXT("FED_U03"), Center + FVector(-1275., 1290., 0.));
		}
		else
		{
			for (int32 I = 0; I < 4; ++I)
			{
				const FVector Point = Center + FVector((I - 1.5) * 850., 0., 0.);
				if (I)
				{
					Spawn(1, Types[I], Point);
				}
				Spawn(0, TEXT("FED_U01"), Point + FVector(0., 495., 0.));
			}
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	auto* State = World->GetGameState<ARealmGameState>();
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("EliteProbe")) || It->GetOwnerSeat() != 1)
		{
			continue;
		}
		if (Args[0] == TEXT("Cast") && It->GetDefinitionId() != Types[0])
		{
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = Router->LastConsumed(1) + 1;
			Order.UnitIds = {It->GetEntityId()};
			Order.DefinitionId = Skills[It->GetDefinitionId() == Types[1] ? 1 : It->GetDefinitionId() == Types[2] ? 2 : 3];
			const auto Result = Router->Submit(1, Order);
			UE_LOG(LogTemp, Display, TEXT("Elite guest %s result %d"), *Order.DefinitionId.ToString(), int32(Result));
		}
		else if (Args[0] == TEXT("Destroy") && Combat && State)
		{
			Combat->ScheduleImpact(0, It->GetEntityId(), 10000, State->Step() + 1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs EliteProbeCommand(TEXT("Realm.EliteProbe"), TEXT("Exercise Emerald elites in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EmeraldEliteProbe));

TAutoConsoleVariable<int32> MountSample(TEXT("Realm.MountSample"), 0, TEXT("Observed Emerald mount state in PIE"));

void EmeraldMountProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmEmeraldMountPIE")))
	{
		return;
	}
	const FVector Center(-100., -11400., 0.);
	const FName Types[] = {TEXT("EMR_U07"), TEXT("EMR_U10"), TEXT("EMR_U11")};
	const FName Skills[] = {TEXT("EMR_A07"), TEXT("EMR_A10"), TEXT("EMR_A11")};
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (Player)
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.bRemembered || Row.Owner != 1 || FVector::Dist2D(Row.Location, Center) > 1500.)
				{
					continue;
				}
				for (int32 I = 0; I < 3; ++I)
				{
					if (Row.Definition == Types[I])
					{
						Flags |= 1 << I;
						Flags |= Row.AbilityCooldown ? 8 << I : 0;
						Flags |= !I && Row.RushSteps ? 64 : 0;
						Flags |= I == 1 && Row.Shield == 100 && Row.MobileSteps ? 128 : 0;
						Flags |= I == 2 && Row.CastHeading ? 256 : 0;
						Flags |= I == 1 && Row.Shield == 80 && Row.Health == 5000 ? 512 : 0;
						Flags |= I && Row.Location.Z != 1200. ? 1024 : 0;
					}
				}
			}
		}
		MountSample.AsVariable()->Set(Flags, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		for (int32 I = 0; I < 3; ++I)
		{
			for (int32 Seat : {0, 1})
			{
				const FVector Point = Center + FVector((I - 1) * 830., Seat ? 0. : 395., (Seat ? I > 0 : I == 1) ? 1200. : 0.);
				auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
				const FName Target(I == 1 ? TEXT("FED_U09") : TEXT("FED_U01"));
				Unit->Initialize(Seat, Seat ? Types[I] : Target);
				Unit->SetMaxHealth(5000);
				Unit->Tags.Add(TEXT("MountProbe"));
				FRealmBlockout::Dress(Unit, Data);
			}
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	auto* State = World->GetGameState<ARealmGameState>();
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("MountProbe")) || It->GetOwnerSeat() != 1)
		{
			continue;
		}
		if (Args[0] == TEXT("Cast"))
		{
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = Router->LastConsumed(1) + 1;
			Order.UnitIds = {It->GetEntityId()};
			Order.DefinitionId = Skills[It->GetDefinitionId() == Types[0] ? 0 : It->GetDefinitionId() == Types[1] ? 1 : 2];
			const auto Result = Router->Submit(1, Order);
			UE_LOG(LogTemp, Display, TEXT("Mount guest %s result %d"), *Order.DefinitionId.ToString(), int32(Result));
		}
		else if (Args[0] == TEXT("Hit") && Combat && State && It->GetDefinitionId() == Types[1])
		{
			Combat->ScheduleImpact(0, It->GetEntityId(), 20, State->Step() + 1);
		}
		else if (Args[0] == TEXT("Destroy") && Combat && State)
		{
			Combat->ScheduleImpact(0, It->GetEntityId(), 10000, State->Step() + 1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs MountProbeCommand(TEXT("Realm.MountProbe"), TEXT("Exercise Emerald mounts in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EmeraldMountProbe));

// Give the observing host real sight of a guest building and its exit before testing private cues.
bool ObserveNightSite(UWorld* World, ARealmBuilding* Site)
{
	const FVector Position = Site->GetActorLocation() + FVector(810., 280., 1200.);
	auto* Drone = World->SpawnActor<ARealmUnit>(Position, FRotator::ZeroRotator);
	if (!Drone || !Drone->Initialize(0, TEXT("FED_U09")))
	{
		return false;
	}
	Drone->SetMaxHealth(255);
	FRealmBlockout::Dress(Drone, World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData());
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->RefreshCurrent();
	return Fog->CanObserve(0, Site->GetEntityId());
}

bool PrepareNightAgeTwo(UWorld* World, const FVector& Center)
{
	auto* Lines = World->GetAuthGameMode()->FindComponentByClass<URealmProductionComponent>();
	if (!Lines)
	{
		return false;
	}
	// Advance only the prerequisite age. Both orders below use live production and normal payment.
	auto* Lab = World->SpawnActor<ARealmBuilding>(Center + FVector(4100., 0., 0.), FRotator::ZeroRotator);
	if (!Lab || !Lab->Initialize(1, TEXT("NGT_B06")))
	{
		return false;
	}
	Lab->SetMaxHealth(1350);
	if (!Lines->Queue(1, Lab->GetEntityId(), TEXT("Age2")))
	{
		return false;
	}
	for (int32 Step = 0; Step < 1200 && Lines->Age(1) == 1; ++Step)
	{
		Lines->AdvanceOneStep();
	}
	return Lines->Age(1) == 2;
}

namespace NightWingNestPIE
{
TAutoConsoleVariable<int32> Health(TEXT("Realm.NightWingNestHP"), 0, TEXT("PIE observed nest health"));
TAutoConsoleVariable<int32> Order(TEXT("Realm.NightWingNestJob"), 0, TEXT("PIE observed gargoyle job"));
TAutoConsoleVariable<int32> Steps(TEXT("Realm.NightWingNestSteps"), -1, TEXT("PIE observed paid steps"));
TAutoConsoleVariable<int32> Paused(TEXT("Realm.NightWingNestPaused"), 0, TEXT("PIE observed nest pause"));
TAutoConsoleVariable<int32> Gargoyle(TEXT("Realm.NightWingNestGargoyle"), 0, TEXT("PIE observed gargoyle ID"));
TAutoConsoleVariable<int32> Release(TEXT("Realm.NightWingNestRelease"), 0, TEXT("PIE observed release steps"));
TAutoConsoleVariable<int32> Result(TEXT("Realm.NightWingNestResult"), 0, TEXT("PIE nest probe result"));
const FVector Center(-100., -11400., 0.);
const FVector Ground = Center + FVector(0., 750., 0.);
const FVector AirExit = Ground + FVector(0., 0., 1200.);

ARealmUnit* Place(UWorld* World, uint8 Seat, FName Type, FVector Point)
{
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
	if (!Unit || !Unit->Initialize(Seat, Type))
	{
		return nullptr;
	}
	Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
	FRealmBlockout::Dress(Unit, Data);
	return Unit;
}

bool Stage(UWorld* World)
{
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B08")) : nullptr;
	if (!Spec || !FRealmPlacement::ExitPoint(*Spec, Center, true).Equals(AirExit, .1) || !PrepareNightAgeTwo(World, Center))
	{
		return false;
	}
	auto* Site = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	if (!Site || !Site->Initialize(1, Spec->Id))
	{
		return false;
	}
	Site->SetMaxHealth(Spec->Health);
	FRealmBlockout::Dress(Site, Data);
	auto* Flyer = Place(World, 1, TEXT("NGT_U11"), AirExit);
	auto* Drone = Place(World, 0, TEXT("FED_U09"), Center + FVector(610., 375., 1200.));
	if (!Flyer || !Drone || !Place(World, 1, TEXT("NGT_U01"), Ground))
	{
		return false;
	}
	Flyer->Tags.Add(TEXT("NestAirBlocker"));
	Drone->Tags.Add(TEXT("NestAirObserver"));
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->RefreshCurrent();
	return Fog->CanObserve(0, Site->GetEntityId()) && Fog->CanObserve(0, Flyer->GetEntityId());
}

bool Clear(UWorld* World)
{
	// Switch observers in one step. The blocker can hit only ground, its replacement only air.
	ARealmUnit* Flyer = nullptr;
	ARealmUnit* Drone = nullptr;
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("NestAirBlocker")))
		{
			Flyer = *It;
		}
		if (It->ActorHasTag(TEXT("NestAirObserver")))
		{
			Drone = *It;
		}
	}
	if (!Flyer || !Drone || !Flyer->GetActorLocation().Equals(AirExit, 1.)
		|| !Flyer->SetActorLocation(Center + FVector(0., -4800., 1200.))
		|| !Drone->SetActorLocation(Center + FVector(0., 4800., 1200.))
		|| !Place(World, 0, TEXT("FED_U01"), Center + FVector(610., 375., 0.)))
	{
		return false;
	}
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	return true;
}

void Read(const FRealmSeatView& View)
{
	int32 HP = 0, JobId = 0, Progress = -1, Recruit = 0, Remaining = 0;
	bool bPaused = false;
	bool bValid = true;
	for (const auto& Row : View.Entities)
	{
		if (Row.bRemembered)
		{
			continue;
		}
		if (Row.Owner == 0 && FVector::Dist2D(Row.Location, Center) < 800.)
		{
			if (Row.Definition == TEXT("FED_U09") || Row.Definition == TEXT("FED_U01"))
			{
				bValid &= Row.Health == Row.MaxHealth;
			}
		}
		if (Row.Owner != 1)
		{
			continue;
		}
		if (Row.Definition == TEXT("NGT_U10"))
		{
			bValid &= !Recruit && Row.Id && Row.Location.Equals(AirExit, 1.) && Row.Health == 287;
			Recruit = int32(Row.Id);
		}
		if (Row.Definition != TEXT("NGT_B08") || !Row.Location.Equals(Center, 1.))
		{
			continue;
		}
		bValid &= !HP && Row.MaxHealth == 1700 && (View.Seat == 0 || (View.Seat == 1 && View.Age == 2));
		HP = Row.Health;
		Remaining = Row.ExitSteps;
		if (Row.Jobs.IsEmpty())
		{
			bValid &= Row.Producing.IsNone() && !Row.Unpaid && !Row.bPaused;
			continue;
		}
		const auto& Job = Row.Jobs[0];
		bValid &= View.Seat == 1 && Row.Jobs.Num() == 1 && Job.Id && Job.Seat == 1
			&& Job.Definition == TEXT("NGT_U10") && Job.Duration == 480 && Job.Cost == 520
			&& Job.Steps >= 0 && Job.Steps <= 480 && Job.Paid == 520 * Job.Steps / 480;
		JobId = int32(Job.Id);
		Progress = Job.Steps;
		bPaused = Job.bPaused;
	}
	Health.AsVariable()->Set(HP, ECVF_SetByCode);
	Order.AsVariable()->Set(JobId, ECVF_SetByCode);
	Steps.AsVariable()->Set(Progress, ECVF_SetByCode);
	Paused.AsVariable()->Set(bPaused ? 1 : 0, ECVF_SetByCode);
	Gargoyle.AsVariable()->Set(Recruit, ECVF_SetByCode);
	Release.AsVariable()->Set(Remaining, ECVF_SetByCode);
	Result.AsVariable()->Set(bValid && !(Recruit && JobId) && (!Remaining || Recruit) ? 1 : -1, ECVF_SetByCode);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNightWingNestPIE")))
	{
		return;
	}
	Result.AsVariable()->Set(0, ECVF_SetByCode);
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			Read(Player->BattleView());
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage") || Args[0] == TEXT("Clear"))
	{
		const bool bOk = Args[0] == TEXT("Stage") ? Stage(World) : Clear(World);
		Result.AsVariable()->Set(bOk ? 1 : -1, ECVF_SetByCode);
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->OwnedIds(1))
	{
		const auto* Entity = Registry->Find(Id);
		if (!Entity || Entity->GetDefinitionId() != TEXT("NGT_B08") || !Entity->GetActorLocation().Equals(Center, 1.))
		{
			continue;
		}
		if (Args[0] == TEXT("Pause") || Args[0] == TEXT("Resume"))
		{
			auto* Lines = Mode->FindComponentByClass<URealmProductionComponent>();
			Result.AsVariable()->Set(Lines && Lines->SetPaused(1, Id, Args[0] == TEXT("Pause")) ? 1 : -1, ECVF_SetByCode);
		}
		else if (Args[0] == TEXT("Hit") || Args[0] == TEXT("Destroy"))
		{
			auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
			const int32 Damage = Args[0] == TEXT("Hit") ? 400 : 1300;
			const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
			Result.AsVariable()->Set(Combat && Combat->ScheduleImpact(0, Id, Damage, Due) ? 1 : -1, ECVF_SetByCode);
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.NightWingNestProbe"), TEXT("Verify private nest production and air lane release"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

namespace AncientTombPIE
{
TAutoConsoleVariable<int32> Health(TEXT("Realm.AncientTombHP"), 0, TEXT("PIE visible tomb health"));
TAutoConsoleVariable<int32> Order(TEXT("Realm.AncientTombJob"), 0, TEXT("PIE visible training job"));
TAutoConsoleVariable<int32> Steps(TEXT("Realm.AncientTombSteps"), -1, TEXT("PIE paid training steps"));
TAutoConsoleVariable<int32> Paused(TEXT("Realm.AncientTombPaused"), 0, TEXT("PIE training pause"));
TAutoConsoleVariable<int32> Mage(TEXT("Realm.AncientTombMage"), 0, TEXT("PIE visible ground recruit"));
TAutoConsoleVariable<int32> Dragon(TEXT("Realm.AncientTombDragon"), 0, TEXT("PIE visible air recruit"));
TAutoConsoleVariable<int32> Release(TEXT("Realm.AncientTombRelease"), 0, TEXT("PIE deployment countdown"));
TAutoConsoleVariable<int32> Air(TEXT("Realm.AncientTombAir"), 0, TEXT("PIE witnessed air release"));
TAutoConsoleVariable<int32> Result(TEXT("Realm.AncientTombResult"), 0, TEXT("PIE tomb probe result"));
const FVector Center(-100., -11400., 0.);
const FVector Ground = Center + FVector(0., 750., 0.);
const FVector Sky = Ground + FVector(0., 0., 1200.);

bool Stage(UWorld* World)
{
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode->FindComponentByClass<URealmProductionComponent>();
	auto* Harvest = Mode->FindComponentByClass<URealmHarvestComponent>();
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B11")) : nullptr;
	if (!Spec || !Lines || !Harvest || !Harvest->GetEconomy(1)
		|| !FRealmPlacement::ExitPoint(*Spec, Center).Equals(Ground, .1)
		|| !FRealmPlacement::ExitPoint(*Spec, Center, true).Equals(Sky, .1))
	{
		return false;
	}
	auto Build = [&](FName Type, FVector Offset) -> ARealmBuilding*
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Center + Offset, FRotator::ZeroRotator);
		if (!Site || !Site->Initialize(1, Type))
		{
			return nullptr;
		}
		Site->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(Type).Health);
		FRealmBlockout::Dress(Site, Data);
		return Site;
	};
	auto* Lab = Build(TEXT("NGT_B06"), {4400., 0., 0.});
	if (!Lab || !Build(TEXT("NGT_B07"), {4400., -1500., 0.}))
	{
		return false;
	}
	Harvest->GetEconomy(1)->Refund(7000);
	for (const auto* Key : {TEXT("Age2"), TEXT("Age3")})
	{
		if (!Lines->Queue(1, Lab->GetEntityId(), FName(Key)))
		{
			return false;
		}
		for (int32 I = 0; I < 1800 && !Lines->GetJobs(Lab->GetEntityId()).IsEmpty(); ++I)
		{
			Lines->AdvanceOneStep();
		}
	}
	auto* Tomb = Build(TEXT("NGT_B11"), FVector::ZeroVector);
	if (Lines->Age(1) != 3 || !Tomb || !Build(TEXT("NGT_B12"), {4400., 1500., 0.}))
	{
		return false;
	}
	auto* Cart = NightWingNestPIE::Place(World, 1, TEXT("NGT_U01"), Ground);
	auto* Gargoyle = NightWingNestPIE::Place(World, 1, TEXT("NGT_U10"), Sky);
	auto* Witness = NightWingNestPIE::Place(World, 0, TEXT("FED_U01"), Center + FVector(610., 375., 0.));
	if (!Cart || !Gargoyle || !Witness)
	{
		return false;
	}
	Cart->Tags.Add(TEXT("TombGroundBlocker"));
	Gargoyle->Tags.Add(TEXT("TombAirBlocker"));
	// A concealed observer sees both exits without drawing fire from either recruit.
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->SetConcealed(Witness->GetEntityId(), true);
	Fog->RefreshCurrent();
	return Fog->CanObserve(0, Tomb->GetEntityId()) && Fog->CanObserve(0, Cart->GetEntityId())
		&& Fog->CanObserve(0, Gargoyle->GetEntityId()) && !Fog->CanObserve(1, Witness->GetEntityId());
}

bool Act(UWorld* World, const FString& Action)
{
	if (Action == TEXT("Stage"))
	{
		return Stage(World);
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Mode = World->GetAuthGameMode();
	for (uint32 Id : Registry->OwnedIds(1))
	{
		auto* Entity = Registry->Find(Id);
		if (!Entity)
		{
			continue;
		}
		if ((Action == TEXT("Ground") && Entity->ActorHasTag(TEXT("TombGroundBlocker")))
			|| (Action == TEXT("Sky") && Entity->ActorHasTag(TEXT("TombAirBlocker"))))
		{
			const FVector Start = Action == TEXT("Ground") ? Ground : Sky;
			if (!Entity->GetActorLocation().Equals(Start, 1.) || !Entity->SetActorLocation(Start + FVector(3500., 0., 0.)))
			{
				return false;
			}
			World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			return true;
		}
		if (Entity->GetDefinitionId() != TEXT("NGT_B11") || !Entity->GetActorLocation().Equals(Center, 1.))
		{
			continue;
		}
		auto* Lines = Mode->FindComponentByClass<URealmProductionComponent>();
		if (Action == TEXT("Pause") || Action == TEXT("Resume"))
		{
			return Lines && Lines->SetPaused(1, Id, Action == TEXT("Pause"));
		}
		if (Action == TEXT("Advance") && Lines)
		{
			// Skip only the middle of a real player order. Observe its last three seconds in live play.
			const auto& Jobs = Lines->GetJobs(Id);
			if (Jobs.Num() != 1 || Jobs[0].bPaused || Jobs[0].Steps >= 60)
			{
				return false;
			}
			const int32 Goal = Jobs[0].Duration - 60;
			const int32 Count = Goal - Jobs[0].Steps;
			for (int32 I = 0; I < Count; ++I)
			{
				Lines->AdvanceOneStep();
			}
			const auto& After = Lines->GetJobs(Id);
			return After.Num() == 1 && After[0].Steps == Goal;
		}
		if (Action == TEXT("Hit") || Action == TEXT("Destroy"))
		{
			auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
			const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
			return Combat && Combat->ScheduleImpact(0, Id, Action == TEXT("Hit") ? 400 : 1900, Due);
		}
	}
	return false;
}

bool Read(const FRealmSeatView& View)
{
	int32 HP = 0, JobId = 0, Progress = -1, GroundId = 0, AirId = 0, Remaining = 0;
	bool bPaused = false, bFlying = false, bValid = true, bDragonOrder = false;
	for (const auto& Row : View.Entities)
	{
		if (Row.bRemembered)
		{
			continue;
		}
		if (Row.Owner == 0 && Row.Definition == TEXT("FED_U01") && FVector::Dist2D(Row.Location, Center) < 800.)
		{
			bValid &= View.Seat == 0 && Row.bConcealed && Row.Health == 340;
		}
		if (Row.Owner != 1)
		{
			continue;
		}
		if (Row.Definition == TEXT("NGT_U13"))
		{
			bValid &= !GroundId && Row.Id && Row.Location.Equals(Ground, 1.) && Row.Health == 332;
			GroundId = int32(Row.Id);
		}
		if (Row.Definition == TEXT("NGT_U15"))
		{
			bValid &= !AirId && Row.Id && Row.Location.Equals(Sky, 1.) && Row.Health == 2639;
			AirId = int32(Row.Id);
		}
		if (Row.Definition != TEXT("NGT_B11") || !Row.Location.Equals(Center, 1.))
		{
			continue;
		}
		bValid &= !HP && Row.MaxHealth == 2300 && (View.Seat == 0 || (View.Seat == 1 && View.Age == 3));
		HP = Row.Health;
		Remaining = Row.ExitSteps;
		bFlying = Row.bAirExit;
		if (Row.Jobs.IsEmpty())
		{
			bValid &= Row.Producing.IsNone() && !Row.Unpaid && !Row.bPaused;
			continue;
		}
		const auto& Job = Row.Jobs[0];
		bDragonOrder = Job.Definition == TEXT("NGT_U15");
		bValid &= View.Seat == 1 && Row.Jobs.Num() == 1 && Job.Id && Job.Seat == 1
			&& (bDragonOrder || Job.Definition == TEXT("NGT_U13")) && Job.Duration == (bDragonOrder ? 1700 : 640)
			&& Job.Cost == (bDragonOrder ? 2520 : 665) && Job.Steps >= 0 && Job.Steps <= Job.Duration
			&& Job.Paid == Job.Cost * Job.Steps / Job.Duration;
		JobId = int32(Job.Id);
		Progress = Job.Steps;
		bPaused = Job.bPaused;
	}
	Health.AsVariable()->Set(HP, ECVF_SetByCode);
	Order.AsVariable()->Set(JobId, ECVF_SetByCode);
	Steps.AsVariable()->Set(Progress, ECVF_SetByCode);
	Paused.AsVariable()->Set(bPaused ? 1 : 0, ECVF_SetByCode);
	Mage.AsVariable()->Set(GroundId, ECVF_SetByCode);
	Dragon.AsVariable()->Set(AirId, ECVF_SetByCode);
	Release.AsVariable()->Set(Remaining, ECVF_SetByCode);
	Air.AsVariable()->Set(bFlying ? 1 : 0, ECVF_SetByCode);
	return bValid && (!JobId || (!AirId && bDragonOrder == bool(GroundId)))
		&& (Remaining ? Remaining <= 24 && GroundId && bFlying == bool(AirId) : !bFlying);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmAncientTombPIE")))
	{
		return;
	}
	bool bOk = false;
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>();
		bOk = Player && Read(Player->BattleView());
	}
	else if (World->GetNetMode() == NM_ListenServer)
	{
		bOk = Act(World, Args[0]);
	}
	Result.AsVariable()->Set(bOk ? 1 : -1, ECVF_SetByCode);
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.AncientTombProbe"), TEXT("PIE tomb production and separate exits"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

namespace BlackIronFoundryPIE
{
TAutoConsoleVariable<int32> Health(TEXT("Realm.BlackIronFoundryHP"), 0, TEXT("PIE observed foundry health"));
TAutoConsoleVariable<int32> Order(TEXT("Realm.BlackIronFoundryJob"), 0, TEXT("PIE observed cavalry job"));
TAutoConsoleVariable<int32> Steps(TEXT("Realm.BlackIronFoundrySteps"), -1, TEXT("PIE observed casting steps"));
TAutoConsoleVariable<int32> Paused(TEXT("Realm.BlackIronFoundryPaused"), 0, TEXT("PIE observed casting pause"));
TAutoConsoleVariable<int32> Rider(TEXT("Realm.BlackIronFoundryRider"), 0, TEXT("PIE observed cavalry ID"));
TAutoConsoleVariable<int32> Result(TEXT("Realm.BlackIronFoundryResult"), 0, TEXT("PIE foundry probe result"));
const FVector Center(-100., -11400., 0.);
const FVector Exit = Center + FVector(0., 650., 0.);

bool Stage(UWorld* World)
{
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	const auto* Spec = Data ? Data->GetCatalog().FindBuilding(TEXT("NGT_B07")) : nullptr;
	if (!Spec || !FRealmPlacement::ExitPoint(*Spec, Center).Equals(Exit, .1) || !PrepareNightAgeTwo(World, Center))
	{
		return false;
	}

	auto* Site = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	auto* Cart = World->SpawnActor<ARealmUnit>(Exit, FRotator::ZeroRotator);
	if (!Site || !Cart || !Site->Initialize(1, Spec->Id) || !Cart->Initialize(1, TEXT("NGT_U01")))
	{
		return false;
	}
	Site->SetMaxHealth(Spec->Health);
	Cart->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("NGT_U01")).Health);
	Cart->Tags.Add(TEXT("BlackIronCartProbe"));
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Cart, Data);
	return ObserveNightSite(World, Site);
}

void Read(const FRealmSeatView& View)
{
	int32 HP = 0, JobId = 0, Progress = -1, Recruit = 0;
	bool bPaused = false;
	bool bValid = true;
	for (const auto& Row : View.Entities)
	{
		if (Row.Owner != 1 || Row.bRemembered)
		{
			continue;
		}
		if (Row.Definition == TEXT("NGT_U07"))
		{
			bValid &= !Recruit && Row.Id && Row.Location.Equals(Exit, 1.);
			Recruit = int32(Row.Id);
		}
		if (Row.Definition != TEXT("NGT_B07") || !Row.Location.Equals(Center, 1.))
		{
			continue;
		}
		bValid &= !HP && Row.MaxHealth == 2100 && (View.Seat == 0 || (View.Seat == 1 && View.Age == 2));
		HP = Row.Health;
		if (Row.Jobs.IsEmpty())
		{
			bValid &= Row.Producing.IsNone() && !Row.Unpaid && !Row.bPaused;
			continue;
		}
		const auto& Job = Row.Jobs[0];
		bValid &= View.Seat == 1 && Row.Jobs.Num() == 1 && Job.Id && Job.Seat == 1
			&& Job.Definition == TEXT("NGT_U07") && Job.Duration == 280 && Job.Cost == 260
			&& Job.Steps >= 0 && Job.Steps <= 280 && Job.Paid == 260 * Job.Steps / 280;
		JobId = int32(Job.Id);
		Progress = Job.Steps;
		bPaused = Job.bPaused;
	}
	Health.AsVariable()->Set(HP, ECVF_SetByCode);
	Order.AsVariable()->Set(JobId, ECVF_SetByCode);
	Steps.AsVariable()->Set(Progress, ECVF_SetByCode);
	Paused.AsVariable()->Set(bPaused ? 1 : 0, ECVF_SetByCode);
	Rider.AsVariable()->Set(Recruit, ECVF_SetByCode);
	Result.AsVariable()->Set(bValid && !(Recruit && JobId) ? 1 : -1, ECVF_SetByCode);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmBlackIronFoundryPIE")))
	{
		return;
	}
	Result.AsVariable()->Set(0, ECVF_SetByCode);
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			Read(Player->BattleView());
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		Result.AsVariable()->Set(Stage(World) ? 1 : -1, ECVF_SetByCode);
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->OwnedIds(1))
	{
		auto* Entity = Registry->Find(Id);
		if (Args[0] == TEXT("Clear") && Entity && Entity->ActorHasTag(TEXT("BlackIronCartProbe")))
		{
			const bool bMoved = Entity->GetActorLocation().Equals(Exit, 1.)
				&& Entity->SetActorLocation(Center + FVector(0., 1600., 0.));
			Result.AsVariable()->Set(bMoved ? 1 : -1, ECVF_SetByCode);
			return;
		}
		if (!Entity || Entity->GetDefinitionId() != TEXT("NGT_B07") || !Entity->GetActorLocation().Equals(Center, 1.))
		{
			continue;
		}
		if (Args[0] == TEXT("Pause") || Args[0] == TEXT("Resume"))
		{
			auto* Lines = Mode->FindComponentByClass<URealmProductionComponent>();
			Result.AsVariable()->Set(Lines && Lines->SetPaused(1, Id, Args[0] == TEXT("Pause")) ? 1 : -1, ECVF_SetByCode);
			return;
		}
		if (Args[0] == TEXT("Hit") || Args[0] == TEXT("Destroy"))
		{
			auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
			const int32 Damage = Args[0] == TEXT("Hit") ? 400 : 1700;
			const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
			Result.AsVariable()->Set(Combat && Combat->ScheduleImpact(0, Id, Damage, Due) ? 1 : -1, ECVF_SetByCode);
			return;
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.BlackIronFoundryProbe"), TEXT("Verify casting privacy and witnessed cavalry release"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

namespace MemoryGalleryPIE
{
TAutoConsoleVariable<int32> Health(TEXT("Realm.MemoryGalleryHP"), 0, TEXT("PIE visible gallery health"));
TAutoConsoleVariable<int32> JobId(TEXT("Realm.MemoryGalleryJob"), 0, TEXT("PIE visible research order"));
TAutoConsoleVariable<int32> Steps(TEXT("Realm.MemoryGallerySteps"), -1, TEXT("PIE visible research progress"));
TAutoConsoleVariable<int32> Paused(TEXT("Realm.MemoryGalleryPaused"), 0, TEXT("PIE visible research pause"));
TAutoConsoleVariable<int32> Result(TEXT("Realm.MemoryGalleryResult"), 0, TEXT("PIE gallery probe result"));
const FVector Center(0., -11500., 0.);

void Read(const FRealmSeatView& View)
{
	const bool bOwner = View.Seat == 1;
	bool bValid = View.Technologies.IsEmpty() || (bOwner && View.Technologies.Num() == 1
		&& View.Technologies[0] == TEXT("NGT_T01"));
	int32 HP = 0, Id = 0, Progress = -1;
	bool bPaused = false;
	for (const auto& Row : View.Entities)
	{
		if (Row.bRemembered || Row.Definition != TEXT("NGT_B06") || !Row.Location.Equals(Center, 1.))
		{
			continue;
		}
		bValid &= !HP && Row.Owner == 1 && Row.MaxHealth == 1350;
		HP = Row.Health;
		if (Row.Jobs.IsEmpty())
		{
			bValid &= !Row.Unpaid && !Row.bPaused && Row.Producing.IsNone();
			continue;
		}
		const auto& Job = Row.Jobs[0];
		bValid &= bOwner && View.Technologies.IsEmpty() && Row.Jobs.Num() == 1 && Job.Id && Job.Seat == 1
			&& Job.Definition == TEXT("NGT_T01") && Job.Duration == 400 && Job.Cost == 250
			&& Job.Steps >= 0 && Job.Steps < 400 && Job.Paid == 250 * Job.Steps / 400;
		Id = int32(Job.Id);
		Progress = Job.Steps;
		bPaused = Job.bPaused;
	}
	Health.AsVariable()->Set(HP, ECVF_SetByCode);
	JobId.AsVariable()->Set(Id, ECVF_SetByCode);
	Steps.AsVariable()->Set(Progress, ECVF_SetByCode);
	Paused.AsVariable()->Set(bPaused ? 1 : 0, ECVF_SetByCode);
	Result.AsVariable()->Set(bValid ? 1 : -1, ECVF_SetByCode);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmMemoryGalleryPIE")))
	{
		return;
	}
	Result.AsVariable()->Set(0, ECVF_SetByCode);
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			Read(Player->BattleView());
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		auto* Site = World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
		if (Data && Site && Site->Initialize(1, TEXT("NGT_B06")))
		{
			Site->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B06")).Health);
			FRealmBlockout::Dress(Site, Data);
			Result.AsVariable()->Set(ObserveNightSite(World, Site) ? 1 : -1, ECVF_SetByCode);
		}
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->OwnedIds(1))
	{
		const auto* Site = Registry->Find(Id);
		if (!Site || Site->GetDefinitionId() != TEXT("NGT_B06") || !Site->GetActorLocation().Equals(Center, 1.))
		{
			continue;
		}
		if (Args[0] == TEXT("Pause") || Args[0] == TEXT("Resume"))
		{
			auto* Lines = Mode->FindComponentByClass<URealmProductionComponent>();
			Result.AsVariable()->Set(Lines && Lines->SetPaused(1, Id, Args[0] == TEXT("Pause")) ? 1 : -1, ECVF_SetByCode);
		}
		else if (Args[0] == TEXT("Hit") || Args[0] == TEXT("Destroy"))
		{
			auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
			const int32 Damage = Args[0] == TEXT("Hit") ? 400 : 950;
			const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
			Result.AsVariable()->Set(Combat && Combat->ScheduleImpact(0, Id, Damage, Due) ? 1 : -1, ECVF_SetByCode);
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.MemoryGalleryProbe"), TEXT("Check private gallery research in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

namespace SoulPalacePIE
{
TAutoConsoleVariable<int32> Health(TEXT("Realm.SoulPalaceHP"), 0, TEXT("PIE visible palace health"));
TAutoConsoleVariable<int32> Cooldown(TEXT("Realm.SoulPalaceCooldown"), 0, TEXT("PIE palace charge"));
TAutoConsoleVariable<int32> Stored(TEXT("Realm.SoulPalaceStored"), 0, TEXT("PIE owner stored souls"));
TAutoConsoleVariable<int32> Queued(TEXT("Realm.SoulPalaceQueued"), 0, TEXT("PIE owner reform queue"));
TAutoConsoleVariable<int32> Progress(TEXT("Realm.SoulPalaceProgress"), -1, TEXT("PIE first job paid steps"));
TAutoConsoleVariable<int32> Pages(TEXT("Realm.SoulPalacePages"), 0, TEXT("PIE witnessed book animation"));
TAutoConsoleVariable<int32> Seals(TEXT("Realm.SoulPalaceSeals"), 0, TEXT("PIE owner batch size"));
TAutoConsoleVariable<int32> Soldier(TEXT("Realm.SoulPalaceSoldier"), 0, TEXT("PIE visible reformed soldier"));
TAutoConsoleVariable<int32> Result(TEXT("Realm.SoulPalaceResult"), 0, TEXT("PIE palace probe result"));
const FVector Center(-100., -11400., 0.);
const FVector Tower = Center + FVector(1300., 0., 0.);
const FVector Exit = Tower + FVector(0., 550., 0.);

bool Stage(UWorld* World, FRealmSoulLedger& Souls)
{
	const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
	if (!Data)
	{
		return false;
	}
	auto Build = [&](FName Type, FVector Position) -> ARealmBuilding*
	{
		auto* Site = World->SpawnActor<ARealmBuilding>(Position, FRotator::ZeroRotator);
		if (!Site || !Site->Initialize(1, Type))
		{
			return nullptr;
		}
		Site->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(Type).Health);
		FRealmBlockout::Dress(Site, Data);
		Souls.RegisterSite(Site, false);
		return Site;
	};
	auto* Palace = Build(TEXT("NGT_B12"), Center);
	auto* Library = Build(TEXT("NGT_B04"), Tower);
	auto* Drone = NightWingNestPIE::Place(World, 0, TEXT("FED_U09"), Center + FVector(650., 600., 1200.));
	if (!Palace || !Library || !Drone || Souls.Cooldown(Palace->GetEntityId()) != 3600)
	{
		return false;
	}
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->RefreshCurrent();
	return Fog->CanObserve(0, Palace->GetEntityId()) && Fog->CanObserve(0, Library->GetEntityId());
}

bool Act(UWorld* World, const FString& Action)
{
	auto* Mode = World->GetAuthGameMode();
	auto* Civ = Mode->FindComponentByClass<URealmCivilizationComponent>();
	if (!Civ)
	{
		return false;
	}
	auto& Souls = Civ->Souls;
	if (Action == TEXT("Stage"))
	{
		return Stage(World, Souls);
	}
	auto* Combat = Mode->FindComponentByClass<URealmCombatComponent>();
	const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
	if (Action == TEXT("Casualties"))
	{
		for (int32 I = 0; I < 6; ++I)
		{
			auto* Unit = NightWingNestPIE::Place(World, 1, TEXT("NGT_U03"), Tower + FVector(740., 240. * I - 600., 0.));
			if (!Unit || !Combat || !Combat->ScheduleImpact(0, Unit->GetEntityId(), 1000, Due))
			{
				return false;
			}
		}
		return true;
	}
	if (Action == TEXT("Collect"))
	{
		int32 Lamps = 0;
		int32 Survivors = 0;
		auto* Entities = World->GetSubsystem<URealmEntityRegistry>();
		for (uint32 Id : Entities->OwnedIds(1))
		{
			const auto* Subject = Entities->Find(Id);
			if (Subject && FVector::DistSquared2D(Subject->GetActorLocation(), Tower) < FMath::Square(1600.))
			{
				Lamps += Subject->IsA<ARealmSoulLamp>();
				Survivors += Subject->GetDefinitionId() == TEXT("NGT_U03");
			}
		}
		UE_LOG(LogTemp, Display, TEXT("GARDEN palace casualties survivors %d lamps %d stored %d"), Survivors, Lamps, Souls.Stored(1).Num());
		if (Survivors || Lamps + Souls.Stored(1).Num() != 6)
		{
			return false;
		}
		// Advance only the slow collection period. The guest must issue the actual cast.
		for (int32 I = 0; I < 240; ++I)
		{
			Souls.AdvanceOneStep();
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return Souls.Stored(1).Num() == 6;
	}
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->OwnedIds(1))
	{
		const auto* Site = Registry->Find(Id);
		if (!Site || Site->GetDefinitionId() != TEXT("NGT_B12") || !Site->GetActorLocation().Equals(Center, 1.))
		{
			continue;
		}
		if (Action == TEXT("Hit") || Action == TEXT("Destroy"))
		{
			return Combat && Combat->ScheduleImpact(0, Id, Action == TEXT("Hit") ? 400 : 2100, Due);
		}
		// Stop one second before each threshold and let the live server cross it.
		const int32 Goal = Action == TEXT("First") ? 2420 : Action == TEXT("Second") ? 1220 : Action == TEXT("Ready") ? 20 : 0;
		const int32 Skip = Souls.Cooldown(Id) - Goal;
		if (!Goal || Skip <= 0)
		{
			return false;
		}
		for (int32 I = 0; I < Skip; ++I)
		{
			Souls.AdvanceOneStep();
		}
		return Souls.Cooldown(Id) == Goal;
	}
	return false;
}

bool Read(const FRealmSeatView& View)
{
	const bool bOwner = View.Seat == 1;
	int32 HP = 0, Charge = 0, Count = 0, Steps = -1, Remaining = 0, Stamps = 0, Recruit = 0;
	bool bValid = bOwner || View.Souls.IsEmpty();
	bool bTower = false;
	uint32 LastDeath = 0;
	for (const auto& Row : View.Entities)
	{
		if (Row.bRemembered || Row.Owner != 1)
		{
			continue;
		}
		if (Row.Definition == TEXT("NGT_B12") && Row.Location.Equals(Center, 1.))
		{
			bValid &= !HP && Row.MaxHealth == 2500 && Row.Jobs.IsEmpty();
			HP = Row.Health;
			Charge = Row.AbilityCooldown;
			Remaining = Row.TowerCue.PalaceSteps;
			Stamps = Row.TowerCue.SealCount;
			bValid &= Charge >= 0 && Charge <= 3600 && Remaining <= 48 && Stamps <= 5
				&& (bOwner ? (Stamps > 0) == (Remaining > 0) : !Stamps && !Charge);
		}
		if (Row.Definition == TEXT("NGT_B04") && Row.Location.Equals(Tower, 1.))
		{
			bTower = true;
			bValid &= bOwner || (Row.Jobs.IsEmpty() && !Row.AbilityCooldown && Row.Producing.IsNone() && !Row.Unpaid);
			Count = Row.Jobs.Num();
			for (const auto& Job : Row.Jobs)
			{
				bValid &= Job.Id && Job.DeathId > LastDeath && Job.Definition == TEXT("NGT_U03") && Job.Seat == 1
					&& Job.bAccelerated && Job.Cost == 54 && Job.Duration == 50 && Job.Steps >= 0 && Job.Steps <= 50
					&& Job.Paid == 54 * Job.Steps / 50 && (!LastDeath || Job.Steps == 0);
				if (!LastDeath)
				{
					Steps = Job.Steps;
				}
				LastDeath = Job.DeathId;
			}
		}
		if (Row.Definition == TEXT("NGT_U03") && Row.Location.Equals(Exit, 1.))
		{
			bValid &= !Recruit && Row.Health == 123;
			Recruit = int32(Row.Id);
		}
	}
	for (const auto& Entry : View.Souls)
	{
		bValid &= Entry.Definition == TEXT("NGT_U03") && Entry.DeathId > LastDeath;
		LastDeath = Entry.DeathId;
	}
	Health.AsVariable()->Set(HP, ECVF_SetByCode);
	Cooldown.AsVariable()->Set(Charge, ECVF_SetByCode);
	Stored.AsVariable()->Set(View.Souls.Num(), ECVF_SetByCode);
	Queued.AsVariable()->Set(Count, ECVF_SetByCode);
	Progress.AsVariable()->Set(Steps, ECVF_SetByCode);
	Pages.AsVariable()->Set(Remaining, ECVF_SetByCode);
	Seals.AsVariable()->Set(Stamps, ECVF_SetByCode);
	Soldier.AsVariable()->Set(Recruit, ECVF_SetByCode);
	return bValid && (!HP || bTower);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmSoulPalacePIE")))
	{
		return;
	}
	auto* Player = World->GetFirstPlayerController<ARealmPlayerController>();
	bool bOk = false;
	if (Args[0] == TEXT("Read"))
	{
		bOk = Player && Read(Player->BattleView());
	}
	else if (Args[0] == TEXT("Cast"))
	{
		bOk = Player && World->GetNetMode() == NM_Client && Player->GetSeatId() == 1
			&& Player->UseAbility(TEXT("NGT_A17")) == ERealmOrderResult::Pending;
	}
	else if (World->GetNetMode() == NM_ListenServer)
	{
		bOk = Act(World, Args[0]);
	}
	Result.AsVariable()->Set(bOk ? 1 : -1, ECVF_SetByCode);
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.SoulPalaceProbe"), TEXT("PIE witnessed palace cast and private batch"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

namespace NameTowerPIE
{
TAutoConsoleVariable<int32> Health(TEXT("Realm.NameTowerHP"), 0, TEXT("PIE observed tower health"));
TAutoConsoleVariable<int32> Cooldown(TEXT("Realm.NameTowerCooldown"), 0, TEXT("PIE owner collection cooldown"));
TAutoConsoleVariable<int32> Stored(TEXT("Realm.NameTowerStored"), 0, TEXT("PIE recovered soul ID"));
TAutoConsoleVariable<int32> Queued(TEXT("Realm.NameTowerQueued"), 0, TEXT("PIE queued soul ID"));
TAutoConsoleVariable<int32> Steps(TEXT("Realm.NameTowerSteps"), -1, TEXT("PIE observed reform steps"));
TAutoConsoleVariable<int32> Lamps(TEXT("Realm.NameTowerLamps"), 0, TEXT("PIE visible ground lamps"));
TAutoConsoleVariable<int32> Soldier(TEXT("Realm.NameTowerSoldier"), 0, TEXT("PIE visible infantry ID"));
TAutoConsoleVariable<int32> Result(TEXT("Realm.NameTowerResult"), 0, TEXT("PIE probe result or casualty ID"));

void Read(const FRealmSeatView& View)
{
	const bool bOwner = View.Seat == 1;
	bool bValid = View.Souls.IsEmpty() || (bOwner && View.Souls.Num() == 1 && View.Souls[0].DeathId
		&& View.Souls[0].Definition == TEXT("NGT_U03"));
	int32 HP = 0, Wait = 0, JobSteps = -1, LampCount = 0;
	uint32 RecruitId = 0, QueuedId = 0;
	for (const auto& Row : View.Entities)
	{
		if (Row.Owner != 1 || Row.bRemembered)
		{
			continue;
		}
		if (Row.Definition == TEXT("SoulLamp"))
		{
			bValid &= Row.LampSteps > 0 && Row.LampSteps <= 600;
			++LampCount;
		}
		else if (Row.Definition == TEXT("NGT_U03"))
		{
			bValid &= !RecruitId && Row.Id != 0;
			RecruitId = Row.Id;
		}
		else if (Row.Definition == TEXT("NGT_B04"))
		{
			bValid &= !HP && Row.MaxHealth == 950 && (bOwner || !Row.AbilityCooldown);
			HP = Row.Health;
			Wait = Row.AbilityCooldown;
			if (Row.Jobs.IsEmpty())
			{
				bValid &= Row.Producing.IsNone() && !Row.Unpaid && !Row.bPaused;
				continue;
			}
			const auto& Job = Row.Jobs[0];
			bValid &= bOwner && View.Souls.IsEmpty() && Row.Jobs.Num() == 1 && Job.Seat == 1 && Job.DeathId
				&& Job.Definition == TEXT("NGT_U03") && !Job.bAccelerated && Job.Cost == 54 && Job.Duration == 100
				&& Job.Steps >= 0 && Job.Steps <= 100 && Job.Paid == 54 * Job.Steps / 100;
			QueuedId = Job.DeathId;
			JobSteps = Job.Steps;
		}
	}
	Health.AsVariable()->Set(HP, ECVF_SetByCode);
	Cooldown.AsVariable()->Set(Wait, ECVF_SetByCode);
	Stored.AsVariable()->Set(View.Souls.IsEmpty() ? 0 : int32(View.Souls[0].DeathId), ECVF_SetByCode);
	Queued.AsVariable()->Set(int32(QueuedId), ECVF_SetByCode);
	Steps.AsVariable()->Set(JobSteps, ECVF_SetByCode);
	Lamps.AsVariable()->Set(LampCount, ECVF_SetByCode);
	Soldier.AsVariable()->Set(int32(RecruitId), ECVF_SetByCode);
	Result.AsVariable()->Set(bValid ? 1 : -1, ECVF_SetByCode);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNameTowerPIE")))
	{
		return;
	}
	Result.AsVariable()->Set(0, ECVF_SetByCode);
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			Read(Player->BattleView());
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("NGT_B04"))
		{
			continue;
		}
		if (Args[0] == TEXT("Observe"))
		{
			Result.AsVariable()->Set(ObserveNightSite(World, *It) ? 1 : -1, ECVF_SetByCode);
			return;
		}
		auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
		if (!Combat || !Fog->CanObserve(0, It->GetEntityId()))
		{
			return;
		}
		if (Args[0] == TEXT("Casualty"))
		{
			// One combat death in range of the live tower. Its regular scan must claim the lamp.
			const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
			const FVector At = It->GetActorLocation() + FVector(650., 450., 0.);
			auto* Unit = World->SpawnActor<ARealmUnit>(At, FRotator::ZeroRotator);
			if (Unit && Unit->Initialize(1, TEXT("NGT_U03")))
			{
				Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("NGT_U03")).Health);
				FRealmBlockout::Dress(Unit, Data);
				Fog->RefreshCurrent();
				const uint32 Id = Unit->GetEntityId();
				Result.AsVariable()->Set(Combat->ScheduleImpact(0, Id, 1000, Due) ? int32(Id) : -1, ECVF_SetByCode);
			}
		}
		else if (Args[0] == TEXT("Hit") || Args[0] == TEXT("Destroy"))
		{
			const int32 Damage = Args[0] == TEXT("Hit") ? 400 : 550;
			Result.AsVariable()->Set(Combat->ScheduleImpact(0, It->GetEntityId(), Damage, Due) ? 1 : -1, ECVF_SetByCode);
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.NameTowerProbe"), TEXT("Verify soul recovery, private reform and public release in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

namespace NightGraveyardPIE
{
TAutoConsoleVariable<int32> Health(TEXT("Realm.GraveyardHP"), 0, TEXT("PIE observed graveyard health"));
TAutoConsoleVariable<int32> Remaining(TEXT("Realm.GraveyardLeft"), -1, TEXT("PIE training steps remaining, -1 if no visible job"));
TAutoConsoleVariable<int32> Result(TEXT("Realm.GraveyardResult"), 0, TEXT("PIE graveyard command or privacy check"));

void Read(const FRealmSeatView& View)
{
	int32 HP = 0, Left = -1;
	bool bValid = true;
	for (const auto& Row : View.Entities)
	{
		if (Row.Definition != TEXT("NGT_B03") || Row.bRemembered)
		{
			continue;
		}
		bValid &= !HP && Row.Owner == 1 && Row.MaxHealth == 1100;
		HP = Row.Health;
		if (Row.Jobs.IsEmpty())
		{
			bValid &= Row.Producing.IsNone() && !Row.Unpaid && !Row.bPaused;
			continue;
		}
		const auto& Job = Row.Jobs[0];
		bValid &= View.Seat == Row.Owner && Row.Jobs.Num() == 1 && Job.Seat == 1 && Job.Definition == TEXT("NGT_U03")
			&& Job.Cost == 90 && Job.Duration == 120 && Job.Steps >= 0 && Job.Steps <= Job.Duration
			&& Job.Paid == Job.Cost * Job.Steps / Job.Duration;
		Left = Job.Duration - Job.Steps;
	}
	Health.AsVariable()->Set(HP, ECVF_SetByCode);
	Remaining.AsVariable()->Set(Left, ECVF_SetByCode);
	Result.AsVariable()->Set(bValid ? 1 : -1, ECVF_SetByCode);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNightGraveyardPIE")))
	{
		return;
	}
	Result.AsVariable()->Set(0, ECVF_SetByCode);
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			Read(Player->BattleView());
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("NGT_B03"))
		{
			continue;
		}
		bool bOK = false;
		if (Args[0] == TEXT("Observe"))
		{
			const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
			const auto* Spec = Data->GetCatalog().FindBuilding(It->GetDefinitionId());
			bOK = Spec && Spec->Grid == FIntPoint(4, 3)
				&& FRealmPlacement::ExitPoint(*Spec, FVector::ZeroVector).Equals(FVector(0., 550., 0.), .1)
				&& ObserveNightSite(World, *It);
		}
		else if (Args[0] == TEXT("Hit") || Args[0] == TEXT("Destroy"))
		{
			const uint32 Id = It->GetEntityId();
			const int32 Damage = Args[0] == TEXT("Hit") ? 500 : 600;
			auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
			bOK = World->GetSubsystem<URealmFogOfWarSubsystem>()->CanObserve(0, Id) && Combat
				&& Combat->ScheduleImpact(0, Id, Damage, World->GetGameState<ARealmGameState>()->Step() + 1);
		}
		Result.AsVariable()->Set(bOK ? 1 : -1, ECVF_SetByCode);
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.NightGraveyardProbe"), TEXT("Verify graveyard training and visible damage in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

namespace NightFurnacePIE
{
TAutoConsoleVariable<int32> Health(TEXT("Realm.FurnaceHP"), 0, TEXT("PIE observed furnace health"));
TAutoConsoleVariable<int32> Haul(TEXT("Realm.FurnaceUnload"), 0, TEXT("PIE observed full cart unloading progress"));
TAutoConsoleVariable<int32> Queue(TEXT("Realm.FurnaceJob"), 0, TEXT("PIE observed worker production"));
TAutoConsoleVariable<int32> Result(TEXT("Realm.FurnaceResult"), 0, TEXT("PIE furnace command or privacy check"));

void Read(const FRealmSeatView& View)
{
	int32 HP = 0, Progress = 0, Jobs = 0;
	bool bValid = true;
	for (const auto& Row : View.Entities)
	{
		if (Row.Owner != 1 || Row.bRemembered)
		{
			continue;
		}
		if (View.Seat != Row.Owner && (Row.CarriedCrystals || Row.HaulProgress || Row.bFullAtLoading
			|| !Row.Jobs.IsEmpty() || Row.Target || !Row.Waypoints.IsEmpty()))
		{
			bValid = false;
		}
		if (Row.Definition == TEXT("NGT_B02"))
		{
			bValid &= !HP && Row.MaxHealth == 1500;
			HP = Row.Health;
			Jobs = Row.Jobs.Num();
			if (Jobs)
			{
				const auto& Job = Row.Jobs[0];
				bValid &= Jobs == 1 && Job.Seat == 1 && Job.Definition == TEXT("NGT_U01")
					&& Job.Cost == 250 && Job.Duration == 280 && Job.Steps <= Job.Duration;
			}
		}
		if (Row.Definition == TEXT("NGT_U01") && Row.CarriedCrystals && Row.HaulProgress)
		{
			bValid &= Row.CarriedCrystals == 100 && Row.bFullAtLoading && Row.HaulProgress <= 100;
			Progress = Row.HaulProgress;
		}
	}
	Health.AsVariable()->Set(HP, ECVF_SetByCode);
	Haul.AsVariable()->Set(Progress, ECVF_SetByCode);
	Queue.AsVariable()->Set(Jobs, ECVF_SetByCode);
	Result.AsVariable()->Set(bValid ? 1 : -1, ECVF_SetByCode);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNightFurnacePIE")))
	{
		return;
	}
	Result.AsVariable()->Set(0, ECVF_SetByCode);
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			Read(Player->BattleView());
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || It->GetDefinitionId() != TEXT("NGT_B02"))
		{
			continue;
		}
		const uint32 Id = It->GetEntityId();
		auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
		if (Args[0] == TEXT("Observe"))
		{
			Result.AsVariable()->Set(ObserveNightSite(World, *It) ? 1 : -1, ECVF_SetByCode);
		}
		else if (Args[0] == TEXT("Hit") || Args[0] == TEXT("Destroy"))
		{
			const int32 Damage = Args[0] == TEXT("Hit") ? 500 : 1000;
			auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
			const bool bQueued = Fog->CanObserve(0, Id) && Combat && Combat->ScheduleImpact(0, Id, Damage,
				World->GetGameState<ARealmGameState>()->Step() + 1);
			Result.AsVariable()->Set(bQueued ? 1 : -1, ECVF_SetByCode);
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.NightFurnaceProbe"), TEXT("Verify furnace visibility and damage in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

namespace NightBonePIE
{
const FVector Center(-100., -11400., 0.);
const FVector Base = Center + FVector(900., -400., 0.);
TAutoConsoleVariable<int32> Seen(TEXT("Realm.BoneSeen"), 0, TEXT("PIE giant, dragon and distant giant"));
TAutoConsoleVariable<int32> Shots(TEXT("Realm.BoneShots"), 0, TEXT("PIE ground and air attacks"));
TAutoConsoleVariable<int32> Casts(TEXT("Realm.BoneCasts"), 0, TEXT("PIE witnessed slams and breath"));
TAutoConsoleVariable<int32> SlamCD(TEXT("Realm.BoneSlamCD"), 0, TEXT("PIE slam cooldown"));
TAutoConsoleVariable<int32> FireCD(TEXT("Realm.BoneFireCD"), 0, TEXT("PIE breath cooldown"));
TAutoConsoleVariable<int32> Stun(TEXT("Realm.BoneStun"), 0, TEXT("PIE stun at 300 cm"));
TAutoConsoleVariable<int32> Ground(TEXT("Realm.BoneGround"), 0, TEXT("PIE nearest truck health"));
TAutoConsoleVariable<int32> Air(TEXT("Realm.BoneAir"), 0, TEXT("PIE drone in the cone"));
TAutoConsoleVariable<int32> Tip(TEXT("Realm.BoneTip"), 0, TEXT("PIE truck at 1400 cm"));
TAutoConsoleVariable<int32> Edge(TEXT("Realm.BoneEdge"), 0, TEXT("PIE truck on 45 degree boundary"));
TAutoConsoleVariable<int32> Safe(TEXT("Realm.BoneSafe"), 0, TEXT("PIE undamaged controls"));
TAutoConsoleVariable<int32> Pulses(TEXT("Realm.BonePulses"), 0, TEXT("PIE remaining ash impacts"));
TAutoConsoleVariable<int32> Steps(TEXT("Realm.BoneSteps"), 0, TEXT("PIE remaining ash steps"));
TAutoConsoleVariable<int32> Lamps(TEXT("Realm.BoneLamps"), 0, TEXT("PIE giant soul lamps"));
TAutoConsoleVariable<int32> Error(TEXT("Realm.BoneError"), 0, TEXT("PIE private or unexpected state"));
TAutoConsoleVariable<int32> Check(TEXT("Realm.BoneCheck"), 0, TEXT("PIE authoritative checks"));

void Read(const FRealmSeatView& View)
{
	int32 Mask = 0, Fire = 0, Witness = 0, Slam = 0, Breath = 0, Stop = 0, TruckHP = 0, DroneHP = 0;
	int32 TipHP = 0, EdgeHP = 0, Controls = 0, Ash = 0, Remaining = 0, Fallen = 0, Invalid = 0;
	for (const auto& Area : View.Areas)
	{
		if (Area.Ability == TEXT("NGT_A15"))
		{
			Invalid |= Ash || !Area.Center.Equals(Base, .1) || !Area.Forward.Equals(FVector::RightVector, .001)
				|| Area.Radius != 1400 || Area.Steps < 1 || Area.Steps > 100 || Area.Pulses != (Area.Steps + 19) / 20 ? 1 : 0;
			Ash = Area.Pulses;
			Remaining = Area.Steps;
		}
	}
	for (const auto& Row : View.Entities)
	{
		const FVector Offset = Row.Location - Center;
		if (Row.bRemembered || FMath::Abs(Offset.X) > 4200. || FMath::Abs(Offset.Y) > 1500.)
		{
			continue;
		}
		if (Row.Owner != View.Seat && (Row.AbilityCooldown || Row.Target || !Row.Waypoints.IsEmpty()))
		{
			Invalid |= 2;
		}
		if (Row.Owner == 0 && (Row.Definition == TEXT("FED_U01") || Row.Definition == TEXT("FED_U09")))
		{
			Invalid |= Row.StunSteps && (Row.MaxHealth != 5001 || Row.StunSteps > 30) ? 4 : 0;
			switch (Row.MaxHealth)
			{
			case 5001:
				Stop = Row.StunSteps;
				TruckHP = Row.Health;
				break;
			case 5002:
				DroneHP = Row.Health;
				break;
			case 5003:
				TipHP = Row.Health;
				break;
			case 5004:
				EdgeHP = Row.Health;
				break;
			case 5005:
			case 5006:
			case 5007:
			case 5008:
				Invalid |= Row.Health != Row.MaxHealth ? 8 : 0;
				Controls |= 1 << (Row.MaxHealth - 5005);
				break;
			}
		}
		if (Row.Owner != 1)
		{
			continue;
		}
		if (Row.Definition == TEXT("SoulLamp"))
		{
			++Fallen;
			Invalid |= Row.LampSteps <= 0 || Row.LampSteps > 600 || Offset.X >= 0.
				|| (View.Seat == 0 && Offset.X < -2400.) ? 16 : 0;
		}
		const bool bDragon = Row.Definition == TEXT("NGT_U15");
		if (!bDragon && Row.Definition != TEXT("NGT_U14"))
		{
			continue;
		}
		const int32 Bit = bDragon ? 2 : Offset.X < -2400. ? 4 : 1;
		// The AI's bAir flag is local to the server. Compare the published type and altitude in both worlds.
		Invalid |= (Mask & Bit) || Row.Location.Z != (bDragon ? 1200. : 0.) ? 32 : 0;
		Mask |= Bit;
		if (Row.CastHeading)
		{
			Witness |= Bit;
			Invalid |= Row.CastHeading != (bDragon ? 9001 : 1) ? 64 : 0;
		}
		if (Bit == 1)
		{
			Slam = Row.AbilityCooldown;
		}
		if (Bit == 2)
		{
			Breath = Row.AbilityCooldown;
		}
		for (uint32 Id : Row.ShotTargets)
		{
			const auto* Other = View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
			Invalid |= Bit == 4 || !Other || Other->bRemembered || Other->Owner != 0
				|| Other->Definition != (bDragon ? TEXT("FED_U09") : TEXT("FED_U01")) || Other->Location.Z != (bDragon ? 1200. : 0.)
				|| Other->MaxHealth != (bDragon ? 5002 : 5001) ? 128 : 0;
			Fire |= Bit;
		}
	}
	Seen.AsVariable()->Set(Mask, ECVF_SetByCode);
	Shots.AsVariable()->Set(Fire, ECVF_SetByCode);
	Casts.AsVariable()->Set(Witness, ECVF_SetByCode);
	SlamCD.AsVariable()->Set(Slam, ECVF_SetByCode);
	FireCD.AsVariable()->Set(Breath, ECVF_SetByCode);
	Stun.AsVariable()->Set(Stop, ECVF_SetByCode);
	Ground.AsVariable()->Set(TruckHP, ECVF_SetByCode);
	Air.AsVariable()->Set(DroneHP, ECVF_SetByCode);
	Tip.AsVariable()->Set(TipHP, ECVF_SetByCode);
	Edge.AsVariable()->Set(EdgeHP, ECVF_SetByCode);
	Safe.AsVariable()->Set(Controls, ECVF_SetByCode);
	Pulses.AsVariable()->Set(Ash, ECVF_SetByCode);
	Steps.AsVariable()->Set(Remaining, ECVF_SetByCode);
	Lamps.AsVariable()->Set(Fallen, ECVF_SetByCode);
	Error.AsVariable()->Set(Invalid, ECVF_SetByCode);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNightBonePIE")))
	{
		return;
	}
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			Read(Player->BattleView());
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	Check.AsVariable()->Set(0, ECVF_SetByCode);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	static TArray<uint32> Casters;
	static uint32 Victim = 0;
	if (Args[0] == TEXT("Stage"))
	{
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		auto Spawn = [&](uint8 Seat, FName Type, FVector Point, int32 HP)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(HP ? HP : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
			FRealmBlockout::Dress(Unit, Data);
			return Unit->GetEntityId();
		};
		const FVector Giant = Center - FVector(1050., 0., 0.);
		Casters.Reset();
		Casters.Add(Spawn(1, TEXT("NGT_U14"), Giant, 0));
		Casters.Add(Spawn(1, TEXT("NGT_U15"), Base + FVector(0., 0., 1200.), 0));
		Casters.Add(Spawn(1, TEXT("NGT_U14"), Center - FVector(3800., 0., 0.), 0));
		// Ordinary fire lands on the closest legal ground and air targets only.
		Victim = Spawn(0, TEXT("FED_U01"), Giant + FVector(0., 300., 0.), 5001);
		Spawn(0, TEXT("FED_U09"), Base + FVector(0., 600., 1200.), 5002);
		Spawn(0, TEXT("FED_U01"), Base + FVector(840., 1120., 0.), 5003);
		Spawn(0, TEXT("FED_U01"), Base + FVector(-800., 800., 0.), 5004);
		// Untouched controls: outside slam, air over slam, beyond breath and just outside the cone.
		Spawn(0, TEXT("FED_U01"), Giant - FVector(0., 301., 0.), 5005);
		Spawn(0, TEXT("FED_U09"), Giant + FVector(-150., 0., 1200.), 5006);
		Spawn(0, TEXT("FED_U01"), Base + FVector(0., 1401., 0.), 5007);
		Spawn(0, TEXT("FED_U01"), Base + FVector(801., 800., 0.), 5008);
		Fog->RefreshCurrent();
		Check.AsVariable()->Set(Fog->CanObserve(0, Casters[0]) && Fog->CanObserve(0, Casters[1])
			&& !Fog->CanObserve(0, Casters[2]) ? 1 : -1, ECVF_SetByCode);
		return;
	}
	if (!Combat || Casters.Num() != 3)
	{
		return;
	}
	bool bOK = true;
	if (Args[0] == TEXT("Cast"))
	{
		auto Use = [&](int32 Index, FVector Aim)
		{
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = Router->LastConsumed(1) + 1;
			Order.UnitIds = {Casters[Index]};
			Order.DefinitionId = Index == 1 ? TEXT("NGT_A15") : TEXT("NGT_A14");
			Order.Destination = Aim;
			return Router->Submit(1, Order) == ERealmOrderResult::Accepted;
		};
		const auto* Truck = Cast<ARealmUnit>(Registry->Find(Victim));
		const FVector Aim = Base + FVector(0., 400., 0.);
		bOK = Truck && !Use(0, Aim) && !Use(1, Base) && !Combat->VisibleCastHeading(Casters[0], 1)
			&& !Combat->VisibleCastHeading(Casters[1], 1) && Use(0, FVector::ZeroVector)
			&& Use(1, Aim) && Use(2, FVector::ZeroVector) && Truck->StunSteps() == 30
			&& !Use(0, FVector::ZeroVector) && !Use(1, Center) && !Combat->VisibleCastHeading(Casters[2], 0);
		for (int32 I = 0; I < Casters.Num(); ++I)
		{
			const auto* Unit = Cast<ARealmUnit>(Registry->Find(Casters[I]));
			bOK &= Unit && Unit->CombatSkillCooldown() == (I == 1 ? 900 : 640)
				&& Combat->VisibleCastHeading(Casters[I], 1) == (I == 1 ? 9001 : 1);
		}
	}
	else if (Args[0] == TEXT("Destroy"))
	{
		const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
		bOK = Fog->CanObserve(0, Casters[0]) && Fog->CanObserve(0, Casters[1]) && !Fog->CanObserve(0, Casters[2]);
		for (uint32 Id : Casters)
		{
			bOK &= Combat->ScheduleImpact(0, Id, 5000, Due);
		}
	}
	else if (Args[0] == TEXT("Verify"))
	{
		for (uint32 Id : Casters)
		{
			bOK &= !Registry->Find(Id);
		}
		TSet<uint32> Pending;
		Pending.Add(Casters[0]);
		Pending.Add(Casters[2]);
		for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1)
			{
				bOK &= Pending.Remove(It->DeathId) == 1;
			}
		}
		bOK &= Pending.IsEmpty();
	}
	else
	{
		return;
	}
	Check.AsVariable()->Set(bOK ? 1 : -1, ECVF_SetByCode);
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.NightBoneProbe"), TEXT("Exercise giant and dragon in two PIE worlds"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

namespace NightVeilPIE
{
const FVector Center(-100., -11400., 0.);
TAutoConsoleVariable<int32> Seen(TEXT("Realm.VeilSeen"), 0, TEXT("PIE visible assassin, mage and distant mage"));
TAutoConsoleVariable<int32> Cloak(TEXT("Realm.VeilCloak"), 0, TEXT("PIE visible concealment"));
TAutoConsoleVariable<int32> Field(TEXT("Realm.VeilField"), 0, TEXT("PIE visible wither pose"));
TAutoConsoleVariable<int32> Marked(TEXT("Realm.VeilMarked"), 0, TEXT("PIE withered riflemen at 700 and 701 cm"));
TAutoConsoleVariable<int32> Recon(TEXT("Realm.VeilRecon"), 0, TEXT("PIE private cloak time"));
TAutoConsoleVariable<int32> Duration(TEXT("Realm.VeilDuration"), 0, TEXT("PIE private field time"));
TAutoConsoleVariable<int32> BladeCD(TEXT("Realm.VeilBladeCD"), 0, TEXT("PIE private assassin cooldown"));
TAutoConsoleVariable<int32> StaffCD(TEXT("Realm.VeilStaffCD"), 0, TEXT("PIE private mage cooldown"));
TAutoConsoleVariable<int32> Scan(TEXT("Realm.VeilScan"), 0, TEXT("PIE private scan radius"));
TAutoConsoleVariable<int32> Mage(TEXT("Realm.VeilMage"), 0, TEXT("PIE near mage HP"));
TAutoConsoleVariable<int32> Scout(TEXT("Realm.VeilScout"), 0, TEXT("PIE scout HP"));
TAutoConsoleVariable<int32> Rifle(TEXT("Realm.VeilRifle"), 0, TEXT("PIE rifleman HP"));
TAutoConsoleVariable<int32> Shots(TEXT("Realm.VeilShots"), 0, TEXT("PIE seen dagger and staff attacks"));
TAutoConsoleVariable<int32> Lamps(TEXT("Realm.VeilLamps"), 0, TEXT("PIE lamps"));
TAutoConsoleVariable<int32> Error(TEXT("Realm.VeilError"), 0, TEXT("PIE unexpected data"));
TAutoConsoleVariable<int32> Check(TEXT("Realm.VeilCheck"), 0, TEXT("PIE authoritative checks"));

void Read(const FRealmSeatView& View)
{
	int32 Mask = 0, Hidden = 0, Casting = 0, Affected = 0, Stealth = 0, Time = 0, Blade = 0, Staff = 0;
	int32 Radius = 0, MageHP = 0, ScoutHP = 0, RifleHP = 0, Fire = 0, Fallen = 0, Invalid = 0;
	for (const auto& Row : View.Entities)
	{
		const FVector Offset = Row.Location - Center;
		if (Row.bRemembered || FMath::Abs(Offset.X) > 4200. || FMath::Abs(Offset.Y) > 1300.)
		{
			continue;
		}
		if (Row.Owner != View.Seat && (Row.AbilityCooldown || Row.ReconSteps || Row.ScanRadius || Row.FieldSteps
			|| Row.Target || !Row.Waypoints.IsEmpty()))
		{
			Invalid |= 1;
		}
		const bool bMarked = (Row.FieldEffects & FRealmAbilityResolver::Wither) != 0;
		if (Row.Owner == 0 && Row.Definition == TEXT("FED_U02") && Row.MaxHealth == 4001)
		{
			Radius = Row.ScanRadius;
			ScoutHP = Row.Health;
			Invalid |= bMarked || Row.bFieldPose ? 2 : 0;
		}
		if (Row.Owner == 0 && Row.Definition == TEXT("FED_U03") && (Row.MaxHealth == 4002 || Row.MaxHealth == 4003))
		{
			const bool bEdge = Row.MaxHealth == 4002;
			if (bMarked)
			{
				Affected |= bEdge ? 1 : 2;
			}
			if (bEdge)
			{
				RifleHP = Row.Health;
			}
			Invalid |= Row.bFieldPose || (!bEdge && Row.Health != 4003) ? 4 : 0;
		}
		if (Row.Owner != 1)
		{
			continue;
		}
		if (Row.Definition == TEXT("SoulLamp"))
		{
			++Fallen;
			Invalid |= Row.LampSteps <= 0 || Row.LampSteps > 600 || (View.Seat == 0 && Offset.X > 2500.) ? 8 : 0;
		}
		const bool bKnife = Row.Definition == TEXT("NGT_U12");
		if (!bKnife && Row.Definition != TEXT("NGT_U13"))
		{
			continue;
		}
		const int32 Bit = bKnife ? 1 : Offset.X < 2500. ? 2 : 4;
		Invalid |= (Mask & Bit) || bMarked || (Bit != 1 && Row.bConcealed) || (Bit != 2 && Row.bFieldPose) ? 16 : 0;
		Mask |= Bit;
		if (Bit == 1)
		{
			Hidden = Row.bConcealed;
			Stealth = Row.ReconSteps;
			Blade = Row.AbilityCooldown;
		}
		if (Bit == 2)
		{
			Casting = Row.bFieldPose;
			Time = Row.FieldSteps;
			Staff = Row.AbilityCooldown;
			MageHP = Row.Health;
		}
		for (uint32 Id : Row.ShotTargets)
		{
			const auto* Other = View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
			Invalid |= Bit == 4 || !Other || Other->bRemembered || Other->Owner != 0
				|| Other->MaxHealth != (bKnife ? 4001 : 4002) ? 32 : 0;
			Fire |= Bit;
		}
	}
	Seen.AsVariable()->Set(Mask, ECVF_SetByCode);
	Cloak.AsVariable()->Set(Hidden, ECVF_SetByCode);
	Field.AsVariable()->Set(Casting, ECVF_SetByCode);
	Marked.AsVariable()->Set(Affected, ECVF_SetByCode);
	Recon.AsVariable()->Set(Stealth, ECVF_SetByCode);
	Duration.AsVariable()->Set(Time, ECVF_SetByCode);
	BladeCD.AsVariable()->Set(Blade, ECVF_SetByCode);
	StaffCD.AsVariable()->Set(Staff, ECVF_SetByCode);
	Scan.AsVariable()->Set(Radius, ECVF_SetByCode);
	Mage.AsVariable()->Set(MageHP, ECVF_SetByCode);
	Scout.AsVariable()->Set(ScoutHP, ECVF_SetByCode);
	Rifle.AsVariable()->Set(RifleHP, ECVF_SetByCode);
	Shots.AsVariable()->Set(Fire, ECVF_SetByCode);
	Lamps.AsVariable()->Set(Fallen, ECVF_SetByCode);
	Error.AsVariable()->Set(Invalid, ECVF_SetByCode);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNightVeilPIE")))
	{
		return;
	}
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			Read(Player->BattleView());
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	Check.AsVariable()->Set(0, ECVF_SetByCode);
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	static TArray<uint32> Casters;
	static uint32 Detector = 0;
	static uint32 Edge = 0;
	static uint32 Outside = 0;
	if (Args[0] == TEXT("Stage"))
	{
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		auto Spawn = [&](uint8 Seat, FName Type, FVector Offset, int32 HP)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(HP);
			FRealmBlockout::Dress(Unit, Data);
			return Unit->GetEntityId();
		};
		Casters.Reset();
		Casters.Add(Spawn(1, TEXT("NGT_U12"), {-1050., 0., 0.}, 196));
		Casters.Add(Spawn(1, TEXT("NGT_U13"), {1050., 0., 0.}, 3000));
		Casters.Add(Spawn(1, TEXT("NGT_U13"), {3800., 0., 0.}, 332));
		// The scout can see the assassin at 1250 cm, but neither can attack yet.
		Detector = Spawn(0, TEXT("FED_U02"), {-2300., 0., 0.}, 4001);
		Edge = Spawn(0, TEXT("FED_U03"), {1050., -700., 0.}, 4002);
		Outside = Spawn(0, TEXT("FED_U03"), {1050., 701., 0.}, 4003);
		Fog->RefreshCurrent();
		Check.AsVariable()->Set(Fog->CanObserve(0, Casters[0]) && Fog->CanObserve(0, Casters[1])
			&& !Fog->CanObserve(0, Casters[2]) ? 1 : -1, ECVF_SetByCode);
		return;
	}
	const auto* Civ = Router->Civilization.Get();
	if (!Combat || !Civ || Casters.Num() != 3)
	{
		return;
	}
	auto Use = [&](uint8 Seat, uint32 Id, FName Skill)
	{
		FRealmOrder Order;
		Order.Sequence = Router->LastConsumed(Seat) + 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Id};
		Order.DefinitionId = Skill;
		return Router->Submit(Seat, Order) == ERealmOrderResult::Accepted;
	};
	bool bOK = true;
	if (Args[0] == TEXT("Cast"))
	{
		const auto* Inner = Cast<ARealmUnit>(Registry->Find(Edge));
		const auto* Outer = Cast<ARealmUnit>(Registry->Find(Outside));
		bOK = Inner && Outer && Use(1, Casters[0], TEXT("NGT_A12")) && Use(1, Casters[1], TEXT("NGT_A13"))
			&& !Use(1, Casters[0], TEXT("NGT_A12")) && !Use(1, Casters[1], TEXT("NGT_A13"))
			&& Civ->Abilities.ReconSteps(Casters[0]) == 180 && Civ->Abilities.FieldSteps(Casters[1]) == 160
			&& (Civ->Abilities.FieldEffects(*Inner) & FRealmAbilityResolver::Wither)
			&& !(Civ->Abilities.FieldEffects(*Outer) & FRealmAbilityResolver::Wither)
			&& !Fog->CanObserve(0, Casters[0]);
	}
	else if (Args[0] == TEXT("Detect"))
	{
		bOK = Use(0, Detector, TEXT("FED_A02")) && Fog->CanObserve(0, Casters[0])
			&& Civ->Abilities.DetectionRadius(Detector) == 1400 && Civ->Abilities.ReconSteps(Casters[0]) > 0;
	}
	else if (Args[0] == TEXT("Approach"))
	{
		auto* Observer = Registry->Find(Detector);
		bOK = Observer && !Fog->CanObserve(0, Casters[0]) && Civ->Abilities.ReconSteps(Casters[0]) > 0
			&& Observer->SetActorLocation(Center + FVector(-2050., 0., 0.));
		Fog->RefreshCurrent();
		bOK &= !Fog->CanObserve(0, Casters[0]);
	}
	else if (Args[0] == TEXT("Destroy"))
	{
		const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
		bOK = !Civ->Abilities.ReconSteps(Casters[0]) && !Civ->Abilities.FieldSteps(Casters[1])
			&& Fog->CanObserve(0, Casters[0]) && Fog->CanObserve(0, Casters[1]) && !Fog->CanObserve(0, Casters[2]);
		for (uint32 Id : Casters)
		{
			bOK &= Combat->ScheduleImpact(0, Id, 5000, Due);
		}
	}
	else if (Args[0] == TEXT("Verify"))
	{
		TSet<uint32> Pending;
		for (uint32 Id : Casters)
		{
			Pending.Add(Id);
			bOK &= !Registry->Find(Id);
		}
		for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1)
			{
				bOK &= Pending.Remove(It->DeathId) == 1;
			}
		}
		bOK &= Pending.IsEmpty();
	}
	else
	{
		return;
	}
	Check.AsVariable()->Set(bOK ? 1 : -1, ECVF_SetByCode);
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.NightVeilProbe"), TEXT("Exercise concealment and wither in two PIE worlds"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

namespace NightWingsPIE
{
const FVector Center(-100., -11400., 0.);
const FVector Flank = Center + FVector(-3200., 0., 0.);
TAutoConsoleVariable<int32> Seen(TEXT("Realm.WingSeen"), 0, TEXT("PIE visible aircraft mask"));
TAutoConsoleVariable<int32> Shots(TEXT("Realm.WingShots"), 0, TEXT("PIE witnessed air/ground fire"));
TAutoConsoleVariable<int32> Air(TEXT("Realm.WingAir"), 0, TEXT("PIE drone HP"));
TAutoConsoleVariable<int32> Ground(TEXT("Realm.WingGround"), 0, TEXT("PIE truck HP"));
TAutoConsoleVariable<int32> Boost(TEXT("Realm.WingBoost"), 0, TEXT("PIE visible night wing steps"));
TAutoConsoleVariable<int32> SpeedCD(TEXT("Realm.WingSpeedCD"), 0, TEXT("PIE observed speed cooldown"));
TAutoConsoleVariable<int32> MistCD(TEXT("Realm.WingMistCD"), 0, TEXT("PIE observed nightfall cooldown"));
TAutoConsoleVariable<int32> Cast(TEXT("Realm.WingCast"), 0, TEXT("PIE visible cast heading mask"));
TAutoConsoleVariable<int32> Areas(TEXT("Realm.WingAreas"), 0, TEXT("PIE visible nightfall centers"));
TAutoConsoleVariable<int32> Steps(TEXT("Realm.WingSteps"), 0, TEXT("PIE nightfall remaining steps"));
TAutoConsoleVariable<int32> Dark(TEXT("Realm.WingDark"), 0, TEXT("PIE truck in nightfall"));
TAutoConsoleVariable<int32> Lamps(TEXT("Realm.WingLamps"), 0, TEXT("PIE ground soul lamps"));
TAutoConsoleVariable<int32> Error(TEXT("Realm.WingError"), 0, TEXT("PIE malformed or private data"));
TAutoConsoleVariable<int32> Check(TEXT("Realm.WingCheck"), 0, TEXT("PIE authoritative checks"));

void Read(const FRealmSeatView& View)
{
	int32 Mask = 0, Fire = 0, AirHP = 0, GroundHP = 0, Mobile = 0, Speed = 0, Mist = 0;
	int32 Heading = 0, Zones = 0, Remaining = 0, Night = 0, Fallen = 0, Invalid = 0;
	for (const auto& Cue : View.Areas)
	{
		if (Cue.Ability != TEXT("NGT_A11"))
		{
			continue;
		}
		const int32 Bit = Cue.Center.Equals(Center, .1) ? 1 : Cue.Center.Equals(Flank, .1) ? 2 : 0;
		Invalid |= !Bit || (Zones & Bit) || Cue.Radius != 600 || Cue.Steps <= 0 || Cue.Steps > 120 ? 1 : 0;
		Zones |= Bit;
		Remaining = Cue.Steps;
	}
	for (const auto& Row : View.Entities)
	{
		if (Row.bRemembered || FVector::DistSquared2D(Row.Location, Center) > FMath::Square(4100.))
		{
			continue;
		}
		if (Row.Owner == 0 && Row.Definition == TEXT("FED_U09") && Row.MaxHealth == 5001)
		{
			AirHP = Row.Health;
			Invalid |= Row.bInNightfall ? 2 : 0;
		}
		if (Row.Owner == 0 && Row.Definition == TEXT("FED_U01") && Row.MaxHealth == 5002)
		{
			GroundHP = Row.Health;
			Night = Row.bInNightfall;
		}
		if (Row.Owner != 1)
		{
			continue;
		}
		if (Row.Definition == TEXT("SoulLamp"))
		{
			++Fallen;
			Invalid |= Row.LampSteps <= 0 || Row.LampSteps > 600 || Row.Location.Z >= 1000. ? 4 : 0;
			Invalid |= View.Seat == 0 && Row.Location.X < Center.X - 2400. ? 8 : 0;
		}
		const bool bStone = Row.Definition == TEXT("NGT_U10");
		if (!bStone && Row.Definition != TEXT("NGT_U11"))
		{
			continue;
		}
		// Bits 1 and 2 are public. Bit 4 crosses the visibility boundary. Bit 8 stays in fog.
		const double X = Row.Location.X - Center.X;
		const int32 Bit = bStone ? (X < 0. ? 1 : 4) : (X < -2400. ? 8 : 2);
		Invalid |= (Mask & Bit) || Row.Location.Z != 1200. || Row.bInNightfall ? 16 : 0;
		Invalid |= View.Seat == 0 && (Row.AbilityCooldown || Row.Target || !Row.Waypoints.IsEmpty()) ? 32 : 0;
		Mask |= Bit;
		if (Row.CastHeading)
		{
			Heading |= Bit;
			Invalid |= bStone || Row.CastHeading != 9001 ? 64 : 0;
		}
		if (Bit == 1)
		{
			Speed = Row.AbilityCooldown;
			Mobile = Row.MobileSteps;
		}
		if (Bit == 2)
		{
			Mist = Row.AbilityCooldown;
		}
		for (uint32 Id : Row.ShotTargets)
		{
			const auto* Target = View.Entities.FindByPredicate([Id](const auto& Other) { return Other.Id == Id; });
			const FName Expected = bStone ? TEXT("FED_U09") : TEXT("FED_U01");
			Invalid |= Bit > 2 || !Target || Target->bRemembered || Target->Owner != 0 || Target->Definition != Expected ? 128 : 0;
			Fire |= Bit;
		}
	}
	Seen.AsVariable()->Set(Mask, ECVF_SetByCode);
	Shots.AsVariable()->Set(Fire, ECVF_SetByCode);
	Air.AsVariable()->Set(AirHP, ECVF_SetByCode);
	Ground.AsVariable()->Set(GroundHP, ECVF_SetByCode);
	Boost.AsVariable()->Set(Mobile, ECVF_SetByCode);
	SpeedCD.AsVariable()->Set(Speed, ECVF_SetByCode);
	MistCD.AsVariable()->Set(Mist, ECVF_SetByCode);
	Cast.AsVariable()->Set(Heading, ECVF_SetByCode);
	Areas.AsVariable()->Set(Zones, ECVF_SetByCode);
	Steps.AsVariable()->Set(Remaining, ECVF_SetByCode);
	Dark.AsVariable()->Set(Night, ECVF_SetByCode);
	Lamps.AsVariable()->Set(Fallen, ECVF_SetByCode);
	Error.AsVariable()->Set(Invalid, ECVF_SetByCode);
}

void Probe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNightWingsPIE")))
	{
		return;
	}
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			Read(Player->BattleView());
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	Check.AsVariable()->Set(0, ECVF_SetByCode);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	static TArray<uint32> Planes;
	static uint32 Observer = 0;
	if (Args[0] == TEXT("Stage"))
	{
		const auto* Data = World->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		auto Spawn = [&](uint8 Seat, FName Type, FVector Offset, int32 HP)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(HP ? HP : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
			FRealmBlockout::Dress(Unit, Data);
			return Unit->GetEntityId();
		};
		Planes.Reset();
		Planes.Add(Spawn(1, TEXT("NGT_U10"), {-1350., -450., 1200.}, 0));
		Planes.Add(Spawn(1, TEXT("NGT_U11"), {0., -400., 1200.}, 0));
		Planes.Add(Spawn(1, TEXT("NGT_U10"), {1371., 0., 1200.}, 0));
		Planes.Add(Spawn(1, TEXT("NGT_U11"), {-3200., -400., 1200.}, 0));
		Spawn(0, TEXT("FED_U09"), {-1500., 300., 1200.}, 5001);
		Observer = Spawn(0, TEXT("FED_U01"), {600., 0., 0.}, 5002);
		Fog->RefreshCurrent();
		Check.AsVariable()->Set(1, ECVF_SetByCode);
		return;
	}
	if (!Combat || Planes.Num() != 4)
	{
		return;
	}
	bool bOK = true;
	if (Args[0] == TEXT("Cast"))
	{
		auto Use = [&](int32 Index, FName Skill, FVector Point)
		{
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = Router->LastConsumed(1) + 1;
			Order.UnitIds = {Planes[Index]};
			Order.DefinitionId = Skill;
			Order.Destination = Point;
			const auto Result = Router->Submit(1, Order);
			UE_LOG(LogTemp, Display, TEXT("NightWings %s index %d result %d"), *Skill.ToString(), Index, int32(Result));
			return Result == ERealmOrderResult::Accepted;
		};
		bOK = Use(0, TEXT("NGT_A10"), FVector::ZeroVector) && Use(1, TEXT("NGT_A11"), Center)
			&& Use(3, TEXT("NGT_A11"), Flank) && !Use(0, TEXT("NGT_A10"), FVector::ZeroVector)
			&& !Use(1, TEXT("NGT_A11"), Center);
	}
	else if (Args[0] == TEXT("Exit") || Args[0] == TEXT("Return"))
	{
		auto* Truck = Registry->Find(Observer);
		bOK = Truck && Truck->SetActorLocation(Center + FVector(Args[0] == TEXT("Exit") ? 601. : 600., 0., 0.));
		Fog->RefreshCurrent();
	}
	else if (Args[0] == TEXT("Destroy"))
	{
		const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
		for (uint32 Id : Planes)
		{
			bOK &= Combat->ScheduleImpact(0, Id, 1000, Due);
		}
	}
	else if (Args[0] == TEXT("Verify"))
	{
		TSet<uint32> Pending;
		for (uint32 Id : Planes)
		{
			Pending.Add(Id);
			bOK &= !Registry->Find(Id);
		}
		for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1)
			{
				bOK &= Pending.Remove(It->DeathId) == 1;
			}
		}
		bOK &= Pending.IsEmpty();
	}
	else
	{
		return;
	}
	if (Args[0] == TEXT("Cast") || Args[0] == TEXT("Exit") || Args[0] == TEXT("Return"))
	{
		const bool bOutside = Args[0] == TEXT("Exit");
		bOK &= Fog->Visible(0, Center + FVector(1370., 0., 0.), 0);
		bOK &= Fog->Visible(0, Center + FVector(1371., 0., 0.), 0) == bOutside;
		bOK &= Fog->CanObserve(0, Planes[2]) == bOutside && !Fog->CanObserve(0, Planes[3]);
	}
	Check.AsVariable()->Set(bOK ? 1 : -1, ECVF_SetByCode);
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Realm.NightWingsProbe"), TEXT("Exercise Night Wings in two PIE worlds"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Probe));
}

const FVector NamePriestCenter(-100., -11400., 0.);
TAutoConsoleVariable<int32> PriestCount(TEXT("Realm.PriestCount"), 0, TEXT("PIE visible priests"));
TAutoConsoleVariable<int32> PriestLit(TEXT("Realm.PriestLit"), 0, TEXT("PIE visible soul carriers"));
TAutoConsoleVariable<int32> PriestLamps(TEXT("Realm.PriestLamps"), 0, TEXT("PIE visible ground lamps"));
TAutoConsoleVariable<int32> PriestCooldown(TEXT("Realm.PriestCooldown"), 0, TEXT("PIE observed collection cooldown"));
TAutoConsoleVariable<int32> PriestRoutes(TEXT("Realm.PriestRoutes"), 0, TEXT("PIE observed priest routes"));
TAutoConsoleVariable<int32> PriestStored(TEXT("Realm.PriestStored"), 0, TEXT("PIE observed stored infantry souls"));
TAutoConsoleVariable<int32> PriestLoss(TEXT("Realm.PriestLoss"), 0, TEXT("PIE server verified two priest death IDs"));

void ReadNamePriest(const FRealmSeatView& View)
{
	int32 Count = 0;
	int32 Lit = 0;
	int32 Lamps = 0;
	int32 Cooldown = 0;
	int32 Routes = 0;
	for (const auto& Row : View.Entities)
	{
		if (Row.bRemembered || Row.Owner != 1)
		{
			continue;
		}
		if (Row.Definition == TEXT("SoulLamp") && Row.LampSteps > 0 && Row.LampSteps <= 600)
		{
			++Lamps;
		}
		if (Row.Definition == TEXT("NGT_U09"))
		{
			++Count;
			Lit += Row.bCarryingSoul;
			Cooldown = FMath::Max(Cooldown, Row.AbilityCooldown);
			Routes += !Row.Waypoints.IsEmpty();
		}
		if (Row.Definition == TEXT("NGT_B04") && View.Seat != 1)
		{
			Cooldown = FMath::Max(Cooldown, Row.AbilityCooldown);
		}
	}
	const bool bExpected = View.Souls.Num() == 1 && View.Souls[0].Definition == TEXT("NGT_U03") && View.Souls[0].DeathId;
	PriestCount.AsVariable()->Set(Count, ECVF_SetByCode);
	PriestLit.AsVariable()->Set(Lit, ECVF_SetByCode);
	PriestLamps.AsVariable()->Set(Lamps, ECVF_SetByCode);
	PriestCooldown.AsVariable()->Set(Cooldown, ECVF_SetByCode);
	PriestRoutes.AsVariable()->Set(Routes, ECVF_SetByCode);
	PriestStored.AsVariable()->Set(View.Souls.IsEmpty() ? 0 : bExpected ? 1 : -1, ECVF_SetByCode);
}

void NamePriestProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNamePriestPIE")))
	{
		return;
	}
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			ReadNamePriest(Player->BattleView());
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	if (!Combat || !Router->Civilization.IsValid())
	{
		return;
	}
	static TSet<uint32> Carriers;
	const int64 Due = World->GetGameState<ARealmGameState>()->Step() + 1;
	if (Args[0] == TEXT("Stage"))
	{
		Carriers.Reset();
		PriestLoss.AsVariable()->Set(0, ECVF_SetByCode);
		auto& Rules = World->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		const auto* Data = Rules.GetData();
		const FVector TowerAt = NamePriestCenter + FVector(450., 2100., 0.);
		auto* Tower = World->SpawnActor<ARealmBuilding>(TowerAt, FRotator::ZeroRotator);
		Tower->Initialize(1, TEXT("NGT_B04"));
		Tower->SetMaxHealth(Data->GetCatalog().GetBuildings().FindChecked(TEXT("NGT_B04")).Health);
		Router->Civilization->Souls.RegisterSite(Tower, false);
		FRealmBlockout::Dress(Tower, Data);
		auto Spawn = [&](uint8 Seat, FName Type, FVector Offset)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(NamePriestCenter + Offset, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
			FRealmBlockout::Dress(Unit, Data);
			return Unit->GetEntityId();
		};
		// Noncombatants cover the return lane and tower, but not the western flank.
		Spawn(0, TEXT("FED_U01"), {520., 0., 0.});
		Spawn(0, TEXT("FED_U01"), {0., 1400., 0.});
		Carriers.Add(Spawn(1, TEXT("NGT_U09"), FVector::ZeroVector));
		Carriers.Add(Spawn(1, TEXT("NGT_U09"), {-3200., 0., 0.}));
		// All lamps are outside the tower's 15 m automatic collection radius.
		Combat->ScheduleImpact(0, Spawn(1, TEXT("NGT_U03"), {0., -450., 0.}), 1000, Due);
		Combat->ScheduleImpact(0, Spawn(1, TEXT("NGT_U04"), {0., 450., 0.}), 1000, Due);
		Combat->ScheduleImpact(0, Spawn(1, TEXT("NGT_U05"), {-3200., -450., 0.}), 1000, Due);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	}
	else if (Args[0] == TEXT("Intercept"))
	{
		for (uint32 Id : Carriers)
		{
			if (Router->Civilization->Souls.Carrying(Id))
			{
				Combat->ScheduleImpact(0, Id, 1000, Due);
			}
		}
	}
	else if (Args[0] == TEXT("Verify"))
	{
		TSet<uint32> Remaining = Carriers;
		bool bValid = Remaining.Num() == 2;
		for (TActorIterator<ARealmSoulLamp> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1 && (Remaining.Remove(It->DeathId) != 1 || Router->Civilization->Souls.Carrying(It->DeathId)))
			{
				bValid = false;
			}
		}
		PriestLoss.AsVariable()->Set(bValid && Remaining.IsEmpty() ? 1 : -1, ECVF_SetByCode);
	}
}

FAutoConsoleCommandWithWorldAndArgs NamePriestCommand(TEXT("Realm.NamePriestProbe"), TEXT("Check priest delivery and interception in two PIE views"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NamePriestProbe));

const FVector MareStart(-100., -11400., 0.);
const FVector MareHidden = MareStart + FVector(-3200., 0., 0.);
const FVector MareDash(0., 700., 0.);
TAutoConsoleVariable<int32> MareFlags(TEXT("Realm.MareFlags"), 0, TEXT("PIE visible nightmare riders, landings, shots and headings"));
TAutoConsoleVariable<int32> MareCooldown(TEXT("Realm.MareCooldown"), -1, TEXT("PIE visible rider cooldown"));
TAutoConsoleVariable<int32> MareFirst(TEXT("Realm.MareFirst"), -1, TEXT("PIE first charge contact health"));
TAutoConsoleVariable<int32> MareSecond(TEXT("Realm.MareSecond"), -1, TEXT("PIE second charge contact health"));
TAutoConsoleVariable<int32> MareLamps(TEXT("Realm.MareLamps"), 0, TEXT("PIE visible nightmare soul lamps"));

void ReadNightmare(const ARealmPlayerController& Player)
{
	int32 Flags = 0;
	int32 Cooldown = -1;
	int32 First = -1;
	int32 Second = -1;
	int32 Lamps = 0;
	for (const auto& Row : Player.BattleView().Entities)
	{
		if (Row.bRemembered || FVector::Dist2D(Row.Location, MareStart) > 4000.)
		{
			continue;
		}
		if (Row.Owner == 0 && Row.Definition == TEXT("FED_U01"))
		{
			if (Row.MaxHealth == 3000)
			{
				First = Row.Health;
			}
			else if (Row.MaxHealth == 3001)
			{
				Second = Row.Health;
			}
		}
		if (Row.Owner != 1)
		{
			continue;
		}
		if (Row.Definition == TEXT("SoulLamp") && Row.LampSteps > 0 && Row.LampSteps <= 600)
		{
			++Lamps;
		}
		if (Row.Definition != TEXT("NGT_U07"))
		{
			continue;
		}
		const bool bFlank = Row.Location.X < MareStart.X - 1500.;
		const FVector Start = bFlank ? MareHidden : MareStart;
		// Each rider uses one nibble for presence, landing, ordinary fire and northward charge.
		int32 Visible = 1;
		if (Row.Location.Equals(Start + MareDash, .5))
		{
			Visible |= 2;
		}
		else if (!Row.Location.Equals(Start, .5))
		{
			Flags |= 256;
		}
		Visible |= !Row.ShotTargets.IsEmpty() ? 4 : 0;
		Visible |= Row.CastHeading == 9001 ? 8 : 0;
		Flags |= bFlank ? Visible << 4 : Visible;
		if (!bFlank)
		{
			Cooldown = Row.AbilityCooldown;
		}
	}
	MareFlags.AsVariable()->Set(Flags, ECVF_SetByCode);
	MareCooldown.AsVariable()->Set(Cooldown, ECVF_SetByCode);
	MareFirst.AsVariable()->Set(First, ECVF_SetByCode);
	MareSecond.AsVariable()->Set(Second, ECVF_SetByCode);
	MareLamps.AsVariable()->Set(Lamps, ECVF_SetByCode);
}

void NightmareProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNightmarePIE")))
	{
		return;
	}
	if (Args[0] == TEXT("Read"))
	{
		if (const auto* Player = World->GetFirstPlayerController<ARealmPlayerController>())
		{
			ReadNightmare(*Player);
		}
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		auto Spawn = [&](uint8 Seat, FName Type, FVector At, int32 HP)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(At, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(HP);
			FRealmBlockout::Dress(Unit, Data);
			return Unit;
		};
		Spawn(1, TEXT("NGT_U07"), MareStart, 282)->Tags.Add(TEXT("NightmareProbe"));
		Spawn(1, TEXT("NGT_U07"), MareHidden, 282)->Tags.Add(TEXT("NightmareProbe"));
		// The later contact receives the lower entity ID. Neither truck blocks the endpoint.
		Spawn(0, TEXT("FED_U01"), MareStart + FVector(-110., 370., 0.), 3001);
		Spawn(0, TEXT("FED_U01"), MareStart + FVector(110., 230., 0.), 3000);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	auto* State = World->GetGameState<ARealmGameState>();
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("NightmareProbe")))
		{
			continue;
		}
		if (Args[0] == TEXT("Cast"))
		{
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = Router->LastConsumed(1) + 1;
			Order.UnitIds = {It->GetEntityId()};
			Order.DefinitionId = TEXT("NGT_A07");
			Order.Destination = It->GetActorLocation() + MareDash;
			const auto Result = Router->Submit(1, Order);
			UE_LOG(LogTemp, Display, TEXT("Nightmare rider %u charge %d"), It->GetEntityId(), int32(Result));
		}
		else if (Args[0] == TEXT("Destroy"))
		{
			Combat->ScheduleImpact(0, It->GetEntityId(), 1000, State->Step() + 1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs NightmareCommand(TEXT("Realm.NightmareProbe"), TEXT("Check nightmare riders in two PIE views"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NightmareProbe));

const FVector NightCenter(-100., -11400., 0.);
const FVector NightLead = NightCenter + FVector(-740., 0., 0.);
TAutoConsoleVariable<int32> NightFlags(TEXT("Realm.NightFlags"), 0, TEXT("PIE infantry, formation, cooldown, effect and shot flags"));
TAutoConsoleVariable<int32> NightSoldiers(TEXT("Realm.NightSoldiers"), 0, TEXT("PIE visible Night infantry count"));
TAutoConsoleVariable<int32> NightHealth(TEXT("Realm.NightHealth"), -1, TEXT("PIE shield wall leader health"));
TAutoConsoleVariable<int32> NightLamps(TEXT("Realm.NightLamps"), 0, TEXT("PIE visible dropped lamps"));

void ReadNightInfantry(const ARealmPlayerController* Player)
{
	int32 Flags = 0;
	int32 Soldiers = 0;
	int32 Health = -1;
	int32 Lamps = 0;
	if (Player)
	{
		for (const auto& Row : Player->BattleView().Entities)
		{
			if (Row.bRemembered || FVector::Dist2D(Row.Location, NightCenter) > 4500.)
			{
				continue;
			}
			if (Row.Owner == 0)
			{
				Flags |= Row.Definition == TEXT("FED_U06") && Row.ShatterSteps ? 64 : 0;
				Flags |= Row.Definition == TEXT("FED_U09") && Row.AirSlowPercent == 25 && Row.Location.Z == 1200. ? 128 : 0;
				continue;
			}
			if (Row.Owner != 1)
			{
				continue;
			}
			if (Row.Definition == TEXT("SoulLamp") && Row.LampSteps > 0 && Row.LampSteps <= 600)
			{
				++Lamps;
				continue;
			}
			const bool bShield = Row.Definition == TEXT("NGT_U03");
			const int32 Role = bShield ? 1 : Row.Definition == TEXT("NGT_U04") ? 2 : Row.Definition == TEXT("NGT_U05") ? 4 : 0;
			if (!Role)
			{
				continue;
			}
			++Soldiers;
			if (bShield)
			{
				if (!Row.Location.Equals(NightLead, 1.))
				{
					continue;
				}
				Health = Row.Health;
				Flags |= Row.bShieldWall ? 8 : 0;
			}
			Flags |= Role;
			Flags |= !bShield && Row.AbilityCooldown ? Role << 3 : 0;
			Flags |= !Row.ShotTargets.IsEmpty() ? Role << 8 : 0;
			Flags |= !bShield && Row.CastHeading == 9001 ? Role << 10 : 0;
		}
	}
	NightFlags.AsVariable()->Set(Flags, ECVF_SetByCode);
	NightSoldiers.AsVariable()->Set(Soldiers, ECVF_SetByCode);
	NightHealth.AsVariable()->Set(Health, ECVF_SetByCode);
	NightLamps.AsVariable()->Set(Lamps, ECVF_SetByCode);
}

void NightInfantryProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmNightInfantryPIE")))
	{
		return;
	}
	if (Args[0] == TEXT("Read"))
	{
		ReadNightInfantry(Cast<ARealmPlayerController>(World->GetFirstPlayerController()));
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		auto Spawn = [&](uint8 Seat, FName Type, FVector Offset)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(NightCenter + Offset, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(5000);
			Unit->Tags.Add(TEXT("NightInfantryProbe"));
			FRealmBlockout::Dress(Unit, Data);
			return Unit;
		};
		// Only the middle soldier is within 3.6 m of both neighbours.
		Spawn(1, TEXT("NGT_U03"), {-740., 0., 0.})->Tags.Add(TEXT("NightLead"));
		Spawn(1, TEXT("NGT_U03"), {-1060., 0., 0.});
		Spawn(1, TEXT("NGT_U03"), {-420., 0., 0.});
		Spawn(1, TEXT("NGT_U04"), {0., 0., 0.});
		Spawn(1, TEXT("NGT_U05"), {740., 0., 0.});
		Spawn(0, TEXT("FED_U01"), {-740., 700., 0.});
		Spawn(0, TEXT("FED_U06"), {0., 700., 0.});
		Spawn(0, TEXT("FED_U09"), {740., 700., 1200.});
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	auto* State = World->GetGameState<ARealmGameState>();
	TArray<ARealmUnit*> Soldiers;
	uint32 Armor = 0;
	uint32 Aircraft = 0;
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("NightInfantryProbe")))
		{
			continue;
		}
		if (It->GetOwnerSeat() == 1)
		{
			Soldiers.Add(*It);
		}
		else if (It->GetDefinitionId() == TEXT("FED_U06"))
		{
			Armor = It->GetEntityId();
		}
		else if (It->GetDefinitionId() == TEXT("FED_U09"))
		{
			Aircraft = It->GetEntityId();
		}
	}
	for (auto* Unit : Soldiers)
	{
		const FName Type = Unit->GetDefinitionId();
		if (Args[0] == TEXT("Cast") && Type != TEXT("NGT_U03"))
		{
			const bool bGuard = Type == TEXT("NGT_U04");
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = Router->LastConsumed(1) + 1;
			Order.UnitIds = {Unit->GetEntityId()};
			Order.DefinitionId = bGuard ? TEXT("NGT_A04") : TEXT("NGT_A05");
			Order.TargetEntityId = bGuard ? Armor : Aircraft;
			const auto Result = Router->Submit(1, Order);
			UE_LOG(LogTemp, Display, TEXT("Night infantry guest %s result %d"), *Order.DefinitionId.ToString(), int32(Result));
		}
		else if (Args[0] == TEXT("Destroy"))
		{
			Combat->ScheduleImpact(0, Unit->GetEntityId(), 10000, State->Step() + 1);
		}
		else if (Type == TEXT("NGT_U03") && (Args[0] == TEXT("Hit") || Args[0] == TEXT("Separate")))
		{
			if (Unit->ActorHasTag(TEXT("NightLead")))
			{
				Combat->ScheduleImpact(0, Unit->GetEntityId(), 100, State->Step() + 1);
			}
			else if (Args[0] == TEXT("Separate"))
			{
				// Keep the flankers alive but out of host sight through the lethal step.
				const double X = Unit->GetActorLocation().X < NightLead.X ? -3800. : -3200.;
				Unit->SetActorLocation(NightCenter + FVector(X, 0., 0.));
			}
		}
	}
	if (Args[0] == TEXT("Separate"))
	{
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	}
}

FAutoConsoleCommandWithWorldAndArgs NightInfantryCommand(TEXT("Realm.NightInfantryProbe"), TEXT("Check night infantry in two PIE views"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NightInfantryProbe));

TAutoConsoleVariable<int32> EmeraldSample(TEXT("Realm.EmeraldSample"), 0, TEXT("Visible Emerald infantry state in PIE"));

void EmeraldInfantryProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmEmeraldInfantryPIE")))
	{
		return;
	}
	const FVector Center(-100., -11400., 0.);
	const FName Types[] = {TEXT("EMR_U03"), TEXT("EMR_U04"), TEXT("EMR_U05")};
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (Player)
		{
			const auto& Rows = Player->BattleView().Entities;
			for (const auto& Row : Rows)
			{
				if (Row.bRemembered || FVector::Dist2D(Row.Location, Center) > 1600.)
				{
					continue;
				}
				if (Row.Owner == 2 && Row.Definition == TEXT("NGT_U01"))
				{
					Flags |= 128;
				}
				for (int32 I = 0; I < 3; ++I)
				{
					if (Row.Definition != Types[I])
					{
						continue;
					}
					Flags |= 1 << I;
					Flags |= Row.AbilityCooldown > 0 ? 8 << I : 0;
					Flags |= I == 1 && Row.RootSteps > 0 ? 64 : 0;
					int32 Visible = 0;
					for (uint32 Id : Row.ShotTargets)
					{
						const auto* Victim = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id && !Item.bRemembered; });
						if (!Victim)
						{
							Flags |= 256;
						}
						else if (!I && Victim->Owner == 2)
						{
							++Visible;
						}
					}
					Flags |= Visible == 2 ? 512 : 0;
				}
			}
		}
		EmeraldSample.AsVariable()->Set(Flags, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		auto Spawn = [&](uint8 Seat, FName Type, FVector Offset)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset, FRotator::ZeroRotator);
			Unit->Initialize(Seat, Type);
			Unit->SetMaxHealth(5000);
			Unit->Tags.Add(TEXT("EmeraldProbe"));
			FRealmBlockout::Dress(Unit, Data);
			return Unit;
		};
		for (int32 I = 0; I < 3; ++I)
		{
			const double X = (I - 1) * 740.;
			Spawn(1, Types[I], {X, 0., 0.});
			Spawn(0, I == 2 ? TEXT("FED_U09") : TEXT("FED_U01"), {X, -740., I == 2 ? 1200. : 0.});
		}
		Spawn(2, TEXT("NGT_U01"), {-740., 990., 0.})->Tags.Add(TEXT("EmeraldPrimary"));
		Spawn(2, TEXT("NGT_U01"), {-995., 990., 0.});
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	auto* State = World->GetGameState<ARealmGameState>();
	uint32 Primary = 0;
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("EmeraldPrimary")))
		{
			Primary = It->GetEntityId();
		}
	}
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("EmeraldProbe")) || It->GetOwnerSeat() != 1)
		{
			continue;
		}
		if (Args[0] == TEXT("Cast") && It->GetDefinitionId() != Types[2] && Primary)
		{
			const bool bVolley = It->GetDefinitionId() == Types[0];
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = Router->LastConsumed(1) + 1;
			Order.UnitIds = {It->GetEntityId()};
			Order.DefinitionId = bVolley ? TEXT("EMR_A03") : TEXT("EMR_A04");
			Order.TargetEntityId = bVolley ? Primary : 0;
			const auto Result = Router->Submit(1, Order);
			UE_LOG(LogTemp, Display, TEXT("Emerald guest %s result %d"), *Order.DefinitionId.ToString(), int32(Result));
		}
		else if (Args[0] == TEXT("Destroy") && Combat && State)
		{
			Combat->ScheduleImpact(0, It->GetEntityId(), 10000, State->Step() + 1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs EmeraldProbeCommand(TEXT("Realm.EmeraldProbe"), TEXT("Exercise Emerald infantry in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EmeraldInfantryProbe));

void TaixuInfantryProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	const FName Types[] = {TEXT("TAI_U03"), TEXT("TAI_U04"), TEXT("TAI_U05")};
	const FName Targets[] = {TEXT("FED_U01"), TEXT("FED_U06"), TEXT("FED_U09")};
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (Player)
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.bRemembered || FVector::Dist2D(Row.Location, Center) > 1600.)
				{
					continue;
				}
				for (int32 I = 0; I < 3; ++I)
				{
					if (Row.Definition == Types[I])
					{
						Flags |= 1 << I;
						Flags |= Row.AbilityCooldown > 0 ? 8 << I : 0;
						Flags |= Row.CastHeading == 9001 ? 64 << I : 0;
					}
				}
				Flags |= Row.Definition == Targets[1] && Row.ArmorBreakSteps ? 512 : 0;
				Flags |= Row.Definition == Targets[2] && Row.AirSlowPercent == 40 && Row.Location.Z == 1200. ? 1024 : 0;
			}
		}
		TaixuSample.AsVariable()->Set(Flags, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		for (int32 I = 0; I < 3; ++I)
		{
			for (int32 Seat : {0,1})
			{
				const FVector Offset((I - 1) * 740., Seat ? 0. : 700., !Seat && I == 2 ? 1200. : 0.);
				auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset,FRotator::ZeroRotator);
				const FName Code = Seat ? Types[I] : Targets[I];
				Unit->Initialize(Seat,Code);
				Unit->SetMaxHealth(5000);
				Unit->Tags.Add(TEXT("TaixuProbe"));
				FRealmBlockout::Dress(Unit,Data);
			}
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	auto* State = World->GetGameState<ARealmGameState>();
	for (int32 I = 0; I < 3; ++I)
	{
		ARealmUnit* Source = nullptr;
		ARealmUnit* Target = nullptr;
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("TaixuProbe")))
			{
				if (It->GetDefinitionId() == Types[I])
				{
					Source = *It;
				}
				if (It->GetDefinitionId() == Targets[I])
				{
					Target = *It;
				}
			}
		}
		if (!Source || !Target)
		{
			return;
		}
		if (Args[0] == TEXT("Cast"))
		{
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = Router->LastConsumed(1) + 1;
			Order.UnitIds = {Source->GetEntityId()};
			Order.DefinitionId = FName(*FString::Printf(TEXT("TAI_A0%d"), I + 3));
			if (I == 0)
			{
				Order.Destination = Target->GetActorLocation();
			}
			else
			{
				Order.TargetEntityId = Target->GetEntityId();
			}
			const auto Result = Router->Submit(1,Order);
			UE_LOG(LogTemp,Display,TEXT("Taixu guest %s result %d"), *Order.DefinitionId.ToString(),int32(Result));
		}
		else if (Args[0] == TEXT("Destroy") && Combat && State)
		{
			Combat->ScheduleImpact(0,Source->GetEntityId(),6000,State->Step()+1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs TaixuProbeCommand(TEXT("Realm.TaixuProbe"), TEXT("Exercise Taixu infantry in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TaixuInfantryProbe));

TAutoConsoleVariable<int32> DragonSample(TEXT("Realm.DragonSample"), -1, TEXT("Local sky dragon state"));

void DragonProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmSkyDragonPIE")))
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	if (Args[0] == TEXT("Read"))
	{
		const auto* PC = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (PC)
		{
			for (const auto& Row : PC->BattleView().Entities)
			{
				if (FVector::Dist2D(Row.Location, Center) > 900.)
				{
					continue;
				}
				if (Row.Definition == TEXT("TAI_U15") && Row.Owner == 1)
				{
					Flags |= 1;
					Flags |= Row.CastHeading == 9001 ? 2 : 0;
					Flags |= Row.AbilityCooldown ? 4 : 0;
				}
				if (Row.Definition == TEXT("FED_U01") && Row.Owner == 0)
				{
					Flags |= Row.Health == 5760 ? 64 : 0;
					Flags |= Row.CloudSteps ? 8 : 0;
				}
			}
		}
		DragonSample.AsVariable()->Set(Flags, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		auto* Unit = World->SpawnActor<ARealmUnit>(Center + FVector(0.,0.,1200.), FRotator::ZeroRotator);
		Unit->Initialize(1, TEXT("TAI_U15"));
		Unit->SetMaxHealth(3335);
		Unit->Tags.Add(TEXT("DragonProbe"));
		FRealmBlockout::Dress(Unit, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	if (Args[0] == TEXT("Observe"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		auto* Enemy = World->SpawnActor<ARealmUnit>(Center + FVector(0.,715.,0.), FRotator::ZeroRotator);
		Enemy->Initialize(0, TEXT("FED_U01"));
		Enemy->SetMaxHealth(6000);
		FRealmBlockout::Dress(Enemy, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
	}
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("DragonProbe")))
		{
			continue;
		}
		const uint32 Id = It->GetEntityId();
		if (Args[0] == TEXT("Destroy"))
		{
			auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
			Combat->ScheduleImpact(0, Id, 5000, World->GetGameState<ARealmGameState>()->Step() + 1);
		}
		else if (Args[0] == TEXT("Observe"))
		{
			auto* Router = World->GetSubsystem<URealmOrderRouter>();
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.UnitIds = {Id};
			Order.DefinitionId = TEXT("TAI_A15");
			Order.Destination = Center + FVector(0.,715.,0.);
			Order.Sequence = Router->LastConsumed(1) + 1;
			const auto Cast = Router->Submit(1,Order);
			It->Stun(145);
			UE_LOG(LogTemp, Display, TEXT("Dragon probe breathe %d"), int32(Cast));
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs DragonProbeCommand(TEXT("Realm.DragonProbe"), TEXT("PIE test of breath"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DragonProbe));

TAutoConsoleVariable<int32> LordSample(TEXT("Realm.LordSample"), -1, TEXT("Local sword lord state"));

void LordProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmSwordLordPIE")))
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	if (Args[0] == TEXT("Read"))
	{
		const auto* PC = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (PC)
		{
			for (const auto& Row : PC->BattleView().Entities)
			{
				if (FVector::Dist2D(Row.Location, Center) > 900.)
				{
					continue;
				}
				if (Row.Definition == TEXT("TAI_U14") && Row.Owner == 1)
				{
					Flags |= 1;
					Flags |= Row.MobileSteps ? 2 : 0;
					Flags |= Row.AbilityCooldown ? 4 : 0;
					Flags |= !Row.ShotTargets.IsEmpty() ? 8 : 0;
				}
				if (Row.Definition == TEXT("FED_U01") && Row.Owner == 0)
				{
					Flags |= Row.Health < 6000 ? 64 : 0;
				}
			}
		}
		LordSample.AsVariable()->Set(Flags, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		auto* Unit = World->SpawnActor<ARealmUnit>(Center, FRotator::ZeroRotator);
		Unit->Initialize(1, TEXT("TAI_U14"));
		Unit->SetMaxHealth(1472);
		Unit->Tags.Add(TEXT("LordProbe"));
		FRealmBlockout::Dress(Unit, Data);
		auto* Enemy = World->SpawnActor<ARealmUnit>(Center + FVector(0.,715.,0.), FRotator::ZeroRotator);
		Enemy->Initialize(0, TEXT("FED_U01"));
		Enemy->SetMaxHealth(6000);
		FRealmBlockout::Dress(Enemy, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("LordProbe")))
		{
			continue;
		}
		const uint32 Id = It->GetEntityId();
		if (Args[0] == TEXT("Destroy"))
		{
			auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
			Combat->ScheduleImpact(0, Id, 2000, World->GetGameState<ARealmGameState>()->Step() + 1);
		}
		else if (Args[0] == TEXT("Ascend"))
		{
			auto* Router = World->GetSubsystem<URealmOrderRouter>();
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.UnitIds = {Id};
			Order.DefinitionId = TEXT("TAI_A14");
			Order.Sequence = Router->LastConsumed(1) + 1;
			const auto Cast = Router->Submit(1,Order);
			UE_LOG(LogTemp, Display, TEXT("Lord probe ascend %d"), int32(Cast));
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs LordProbeCommand(TEXT("Realm.LordProbe"), TEXT("PIE test of ascension"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LordProbe));

TAutoConsoleVariable<int32> MasterSample(TEXT("Realm.MasterSample"), -1, TEXT("Local formation master state"));

void MasterProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmFormationMasterPIE")))
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	if (Args[0] == TEXT("Read"))
	{
		const auto* PC = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (PC)
		{
			for (const auto& Row : PC->BattleView().Entities)
			{
				if (FVector::Dist2D(Row.Location, Center) > 900.)
				{
					continue;
				}
				if (Row.Definition == TEXT("TAI_U13") && Row.Owner == 1)
				{
					Flags |= 1;
					Flags |= Row.CastHeading ? 2 : 0;
					Flags |= Row.AbilityCooldown ? 4 : 0;
					Flags |= Row.Formation ? 8 : 0;
				}
				if (Row.Definition == TEXT("FED_U01") && Row.Owner == 0)
				{
					Flags |= Row.Health == 442 ? 64 : 0;
					Flags |= Row.Health == 232 ? 16 : 0;
				}
			}
		}
		MasterSample.AsVariable()->Set(Flags, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		auto* Unit = World->SpawnActor<ARealmUnit>(Center, FRotator::ZeroRotator);
		Unit->Initialize(1, TEXT("TAI_U13"));
		Unit->SetMaxHealth(420);
		Unit->Tags.Add(TEXT("MasterProbe"));
		FRealmBlockout::Dress(Unit, Data);
		auto* Enemy = World->SpawnActor<ARealmUnit>(Center + FVector(0.,715.,0.), FRotator::ZeroRotator);
		Enemy->Initialize(0, TEXT("FED_U01"));
		Enemy->SetMaxHealth(500);
		FRealmBlockout::Dress(Enemy, Data);
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		// Wait for the opening strike on both views before measuring the storm separately.
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		FRealmOrder Attack;
		Attack.Kind = ERealmOrderKind::Attack;
		Attack.TargetEntityId = Enemy->GetEntityId();
		Attack.UnitIds = {Unit->GetEntityId()};
		Attack.Sequence = Router->LastConsumed(1) + 1;
		const auto Result = Router->Submit(1, Attack);
		UE_LOG(LogTemp, Display, TEXT("Master probe opening shot %d"), int32(Result));
		return;
	}
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("MasterProbe")))
		{
			continue;
		}
		const uint32 Id = It->GetEntityId();
		if (Args[0] == TEXT("Destroy"))
		{
			auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
			Combat->ScheduleImpact(0, Id, 600, World->GetGameState<ARealmGameState>()->Step() + 1);
		}
		else if (Args[0] == TEXT("Storm"))
		{
			auto* Site = World->SpawnActor<ARealmBuilding>(Center - FVector(0.,790.,0.), FRotator::ZeroRotator);
			const auto Anchor = Site->Initialize(1, TEXT("TAI_B04"));
			for (int32 I = 0; I < 3; ++I)
			{
				auto* Guard = World->SpawnActor<ARealmUnit>(Center + FVector((I - 1) * 310.,-465.,0.), FRotator::ZeroRotator);
				Guard->Initialize(1, TEXT("TAI_U03"));
				Guard->SetMaxHealth(250);
				Guard->Stun(200);
			}
			auto* Router = World->GetSubsystem<URealmOrderRouter>();
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.UnitIds = {Anchor};
			Order.DefinitionId = TEXT("TAI_A16");
			Order.Sequence = Router->LastConsumed(1) + 1;
			const auto Formation = Router->Submit(1,Order);
			Order.UnitIds = {Id};
			Order.DefinitionId = TEXT("TAI_A13");
			++Order.Sequence;
			const auto Cast = Router->Submit(1,Order);
			It->Stun(200);
			UE_LOG(LogTemp, Display, TEXT("Master probe formation %d cast %d"), int32(Formation), int32(Cast));
		}
		return;
	}
}

FAutoConsoleCommandWithWorldAndArgs MasterProbeCommand(TEXT("Realm.MasterProbe"), TEXT("PIE test of the sword storm"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MasterProbe));

TAutoConsoleVariable<int32> ShadeSample(TEXT("Realm.ShadeSample"), -1, TEXT("Visible sword and cloak states in PIE"));

void ShadeProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1
		|| !FParse::Param(FCommandLine::Get(), TEXT("RealmShadePIE")))
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (Player)
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (FVector::Dist2D(Row.Location, Center) > 1500.)
				{
					continue;
				}
				if (Row.Definition == TEXT("TAI_U12") && Row.Owner == 1)
				{
					Flags |= 1;
					Flags |= Row.bConcealed ? 2 : 0;
					Flags |= Row.ReconSteps ? 4 : 0;
					Flags |= Row.AbilityCooldown ? 8 : 0;
					Flags |= Row.bRemembered ? 64 : 0;
				}
				if (Row.Definition == TEXT("FED_U02") && Row.Owner == 0)
				{
					Flags |= Row.ScanRadius == 1400 ? 16 : 0;
					Flags |= Row.Health < 500 ? 32 : 0;
				}
			}
		}
		ShadeSample.AsVariable()->Set(Flags, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		for (int32 I = 0; I < 2; ++I)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Center + FVector(0., I ? 1250. : 0.,0.), FRotator::ZeroRotator);
			Unit->Initialize(I ? 0 : 1, I ? TEXT("FED_U02") : TEXT("TAI_U12"));
			Unit->SetMaxHealth(I ? 500 : 247);
			Unit->Tags.Add(TEXT("ShadeProbe"));
			FRealmBlockout::Dress(Unit, Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	uint32 Agent = 0;
	uint32 Scout = 0;
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("ShadeProbe")))
		{
			if (It->GetOwnerSeat() == 1)
			{
				Agent = It->GetEntityId();
			}
			else
			{
				Scout = It->GetEntityId();
			}
		}
	}
	if (Args[0] == TEXT("Destroy"))
	{
		auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
		auto* State = World->GetGameState<ARealmGameState>();
		if (Combat && State)
		{
			Combat->ScheduleImpact(0, Agent, 600, State->Step() + 1);
		}
		return;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	const bool bScan = Args[0] == TEXT("Scan");
	const uint8 Seat = bScan ? 0 : 1;
	FRealmOrder Order;
	Order.Sequence = Router->LastConsumed(Seat) + 1;
	Order.UnitIds = {bScan ? Scout : Agent};
	if (Args[0] == TEXT("Attack"))
	{
		Order.Kind = ERealmOrderKind::Attack;
		Order.TargetEntityId = Scout;
	}
	else if (bScan || Args[0] == TEXT("Hide"))
	{
		Order.Kind = ERealmOrderKind::Ability;
		Order.DefinitionId = bScan ? TEXT("FED_A02") : TEXT("TAI_A12");
	}
	else
	{
		return;
	}
	const auto Result = Router->Submit(Seat, Order);
	UE_LOG(LogTemp, Display, TEXT("Shade probe %s %d"), *Args[0], int32(Result));
}

FAutoConsoleCommandWithWorldAndArgs ShadeProbeCommand(TEXT("Realm.ShadeProbe"), TEXT("PIE test of stealth and detection"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ShadeProbe));

TAutoConsoleVariable<int32> SkyJunkSample(TEXT("Realm.SkyJunkSample"), -1, TEXT("PIE visibility of sky junk"));

void SkyJunkProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (Player)
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.bRemembered || Row.Definition != TEXT("TAI_U11") || Row.Owner != 1
					|| FVector::Dist2D(Row.Location, Center) > 120.)
				{
					continue;
				}
				Flags |= 1;
				Flags |= Row.AbilityCooldown ? 2 : 0;
				Flags |= Row.CastHeading == 9001 ? 4 : 0;
				Flags |= !Row.ShotTargets.IsEmpty() ? 8 : 0;
			}
		}
		SkyJunkSample.AsVariable()->Set(Flags, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		for (int32 I = 0; I < 2; ++I)
		{
			auto* Unit = World->SpawnActor<ARealmUnit>(Center + (I ? FVector(0., 720., 1200.) : FVector(0.,0.,1200.)),
				FRotator::ZeroRotator);
			Unit->Initialize(I ? 0 : 1, I ? TEXT("FED_U09") : TEXT("TAI_U11"));
			Unit->SetMaxHealth(471);
			Unit->Tags.Add(TEXT("SkyJunkProbe"));
			FRealmBlockout::Dress(Unit,Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	uint32 Source = 0;
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() == 1 && It->ActorHasTag(TEXT("SkyJunkProbe")))
		{
			Source = It->GetEntityId();
		}
	}
	if (Args[0] == TEXT("Cast"))
	{
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.Sequence = Router->LastConsumed(1) + 1;
		Order.UnitIds = {Source};
		Order.Destination = Center + FVector(0., 720., 0.);
		Order.DefinitionId = TEXT("TAI_A11");
		const auto Result = Router->Submit(1,Order);
		UE_LOG(LogTemp, Display, TEXT("SkyJunk result %d"), int32(Result));
	}
	else if (Args[0] == TEXT("Destroy"))
	{
		auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
		auto* State = World->GetGameState<ARealmGameState>();
		if (Combat && State)
		{
			Combat->ScheduleImpact(0,Source,600,State->Step()+1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs SkyJunkProbeCommand(TEXT("Realm.SkyJunkProbe"), TEXT("Check sky junk in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SkyJunkProbe));

TAutoConsoleVariable<int32> HerbalistSample(TEXT("Realm.HerbalistSample"), -1, TEXT("PIE visibility of medicine"));

void HerbalistProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (Player)
		{
			uint32 Patient = 0;
			uint32 Target = 0;
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.bRemembered || Row.Owner != 1 || FVector::Dist2D(Row.Location, Center) > 900.)
				{
					continue;
				}
				if (Row.Definition == TEXT("TAI_U09"))
				{
					Flags |= 1;
					Flags |= Row.AbilityCooldown ? 8 : 0;
					Target = Row.PillTarget;
				}
				if (Row.Definition == TEXT("TAI_U06"))
				{
					Patient = Row.Id;
					Flags |= 2;
					Flags |= Row.Health == 460 ? 4 : 0;
				}
			}
			Flags |= Target && Target == Patient ? 16 : 0;
		}
		HerbalistSample.AsVariable()->Set(Flags, ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector Offset[] = {{0.,0.,0.},{0.,680.,0.},{500.,290.,0.}};
			const FName Type[] = {TEXT("TAI_U09"),TEXT("TAI_U06"),TEXT("FED_U01")};
			auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset[I], FRotator::ZeroRotator);
			Unit->Initialize(I == 2 ? 0 : 1, Type[I]);
			Unit->SetMaxHealth(500);
			if (I == 1)
			{
				Unit->ApplyDamagePoints(200);
			}
			Unit->Tags.Add(TEXT("HerbalistProbe"));
			FRealmBlockout::Dress(Unit,Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	uint32 Source = 0;
	uint32 Patient = 0;
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() == 1 && It->ActorHasTag(TEXT("HerbalistProbe")))
		{
			if (It->GetDefinitionId() == TEXT("TAI_U09"))
			{
				Source = It->GetEntityId();
			}
			else
			{
				Patient = It->GetEntityId();
			}
		}
	}
	if (Args[0] == TEXT("Cast"))
	{
		auto* Router = World->GetSubsystem<URealmOrderRouter>();
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.Sequence = Router->LastConsumed(1) + 1;
		Order.UnitIds = {Source};
		Order.TargetEntityId = Patient;
		Order.DefinitionId = TEXT("TAI_A09");
		const auto Result = Router->Submit(1,Order);
		UE_LOG(LogTemp, Display, TEXT("Herbalist result %d"), int32(Result));
	}
	else if (Args[0] == TEXT("Destroy"))
	{
		auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
		auto* State = World->GetGameState<ARealmGameState>();
		if (Combat && State)
		{
			Combat->ScheduleImpact(0,Source,600,State->Step()+1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs HerbalistProbeCommand(TEXT("Realm.HerbalistProbe"), TEXT("Check medicine in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HerbalistProbe));

TAutoConsoleVariable<int32> RiderSample(TEXT("Realm.RiderSample"), -1, TEXT("Visible sword rider states for this PIE player"));

void SwordRiderProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	const FName Types[] = {TEXT("TAI_U07"), TEXT("TAI_U10")};
	if (Args[0] == TEXT("Read"))
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		int32 Flags = 0;
		if (Player)
		{
			for (const auto& Row : Player->BattleView().Entities)
			{
				if (Row.bRemembered || FVector::Dist2D(Row.Location,Center) > 2100.)
				{
					continue;
				}
				if (Row.Definition == Types[0])
				{
					Flags |= 1;
					Flags |= Row.bSwordArmed ? 4 : 0;
					Flags |= Row.AbilityCooldown ? 16 : 0;
					Flags |= !Row.ShotTargets.IsEmpty() ? 64 : 0;
				}
				if (Row.Definition == Types[1])
				{
					Flags |= 2;
					Flags |= Row.MobileSteps ? 8 : 0;
					Flags |= Row.AbilityCooldown ? 32 : 0;
					Flags |= !Row.ShotTargets.IsEmpty() ? 128 : 0;
				}
			}
		}
		RiderSample.AsVariable()->Set(Flags,ECVF_SetByCode);
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	if (Args[0] == TEXT("Stage") || Args[0] == TEXT("Targets"))
	{
		TArray<FString> Errors;
		const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
		if (!Data)
		{
			return;
		}
		const bool bStage = Args[0] == TEXT("Stage");
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Offset(I ? 450. : -450.,bStage ? 0. : I ? 890. : 1470.,I ? 1200. : 0.);
			const FName Code = bStage ? Types[I] : FName(I ? TEXT("FED_U09") : TEXT("FED_U01"));
			auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset,FRotator::ZeroRotator);
			Unit->Initialize(bStage ? 1 : 0,Code);
			Unit->SetMaxHealth(5000);
			Unit->Tags.Add(TEXT("RiderProbe"));
			FRealmBlockout::Dress(Unit,Data);
		}
		if (bStage)
		{
			// A passive observer reveals both launch positions and the landing to seat zero.
			auto* Scout = World->SpawnActor<ARealmUnit>(Center + FVector(0.,-460.,1200.),FRotator::ZeroRotator);
			Scout->Initialize(0,TEXT("FED_U09"));
			Scout->SetMaxHealth(5000);
			FRealmBlockout::Dress(Scout,Data);
		}
		World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
		return;
	}
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	auto* Combat = World->GetAuthGameMode()->FindComponentByClass<URealmCombatComponent>();
	auto* State = World->GetGameState<ARealmGameState>();
	for (TActorIterator<ARealmUnit> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() != 1 || !It->ActorHasTag(TEXT("RiderProbe")))
		{
			continue;
		}
		if (Args[0] == TEXT("Cast"))
		{
			const bool bAir = It->GetDefinitionId() == Types[1];
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::Ability;
			Order.Sequence = Router->LastConsumed(1) + 1;
			Order.UnitIds = {It->GetEntityId()};
			Order.DefinitionId = bAir ? TEXT("TAI_A10") : TEXT("TAI_A07");
			if (!bAir)
			{
				Order.Destination = It->GetActorLocation() + FVector(0.,800.,0.);
			}
			const auto Result = Router->Submit(1,Order);
			UE_LOG(LogTemp,Display,TEXT("Sword rider %s result %d"),*Order.DefinitionId.ToString(),int32(Result));
		}
		else if (Args[0] == TEXT("Destroy") && Combat && State)
		{
			Combat->ScheduleImpact(0,It->GetEntityId(),6000,State->Step()+1);
		}
	}
}

FAutoConsoleCommandWithWorldAndArgs RiderProbeCommand(TEXT("Realm.RiderProbe"), TEXT("Check sword riders in PIE"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SwordRiderProbe));

void StageAerie(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Data)
	{
		return;
	}
	const FVector Center(-100.,-11400.,1200.);
	auto Spawn = [&](uint8 Seat, FName Code, FVector Offset)
	{
		auto* Unit = World->SpawnActor<ARealmUnit>(Center + Offset, FRotator::ZeroRotator);
		Unit->Initialize(Seat,Code);
		Unit->SetMaxHealth(Seat ? Data->GetCatalog().GetUnits().FindChecked(Code).Health : 5000);
		FRealmBlockout::Dress(Unit, Data);
	};
	Spawn(1,TEXT("ARC_U10"),{-545.,0.,0.});
	Spawn(1,TEXT("ARC_U11"),{545.,0.,0.});
	Spawn(0,TEXT("FED_U09"),{-545.,950.,0.});
	Spawn(0,TEXT("FED_U01"),{545.,800.,-1200.});
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
}

FAutoConsoleCommandWithWorld AerieProbe(TEXT("Realm.TestAerie"), TEXT("Stage Arcane flyers and visible Federation targets"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageAerie));

TAutoConsoleVariable<int32> AerieState(TEXT("Realm.AerieState"), -1, TEXT("View of wyvern cooldown, breath heading and gust slow"));

void ReadAerie(UWorld* World)
{
	AerieState.AsVariable()->Set(-1, ECVF_SetByCode);
	if (World && World->WorldType == EWorldType::PIE)
	{
		const auto* Player = Cast<ARealmPlayerController>(World->GetFirstPlayerController());
		if (!Player)
		{
			return;
		}
		int32 Flags = 0;
		for (const auto& Row : Player->BattleView().Entities)
		{
			if (Row.bRemembered || FVector::Dist2D(Row.Location,FVector(-100.,-11400.,0.)) > 1800.)
			{
				continue;
			}
			if (Row.Definition == TEXT("ARC_U11"))
			{
				Flags |= 1;
				Flags |= Row.AbilityCooldown > 0 ? 2 : 0;
				Flags |= Row.CastHeading ? 4 : 0;
			}
			if (Row.Definition == TEXT("FED_U09") && Row.AirSlowPercent == 15)
			{
				Flags |= 8;
			}
		}
		AerieState.AsVariable()->Set(Flags, ECVF_SetByCode);
	}
}

FAutoConsoleCommandWithWorld AerieViewProbe(TEXT("Realm.ReadAerie"), TEXT("Read only this seat's flight observations"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&ReadAerie));

void FinishAerie(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	auto* State = World->GetGameState<ARealmGameState>();
	if (Combat && State)
	{
		for (TActorIterator<ARealmUnit> It(World); It; ++It)
		{
			if (It->GetOwnerSeat() == 1 && (It->GetDefinitionId() == TEXT("ARC_U10") || It->GetDefinitionId() == TEXT("ARC_U11"))
				&& FVector::Dist2D(It->GetActorLocation(),FVector(-100.,-11400.,0.)) < 800.)
			{
				Combat->ScheduleImpact(0,It->GetEntityId(),600,State->Step()+1);
			}
		}
	}
}

FAutoConsoleCommandWithWorld AerieFinishProbe(TEXT("Realm.FinishAerie"), TEXT("Destroy the staged flyers in sight of both seats"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&FinishAerie));

void StageSpecialists(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Data)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	for (bool bWalker : {true, false})
	{
		const FName Kind = bWalker ? TEXT("ARC_U07") : TEXT("ARC_U09");
		const FVector Point = Center + FVector(bWalker ? -270. : 270.,0.,0.);
		auto* Unit = World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(1, Kind);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Kind).Health);
		if (bWalker)
		{
			Unit->ApplyDamagePoints(90);
		}
		FRealmBlockout::Dress(Unit, Data);
	}
	auto* Watch = World->SpawnActor<ARealmBuilding>(Center + FVector(0.,2000.,0.), FRotator::ZeroRotator);
	Watch->Initialize(0, TEXT("FED_B10"));
	Watch->SetMaxHealth(1450);
	FRealmBlockout::Dress(Watch, Data);
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
}

FAutoConsoleCommandWithWorld SpecialistsProbe(TEXT("Realm.TestSpecialists"), TEXT("Stage a wounded walker and a healer in sight of the host"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageSpecialists));

void StageScholars(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Mode = World->GetAuthGameMode();
	auto* Lines = Mode ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!Lines || !Lines->Civilization.IsValid() || !Data)
	{
		return;
	}
	const FVector Center(-100.,-11400.,0.);
	for (int32 I = 0; I < 3; ++I)
	{
		auto* Caster = World->SpawnActor<ARealmUnit>(Center + FVector((I-1)*610.,0.,0.), FRotator::ZeroRotator);
		const FName Kind(*FString::Printf(TEXT("ARC_U0%d"), I + 3));
		Caster->Initialize(1, Kind);
		Caster->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Kind).Health);
		FRealmBlockout::Dress(Caster, Data);
		auto* Tower = World->SpawnActor<ARealmBuilding>(Center + FVector((I-1)*1000.,-2000.,0.), FRotator::ZeroRotator);
		Tower->Initialize(1, TEXT("ARC_B04"));
		Lines->Civilization->Elements.RegisterTower(Tower);
	}
	auto* Watch = World->SpawnActor<ARealmBuilding>(Center + FVector(0.,1950.,0.), FRotator::ZeroRotator);
	Watch->Initialize(0, TEXT("FED_B10"));
	Watch->SetMaxHealth(1450);
	FRealmBlockout::Dress(Watch, Data);
	auto* Target = World->SpawnActor<ARealmUnit>(Center + FVector(0.,720.,0.), FRotator::ZeroRotator);
	Target->Initialize(0, TEXT("FED_U01"));
	Target->SetMaxHealth(6000);
	FRealmBlockout::Dress(Target, Data);
	World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
}

FAutoConsoleCommandWithWorld ScholarsProbe(TEXT("Realm.TestScholars"), TEXT("Observe Arcane spell gestures from both sides in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageScholars));

void StageHostAircraft(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	for (TActorIterator<ARealmBuilding> It(World); It; ++It)
	{
		if (It->GetOwnerSeat() == 1 && It->GetDefinitionId() == TEXT("FED_B09"))
		{
			TArray<FString> Errors;
			const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
			if (!Data)
			{
				return;
			}
			const FVector At = It->GetActorLocation() + FVector(0.,1120.,1200.);
			if (auto* Plane = World->SpawnActor<ARealmUnit>(At, FRotator::ZeroRotator))
			{
				Plane->Initialize(0, TEXT("NGT_U10"));
				Plane->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("NGT_U10")).Health);
				FRealmBlockout::Dress(Plane, Data);
				World->GetSubsystem<URealmFogOfWarSubsystem>()->RefreshCurrent();
			}
			return;
		}
	}
}

FAutoConsoleCommandWithWorld HostAircraftProbe(TEXT("Realm.TestHostAircraft"), TEXT("Stage an opposing aircraft near guest air defense in PIE"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&StageHostAircraft));
}

#endif
