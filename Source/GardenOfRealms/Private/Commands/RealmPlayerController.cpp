#include "Commands/RealmPlayerController.h"
#include "Art/RealmBridgeVisual.h"
#include "UI/RealmUserSettings.h"
#include "UI/RealmPause.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Core/RealmGameState.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Core/RealmGameMode.h"
#include "Network/RealmLanSessionService.h"
#include "Commands/RealmOrderRouter.h"
#include "Core/RealmEntity.h"
#include "Core/RealmPlayerState.h"
#include "Camera/RealmCameraPawn.h"
#include "Core/RealmLayout.h"
#include "Core/RealmBlockout.h"
#include "Core/RealmCatalogAsset.h"
#include "Network/RealmTravelCoordinator.h"
#include "Engine/GameInstance.h"
#include "Economy/RealmHarvestComponent.h"
#include "Units/RealmUnit.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Core/RealmTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameModeBase.h"
#include "UI/RealmResult.h"
#include "UObject/ConstructorHelpers.h"

ARealmPlayerController::ARealmPlayerController()
{
	static ConstructorHelpers::FClassFinder<URealmResult> Result(TEXT("/Game/UI/WBP_Result"));
	ResultClass = Result.Class;
}

void ARealmPlayerController::ShowResult()
{
	if (GetNetMode() == NM_Client && !PrivateReport)
	{
		return;
	}
	if (!bHasResult && ResultClass && IsLocalController())
	{
		if (BattleMenu.IsValid())
		{
			BattleMenu->Dismiss();
			BattleMenu.Reset();
		}
		FlushPressedKeys();
		bHasResult = true;
		auto* Panel = CreateWidget<URealmResult>(this, ResultClass);
		Panel->SetIsFocusable(true);
		Panel->AddToViewport(10);
		SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Panel->TakeWidget()));
		if (!HasAuthority())
		{
			ServerResultShown(BattleRound);
		}
	}
}

bool ARealmPlayerController::Surrender()
{
	if (!HasAuthority())
	{
		if (!RemoteProduction || Remaining != 0 || bEliminated || bSurrenderPending)
		{
			return false;
		}
		bSurrenderPending = true;
		ServerSurrender();
		return true;
	}
	auto* Mode = GetWorld()->GetAuthGameMode();
	if (GetNetMode() == NM_ListenServer)
	{
		const auto* Identity = GetPlayerState<ARealmPlayerState>();
		const auto* Battle = Cast<ARealmGameMode>(Mode);
		if (!Identity || Identity->GetSeatId() != Seat || !Battle || Battle->IsAborting())
		{
			return false;
		}
	}
	auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
	return Combat && Combat->Surrender(Seat);
}

void ARealmPlayerController::ServerSurrender_Implementation()
{
	Surrender();
}

bool ARealmPlayerController::IsBattleMenuOpen() const
{
	return BattleMenu.IsValid() && BattleMenu->IsInViewport();
}

void ARealmPlayerController::OpenBattleMenu()
{
	if (!IsLocalController() || bHasResult || IsBattleMenuOpen())
	{
		return;
	}
	ConfirmExitUntil = 0.;
	auto* Type = LoadClass<URealmPause>(nullptr, TEXT("/Game/UI/WBP_Pause.WBP_Pause_C"));
	if (auto* Panel = CreateWidget<URealmPause>(this, Type ? Type : URealmPause::StaticClass()))
	{
		BattleMenu = Panel;
		Panel->Open();
	}
}

FString ARealmPlayerController::ExitLabel() const
{
	if (GetNetMode() == NM_Standalone)
	{
		return TEXT("返回主菜单");
	}
	if (ConfirmExitUntil > FPlatformTime::Seconds())
	{
		return HasAuthority() ? TEXT("确认中止全局？") : bEliminated ? TEXT("确认离开？") : TEXT("确认交给电脑？");
	}
	return HasAuthority() ? TEXT("中止会战") : TEXT("离开会战");
}

void ARealmPlayerController::RequestExit()
{
	if (GetNetMode() == NM_Standalone)
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_Boot"));
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (ConfirmExitUntil <= Now)
	{
		ConfirmExitUntil = Now + 4.;
		return;
	}
	ConfirmExitUntil = 0.;
	if (auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>())
	{
		Mode->AbortBattle();
	}
	else
	{
		GetGameInstance()->GetSubsystem<URealmLanSessionService>()->Leave();
	}
}

void ARealmPlayerController::ClientHostAborted_Implementation()
{
	GetGameInstance()->GetSubsystem<URealmLanSessionService>()->HostAborted();
}

uint32 ARealmPlayerController::CoreId() const
{
	if (!HasAuthority())
	{
		return LocalView.Core;
	}
	auto* Mode = GetWorld()->GetAuthGameMode();
	const auto* Harvest = Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
	return Harvest ? Harvest->GetCore(Seat) : 0;
}

FString ARealmPlayerController::CivilizationCode() const
{
	const auto* Core = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(CoreId());
	return Core ? Core->GetDefinitionId().ToString().Left(3) : FString();
}

ARealmBuilding* ARealmPlayerController::SelectedFacility() const
{
	const auto Ids = GetSelectedIds();
	auto* Building = Ids.Num() == 1 ? Cast<ARealmBuilding>(GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Ids[0])) : nullptr;
	return Building && Building->GetOwnerSeat() == Seat ? Building : nullptr;
}

ERealmOrderResult ARealmPlayerController::SubmitFacilityOrder(ERealmOrderKind Kind, uint32 Facility, FName Definition, FVector Point)
{
	FRealmOrder Order;
	Order.Kind = Kind;
	Order.Sequence = NextSequence++;
	Order.UnitIds = {Facility};
	Order.DefinitionId = Definition;
	Order.Destination = Point;
	return SubmitLocal(Order);
}

bool ARealmPlayerController::OrderProduction(FName Id)
{
	const auto* Facility = SelectedFacility();
	return OrderProductionAt(Facility ? Facility->GetEntityId() : 0, Id);
}

bool ARealmPlayerController::SelectFacility(uint32 FacilityId)
{
	const auto* Site = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(FacilityId);
	if (bEliminated || !Site || !Site->IsA<ARealmBuilding>() || Site->GetOwnerSeat() != Seat || !Site->IsVisibleTo(Seat))
	{
		return false;
	}
	BlueprintId = NAME_None;
	bAttackPending = false;
	Press.Reset();
	Selection.Replace(Seat, {FacilityId});
	return true;
}

bool ARealmPlayerController::OrderProductionAt(uint32 FacilityId, FName Id)
{
	const auto Result = FacilityId ? SubmitFacilityOrder(ERealmOrderKind::Produce, FacilityId, Id)
		: ERealmOrderResult::InvalidSource;
	if (Result == ERealmOrderResult::Pending)
	{
		GroupMessage = RealmOrderMessage(Result, ERealmOrderKind::Produce);
		return true;
	}
	const bool bQueued = Result == ERealmOrderResult::Accepted;
	GroupMessage = bQueued ? TEXT("已加入队列") : TEXT("无法排产，请检查生产设施、前置条件与数量上限");
	return bQueued;
}

bool ARealmPlayerController::CancelProduction()
{
	const auto* Facility = SelectedFacility();
	auto* Lines = GetProduction();
	if (Facility && Lines)
	{
		const auto& Jobs = Lines->GetJobs(Facility->GetEntityId());
		if (!Jobs.IsEmpty() && Jobs[0].Seat == Seat)
		{
			FRealmOrder Order;
			Order.Kind = ERealmOrderKind::CancelProduction;
			Order.Sequence = NextSequence++;
			Order.UnitIds = {Facility->GetEntityId()};
			Order.JobId = Jobs[0].Id;
			const auto Result = SubmitLocal(Order);
			if (Result == ERealmOrderResult::Pending)
			{
				GroupMessage = RealmOrderMessage(Result, Order.Kind);
				return true;
			}
			if (Result != ERealmOrderResult::Accepted)
			{
				return false;
			}
			GroupMessage = TEXT("已取消，退回已付庭晶");
			return true;
		}
	}
	return false;
}

void ARealmPlayerController::UpdateHiddenComponents(const FVector& ViewLocation, TSet<FPrimitiveComponentId>& HiddenComponents)
{
	Super::UpdateHiddenComponents(ViewLocation, HiddenComponents);
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	if (!Nav || !Nav->Bay() || !Nav->Bay()->IsOldRoadOpen() || Seat == MAX_uint8)
	{
		return;
	}
	const bool bLower = ARealmBridgeVisual::WantsLower(GetWorld());
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->VisibleIds(Seat))
	{
		const auto* Entity = Registry->Find(Id);
		if (Entity && ARealmBridgeVisual::OnOtherLevel(*Entity, bLower))
		{
			for (auto* Part : TInlineComponentArray<UPrimitiveComponent*>(Entity))
			{
				HiddenComponents.Add(Part->GetPrimitiveSceneId());
			}
		}
	}
}

void ARealmPlayerController::BeginPlay()
{
	Super::BeginPlay();
	Selection = FRealmSelection(GetWorld()->GetSubsystem<URealmEntityRegistry>());
	Selection.Replace(Seat, {});
}

void ARealmPlayerController::ClientPrepareBattle_Implementation(uint8 SeatId, int32 Count, uint8 Spawn, uint32 Round)
{
	BattleRound = Round;
	Remaining = -1;
	Seat = SeatId;
	Selection.Replace(Seat, {});
	const FString Level = UGameplayStatics::GetCurrentLevelName(this);
	const FString Map = Level == TEXT("L_OPEN") ? TEXT("OPEN") : Level == TEXT("L_BAY") ? TEXT("BAY") : TEXT("");
	const FString Path = FString::Printf(TEXT("/Game/Data/Maps/DA_%s_%d.DA_%s_%d"), *Map, Count, *Map, Count);
	const auto* Layout = LoadObject<URealmLayout>(nullptr, *Path);
	TArray<FString> Errors;
	FRealmLayoutData Sites;
	bool bValid = Layout && Layout->Resolve(FName(*Map), Count, Sites) && Sites.Starts.IsValidIndex(Spawn)
		&& URealmCatalogAsset::LoadValidated(Errors) != nullptr;
#if WITH_DEV_AUTOMATION_TESTS
	if (SeatId == 1 && Round == 1 && FParse::Param(FCommandLine::Get(), TEXT("RealmTestLoadFailure")))
	{
		bValid = false;
	}
#endif
	if (bValid)
	{
		if (!HasAuthority())
		{
			RemoteCatalog = URealmCatalogAsset::LoadValidated(Errors);
			auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
			Nav->Configure(RemoteCatalog, false);
			if (Sites.bOpenField)
			{
				Nav->ConfigureOpenField(Sites);
				FRealmBlockout::OpenField(GetWorld(), Sites);
			}
			else
			{
				Nav->ConfigureBay(Count);
				Nav->Bay()->ConfigureLayout(Sites);
			}
			if (!Sites.bOpenField && Count == 3)
			{
				FRealmBlockout::ShortRing(GetWorld());
			}
			auto& Rules = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
			Rules.Configure(GetWorld(), RemoteCatalog, nullptr, Sites.HalfExtent);
			Rules.ApplyLayout(FName(*Map), Sites);
			for (const auto& Forest : Sites.Woodlands)
			{
				FRealmBlockout::Woodland(GetWorld(), Forest.Center, Forest.Direction);
			}
		}
		InitialFocus = Sites.Starts[Spawn];
		InitialExtent = Sites.HalfExtent;
		ApplyInitialFocus();
	}
	ServerLoaded(Round, bValid);
}

void ARealmPlayerController::OnRep_Pawn()
{
	Super::OnRep_Pawn();
	ApplyInitialFocus();
}

void ARealmPlayerController::ApplyInitialFocus()
{
	if (InitialExtent > 0. && IsLocalController())
	{
		if (auto* Camera = Cast<ARealmCameraPawn>(GetPawn()))
		{
			Camera->SetHalfMap(InitialExtent);
			Camera->FocusGround(InitialFocus);
			InitialExtent = 0.;
		}
	}
}

void ARealmPlayerController::ServerLoaded_Implementation(uint32 Round, bool bValid)
{
	auto* Session = GetGameInstance()->GetSubsystem<URealmTravelCoordinator>();
	const double Now = FPlatformTime::Seconds();
	if (Session->ConfirmLoad(Round, Seat, bValid, Now))
	{
		UE_LOG(LogTemp, Display, TEXT("Realm loaded seat=%d round=%u valid=%d"), Seat, Round, bValid);
	}
}

void ARealmPlayerController::ClientCountdown_Implementation(int32 Seconds)
{
	Remaining = Seconds;
}

void ARealmPlayerController::AssignSeat(uint8 InSeat)
{
	if (HasAuthority() && InSeat < MaxRealmSeats)
	{
		PendingVehicleLosses.Reset();
		Seat = InSeat;
		if (GetNetMode() == NM_Standalone)
		{
			NextSequence = GetWorld()->GetSubsystem<URealmOrderRouter>()->LastConsumed(Seat) + 1;
			// Offline matches have no network snapshots. Apply the same filter after each fog update.
			LocalView = FRealmSeatView();
			LocalView.Seat = Seat;
			auto& AfterVision = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->AfterVision;
			if (!AfterVision.IsBoundToObject(this))
			{
				AfterVision.AddWeakLambda(this, [this](int64 Step)
				{
					const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
					LocalView.Seat = Seat;
					LocalView.Step = Step;
					LocalView.RefreshEffects(bEliminated ? nullptr : Civ, *GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>());
				});
			}
		}
		if (auto* State = GetPlayerState<ARealmPlayerState>())
		{
			State->BindSeat(Seat);
		}
		Selection.Replace(Seat, {});
		FlushPressedKeys();
	}
}

void ARealmPlayerController::FlushPressedKeys()
{
	if (auto* Camera = Cast<ARealmCameraPawn>(GetPawn()))
	{
		Camera->ClearCameraInput();
	}
	Press.Reset();
	bAttackPending = false;
	BlueprintId = NAME_None;
	PendingBuild = 0;
	LastClickTime = LastGroupTime = -1.;
	GroupMessage.Reset();
	Super::FlushPressedKeys();
}

void ARealmPlayerController::FocusSelectionType(FName Type)
{
	if (bEliminated || !BlueprintId.IsNone())
	{
		return;
	}
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	auto Matches = GetSelectedIds();
	Matches.RemoveAll([&](uint32 Id)
	{
		const auto* Member = Registry->Find(Id);
		return !Member || Member->GetDefinitionId() != Type;
	});
	if (!Matches.IsEmpty())
	{
		Selection.Replace(Seat, Matches);
		Press.Reset();
		bAttackPending = false;
		GroupMessage.Reset();
		Rejection.Reset();
		LastGroupTime = -1.;
	}
}

void ARealmPlayerController::CommandSelection(ERealmOrderKind Kind)
{
	if (bEliminated || GetSelectionCount() == 0)
	{
		return;
	}
	Press.Reset();
	bAttackPending = Kind == ERealmOrderKind::AttackMove;
	if (bAttackPending)
	{
		GroupMessage = TEXT("点选攻击移动位置");
	}
	else if (Kind == ERealmOrderKind::Stop || Kind == ERealmOrderKind::Guard)
	{
		Issue(Kind, FVector::ZeroVector, 0, false);
	}
}

bool ARealmPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (IsBattleMenuOpen())
	{
		return true;
	}
	const bool bHandled = Super::InputKey(Params);
	if (Seat >= MaxRealmSeats || !IsLocalController() || !FSlateApplication::IsInitialized())
	{
		return bHandled;
	}
	const auto Modifiers = FSlateApplication::Get().GetModifierKeys();
	const double Now = GetWorld()->GetRealTimeSeconds();
	const bool bDown = Params.Event == IE_Pressed || Params.Event == IE_DoubleClick;
	if (bDown && Params.Key == EKeys::Escape && GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay())
	{
		OpenBattleMenu();
		return true;
	}
	if (bEliminated)
	{
		return bHandled;
	}
	if (!BlueprintId.IsNone() && (Params.Key == EKeys::LeftMouseButton || Params.Key == EKeys::RightMouseButton))
	{
		if (bDown && Params.Key == EKeys::RightMouseButton)
		{
			BlueprintId = NAME_None;
			PendingBuild = 0;
			GroupMessage.Reset();
		}
		else if (bDown)
		{
			FVector2D Mouse;
			if (GetMousePosition(Mouse.X, Mouse.Y))
			{
				ConfirmBuilding(Mouse);
			}
		}
		return true;
	}
	if (bDown && (Params.Key == EKeys::RightMouseButton || (bAttackPending && Params.Key == EKeys::LeftMouseButton)))
	{
		FVector2D Mouse;
		if (GetMousePosition(Mouse.X, Mouse.Y))
		{
			CommandAt(Mouse, Modifiers.IsShiftDown(), bAttackPending);
		}
		Press.Reset();
		bAttackPending = false;
		return true;
	}
	const auto& Keys = URealmUserSettings::For(GetWorld());
	if (bDown && Keys.IsCommand(Params.Key) && GetSelectionCount() > 0)
	{
		CommandSelection(Params.Key == Keys.AttackMove ? ERealmOrderKind::AttackMove :
			Params.Key == Keys.Stop ? ERealmOrderKind::Stop : ERealmOrderKind::Guard);
		return true;
	}
	if (Params.Key == EKeys::LeftMouseButton)
	{
		FVector2D Mouse;
		if (!GetMousePosition(Mouse.X, Mouse.Y))
		{
			Press.Reset();
			return bHandled;
		}
		if (bDown)
		{
			Press = Mouse;
			return true;
		}
		if (Params.Event == IE_Released && Press)
		{
			const bool bClick = (*Press - Mouse).SizeSquared() <= 25.;
			const bool bDouble = bClick && Now - LastClickTime <= .25 && (Mouse - PreviousClick).SizeSquared() <= 36.;
			SelectScreen(*Press, Mouse, Modifiers.IsShiftDown(), bDouble);
			LastClickTime = bClick && !bDouble ? Now : -1.;
			PreviousClick = Mouse;
			Press.Reset();
			return true;
		}
	}
	if (bDown)
	{
		static const TArray<FKey> Numbers{EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four,
			EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
		const int32 Index = Numbers.IndexOfByKey(Params.Key);
		if (Index != INDEX_NONE)
		{
			UseGroup(Index, Modifiers.IsControlDown(), Now);
			return true;
		}
	}
	return bHandled;
}

TOptional<FBox2D> ARealmPlayerController::GetDragRect() const
{
	FVector2D Mouse;
	if (!Press || !GetMousePosition(Mouse.X, Mouse.Y) || (*Press - Mouse).SizeSquared() <= 25.)
	{
		return {};
	}
	return FBox2D(Press->ComponentMin(Mouse), Press->ComponentMax(Mouse));
}

const ARealmEntity* ARealmPlayerController::Pick(FVector2D Cursor, bool bOwnedOnly) const
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const bool bUnder = ARealmBridgeVisual::WantsLower(GetWorld());
	const ARealmEntity* Closest = nullptr;
	double Best = TNumericLimits<double>::Max();
	for (uint32 Id : Registry->VisibleIds(Seat))
	{
		const ARealmEntity* Entity = Registry->Find(Id);
		FVector2D Pixel;
		if (!Entity || (bOwnedOnly && (Entity->GetOwnerSeat() != Seat || Entity->IsA<ARealmSoulLamp>()))
			|| !ProjectWorldLocationToScreen(Entity->GetActorLocation(), Pixel))
		{
			continue;
		}
		FVector2D Top;
		ProjectWorldLocationToScreen(Entity->GetActorLocation() + FVector(0., 0., Entity->GetPickHeight()), Top);
		FVector2D Side;
		ProjectWorldLocationToScreen(Entity->GetActorLocation() + FVector(0., Entity->GetPickRadius(), 0.), Side);
		const double Radius = FMath::Max(8., (Pixel - Side).Size());
		const double Distance = FMath::PointDistToSegment(FVector(Cursor, 0.), FVector(Pixel, 0.), FVector(Top, 0.));
		// In the overlapping spans a deck deposit must not consume a lower-road click.
		if (ARealmBridgeVisual::OnOtherLevel(*Entity, bUnder))
		{
			continue;
		}
		if (Distance <= Radius && Distance < Best)
		{
			Closest = Entity;
			Best = Distance;
		}
	}
	return Closest;
}

void ARealmPlayerController::SelectScreen(FVector2D Start, FVector2D End, bool bToggle, bool bSameType)
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const bool bBox = (End - Start).SizeSquared() > 25.;
	const auto* Closest = bBox ? nullptr : Pick(End, true);
	TArray<uint32> Candidates;
	if (bBox || (Closest && bSameType))
	{
		const bool bUnder = ARealmBridgeVisual::WantsLower(GetWorld());
		int32 Width, Height;
		GetViewportSize(Width, Height);
		const FBox2D Bounds = bBox ? FBox2D(Start.ComponentMin(End), Start.ComponentMax(End))
			: FBox2D(FVector2D::ZeroVector, FVector2D(Width, Height));
		for (uint32 Id : Registry->VisibleIds(Seat))
		{
			const ARealmEntity* Entity = Registry->Find(Id);
			FVector2D Pixel;
			if (Entity && Entity->GetOwnerSeat() == Seat && !Entity->IsA<ARealmSoulLamp>()
				&& !ARealmBridgeVisual::OnOtherLevel(*Entity, bUnder)
				&& (!Closest || Entity->GetDefinitionId() == Closest->GetDefinitionId())
				&& ProjectWorldLocationToScreen(Entity->GetActorLocation(), Pixel) && Bounds.IsInsideOrOn(Pixel))
			{
				Candidates.Add(Id);
			}
		}
	}
	else if (Closest)
	{
		Candidates.Add(Closest->GetEntityId());
	}
	if (bToggle)
	{
		Selection.Toggle(Candidates);
	}
	else
	{
		Selection.Replace(Seat, Candidates);
	}
	bAttackPending = false;
	GroupMessage.Reset();
	Rejection.Reset();
	LastGroupTime = -1.;
}

void ARealmPlayerController::UseGroup(uint8 Index, bool bStore, double Time)
{
	bAttackPending = false;
	if (bStore)
	{
		Selection.StoreGroup(Index);
		GroupMessage = FString::Printf(TEXT("已编入 %d 组"), Index);
		LastGroupTime = -1.;
		return;
	}
	Selection.RecallGroup(Index);
	GroupMessage = FString::Printf(TEXT("第 %d 组"), Index);
	if (Index == LastGroup && Time - LastGroupTime <= .35)
	{
		auto* Camera = Cast<ARealmCameraPawn>(GetPawn());
		const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
		const TArray<uint32> Live = GetSelectedIds();
		if (Camera && !Live.IsEmpty())
		{
			FVector Center = FVector::ZeroVector;
			for (uint32 Id : Live)
			{
				Center += Registry->Find(Id)->GetActorLocation();
			}
			Camera->FocusGround(Center / Live.Num());
		}
	}
	LastGroup = Index;
	LastGroupTime = Time;
}

namespace
{
const FRealmAbilityDefinition* TargetedSkill(const ARealmEntity* Unit)
{
	const auto* Catalog = Unit ? Unit->GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData() : nullptr;
	if (Catalog && Unit->IsA<ARealmBuilding>())
	{
		return Catalog->GetCatalog().GetAbilities().Find(FRealmAbilityResolver::UltimateFor(Unit->GetDefinitionId()));
	}
	const auto* Spec = Catalog ? Catalog->GetCatalog().GetUnits().Find(Unit->GetDefinitionId()) : nullptr;
	static const TSet<FName> Supported = {TEXT("ARC_A03"), TEXT("ARC_A04"), TEXT("ARC_A05"), TEXT("ARC_A06"),
		TEXT("ARC_A08"), TEXT("ARC_A12"), TEXT("ARC_A13"), TEXT("TAI_A03"), TEXT("TAI_A04")};
	return Spec && (Supported.Contains(Spec->AbilityId) || FRealmAbilityResolver::TargetsEnemyUnit(Spec->AbilityId)
		|| FRealmAbilityResolver::IsDirectedSkill(Unit->GetDefinitionId(), Spec->AbilityId))
		? Catalog->GetCatalog().GetAbilities().Find(Spec->AbilityId) : nullptr;
}
}

FString ARealmPlayerController::GetSelectionMessage() const
{
	if (!bEliminated && !Rejection.IsEmpty() && GetWorld()->GetRealTimeSeconds() < RejectionUntil)
	{
		return Rejection;
	}
	const auto Ids = GetSelectedIds();
	const int32 Count = Ids.Num();
	const auto* Unit = Count == 1 ? GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Ids[0]) : nullptr;
	const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
	FString SelfSkillHint;
	if (const auto* Field = Unit ? FRealmAbilityResolver::FieldFor(Unit->GetDefinitionId()) : nullptr)
	{
		const auto* Actor = CastChecked<ARealmUnit>(Unit);
		const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		const auto* Ability = Data ? Data->GetCatalog().GetAbilities().Find(Field->Skill) : nullptr;
		const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
		const int32 Left = Civ ? Civ->Abilities.FieldSteps(Ids[0]) : Row ? Row->FieldSteps : 0;
		const int32 Time = HasAuthority() ? Actor->CombatSkillCooldown() : Row ? Row->AbilityCooldown : 0;
		const FString Status = Left ? FString::Printf(TEXT("剩余 %.1f 秒"), Left * .05)
			: Time ? FString::Printf(TEXT("冷却 %.1f 秒"), Time * .05)
			: FString::Printf(TEXT("右键自身，持续 %d 秒"), Field->Duration / 20);
		const FString Name = Ability ? Ability->NameZh : Field->Skill.ToString();
		return FString::Printf(TEXT("%s　·　%d 米　·　%s　·　%s"), *Name, Field->Radius / 100, Field->Description, *Status);
	}
	if (const auto* Mobile = Unit ? FRealmAbilityResolver::MobileFor(Unit->GetDefinitionId()) : nullptr)
	{
		const auto* Actor = CastChecked<ARealmUnit>(Unit);
		const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		const auto* Ability = Data ? Data->GetCatalog().GetAbilities().Find(Mobile->Skill) : nullptr;
		const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
		const int32 Left = HasAuthority() ? Actor->MobileSteps() : Row ? Row->MobileSteps : 0;
		const int32 Cooldown = HasAuthority() ? Actor->MobileCooldown() : Row ? Row->AbilityCooldown : 0;
		const int32 Shield = HasAuthority() ? Actor->GetShield() : Row ? Row->Shield : 0;
		const FString Detail = Mobile->Shield ? FString::Printf(TEXT("护盾 %d/%d"), Left ? Shield : Mobile->Shield, Mobile->Shield)
			: Mobile->Reduction ? FString::Printf(TEXT("减伤 %d%%"), Mobile->Reduction)
			: Mobile->IntervalReduction ? FString::Printf(TEXT("攻击间隔缩短 %d%%"), Mobile->IntervalReduction)
			: FString::Printf(TEXT("加速 %d%%"), Mobile->SpeedBonus);
		const FString Status = Left ? FString::Printf(TEXT("剩余 %.1f 秒"), Left * .05)
			: Cooldown ? FString::Printf(TEXT("冷却 %.1f 秒"), Cooldown * .05)
			: FString::Printf(TEXT("右键自身施放，持续 %d 秒"), Mobile->Duration / 20);
		const FString Title = Ability ? Ability->NameZh : Mobile->Skill.ToString();
		const FString Speed = Mobile->SpeedBonus && Mobile->IntervalReduction ? FString::Printf(TEXT("，移速提高 %d%%"), Mobile->SpeedBonus) : FString();
		SelfSkillHint = Mobile->Shield && !Left ? FString::Printf(TEXT("%s　·　%d 点护盾　·　%s"), *Title, Mobile->Shield, *Status)
			: FString::Printf(TEXT("%s　·　%s%s　·　%s"), *Title, *Detail, *Speed, *Status);
	}
	if (const auto* Recon = Unit ? FRealmAbilityResolver::ReconFor(Unit->GetDefinitionId()) : nullptr)
	{
		const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		const auto* Ability = Data ? Data->GetCatalog().GetAbilities().Find(Recon->Skill) : nullptr;
		const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
		const int32 Left = Civ ? Civ->Abilities.ReconSteps(Ids[0]) : Row ? Row->ReconSteps : 0;
		const int32 Cooldown = Civ ? Civ->Abilities.ReconCooldown(Ids[0]) : Row ? Row->AbilityCooldown : 0;
		const FString Detail = Recon->Radius ? FString::Printf(TEXT("反隐 %d 米"), Recon->Radius / 100) : TEXT("隐形，开火显形");
		const FString Status = Left ? FString::Printf(TEXT("生效中 %.1f 秒"), Left * .05)
			: Cooldown ? FString::Printf(TEXT("冷却 %.1f 秒"), Cooldown * .05)
			: FString::Printf(TEXT("右键自身施放，持续 %d 秒"), Recon->Duration / 20);
		SelfSkillHint = FString::Printf(TEXT("%s　·　%s　·　%s"), Ability ? *Ability->NameZh : TEXT("侦察"), *Detail, *Status);
	}
	if (Unit && (Unit->GetDefinitionId() == TEXT("NGT_U04") || Unit->GetDefinitionId() == TEXT("TAI_U05")
		|| Unit->GetDefinitionId() == TEXT("NGT_U05")
		|| Unit->GetDefinitionId() == TEXT("ARC_U10")))
	{
		const auto* Actor = CastChecked<ARealmUnit>(Unit);
		const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
		const int32 Left = HasAuthority() ? Actor->CombatSkillCooldown() : Row ? Row->AbilityCooldown : 0;
		const bool bPassive = Unit->GetDefinitionId() == TEXT("ARC_U10");
		const bool bShatter = Unit->GetDefinitionId() == TEXT("NGT_U04");
		const TCHAR* Detail = bShatter ? TEXT("碎甲　·　穿甲伤害提高 20% 持续 5 秒")
			: bPassive ? TEXT("疾风羽　·　命中空军减速 15% 持续 2 秒")
			: Unit->GetDefinitionId() == TEXT("TAI_U05") ? TEXT("雷缚　·　减速 40% 持续 4 秒") : TEXT("锁翼　·　减速 25% 持续 5 秒");
		const FString Status = Left ? FString::Printf(TEXT("冷却 %.1f 秒"), Left * .05)
			: bPassive ? TEXT("自动触发") : bShatter ? TEXT("Ctrl + 右键 16 米内敌方重甲")
			: TEXT("Ctrl + 右键 19 米内敌方空军");
		SelfSkillHint = FString::Printf(TEXT("%s　·　%s"), Detail, *Status);
	}
	if (const auto* Dash = Unit ? FRealmAbilityResolver::DashFor(Unit->GetDefinitionId()) : nullptr)
	{
		const auto* Actor = CastChecked<ARealmUnit>(Unit);
		const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
		const int32 Left = HasAuthority() ? Actor->CombatSkillCooldown() : Row ? Row->AbilityCooldown : 0;
		const bool bArmed = HasAuthority() ? Actor->SwordArmed() : Row && Row->bSwordArmed;
		const TCHAR* Detail = Dash->Skill == TEXT("TAI_A07") ? (bArmed ? TEXT("御剑冲锋　·　双倍首击就绪") : TEXT("御剑冲锋　·　下一击伤害加倍"))
			: Dash->Skill == TEXT("NGT_A07") ? TEXT("梦魇冲锋　·　首个敌军受到 45 伤害") : TEXT("闪电步");
		const FString Status = Left ? FString::Printf(TEXT("冷却 %.1f 秒"), Left * .05) : TEXT("Ctrl + 右键同层空地");
		SelfSkillHint = FString::Printf(TEXT("%s　·　%d 米　·　%s"), Detail, Dash->RangeCm / 100, *Status);
	}
	if (!SelfSkillHint.IsEmpty() && !FRealmCultivation::IsDisciple(Unit->GetDefinitionId()) && Unit->GetDefinitionId() != TEXT("TAI_U14"))
	{
		return SelfSkillHint;
	}
	if (Unit && !FRealmFieldSupport::AbilityFor(Unit->GetDefinitionId()).IsNone())
	{
		const uint32 Id = Unit->GetEntityId();
		const auto* Row = LocalView.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (Unit->GetDefinitionId() == TEXT("TAI_U09"))
		{
			const int32 Left = Civ ? Civ->Support.Cooldown(Id) : Row ? Row->AbilityCooldown : 0;
			return Left ? FString::Printf(TEXT("灵药修士 · 丹药冷却 %.1f 秒"), Left * .05)
				: TEXT("灵药修士 · 右键 9 米内己方单位，恢复 160 生命");
		}
		const auto Status = Civ ? Civ->Support.State(Id) : Row ? static_cast<ERealmSupportState>(Row->SupportState) : ERealmSupportState::Idle;
		const bool bWorking = Status == ERealmSupportState::Working;
		if (Unit->GetDefinitionId() == TEXT("FED_U09"))
		{
			if (Status == ERealmSupportState::RepairLocked)
			{
				return TEXT("工程无人机 · 建筑刚受到攻击，等待维修");
			}
			if (Status == ERealmSupportState::NeedsFunds)
			{
				return TEXT("工程无人机 · 庭晶不足，维修暂停");
			}
			return bWorking ? TEXT("工程无人机 · 维修中，每秒消耗 2 庭晶")
				: TEXT("工程无人机 · 右键 6 米内己方机械或建筑，每秒 2 庭晶修复 15 生命");
		}
		return bWorking ? TEXT("治愈术士 · 持续治疗中，每秒恢复 18 生命") : TEXT("治愈术士 · 右键 9 米内己方单位，每秒恢复 18 生命");
	}
	if (Unit && Unit->GetDefinitionId() == TEXT("NGT_U09"))
	{
		const uint32 Id = Unit->GetEntityId();
		const auto* Row = LocalView.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		const bool bCarrying = Civ ? Civ->Souls.Carrying(Id) : Row && Row->bCarryingSoul;
		const int32 Left = Civ ? Civ->Souls.Cooldown(Id) : Row ? Row->AbilityCooldown : 0;
		return bCarrying ? TEXT("携行魂灯 · 靠近守名塔交接") : Left ? FString::Printf(TEXT("引魂冷却 %.1f 秒"), Left * .05)
			: TEXT("引魂 · 右键 6 米内己方魂灯，自动返塔");
	}
	if (Unit && Unit->GetDefinitionId() == TEXT("NGT_B04"))
	{
		const int32 Stored = Civ ? Civ->Souls.Stored(Seat).Num() : LocalView.Souls.Num();
		const auto* Tower = CastChecked<ARealmBuilding>(Unit);
		const auto* Row = LocalView.Entities.FindByPredicate([Tower](const auto& Item) { return Item.Id == Tower->GetEntityId(); });
		const int32 HP = HasAuthority() ? Tower->GetHealth() : Row ? Row->Health : 0;
		const int32 MaxHP = HasAuthority() ? Tower->GetMaxHealth() : Row ? Row->MaxHealth : 0;
		return FString::Printf(TEXT("守名塔 %d/%d · 已入库 %d 盏 · 右键本塔重塑最早记录"), HP, MaxHP, Stored);
	}
	if (Unit && (FRealmCultivation::IsDisciple(Unit->GetDefinitionId()) || FRealmCultivation::IsAnchor(Unit->GetDefinitionId())
		|| Unit->GetDefinitionId() == TEXT("TAI_U13") || Unit->GetDefinitionId() == TEXT("TAI_U14")))
	{
		const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
		const uint32 Id = Unit->GetEntityId();
		const auto Kind = Civ ? Civ->Cultivation.Formation(Id) : Row ? static_cast<ERealmFormationKind>(Row->Formation) : ERealmFormationKind::None;
		const TCHAR* Mode = Kind == ERealmFormationKind::Sword ? TEXT("剑阵") : Kind == ERealmFormationKind::Defense ? TEXT("防御阵")
			: Kind == ERealmFormationKind::Gathering ? TEXT("聚灵阵") : TEXT("未结阵");
		if (FRealmCultivation::IsAnchor(Unit->GetDefinitionId()))
		{
			const int32 Left = Civ ? Civ->Cultivation.Remaining(Id) : Row ? Row->RetreatSteps : 0;
			const FString Slot = Left < 0 ? TEXT("出口受阻") : Left ? FString::Printf(TEXT("闭关 %.1f 秒　·　Ctrl + 右键阵眼中断"), Left * .05) : TEXT("闭关位空闲");
			return FString::Printf(TEXT("%s　·　右键本阵眼切阵　·　%s"), Mode, *Slot);
		}
		if (Unit->GetDefinitionId() == TEXT("TAI_U13"))
		{
			const int32 Time = Civ ? Civ->Cultivation.Cooldown(Id) : Row ? Row->AbilityCooldown : 0;
			return FString::Printf(TEXT("%s　·　万剑归宗　·　%s"), Mode, Time ? *FString::Printf(TEXT("冷却 %.1f 秒"), Time * .05) : TEXT("剑阵中 Ctrl + 右键施放"));
		}
		const FName Type = Unit->GetDefinitionId();
		const auto* Lines = GetProduction();
		const bool bMastery = Lines && Lines->HasTechnology(Seat, TEXT("TAI_T06")) && Kind != ERealmFormationKind::None;
		if (Type == TEXT("TAI_U14"))
		{
			return FString::Printf(TEXT("%s\n化神剑尊　·　%s%s"), *SelfSkillHint, Mode, bMastery ? TEXT("　·　万剑天心增伤 12%") : TEXT(""));
		}
		const int32 Rank = Civ ? Civ->Cultivation.Rank(Id) : Row ? Row->Rank : 0;
		const int32 Points = Civ ? Civ->Cultivation.Points(Id) : Row ? Row->Cultivation : 0;
		FString Status = FString::Printf(TEXT("%s　·　突破 %d / 2　·　修为 %d　·　%s"), Mode, Rank, Points,
			Rank >= 2 ? TEXT("境界已满") : TEXT("满 100 右键附近阵眼闭关"));
		if (Type == TEXT("TAI_U03") || Type == TEXT("TAI_U04"))
		{
			const bool bWave = Type == TEXT("TAI_U03");
			const int32 Time = Civ ? Civ->Cultivation.Cooldown(Id) : Row ? Row->AbilityCooldown : 0;
			Status += bWave ? FString::Printf(TEXT("　·　剑气至多 %d 人"), Lines && Lines->HasTechnology(Seat, TEXT("TAI_T04")) ? 4 : 3)
				: FString::Printf(TEXT("　·　破罡 %d 秒"), Lines && Lines->HasTechnology(Seat, TEXT("TAI_T05")) ? 7 : 5);
			Status += Time ? FString::Printf(TEXT("　·　冷却 %.1f 秒"), Time * .05)
				: bWave ? TEXT("　·　Ctrl + 右键地面") : TEXT("　·　Ctrl + 右键重甲");
		}
		else if (Type == TEXT("TAI_U10") && bMastery)
		{
			Status += TEXT("　·　万剑天心增伤 12%");
		}
		return SelfSkillHint.IsEmpty() ? Status : SelfSkillHint + TEXT("\n") + Status;
	}
	if (const auto* Skill = TargetedSkill(Unit); Skill && !FRealmAbilityResolver::IsVolley(Skill->Id))
	{
		const auto* Record = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
		if (Unit->IsA<ARealmBuilding>())
		{
			const int32 Left = Civ ? Civ->Abilities.Remaining(Ids[0]) : Record ? Record->AbilityCooldown : 0;
			const FString Status = Left ? FString::Printf(TEXT("充能剩余 %.1f 秒"), Left * .05) : TEXT("已就绪　·　Ctrl + 右键可见地面");
			return FString::Printf(TEXT("%s　·　%s　·　%s"), *Skill->NameZh, *Status,
				Skill->TelegraphS ? TEXT("预警 8 秒") : TEXT("治疗与减伤"));
		}
		if (Skill->Id == TEXT("NGT_A11"))
		{
			const int32 Left = HasAuthority() ? CastChecked<ARealmUnit>(Unit)->CombatSkillCooldown() : Record ? Record->AbilityCooldown : 0;
			const FString Status = Left ? FString::Printf(TEXT("冷却 %.1f 秒"), Left * .05) : TEXT("Ctrl + 右键 13 米内可见地面");
			return FString::Printf(TEXT("夜幕　·　%s　·　无消耗\n半径 6 米，敌方视野降低 30%%，离开区域或 6 秒后恢复　·　冷却周期 %.0f 秒"),
				*Status, double(Skill->CooldownS));
		}
		if (const auto* Burst = FRealmAbilityResolver::BurstFor(Unit->GetDefinitionId()); Burst && Burst->Directed())
		{
			const int32 Left = HasAuthority() ? CastChecked<ARealmUnit>(Unit)->CombatSkillCooldown() : Record ? Record->AbilityCooldown : 0;
			const FString Status = Left ? FString::Printf(TEXT("冷却 %.1f 秒"), Left * .05) : TEXT("Ctrl + 右键可见地面定向");
			if (Burst->IsBreath())
			{
				const TCHAR* Effect = Burst->Skill == TEXT("TAI_A15") ? TEXT("命中后减速 20%，持续 5 秒")
					: TEXT("灰烬每秒对地 20 伤害，持续 5 秒");
				return FString::Printf(TEXT("%s　·　%d 米 90° 扇形　·　地空 %d 伤害　·　%s\n%s　·　无消耗　·　即时生效　·　冷却周期 %.0f 秒"),
					*Skill->NameZh, Burst->Radius / 100, Burst->Damage, *Status, Effect, double(Skill->CooldownS));
			}
			if (Burst->IsSalvo())
			{
				const bool bBombs = Burst->Shape == FRealmGroundBurst::EShape::BombRun;
				const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
				const auto* Cannon = Data ? Data->GetCatalog().FindUnit(Unit->GetDefinitionId()) : nullptr;
				const FString Pattern = bBombs ? FString(TEXT("沿 12 米直线投 3 枚炸弹"))
					: FString::Printf(TEXT("%.0f 米内同一落点 %d 轮剑雨"), Cannon ? Cannon->RangeCm / 100. : 0., FRealmGroundBurst::SalvoCount);
				return FString::Printf(TEXT("%s　·　%s　·　%s\n半径 %d 米，每 0.5 秒对地 %d 伤害　·　无消耗　·　冷却周期 %.0f 秒"),
					*Skill->NameZh, *Pattern, *Status, Burst->Radius / 100, Burst->Damage, double(Skill->CooldownS));
			}
			const FString Shape = Burst->Shape == FRealmGroundBurst::EShape::Cone ? TEXT("90° 扇形")
				: FString::Printf(TEXT("宽 %d 米直线"), Burst->HalfWidth * 2 / 100);
			return FString::Printf(TEXT("%s　·　%d 米%s　·　对地 %d 伤害　·　%s\n无消耗　·　即时生效　·　冷却周期 %.0f 秒"),
				*Skill->NameZh, Burst->Radius / 100, *Shape, Burst->Damage, *Status, double(Skill->CooldownS));
		}
		const int32 Time = Civ ? Civ->Elements.Cooldown(Ids[0]) : Record ? Record->AbilityCooldown : 0;
		const FString Ready = Time ? FString::Printf(TEXT("冷却 %.1f 秒"), Time * .05) :
			Skill->Id == TEXT("ARC_A05") ? TEXT("Ctrl + 右键敌军") : TEXT("Ctrl + 右键地面");
		const int32 Cost = FRealmElementField::CostOf(Skill->Id);
		const FString Price = Cost ? FString::Printf(TEXT(" −%d"), Cost) : FString();
		const auto* Actor = CastChecked<ARealmUnit>(Unit);
		const int32 Capacity = HasAuthority() ? Actor->GetShieldCapacity() : Record ? Record->ShieldCapacity : 0;
		const int32 Shield = HasAuthority() ? Actor->GetShield() : Record ? Record->Shield : 0;
		const FString Barrier = Capacity ? FString::Printf(TEXT("　·　护盾 %d/%d"), Shield, Capacity) : FString();
		if (Skill->Id == TEXT("ARC_A06") || Skill->Id == TEXT("ARC_A13"))
		{
			const auto* Lines = GetProduction();
			const int32 HP = HasAuthority() ? Actor->GetHealth() : Record ? Record->Health : 0;
			const int32 MaxHP = HasAuthority() ? Actor->GetMaxHealth() : Record ? Record->MaxHealth : 0;
			if (Skill->Id == TEXT("ARC_A13"))
			{
				const int32 Radius = Lines && Lines->HasTechnology(Seat, TEXT("ARC_T06")) ? 8 : 6;
				return FString::Printf(TEXT("大元素使 %d/%d　·　元素禁锢半径 %d 米　·　定身 2 秒　·　%s"), HP, MaxHP, Radius, *Ready);
			}
			const bool bArmed = HasAuthority() ? Actor->RunesArmed() : Record && Record->bRunesArmed;
			const int32 Steps = HasAuthority() ? Actor->RuneSteps() : Record ? Record->RuneSteps : 0;
			const int32 Duration = Lines && Lines->HasTechnology(Seat, TEXT("ARC_T05")) ? 7 : 5;
			const FString Status = Steps ? FString::Printf(TEXT("减伤 20%%，剩余 %.1f 秒"), Steps * .05)
				: bArmed ? FString::Printf(TEXT("等待首次受击，随后减伤 %d 秒"), Duration)
				: Time ? Ready : FString::Printf(TEXT("右键自身，首次受击后减伤 %d 秒"), Duration);
			return FString::Printf(TEXT("符文魔像 %d/%d　·　符文甲　·　%s"), HP, MaxHP, *Status);
		}
		return FString::Printf(TEXT("%s　%s%s　·　%s　·　元素 %d / %d%s"), *GroupMessage, *Skill->NameZh, *Price, *Ready,
			Civ ? Civ->Elements.Energy(Seat) : LocalView.Elements, Civ ? Civ->Elements.Capacity(Seat) : LocalView.ElementCapacity, *Barrier);
	}
	if (Unit && Unit->GetDefinitionId() == TEXT("EMR_U09"))
	{
		const auto* Beast = CastChecked<ARealmUnit>(Unit);
		const auto* Camp = Civ ? Civ->Workshops.Find(Ids[0]) : nullptr;
		const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
		const uint8 Phase = Camp ? static_cast<uint8>(Camp->Phase) : !Civ && Row ? Row->CampPhase : MAX_uint8;
		const int32 Time = Camp ? Camp->Remaining : Row ? Row->CampSteps : 0;
		const int32 Capacity = HasAuthority() ? Beast->GetShieldCapacity() : Row ? Row->ShieldCapacity : 0;
		const int32 Shield = HasAuthority() ? Beast->GetShield() : Row ? Row->Shield : 0;
		const int32 HP = HasAuthority() ? Beast->GetHealth() : Row ? Row->Health : 0;
		const int32 MaxHP = HasAuthority() ? Beast->GetMaxHealth() : Row ? Row->MaxHealth : 0;
		FString Info = FString::Printf(TEXT("驮城巨兽 %d/%d　·　"), HP, MaxHP);
		if (Capacity)
		{
			Info += FString::Printf(TEXT("护盾 %d/%d　·　"), Shield, Capacity);
		}
		if (Phase == static_cast<uint8>(ERealmCampPhase::Travelling))
		{
			return Info + (GroupMessage == TEXT("扎营位置无效") ? TEXT("扎营位置无效　·　9 米内选可见空地，避开出口")
				: TEXT("已装载工坊　·　Ctrl + 右键在 9 米内扎营"));
		}
		if (Phase != MAX_uint8)
		{
			return Info + FString::Printf(TEXT("%s　%.1f 秒　·　工坊已停产"),
				Phase == static_cast<uint8>(ERealmCampPhase::Packing) ? TEXT("装载中") : TEXT("扎营中"), Time * .05);
		}
		return Info + (GroupMessage == TEXT("无法装载") ? TEXT("无法装载　·　请接近己方兽背工坊")
			: TEXT("在 9 米内右键己方兽背工坊装载"));
	}
	if (Unit)
	{
		const auto* Asset = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		const FName Type = Unit->GetDefinitionId();
		const auto* Lines = GetProduction();
		const auto* Research = Lines ? Lines->ResearchFor(Seat) : nullptr;
		if (const auto* Burst = FRealmAbilityResolver::BurstFor(Type))
		{
			const auto* Skill = Asset ? Asset->GetCatalog().GetAbilities().Find(Burst->Skill) : nullptr;
			const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
			const int32 Time = HasAuthority() ? CastChecked<ARealmUnit>(Unit)->CombatSkillCooldown() : Row ? Row->AbilityCooldown : 0;
			const FString Status = Time ? FString::Printf(TEXT("冷却 %.1f 秒"), Time * .05) : TEXT("右键自身施放");
			const FString Targets = Burst->bHitBuildings ? TEXT("地面单位和建筑") : TEXT("地面单位");
			const FString Stun = Burst->StunSteps ? FString::Printf(TEXT("，眩晕 %.1f 秒"), Burst->StunSteps * .05) : FString();
			const FString Name = Skill ? Skill->NameZh : Burst->Skill.ToString();
			SelfSkillHint = FString::Printf(TEXT("%s　·　%d 米内敌方%s受到 %d 伤害%s　·　%s\n"),
				*Name, Burst->Radius / 100, *Targets, Burst->Damage, *Stun, *Status);
		}
		if (Type == TEXT("FED_U05") || Type == TEXT("FED_U06") || Type == TEXT("EMR_U05")
			|| Type == TEXT("EMR_U08") || Type == TEXT("NGT_U08"))
		{
			const auto* Shooter = CastChecked<ARealmUnit>(Unit);
			const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
			const int32 Time = HasAuthority() ? Shooter->CombatSkillCooldown() : Row ? Row->AbilityCooldown : 0;
			const TCHAR* Detail = Type == TEXT("FED_U05") ? TEXT("双联追踪　·　另一空中目标受到 50% 基础伤害")
				: Type == TEXT("FED_U06") ? TEXT("电容蓄能　·　静止 3 秒后下一击增伤 25%")
				: Type == TEXT("EMR_U05") ? TEXT("穿羽　·　连续命中同一空中目标追加 24 伤害")
				: Type == TEXT("NGT_U08") ? TEXT("腐蚀　·　命中建筑后每秒 22 伤害，持续 6 秒")
				: TEXT("裂木弹　·　命中建筑追加 95 伤害");
			FString Status = Time ? FString::Printf(TEXT("冷却 %.1f 秒"), Time * .05) : TEXT("自动触发");
			if (!Time && Type == TEXT("FED_U06"))
			{
				const int32 Steps = HasAuthority() ? Shooter->ChargeSteps() : Row ? Row->ChargeSteps : 0;
				Status = Steps >= 60 ? TEXT("蓄能完成") : FString::Printf(TEXT("蓄能 %.2f / 3 秒"), Steps * .05);
			}
			return FString::Printf(TEXT("%s　·　%s"), Detail, *Status);
		}
		if (Type == TEXT("EMR_U07") || Type == TEXT("EMR_U14"))
		{
			const auto* Beast = CastChecked<ARealmUnit>(Unit);
			const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
			const int32 Cooldown = HasAuthority() ? Beast->BeastCooldown() : Row ? Row->AbilityCooldown : 0;
			const FString Status = Cooldown ? FString::Printf(TEXT("冷却 %.1f 秒"), Cooldown * .05) : TEXT("右键自身施放");
			if (Type == TEXT("EMR_U14"))
			{
				const int32 Radius = Lines && Lines->HasTechnology(Seat, TEXT("EMR_T06")) ? 8 : 6;
				return FString::Printf(TEXT("远古猛犸　·　践踏半径 %d 米　·　伤害 110，眩晕 1 秒　·　%s"), Radius, *Status);
			}
			const int32 Steps = HasAuthority() ? Beast->RushSteps() : Row ? Row->RushSteps : 0;
			const bool bArmed = HasAuthority() ? Beast->RushArmed() : Row && Row->bRushArmed;
			const int32 Duration = Lines && Lines->HasTechnology(Seat, TEXT("EMR_T05")) ? 16 : 22;
			FString Info = FString::Printf(TEXT("兽人骑兵　·　奔袭间隔 %d 秒　·　%s"), Duration, *Status);
			if (Steps)
			{
				Info += FString::Printf(TEXT("　·　加速 30%% 剩余 %.1f 秒"), Steps * .05);
			}
			return bArmed ? Info + TEXT("　·　首击待发 +35") : Info;
		}
		if (Type == TEXT("EMR_U04"))
		{
			const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
			const int32 Root = Civ ? Civ->RootSteps(Ids[0]) : Row ? Row->RootSteps : 0;
			const int32 Cooldown = Civ ? Civ->RootCooldown(Ids[0]) : Row ? Row->AbilityCooldown : 0;
			const int32 Percent = Lines && Lines->HasTechnology(Seat, TEXT("EMR_T07")) ? 45 : 35;
			const FString Status = Root ? FString::Printf(TEXT("扎根中 %.1f 秒"), Root * .05)
				: Cooldown ? FString::Printf(TEXT("扎根冷却 %.1f 秒"), Cooldown * .05) : TEXT("右键自身扎根 6 秒");
			const auto* Guard = CastChecked<ARealmUnit>(Unit);
			const auto* Spec = Asset ? Asset->GetCatalog().FindUnit(Type) : nullptr;
			const int32 HP = HasAuthority() ? Guard->GetHealth() : Row ? Row->Health : 0;
			const int32 MaxHP = HasAuthority() ? Guard->GetMaxHealth() : Row ? Row->MaxHealth : 0;
			return FString::Printf(TEXT("藤桥卫士 %d/%d　·　对地 %.0f 米　·　%s　·　扎根减伤 %d%%"),
				HP, MaxHP, Spec ? Spec->RangeCm / 100. : 0., *Status, Percent);
		}
		if (Type == TEXT("NGT_U06"))
		{
			const auto* Knight = CastChecked<ARealmUnit>(Unit);
			const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
			const int32 Steps = HasAuthority() ? Knight->GuardSteps() : Row ? Row->GuardSteps : 0;
			const int32 Cooldown = HasAuthority() ? Knight->GuardCooldown() : Row ? Row->AbilityCooldown : 0;
			if (Steps)
			{
				const int32 Shield = HasAuthority() ? Knight->GetShield() : Row->Shield;
				const int32 Capacity = HasAuthority() ? Knight->GetShieldCapacity() : Row->ShieldCapacity;
				return FString::Printf(TEXT("黑甲骑士　·　护盾 %d/%d　·　剩余 %.1f 秒"), Shield, Capacity, Steps * .05);
			}
			const int32 Amount = Lines && Lines->HasTechnology(Seat, TEXT("NGT_T05")) ? 225 : 160;
			return Cooldown ? FString::Printf(TEXT("黑甲骑士　·　黑甲守护冷却 %.1f 秒"), Cooldown * .05)
				: FString::Printf(TEXT("黑甲骑士　·　右键自身获得 %d 点护盾，持续 7 秒"), Amount);
		}
		if (Type == TEXT("NGT_B09"))
		{
			const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
			const int32 Steps = HasAuthority() ? CastChecked<ARealmBuilding>(Unit)->GetCanopySteps() : Row ? Row->CanopySteps : 0;
			if (Steps)
			{
				return FString::Printf(TEXT("灵魂尖塔　·　对空 23 米　·　间隔 0.75 秒　·　永夜天幕剩余 %.2f 秒"), Steps * .05);
			}
			return Lines && Lines->HasTechnology(Seat, TEXT("NGT_T09"))
				? TEXT("灵魂尖塔　·　对空 23 米　·　间隔 1 秒　·　击毁空军后加速 5 秒")
				: TEXT("灵魂尖塔　·　对空 23 米　·　间隔 1 秒　·　未研究永夜天幕");
		}
		if (Type == TEXT("TAI_B05"))
		{
			const auto* Row = LocalView.Entities.FindByPredicate([Unit](const auto& Item) { return Item.Id == Unit->GetEntityId(); });
			const bool bInFormation = Civ ? Civ->Cultivation.Formation(Ids[0]) != ERealmFormationKind::None : Row && Row->Formation != 0;
			const bool bStudy = Lines && Lines->HasTechnology(Seat, TEXT("TAI_T08"));
			const TCHAR* Status = !bStudy ? TEXT("未研究护山符") : bInFormation ? TEXT("护山符生效") : TEXT("需在运行阵法内");
			return FString::Printf(TEXT("守山剑阵　·　对地 17 米　·　伤害 %d　·　%s"), bStudy && bInFormation ? 42 : 35, Status);
		}
		if (Type == TEXT("TAI_B09"))
		{
			return Lines && Lines->HasTechnology(Seat, TEXT("TAI_T09"))
				? TEXT("九霄雷阵　·　对空 23 米　·　对已减速空军增伤 25%") : TEXT("九霄雷阵　·　对空 23 米　·　基础伤害 55");
		}
		if (Type == TEXT("EMR_B09"))
		{
			return Lines && Lines->HasTechnology(Seat, TEXT("EMR_T09"))
				? TEXT("风语巨树　·　视野 17 米　·　反隐 5 米") : TEXT("风语巨树　·　视野 12 米");
		}
		if (Type == TEXT("FED_B09"))
		{
			const double Range = Research ? Research->WeaponRange(Type, 2300.) : 2300.;
			return FString::Printf(TEXT("天盾系统　·　对空 %.0f 米　·　基础伤害 55"), Range / 100.);
		}
		const auto* Spec = Asset ? Asset->GetCatalog().FindUnit(Type) : nullptr;
		if (Spec)
		{
			const auto* Actor = CastChecked<ARealmUnit>(Unit);
			const auto* Row = LocalView.Entities.FindByPredicate([Actor](const auto& Item) { return Item.Id == Actor->GetEntityId(); });
			const bool bInWoodland = Type == TEXT("EMR_U03") && (Civ
				? Civ->InWoodland(Actor->GetActorLocation(), GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(Ids[0]))
				: Row && Row->bInWoodland);
			const double Range = Research ? Research->WeaponRange(Type, Spec->RangeCm, bInWoodland) : Spec->RangeCm;
			const int32 HP = HasAuthority() ? Actor->GetHealth() : Row ? Row->Health : 0;
			const int32 MaxHP = HasAuthority() ? Actor->GetMaxHealth() : Row ? Row->MaxHealth : 0;
			if (FRealmAbilityResolver::IsVolley(Spec->AbilityId))
			{
				const auto* Ability = Asset->GetCatalog().GetAbilities().Find(Spec->AbilityId);
				const int32 Cooldown = HasAuthority() ? Actor->CombatSkillCooldown() : Row ? Row->AbilityCooldown : 0;
				const int32 Lock = HasAuthority() ? Actor->LockSteps() : Row ? Row->LockSteps : 0;
				const FString Action = Lock ? FString::Printf(TEXT("引导中 %.1f 秒"), Lock * .05)
					: Cooldown ? FString::Printf(TEXT("冷却 %.1f 秒"), Cooldown * .05) : TEXT("Ctrl + 右键敌方地面目标");
				const TCHAR* Effect = Type == TEXT("FED_U04") ? TEXT("静止 2 秒追加穿甲弹，移动或失去目标中断")
					: TEXT("立即对主目标和 3 米内最近的另一个目标各造成 20 伤害");
				return FString::Printf(TEXT("%s %d/%d　·　对地 %.0f 米　·　%s　·　%s\n%s　·　无消耗　·　冷却周期 %.0f 秒"),
					*Spec->NameZh, HP, MaxHP, Range / 100., Ability ? *Ability->NameZh : TEXT("齐射"), *Action,
					Effect, Ability ? double(Ability->CooldownS) : 0.);
			}
			if (Type == TEXT("FED_U08"))
			{
				const bool bLocked = HasAuthority() ? Actor->SiegeLocked() : Row && Row->bSiegeLocked;
				const int32 Steps = HasAuthority() ? Actor->DeploySteps() : Row ? Row->DeploySteps : 0;
				const int32 Cooldown = HasAuthority() ? Actor->CombatSkillCooldown() : Row ? Row->AbilityCooldown : 0;
				const double Reach = Range + (bLocked && !Steps ? ARealmUnit::SiegeBonusCm : 0.);
				const FString Position = Steps ? FString::Printf(TEXT("展开中 %.1f 秒，无法移动"), Steps * .05)
					: bLocked ? TEXT("已架稳，无法移动") : TEXT("可移动");
				const FString Action = Cooldown ? FString::Printf(TEXT("冷却 %.1f 秒"), Cooldown * .05)
					: bLocked ? TEXT("右键自身解除") : TEXT("右键自身架炮，3 秒后射程增加 8 米");
				return FString::Printf(TEXT("攻城炮车 %d/%d　·　对地 %.0f 米　·　%s\n架炮　·　%s　·　无消耗　·　切换间隔 5 秒"),
					HP, MaxHP, Reach / 100., *Position, *Action);
			}
			if (Type == TEXT("NGT_U03"))
			{
				const bool bWall = HasAuthority() ? Actor->InShieldWall() : Row && Row->bShieldWall;
				const TCHAR* Status = !bWall ? TEXT("3.6 米内需两名同型友军") : Lines && Lines->HasTechnology(Seat, TEXT("NGT_T04"))
					? TEXT("列阵减伤 10%　·　增伤 12%") : TEXT("列阵减伤 10%");
				return FString::Printf(TEXT("骸骨步兵 %d/%d　·　对地 12 米　·　%s"), HP, MaxHP, Status);
			}
			if (Type == TEXT("NGT_U14") && Lines && Lines->HasTechnology(Seat, TEXT("NGT_T06")))
			{
				return SelfSkillHint + FString::Printf(TEXT("深渊骨巨人 %d/%d　·　对地 20 米　·　对建筑增伤 25%%"), HP, MaxHP);
			}
			return SelfSkillHint + FString::Printf(TEXT("%s %d/%d　·　%s　·　%s　·　%s　%s"), *Spec->NameZh, HP, MaxHP, *Spec->Role, *Spec->Armor.ToString(),
				Spec->HasWeapon() ? *FString::Printf(TEXT("对%s %.0f 米"), *Spec->Targets.ToString(), Range / 100.) : TEXT("无普通攻击"),
				*GroupMessage);
		}
	}
	if (Count == 0 && GroupMessage.IsEmpty())
	{
		return TEXT("左键点选或框选　·　双击同类　·　Shift 增减");
	}
	return FString::Printf(TEXT("%s　已选 %d　·　Ctrl + 数字编组　·　双按定位"), *GroupMessage, Count);
}

ERealmOrderResult ARealmPlayerController::UseAbility(FName Ability, uint32 Target, bool bRepair, FVector Point)
{
	FRealmOrder Order;
	Order.UnitIds = GetSelectedIds();
	Order.Kind = ERealmOrderKind::Ability;
	Order.DefinitionId = Ability;
	Order.TargetEntityId = Target;
	Order.Sequence = NextSequence++;
	Order.bRepair = bRepair;
	const auto* Source = Order.UnitIds.Num() == 1 ? GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Order.UnitIds[0]) : nullptr;
	const bool bSelfSkill = Source && !Ability.IsNone() && FRealmAbilityResolver::SelfSkillFor(Source->GetDefinitionId()) == Ability;
	const bool bEnemySkill = FRealmAbilityResolver::TargetsEnemyUnit(Ability);
	const bool bDirected = Source && FRealmAbilityResolver::IsDirectedSkill(Source->GetDefinitionId(), Ability);
	if (Order.UnitIds.Num() == 1 && (bSelfSkill || bEnemySkill || bDirected || Ability == TEXT("EMR_A04") || Ability == TEXT("EMR_A07") || Ability == TEXT("EMR_A14")
		|| Ability.ToString().StartsWith(TEXT("ARC_"))
		|| Ability.ToString().StartsWith(TEXT("TAI_"))))
	{
		Order.RoadLayer = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->GetLayer(Order.UnitIds[0]);
	}
	Order.Destination = Point;
	Rejection.Reset();
	const auto Result = SubmitLocal(Order);
	if (bSelfSkill || bEnemySkill || bDirected || Ability == TEXT("FED_A09") || Ability == TEXT("ARC_A09") || Ability == TEXT("TAI_A09") || Ability == TEXT("EMR_A04")
		|| Ability == TEXT("NGT_A06") || Ability == TEXT("EMR_A07") || Ability == TEXT("EMR_A14")
		|| (Ability.ToString().EndsWith(TEXT("_A17")) && Ability != TEXT("NGT_A17")))
	{
		Rejection = Result == ERealmOrderResult::Accepted || Result == ERealmOrderResult::Pending ? FString() : RealmOrderMessage(Result, Order.Kind);
		RejectionUntil = GetWorld()->GetRealTimeSeconds() + 2.;
		return Result;
	}
	if (Ability.ToString().StartsWith(TEXT("NGT_")) && Result == ERealmOrderResult::Accepted)
	{
		Rejection.Reset();
		GroupMessage = Ability == TEXT("NGT_A17") ? TEXT("亡者归来已入列") :
			Ability == TEXT("NGT_A16") ? TEXT("重塑已入列") : TEXT("引魂返塔");
	}
	else if (Ability.ToString().StartsWith(TEXT("NGT_")) && Result != ERealmOrderResult::Pending)
	{
		Rejection = RealmOrderMessage(Result, Order.Kind);
		RejectionUntil = GetWorld()->GetRealTimeSeconds() + 2.;
	}
	else if (Result == ERealmOrderResult::Pending || Ability.ToString().StartsWith(TEXT("ARC_")) || Ability.ToString().StartsWith(TEXT("TAI_")))
	{
		GroupMessage = RealmOrderMessage(Result, Order.Kind);
	}
	else if (Ability == TEXT("EMR_A09"))
	{
		GroupMessage = Result == ERealmOrderResult::Accepted ? TEXT("") : Target ? TEXT("无法装载") : TEXT("扎营位置无效");
	}
	else if (Result == ERealmOrderResult::Accepted)
	{
		GroupMessage = Ability == TEXT("FED_A18") ? TEXT("生产线切换中") :
			bRepair ? TEXT("已接入维修回路") : TEXT("供电目标已更新");
	}
	else
	{
		GroupMessage = TEXT("无法执行，请检查冷却和目标");
	}
	return Result;
}

bool ARealmPlayerController::DeployWorkshop(FVector2D Pixel)
{
	const auto Cell = BuildCellAt(Pixel);
	if (!Cell)
	{
		return false;
	}
	const auto Result = UseAbility(TEXT("EMR_A09"), 0, false, FRealmPlacement::Center(*Cell));
	return Result == ERealmOrderResult::Pending || Result == ERealmOrderResult::Accepted;
}

bool ARealmPlayerController::CastElementAt(FVector2D Pixel)
{
	const auto Result = TargetedSkillOrder(Pixel);
	return Result == ERealmOrderResult::Pending || Result == ERealmOrderResult::Accepted;
}

ERealmOrderResult ARealmPlayerController::TargetedSkillOrder(FVector2D Pixel)
{
	const auto Ids = GetSelectedIds();
	const auto* Unit = Ids.Num() == 1 ? GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Ids[0]) : nullptr;
	const auto* Skill = TargetedSkill(Unit);
	if (!Skill)
	{
		return ERealmOrderResult::InvalidSource;
	}
	const FName Ability = Skill->Id;
	if (Ability == TEXT("ARC_A06"))
	{
		return UseAbility(Ability);
	}
	if (Ability == TEXT("ARC_A05") || Ability == TEXT("TAI_A04") || FRealmAbilityResolver::TargetsEnemyUnit(Ability))
	{
		const auto* Target = Pick(Pixel, false);
		if (!Target || Target->GetOwnerSeat() == Seat || Target->GetOwnerSeat() >= MaxRealmSeats)
		{
			Rejection = TEXT("请指定可见的敌军");
			RejectionUntil = GetWorld()->GetRealTimeSeconds() + 2.;
			return ERealmOrderResult::InvalidTarget;
		}
		return UseAbility(Ability, Target->GetEntityId());
	}
	const auto Point = SkillGroundPoint(Pixel, Ids[0]);
	if (!Point)
	{
		Rejection = TEXT("请选择同层地面");
		RejectionUntil = GetWorld()->GetRealTimeSeconds() + 2.;
		return ERealmOrderResult::InvalidDestination;
	}
	if (const auto* Burst = FRealmAbilityResolver::BurstFor(Unit->GetDefinitionId());
		Burst && Burst->Shape == FRealmGroundBurst::EShape::Rain)
	{
		const auto* Data = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.GetData();
		const auto* Cannon = Data ? Data->GetCatalog().FindUnit(Unit->GetDefinitionId()) : nullptr;
		if (Cannon && !FRealmGroundBurst::InRainRange(Unit->GetActorLocation(), *Point, Cannon->RangeCm))
		{
			Rejection = FString::Printf(TEXT("%s　·　请选择 %.0f 米内的落区"), *Skill->NameZh, Cannon->RangeCm / 100.);
			RejectionUntil = GetWorld()->GetRealTimeSeconds() + 2.;
			return ERealmOrderResult::InvalidDestination;
		}
	}
	const auto* Dash = FRealmAbilityResolver::DashFor(Unit->GetDefinitionId());
	if (Dash && !Dash->InRange(Unit->GetActorLocation(), *Point))
	{
		Rejection = FString::Printf(TEXT("%s　·　请选择 %d 米内的其他落点"), *Skill->NameZh, Dash->RangeCm / 100);
		RejectionUntil = GetWorld()->GetRealTimeSeconds() + 2.;
		return ERealmOrderResult::InvalidDestination;
	}
	if (Dash && FRealmPlacement::VisibleUnitAtLanding(*Unit, *Point))
	{
		Rejection = FString::Printf(TEXT("%s　·　落点已被占用，请选择空地"), *Skill->NameZh);
		RejectionUntil = GetWorld()->GetRealTimeSeconds() + 2.;
		return ERealmOrderResult::InvalidDestination;
	}
	return UseAbility(Ability, 0, false, *Point);
}

TOptional<FVector> ARealmPlayerController::SkillGroundPoint(FVector2D Pixel, uint32 SourceId) const
{
	FVector Origin, Ray;
	if (!DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Origin, Ray) || FMath::IsNearlyZero(Ray.Z))
	{
		return {};
	}
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	if (const auto* Bay = Nav->Bay())
	{
		const uint8 Layer = Nav->GetLayer(SourceId);
		const auto Hit = Bay->TraceLayer(FRay(Origin, Ray), Layer);
		if (!Hit.bHit || FRealmRoadGraph::LayerAt(Hit.Position, Hit.Layer) != Layer)
		{
			return {};
		}
		return FVector(Hit.Position.X, Hit.Position.Y, 0.);
	}
	return Origin - Ray * (Origin.Z / Ray.Z);
}

ERealmOrderResult ARealmPlayerController::CommandAt(FVector2D Pixel, bool bAppend, bool bAttackMove)
{
	using K = ERealmOrderKind;
	const ARealmEntity* Target = Pick(Pixel, false);
	const auto Ids = GetSelectedIds();
	const auto* Unit = Ids.Num() == 1 ? GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Ids[0]) : nullptr;
	if (!bAttackMove && FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsControlDown()
		&& TargetedSkill(Unit))
	{
		return TargetedSkillOrder(Pixel);
	}
	if (!bAttackMove && Unit)
	{
		const bool bCtrl = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsControlDown();
		const FName Support = FRealmFieldSupport::AbilityFor(Unit->GetDefinitionId());
		if (!Support.IsNone() && Target && Target->GetOwnerSeat() == Seat)
		{
			if (bAppend)
			{
				Rejection = TEXT("支援不能追加到路线，请直接右键目标");
				RejectionUntil = GetWorld()->GetRealTimeSeconds() + 2.;
				return ERealmOrderResult::InvalidKind;
			}
			return UseAbility(Support, Target->GetEntityId());
		}
		if (Target && Target->IsA<ARealmSoulLamp>() && Target->GetOwnerSeat() == Seat && Unit->GetDefinitionId() == TEXT("NGT_U09"))
		{
			return UseAbility(TEXT("NGT_A09"), Target->GetEntityId());
		}
		if (Target == Unit && !bAppend)
		{
			const FName Skill = FRealmAbilityResolver::SelfSkillFor(Unit->GetDefinitionId());
			if (!Skill.IsNone())
			{
				return UseAbility(Skill);
			}
		}
		if (Target == Unit && Unit->GetDefinitionId() == TEXT("ARC_U06") && !bAppend)
		{
			return UseAbility(TEXT("ARC_A06"));
		}
		if (Target == Unit && Unit->GetDefinitionId() == TEXT("NGT_U06") && !bAppend)
		{
			return UseAbility(TEXT("NGT_A06"));
		}
		if (Target == Unit && !bAppend && (Unit->GetDefinitionId() == TEXT("EMR_U07") || Unit->GetDefinitionId() == TEXT("EMR_U14")))
		{
			return UseAbility(Unit->GetDefinitionId() == TEXT("EMR_U07") ? TEXT("EMR_A07") : TEXT("EMR_A14"));
		}
		if (Target == Unit && Unit->GetDefinitionId() == TEXT("EMR_U04") && !bAppend)
		{
			return UseAbility(TEXT("EMR_A04"));
		}
		if (Target == Unit && Unit->GetDefinitionId() == TEXT("NGT_B04"))
		{
			const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
			const auto Entries = Civ ? Civ->Souls.Stored(Seat) : LocalView.Souls;
			return UseAbility(TEXT("NGT_A16"), Entries.IsEmpty() ? 0 : Entries[0].DeathId);
		}
		if (bCtrl && Unit->GetDefinitionId() == TEXT("TAI_U13"))
		{
			return UseAbility(TEXT("TAI_A13"));
		}
		if (Target && Target->GetOwnerSeat() == Seat && FRealmCultivation::IsAnchor(Target->GetDefinitionId())
			&& (Unit == Target || FRealmCultivation::IsDisciple(Unit->GetDefinitionId())))
		{
			return UseAbility(TEXT("TAI_A16"), Unit == Target && !bCtrl ? 0 : Target->GetEntityId());
		}
	}
	if (!bAttackMove && Unit && Unit->GetDefinitionId() == TEXT("EMR_U09"))
	{
		if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsControlDown())
		{
			const auto Cell = BuildCellAt(Pixel);
			return Cell ? UseAbility(TEXT("EMR_A09"), 0, false, FRealmPlacement::Center(*Cell))
				: ERealmOrderResult::InvalidDestination;
		}
		if (Target && Target->GetOwnerSeat() == Seat && Target->GetDefinitionId() == TEXT("EMR_B03"))
		{
			return UseAbility(TEXT("EMR_A09"), Target->GetEntityId());
		}
	}
	if (Target && !bAttackMove)
	{
		if (Target->IsA<ARealmDeposit>())
		{
			return Issue(K::Interact, Target->GetActorLocation(), Target->GetEntityId(), bAppend);
		}
		if (Target->GetOwnerSeat() != Seat)
		{
			return Issue(K::Attack, Target->GetActorLocation(), Target->GetEntityId(), bAppend);
		}
		if (Target->IsA<ARealmBuilding>())
		{
			const auto* Facility = SelectedFacility();
			if (Facility && Facility->GetDefinitionId() == TEXT("FED_B04"))
			{
				const bool bRepair = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsControlDown();
				return UseAbility(TEXT("FED_A16"), Target->GetEntityId(), bRepair);
			}
			return Issue(K::Interact, Target->GetActorLocation(), Target->GetEntityId(), bAppend);
		}
	}
	FVector Origin, Direction;
	if (!DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Origin, Direction) || FMath::IsNearlyZero(Direction.Z))
	{
		GroupMessage = RealmOrderMessage(ERealmOrderResult::InvalidDestination, K::Move);
		return ERealmOrderResult::InvalidDestination;
	}
	const auto* Nav = GetWorld()->GetSubsystem<URealmNavigationSubsystem>();
	const bool bAllAir = !Ids.IsEmpty() && !Ids.ContainsByPredicate([Nav](uint32 Id) { return !Nav->IsAir(Id); });
	if (const auto* Bay = Nav->Bay(); Bay && !bAllAir)
	{
		const bool bLow = ARealmBridgeVisual::WantsLower(GetWorld());
		const auto Hit = Bay->TraceLayer(FRay(Origin, Direction), bLow ? 1 : 0);
		if (!Hit.bHit)
		{
			GroupMessage = TEXT("此处没有可用道路");
			return ERealmOrderResult::InvalidDestination;
		}
		const FVector Ground(Hit.Position.X, Hit.Position.Y, 0.);
		const uint8 Layer = !Bay->IsOpenField() && Hit.Route == ERealmBayRoute::Shore && bLow ? 1 : Hit.Layer;
		return Issue(bAttackMove ? K::AttackMove : K::Move, Ground, 0, bAppend, Layer);
	}
	const FVector Point = Origin - Direction * (Origin.Z / Direction.Z);
	return Issue(bAttackMove ? K::AttackMove : K::Move, Point, 0, bAppend);
}

bool ARealmPlayerController::ToggleOldRoad()
{
#if !UE_BUILD_SHIPPING
	auto* Bay = GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->Bay();
	if (HasAuthority() && GetNetMode() == NM_Standalone && Bay && !Bay->IsOpenField())
	{
		Bay->SetOldRoad(!Bay->IsOldRoadOpen());
		return Bay->IsOldRoadOpen();
	}
#endif
	return false;
}

ERealmOrderResult ARealmPlayerController::Issue(ERealmOrderKind Kind, FVector Point, uint32 Target, bool bAppend, TOptional<uint8> Layer)
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	FRealmOrder Order;
	Order.Sequence = NextSequence++;
	Order.RoadLayer = Layer.Get(GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->PreferredLayer());
	Order.Kind = Kind;
	Order.Destination = Point;
	Order.TargetEntityId = Target;
	Order.bAppend = bAppend;
	const TArray<uint32> Ids = GetSelectedIds();
	const bool bMine = Kind == ERealmOrderKind::Interact && Cast<ARealmDeposit>(Registry->Find(Target)) != nullptr;
	for (uint32 Id : Ids)
	{
		if (Registry->Find(Id)->IsA<ARealmUnit>() && (Kind != ERealmOrderKind::Interact || URealmHarvestComponent::CanHarvest(Registry->Find(Id)->GetDefinitionId())))
		{
			Order.UnitIds.Add(Id);
		}
	}
	if (Order.UnitIds.IsEmpty() && Kind == ERealmOrderKind::Move)
	{
		Order.Kind = ERealmOrderKind::Rally;
		Order.UnitIds = Ids;
	}
	const auto Result = SubmitLocal(Order);
	GroupMessage = Result == ERealmOrderResult::Accepted && bMine ? TEXT("采集庭晶") : RealmOrderMessage(Result, Order.Kind);
	if (Result == ERealmOrderResult::Accepted && Order.Kind != ERealmOrderKind::Stop)
	{
		GroupMessage = (bAppend ? TEXT("已追加 · ") : TEXT("已下令 · ")) + GroupMessage;
	}
	return Result;
}

TArray<FVector> ARealmPlayerController::GetWaypoints() const
{
	TArray<FVector> Points;
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Router = GetWorld()->GetSubsystem<URealmOrderRouter>();
	for (uint32 Id : GetSelectedIds())
	{
		if (GetNetMode() != NM_Standalone)
		{
			const auto* Item = LocalView.Entities.FindByPredicate([Id](const auto& Row) { return Row.Id == Id; });
			if (Item && !Item->Waypoints.IsEmpty())
			{
				Points.Add(Item->Location);
				Points.Append(Item->Waypoints);
				break;
			}
			continue;
		}
		const auto& Queue = Router->GetQueue(Id);
		if (Queue.IsEmpty())
		{
			continue;
		}
		Points.Add(Registry->Find(Id)->GetActorLocation());
		GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->AppendRoute(Id, Queue[0].Sequence, Points);
		for (const auto& Order : Queue)
		{
			if (Order.Kind != ERealmOrderKind::Guard && Order.Kind != ERealmOrderKind::Ability)
			{
				const auto* Dock = &Order == &Queue[0] ? Router->GetApproach(Id) : nullptr;
				Points.Add(Dock ? *Dock : Order.Destination);
			}
		}
		break;
	}
	return Points;
}

void ARealmPlayerController::ChooseBuilding(FName Id)
{
	PendingBuild = 0;
	BlueprintId = NAME_None;
	bAttackPending = false;
	Press.Reset();
	auto& Rules = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
	if (Id == TEXT("Cancel"))
	{
		const auto Result = SubmitFacilityOrder(ERealmOrderKind::CancelConstruction, CoreId(), NAME_None);
		GroupMessage = Result == ERealmOrderResult::Pending ? RealmOrderMessage(Result, ERealmOrderKind::CancelConstruction)
			: Result == ERealmOrderResult::Accepted ? TEXT("施工已取消，已付费用退回") : TEXT("当前没有施工项目");
	}
	else if (Id == TEXT("Repair"))
	{
		bool bChanged = false;
		bool bPending = false;
		for (uint32 EntityId : GetSelectedIds())
		{
			const auto Result = SubmitFacilityOrder(ERealmOrderKind::ToggleRepair, EntityId, NAME_None);
			bChanged |= Result == ERealmOrderResult::Accepted;
			bPending |= Result == ERealmOrderResult::Pending;
		}
		GroupMessage = bPending ? TEXT("等待房主确认") : bChanged ? TEXT("维修状态已切换") : TEXT("请先选中己方建筑");
	}
	else if (Rules.Current(Seat))
	{
		GroupMessage = FRealmPlacement::Message(ERealmPlacementResult::Busy);
	}
	else
	{
		BlueprintId = Id;
		GroupMessage = TEXT("左键施工，右键取消");
	}
}

TOptional<FIntPoint> ARealmPlayerController::BuildCellAt(FVector2D Pixel) const
{
	FVector Origin, Ray;
	if (DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Origin, Ray) && !FMath::IsNearlyZero(Ray.Z))
	{
		return FRealmPlacement::Snap(Origin - Ray * (Origin.Z / Ray.Z));
	}
	return {};
}

TOptional<FIntPoint> ARealmPlayerController::BuildCell() const
{
	FVector2D Mouse;
	return GetMousePosition(Mouse.X, Mouse.Y) ? BuildCellAt(Mouse) : TOptional<FIntPoint>();
}

bool ARealmPlayerController::ConfirmBuilding(FVector2D Pixel)
{
	if (const auto Cell = BuildCellAt(Pixel))
	{
		auto& Rules = GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules;
		const auto Result = Rules.Check(Seat, BlueprintId, *Cell);
		const auto Reply = PendingBuild ? ERealmOrderResult::Pending
			: SubmitFacilityOrder(ERealmOrderKind::Build, CoreId(), BlueprintId, FRealmPlacement::Center(*Cell));
		if (Reply == ERealmOrderResult::Pending)
		{
			GroupMessage = RealmOrderMessage(Reply, ERealmOrderKind::Build);
			return true;
		}
		if (Reply == ERealmOrderResult::Accepted)
		{
			BlueprintId = NAME_None;
			GroupMessage = TEXT("已开始施工");
			return true;
		}
		GroupMessage = FRealmPlacement::Message(Rules.Current(Seat) ? ERealmPlacementResult::Busy : Result);
	}
	return false;
}

void ARealmPlayerController::ClientReport_Implementation(uint32 Round, const FRealmBattleReport& Report)
{
	if (BattleRound != Round || bHasResult || HasAuthority())
	{
		return;
	}
	PrivateReport = Report;
	const auto* State = GetWorld()->GetGameState<ARealmGameState>();
	if (State && State->IsFinished())
	{
		ShowResult();
	}
}

void ARealmPlayerController::ServerResultShown_Implementation(uint32 Round)
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>())
	{
		Mode->ConfirmResult(Round, Seat);
	}
}

bool ARealmPlayerController::ReturnAfterResult()
{
	auto* Mode = GetWorld()->GetAuthGameMode<ARealmGameMode>();
	return IsLocalController() && bHasResult && Mode && Mode->ReturnAfterResult();
}
