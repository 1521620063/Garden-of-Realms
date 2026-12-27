#include "Civilizations/RealmCivilizationComponent.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmFactionProfile.h"
#include "Commands/RealmOrderRouter.h"
#include "Economy/RealmHarvestComponent.h"
#include "Navigation/RealmNavigationSubsystem.h"
#include "UObject/ConstructorHelpers.h"

URealmCivilizationComponent::URealmCivilizationComponent()
{
	static ConstructorHelpers::FObjectFinder<URealmFactionProfile> Profile(TEXT("/Game/Civilizations/Federation/DA_FED.DA_FED"));
	Federation = Profile.Object;
}

void URealmCivilizationComponent::Configure(URealmHarvestComponent* Economy, URealmProductionComponent* Lines)
{
	if (bConfigured || !Economy || !Lines || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	bConfigured = true;
	Power.Configure(Economy, Lines);
	GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization = this;
	GetWorld()->GetSubsystem<URealmNavigationSubsystem>()->BeforeProduction.AddUObject(this, &URealmCivilizationComponent::AdvanceOneStep);
	Lines->Civilization = this;
	GetWorld()->GetSubsystem<URealmConstructionSubsystem>()->Rules.Civilization = this;
}

void URealmCivilizationComponent::AdvanceOneStep()
{
	Power.AdvanceOneStep();
}

ERealmOrderResult URealmCivilizationComponent::ApplyOrder(const FRealmOrder& Order)
{
	using R = ERealmOrderResult;
	if (!bConfigured || Order.UnitIds.Num() != 1 || Order.Kind != ERealmOrderKind::Ability || Order.bAppend)
	{
		return R::InvalidKind;
	}
	const uint32 Id = Order.UnitIds[0];
	const auto* Source = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Id);
	if (!Source || !Federation || !Federation->Orders.Contains(Order.DefinitionId))
	{
		return R::InvalidSource;
	}
	if (Order.DefinitionId == TEXT("FED_A16"))
	{
		return Power.Assign(Id, Order.TargetEntityId, Order.bRepair) ? R::Accepted : R::InvalidTarget;
	}
	if (Order.DefinitionId == TEXT("FED_A18") && !Order.TargetEntityId && !Order.bRepair)
	{
		return Power.Switch(Id) ? R::Accepted : R::InvalidSource;
	}
	return R::InvalidKind;
}
