#include "Art/RealmSpiritCircleVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
	FVector SteleOffset(int32 Index)
	{
		const double Radians = FMath::DegreesToRadians(-90. - Index * 120.);
		return FVector(234. * FMath::Cos(Radians),234. * FMath::Sin(Radians),53.);
	}
}

URealmSpiritCircleVisual::URealmSpiritCircleVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSpiritCircleVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmSpiritCircleVisual>() || Assemble(Site, Color));
}

URealmSpiritCircleVisual* URealmSpiritCircleVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TArray<FString> Names = {TEXT("Base")};
	for (int32 I = 0; I < 3; ++I)
	{
		for (const TCHAR* Prefix : {TEXT("Stele"), TEXT("Light"), TEXT("Screen"), TEXT("Jade")})
		{
			Names.Add(FString::Printf(TEXT("%s%d"), Prefix, I));
		}
	}
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/SpiritCircle/TAI_B04_%s.TAI_B04_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmSpiritCircleVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, FVector Pivot, USceneComponent* Parent = nullptr)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent ? Parent : Rig);
		Part->SetRelativeLocation(Pivot);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Circle")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	const FVector Axis = Rig->Base->GetSocketTransform(TEXT("Formation"),RTS_Component).GetLocation();
	for (int32 I = 0; I < 3; ++I)
	{
		const FString Suffix = FString::FromInt(I);
		auto* Stone = Piece(TEXT("Stele") + Suffix,SteleOffset(I));
		auto* Light = Piece(TEXT("Light") + Suffix,FVector::ZeroVector,Stone);
		Light->SetVisibility(false);
		Rig->Steles.Add(Stone);
		Rig->Lights.Add(Light);
		Rig->Screens.Add(Piece(TEXT("Screen") + Suffix,{0.,0.,50.}));
		Rig->Jade.Add(Piece(TEXT("Jade") + Suffix,Axis));
	}
	return Rig;
}

void URealmSpiritCircleVisual::Animate(double Seconds, int32 Health, ERealmFormationKind Formation, int32 Remaining)
{
	Age += Seconds;
	const bool bActive = Formation != ERealmFormationKind::None;
	const double Speed = Formation == ERealmFormationKind::Sword ? 64. :
		Formation == ERealmFormationKind::Defense ? -32. : Formation == ERealmFormationKind::Gathering ? 38. : 12.;
	Angle = FMath::Fmod(Angle + Seconds * Speed,360.);
	// A negative timer means the occupant is waiting for a legal exit.
	Closure = FMath::FInterpConstantTo(Closure, Remaining != 0 ? 1. : 0., Seconds, 2.);
	const double Closed = FMath::SmoothStep(0.,1.,Closure);
	const double Floor = FMath::SmoothStep(0.,.38,Age);
	Base->SetRelativeLocation({0.,0.,-52. * (1. - Floor)});
	for (int32 I = 0; I < 3; ++I)
	{
		const double Rise = FMath::SmoothStep(.31 + I * .13,1.05 + I * .13,Age);
		Steles[I]->SetRelativeScale3D({1.,1.,FMath::Max(.001,Rise)});
		Lights[I]->SetVisibility(bActive);
		Screens[I]->SetRelativeScale3D({1.,1.,1. + 5. * Closed});
		Screens[I]->SetRelativeLocation({0.,0.,50. * Floor});
		auto* Sector = Jade[I].Get();
		Sector->SetRelativeRotation(FRotator(0.,Angle,0.));
		// Damage opens a gap in one sector without changing the rules of the formation.
		const bool bCracked = Health > 0 && Health < 475 && I == 1;
		Sector->SetRelativeLocation({0.,0.,102. * Floor - (bCracked ? 32. : 0.)});
		Sector->SetRelativeScale3D(FVector(bCracked ? .78 : 1.));
	}
}

void URealmSpiritCircleVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	for (int32 I = 0; I < 3; ++I)
	{
		const double T = FMath::Clamp((Fall - .09 * I) / .82,0.,1.);
		const FVector Out = SteleOffset(I).GetSafeNormal2D();
		const FVector Drift = FRotator(0.,Angle,0.).RotateVector(Out);
		const double Height = 102. + 66. * T - 144. * T * T;
		Jade[I]->SetRelativeLocationAndRotation(Drift * (90. * T) + FVector(0.,0.,Height),
			FRotator(26. * FMath::Sin(UE_DOUBLE_PI * T),Angle + 14. * T,0.));
		Steles[I]->SetRelativeRotation(FQuat(FVector::CrossProduct(FVector::UpVector, Out), 1.39 * T * T));
		Screens[I]->SetRelativeScale3D({1.,1.,FMath::Max(.01,1. - T)});
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.,1.54,Fall)));
}

void URealmSpiritCircleVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds,Tick,Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const uint32 Id = Site->GetEntityId();
	const bool bOwner = Site->GetOwnerSeat() == Player->GetSeatId();
	int32 Health = Site->GetHealth();
	int32 Remaining = 0;
	auto Formation = ERealmFormationKind::None;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		if (bOwner && Civ)
		{
			Formation = Civ->Cultivation.Formation(Id);
			Remaining = Civ->Cultivation.Remaining(Id);
		}
	}
	else
	{
		const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			return;
		}
		Health = Row->Health;
		if (bOwner)
		{
			Formation = static_cast<ERealmFormationKind>(Row->Formation);
			Remaining = Row->RetreatSteps;
		}
	}
	Animate(Seconds,Health,Formation,Remaining);
}

void URealmSpiritCircleVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Site || Site->IsHidden() || !Player || !Site->IsVisibleTo(Player->GetSeatId()))
	{
		return;
	}
	auto* Shell = GetWorld()->SpawnActor<AActor>();
	if (!Shell)
	{
		return;
	}
	auto* Root = NewObject<USceneComponent>(Shell);
	Shell->SetRootComponent(Root);
	Root->RegisterComponent();
	Shell->SetActorTransform(Site->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Angle = Angle;
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("CircleRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
