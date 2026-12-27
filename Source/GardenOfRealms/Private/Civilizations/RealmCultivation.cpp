#include "Civilizations/RealmCultivation.h"

#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmEntity.h"
#include "Core/RealmTypes.h"
#include "Economy/RealmHarvestComponent.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Units/RealmUnit.h"

namespace
{
const FName Mechanic(TEXT("TAI_A16"));
const FName Storm(TEXT("TAI_A13"));
const FName B04(TEXT("TAI_B04"));
const FName B10(TEXT("TAI_B10"));

bool IsTaiUnit(FName Id)
{
	const FString Name = Id.ToString();
	if (!Name.StartsWith(TEXT("TAI_U")))
	{
		return false;
	}
	const int32 Number = FCString::Atoi(*Name.Right(2));
	return Number >= 3 && Number <= 14;
}

bool IsCultivationUnit(FName Id)
{
	return Id == TEXT("TAI_U03") || Id == TEXT("TAI_U04") || Id == TEXT("TAI_U05")
		|| Id == TEXT("TAI_U06") || Id == TEXT("TAI_U07") || Id == TEXT("TAI_U10") || Id == TEXT("TAI_U12");
}
}

void FRealmCultivation::Configure(URealmProductionComponent* Lines, URealmCombatComponent* InCombat)
{
	Production = Lines;
	Combat = InCombat;
	Clock = 0;
	Disciples.Reset();
	Anchors.Reset();
	AbilityReady.Reset();
}

void FRealmCultivation::BindCombat(URealmCombatComponent* InCombat)
{
	Combat = InCombat;
}

void FRealmCultivation::OnEntityRemoved(uint32 Id)
{
	if (auto* Removed = Disciples.Find(Id))
	{
		const uint32 Anchor = Removed->Anchor;
		Disciples.Remove(Id);
		if (Anchor)
		{
			UpdateFormation(Anchor);
		}
	}
	if (Anchors.Contains(Id))
	{
		TArray<uint32> Members;
		for (uint32 Member : Anchors.FindChecked(Id))
		{
			Members.Add(Member);
		}
		for (uint32 Member : Members)
		{
			if (auto* State = Disciples.Find(Member))
			{
				State->Formation = EFormation::None;
				if (State->ReadyAt > Clock)
				{
					CancelRetreat(Member, true);
				}
			}
			if (Production.IsValid())
			{
				Production->GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->SetConcealed(Member, false);
			}
		}
		Anchors.Remove(Id);
	}
}

bool FRealmCultivation::InterruptRetreat(uint32 Id)
{
	const auto* State = Disciples.Find(Id);
	if (!State || State->ReadyAt <= Clock)
	{
		return false;
	}
	const uint32 Anchor = State->Anchor;
	CancelRetreat(Id, true);
	if (Production.IsValid())
	{
		Production->GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->SetConcealed(Id, false);
		if (const auto* Entity = Production->GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id))
		{
			const_cast<ARealmEntity*>(Entity)->SetVisibleTo(Entity->GetOwnerSeat(), true);
		}
	}
	if (Anchor)
	{
		UpdateFormation(Anchor);
	}
	return true;
}

bool FRealmCultivation::IsCultivable(const ARealmEntity& Unit) const
{
	return IsCultivationUnit(Unit.GetDefinitionId());
}

bool FRealmCultivation::IsFormationMember(const ARealmEntity& Unit) const
{
	return IsTaiUnit(Unit.GetDefinitionId());
}

bool FRealmCultivation::ValidAnchor(uint8 Seat, uint32 Id) const
{
	if (!Production.IsValid())
	{
		return false;
	}
	const auto* Entity = Production->GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id);
	return Entity && Entity->GetOwnerSeat() == Seat && (Entity->GetDefinitionId() == B04 || Entity->GetDefinitionId() == B10);
}

bool FRealmCultivation::Retreating(uint32 Id) const
{
	const auto* State = Disciples.Find(Id);
	return State && State->ReadyAt > Clock;
}

int32 FRealmCultivation::Points(uint32 Id) const
{
	const auto* State = Disciples.Find(Id);
	return State ? State->Points : 0;
}

int32 FRealmCultivation::Rank(uint32 Id) const
{
	const auto* State = Disciples.Find(Id);
	return State ? State->Rank : 0;
}

double FRealmCultivation::DamageFactor(uint32 Id) const
{
	const auto* State = Disciples.Find(Id);
	if (!State)
	{
		return 1.;
	}
	const double RankFactor = 1. + .1 * State->Rank;
	const bool bSword = State->Formation == EFormation::Sword && Anchors.FindRef(State->Anchor).Num() >= 3;
	return RankFactor * (bSword ? 1.15 : 1.);
}

double FRealmCultivation::Reduction(uint32 Id) const
{
	const auto* State = Disciples.Find(Id);
	return State && State->Formation == EFormation::Defense && Anchors.FindRef(State->Anchor).Num() >= 3 ? .15 : 0.;
}

bool FRealmCultivation::InSwordFormation(uint32 Id) const
{
	const auto* State = Disciples.Find(Id);
	return State && State->Formation == EFormation::Sword && Anchors.FindRef(State->Anchor).Num() >= 3;
}

void FRealmCultivation::CancelRetreat(uint32 Id, bool bKeepPoints)
{
	if (auto* State = Disciples.Find(Id))
	{
		State->ReadyAt = 0;
		State->Anchor = 0;
		State->Progress = 0;
		if (!bKeepPoints)
		{
			State->Points = 0;
		}
	}
}

bool FRealmCultivation::BeginRetreat(uint32 Id, uint32 Anchor)
{
	const auto* Registry = Production.IsValid() ? Production->GetWorld()->GetSubsystem<URealmEntityRegistry>() : nullptr;
	const auto* Source = Registry ? Registry->Find(Id) : nullptr;
	if (!Source || !Source->IsA<ARealmUnit>() || !IsCultivable(*Source) || !ValidAnchor(Source->GetOwnerSeat(), Anchor))
	{
		return false;
	}
	auto* State = Disciples.Find(Id);
	if (!State || State->Points < 100 || State->Rank >= 2 || Retreating(Id))
	{
		return false;
	}
	for (const auto& Pair : Disciples)
	{
		if (Pair.Value.Anchor == Anchor && Pair.Value.ReadyAt > Clock)
		{
			return false;
		}
	}
	State->Anchor = Anchor;
	State->ReadyAt = Clock + (Production->HasTechnology(Source->GetOwnerSeat(), TEXT("TAI_T10")) ? 340 : 400);
	State->Progress = 0;
	State->Formation = EFormation::None;
	Production->GetWorld()->GetSubsystem<URealmOrderRouter>()->Retire(Id);
	Production->GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->SetConcealed(Id, true);
	UpdateFormation(Anchor);
	return true;
}

void FRealmCultivation::UpdateFormation(uint32 Anchor)
{
	if (!Production.IsValid())
	{
		return;
	}
	const auto* Registry = Production->GetWorld()->GetSubsystem<URealmEntityRegistry>();
	TSet<uint32>& Members = Anchors.FindOrAdd(Anchor);
	Members.Reset();
	const auto* Site = Registry->Find(Anchor);
	if (!Site)
	{
		return;
	}
	for (const auto& Pair : Registry->Entities)
	{
		const auto* Unit = Registry->Find(Pair.Key);
		if (Unit && Unit->GetOwnerSeat() == Site->GetOwnerSeat() && IsFormationMember(*Unit)
			&& !Retreating(Unit->GetEntityId())
			&& FVector::DistSquared2D(Unit->GetActorLocation(), Site->GetActorLocation()) <= FMath::Square(1000.))
		{
			Members.Add(Pair.Key);
		}
	}
	for (auto It = Disciples.CreateIterator(); It; ++It)
	{
		if (It.Value().Anchor == Anchor && !Members.Contains(It.Key()))
		{
			It.Value().Formation = EFormation::None;
		}
	}
}

bool FRealmCultivation::ToggleFormation(uint32 Source, uint32 Anchor)
{
	const auto* Registry = Production.IsValid() ? Production->GetWorld()->GetSubsystem<URealmEntityRegistry>() : nullptr;
	const auto* Actor = Registry ? Registry->Find(Source) : nullptr;
	if (!Actor || !ValidAnchor(Actor->GetOwnerSeat(), Anchor))
	{
		return false;
	}
	UpdateFormation(Anchor);
	if (Anchors.FindRef(Anchor).Num() < 3)
	{
		return false;
	}
	EFormation Next = EFormation::Sword;
	for (const auto& Pair : Disciples)
	{
		if (Pair.Value.Anchor == Anchor && Pair.Value.Formation != EFormation::None)
		{
			Next = Pair.Value.Formation == EFormation::Sword ? EFormation::Defense
				: Pair.Value.Formation == EFormation::Defense ? EFormation::Gathering : EFormation::Sword;
			break;
		}
	}
	for (uint32 Id : Anchors.FindRef(Anchor))
	{
		Disciples.FindOrAdd(Id).Anchor = Anchor;
		Disciples.FindOrAdd(Id).Formation = Next;
	}
	return true;
}

bool FRealmCultivation::CastStorm(uint32 Source)
{
	if (!Combat.IsValid() || !Production.IsValid() || AbilityReady.FindRef(Source) > Clock)
	{
		return false;
	}
	const auto* State = Disciples.Find(Source);
	if (!State || !InSwordFormation(Source))
	{
		return false;
	}
	const auto* Registry = Production->GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const auto* Caster = Registry->Find(Source);
	if (!Caster || Caster->GetDefinitionId() != TEXT("TAI_U13"))
	{
		return false;
	}
	for (const auto& Pair : Registry->Entities)
	{
		const auto* Target = Registry->Find(Pair.Key);
		if (Target && Target->GetOwnerSeat() != Caster->GetOwnerSeat()
			&& FVector::DistSquared2D(Target->GetActorLocation(), Caster->GetActorLocation()) <= FMath::Square(800.))
		{
			Combat->ScheduleImpact(Caster->GetOwnerSeat(), Pair.Key, 210, Clock + 1);
		}
	}
	AbilityReady.Add(Source, Clock + 3600);
	return true;
}

ERealmOrderResult FRealmCultivation::ApplyOrder(const FRealmOrder& Order, ARealmEntity& Source)
{
	if (!Production.IsValid())
	{
		return ERealmOrderResult::InvalidSource;
	}
	if (Order.DefinitionId == Storm)
	{
		return CastStorm(Source.GetEntityId()) ? ERealmOrderResult::Accepted : ERealmOrderResult::InvalidTarget;
	}
	if (Order.DefinitionId != Mechanic)
	{
		return ERealmOrderResult::InvalidKind;
	}
	if (Source.IsA<ARealmBuilding>())
	{
		return ToggleFormation(Source.GetEntityId(), Source.GetEntityId()) ? ERealmOrderResult::Accepted : ERealmOrderResult::InvalidTarget;
	}
	if (!Source.GetDefinitionId().ToString().StartsWith(TEXT("TAI_U")))
	{
		return ERealmOrderResult::InvalidSource;
	}
	if (Order.TargetEntityId)
	{
		return BeginRetreat(Source.GetEntityId(), Order.TargetEntityId) ? ERealmOrderResult::Accepted : ERealmOrderResult::InvalidTarget;
	}
	return ToggleFormation(Source.GetEntityId(), Order.TargetEntityId) ? ERealmOrderResult::Accepted : ERealmOrderResult::InvalidTarget;
}

void FRealmCultivation::AdvanceOneStep()
{
	++Clock;
	if (!Production.IsValid())
	{
		return;
	}
	const auto* Registry = Production->GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (const auto& Pair : Registry->Entities)
	{
		const auto* Entity = Registry->Find(Pair.Key);
		if (Entity && IsCultivationUnit(Entity->GetDefinitionId()))
		{
			Disciples.FindOrAdd(Pair.Key);
		}
	}
	for (auto It = Disciples.CreateIterator(); It; ++It)
	{
		const auto* Unit = Registry->Find(It.Key());
		if (!Unit)
		{
			It.RemoveCurrent();
			continue;
		}
		auto& State = It.Value();
		if (!Retreating(It.Key()) && IsCultivable(*Unit))
		{
			const double Radius = Production->HasTechnology(Unit->GetOwnerSeat(), TEXT("TAI_T11")) ? 1200. : 1000.;
			bool bGuarding = false;
			for (const auto& Candidate : Registry->Entities)
			{
				const auto* Anchor = Registry->Find(Candidate.Key);
				if (Anchor && Anchor->GetOwnerSeat() == Unit->GetOwnerSeat()
					&& (Anchor->GetDefinitionId() == B04 || Anchor->GetDefinitionId() == B10)
					&& FVector::DistSquared2D(Unit->GetActorLocation(), Anchor->GetActorLocation()) <= FMath::Square(Radius))
				{
					bGuarding = true;
					break;
				}
			}
			if (bGuarding && ++State.Progress >= 100)
			{
				State.Progress = 0;
				++State.Points;
			}
		}
		if (State.ReadyAt > 0 && State.ReadyAt <= Clock)
		{
			State.ReadyAt = 0;
			State.Points -= 100;
			++State.Rank;
			State.Anchor = 0;
			State.Progress = 0;
			State.Formation = EFormation::None;
			Production->GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>()->SetConcealed(It.Key(), false);
			const_cast<ARealmEntity*>(Unit)->SetVisibleTo(Unit->GetOwnerSeat(), true);
			if (auto* Trained = Cast<ARealmUnit>(const_cast<ARealmEntity*>(Unit)))
			{
				Trained->SetCultivationRank(State.Rank);
			}
		}
	}
	for (auto& Pair : Anchors)
	{
		UpdateFormation(Pair.Key);
	}
}
