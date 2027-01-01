#include "Art/RealmWorldBloomVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"

URealmWorldBloomVisual::URealmWorldBloomVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmWorldBloomVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color, int32 Steps)
{
	if (!Site || Site->GetNetMode() == NM_DedicatedServer || Steps <= 0)
	{
		return false;
	}
	if (Site->FindComponentByClass<URealmWorldBloomVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Site, Color);
	if (!Rig)
	{
		return false;
	}
	Rig->ChargeSteps = Steps;
	Rig->Pose();
	return true;
}

URealmWorldBloomVisual* URealmWorldBloomVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Key : {TEXT("Base"), TEXT("Stump"), TEXT("Bowl"), TEXT("Heart"), TEXT("Seeds"),
		TEXT("Petal0"), TEXT("Petal1"), TEXT("Petal2"), TEXT("Petal3"), TEXT("Petal4"), TEXT("Petal5"), TEXT("Petal6"), TEXT("Petal7")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/WorldBloom/EMR_B12_%s.EMR_B12_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		const FName Name(Key);
		if (!Mesh || (Name != TEXT("Base") && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name))
			|| (Name == TEXT("Heart") && !Mesh->FindSocket(TEXT("Emitter"))))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmWorldBloomVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	const auto* Ground = Meshes.FindChecked(TEXT("Base"));
	auto Piece = [&](const FString& Key)
	{
		const FName Name(*Key);
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		if (Name != TEXT("Base"))
		{
			Part->SetRelativeLocation(Ground->FindSocket(Name)->RelativeLocation);
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(TEXT("Bloom") + Key)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"));
	Rig->Base->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Stump = Piece(TEXT("Stump"));
	Rig->Bowl = Piece(TEXT("Bowl"));
	Rig->Heart = Piece(TEXT("Heart"));
	Rig->Seeds = Piece(TEXT("Seeds"));
	Rig->Seeds->SetCastShadow(false);
	Rig->CupPivot = Rig->Bowl->GetRelativeLocation();
	Rig->HeartOffset = Rig->Heart->GetRelativeLocation() - Rig->CupPivot;
	for (int32 I = 0; I < 8; ++I)
	{
		auto* Petal = Piece(FString::Printf(TEXT("Petal%d"), I));
		Rig->Petals.Add(Petal);
		Rig->Hinges[I] = Petal->GetRelativeLocation() - Rig->CupPivot;
		Rig->Axes[I] = FVector::CrossProduct(FVector::UpVector, Rig->Hinges[I]).GetSafeNormal();
	}
	return Rig;
}

void URealmWorldBloomVisual::Pose()
{
	const double Rise = FMath::SmoothStep(0., 1., Age);
	const double Cup = FMath::SmoothStep(.66, 1.38, Age);
	const double Bud = FMath::SmoothStep(1.16, 2., Age);
	const double Drop = FMath::SmoothStep(.12, 1.38, Fall);
	const double Height = (.025 + .975 * Rise) * (1. - .68 * Drop);
	Stump->SetRelativeScale3D(FVector(1., 1., Height));
	const double Foot = Stump->GetRelativeLocation().Z;
	const FVector Seat(0., 0., Foot + (CupPivot.Z - Foot) * Height);
	const double Roll = FMath::Lerp(Tilt, 70., FMath::SmoothStep(.1, 1.09, Fall));
	const FQuat Lean = FRotator(0., 0., Roll).Quaternion();
	Bowl->SetRelativeLocationAndRotation(Seat, Lean);
	Bowl->SetRelativeScale3D(FVector(FMath::Max(.01, Cup)));
	Bowl->SetVisibility(Cup > 0.);
	Heart->SetRelativeLocationAndRotation(Seat + Lean.RotateVector(HeartOffset * Cup), Lean);
	Heart->SetRelativeScale3D(FVector(FMath::Max(.01, Bud * (1. - .93 * Drop))));
	Heart->SetVisibility(Bud > 0.);

	const double Idle = 7. + 2.8 * FMath::Sin(Age * 2.);
	const double Release = Flight < 0. ? 0. : 1. - FMath::SmoothStep(.18, .98, Flight);
	const double Angle = FMath::Lerp(Idle, 45., FMath::Max(Charge, Release));
	for (int32 I = 0; I < Petals.Num(); ++I)
	{
		// Offset each petal's fall around the rim. The hinge stays on the bowl until detachment.
		const double Time = FMath::Max(0., Fall - (I % 3) * .09);
		const double Scatter = FMath::SmoothStep(0., 1.16, Time);
		const double Sink = FMath::Min(1., .79 * Time * Time);
		const FVector Hinge = Seat + Lean.RotateVector(Hinges[I] * Cup);
		const FVector Land = Hinges[I].GetSafeNormal2D() * 265. + FVector(0., 0., 52.);
		const FVector Location(FMath::Lerp(Hinge.X, Land.X, Scatter), FMath::Lerp(Hinge.Y, Land.Y, Scatter),
			FMath::Lerp(Hinge.Z, Land.Z, Sink));
		const FQuat Spin(Axes[I], FMath::DegreesToRadians(FMath::Lerp(Angle, 96., Scatter)));
		Petals[I]->SetRelativeLocationAndRotation(Location, FQuat::Slerp(Lean, FQuat::Identity, Scatter) * Spin);
		Petals[I]->SetRelativeScale3D(FVector(FMath::Max(.01, Bud * (1. - .51 * Scatter))));
		Petals[I]->SetVisibility(Bud > 0.);
	}
	const FVector Origin = Heart->GetSocketTransform(TEXT("Emitter"), RTS_Component).GetLocation();
	const double T = FMath::Max(0., Flight);
	const FVector Launch = Heart->GetRelativeTransform().TransformPosition(Origin);
	Seeds->SetRelativeLocationAndRotation(Launch + FVector(38. * T, 66. * T, 440. * T * (2. - T)), FRotator(0., T * 105., 0.));
	const double Fan = .26 + 1.32 * FMath::SmoothStep(0., .7, T);
	Seeds->SetRelativeScale3D(FVector(Fan, Fan, 1.) * (1. - FMath::SmoothStep(.74, 1., T)));
	Seeds->SetVisibility(Flight >= 0. && Fall < 0.);
}

void URealmWorldBloomVisual::ClearCast()
{
	Previous = INDEX_NONE;
	Flight = -1.;
	Charge = 0.;
}

void URealmWorldBloomVisual::RestoreBuilt(const URealmProductionComponent& Production)
{
	Age = 2.;
	ClearCast();
	Refresh(0.f, &Production);
}

void URealmWorldBloomVisual::Refresh(float Seconds, const URealmProductionComponent* InitialProduction)
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Site || !Player || Site->IsHidden())
	{
		ClearCast();
		Pose();
		return;
	}
	const bool bOwner = Player->GetSeatId() == Site->GetOwnerSeat();
	const auto& View = Player->BattleView();
	int32 Remaining = INDEX_NONE;
	bool bDamaged = Site->GetHealth() * 2 <= Site->GetMaxHealth();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = InitialProduction ? InitialProduction : Player->GetProduction();
		if (bOwner && Lines && Lines->Civilization.IsValid())
		{
			Remaining = Lines->Civilization->AbilityCooldown(*Site);
		}
	}
	else
	{
		const auto* Row = View.Entities.FindByPredicate([Site](const auto& Item) { return Item.Id == Site->GetEntityId(); });
		if (!Row || Row->bRemembered)
		{
			ClearCast();
			Pose();
			return;
		}
		bDamaged = Row->Health * 2 <= Row->MaxHealth;
		if (bOwner)
		{
			Remaining = Row->AbilityCooldown;
		}
	}
	Age = FMath::Max(Age + Seconds, bOwner ? 0. : 2.);
	const double Lean = bDamaged ? 12. : 0.;
	Tilt = InitialProduction ? Lean : FMath::FInterpConstantTo(Tilt, Lean, Seconds, 32.);
	if (Remaining == INDEX_NONE)
	{
		ClearCast();
	}
	else
	{
		// Only a successful cast restarts this altar's cooldown. The offline area arrives one vision update later.
		// Ignore the first sample after load or visibility loss, even if the support area is still active.
		if (Previous != INDEX_NONE && Remaining > Previous)
		{
			Flight = 0.;
		}
		Previous = Remaining;
		const int32 Elapsed = FMath::Max(0, ChargeSteps - Remaining);
		Charge = FMath::SmoothStep(0., double(ChargeSteps), double(Elapsed));
		if (Flight >= 0.)
		{
			Flight = Elapsed < 32 ? Elapsed / 32. : -1.;
		}
	}
	Pose();
}

void URealmWorldBloomVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		Pose();
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.5, 1.96, Fall)));
	}
	else if (!bReleased)
	{
		Refresh(Seconds, nullptr);
	}
}

void URealmWorldBloomVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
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
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("slate"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Age = Age;
	Rig->Charge = Charge;
	Rig->Tilt = Tilt;
	Rig->Fall = 0.;
	Rig->Pose();
	Shell->Tags.Add(TEXT("BloomRemnant"));
	Shell->SetLifeSpan(2.f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
