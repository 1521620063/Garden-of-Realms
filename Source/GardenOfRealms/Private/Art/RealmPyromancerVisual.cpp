#include "Art/RealmPyromancerVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

URealmPyromancerVisual::URealmPyromancerVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmPyromancerVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmPyromancerVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color);
	if (Rig)
	{
		Rig->Present(0.f, -1, 0, 0);
	}
	return Rig != nullptr;
}

URealmPyromancerVisual* URealmPyromancerVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Arcane/ARC_U08_Mesh.ARC_U08_Mesh"));
	const auto* Focus = Hull ? Hull->FindSocket(TEXT("Focus")) : nullptr;
	if (!Focus)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Dais"), TEXT("Sleeve"), TEXT("Core"), TEXT("Hem")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Arcane/Pyromancer/ARC_U08_%s.ARC_U08_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmPyromancerVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Previous = Owner->GetActorLocation();
	Rig->Team = Color;
	Rig->RegisterComponent();
	auto Piece = [&](USceneComponent* Parent, const TCHAR* Name, FVector Offset)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Name));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Pyre")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Rig->Socket = Focus->RelativeLocation;
	Rig->Body = Piece(Rig, TEXT("Body"), {-35.,0.,83.});
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Hem = Piece(Rig->Body, TEXT("Hem"), {-21.,0.,114.});
	Rig->Core = Piece(Rig, TEXT("Core"), Rig->Socket);
	for (double Side : {-1., 1.})
	{
		auto* Slab = Piece(Rig, TEXT("Dais"), {0.,Side * 108.,45.});
		Slab->SetRelativeScale3D({1.,-Side,1.});
		Slab->SetMaterialByName(TEXT("rune"), Color);
		Rig->Slabs.Add(Slab);
		auto* Sleeve = Piece(Rig->Body, TEXT("Sleeve"), {4.,Side * 49.,173.});
		Sleeve->SetRelativeScale3D({1.,-Side,1.});
		Rig->Sleeves.Add(Sleeve);
	}
	return Rig;
}

void URealmPyromancerVisual::Present(float Seconds, int32 Cooldown, uint32 Target, int32 Health)
{
	if (bReleased || Fall >= 0.)
	{
		return;
	}
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	const double Distance = Travel.Size2D();
	if (Distance > .1 && Distance < 300.)
	{
		Heading = Travel.Rotation().Yaw;
		Speed = 1.;
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - 3. * Seconds);
	}
	// The first snapshot can be a restored game mid-cooldown.
	const bool bCast = LastCooldown == 0 && Cooldown > 0;
	LastCooldown = Cooldown;
	if (bCast || (Target && !bShooting))
	{
		FireAge = 0.;
		if (Target)
		{
			if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
			{
				Heading = (Victim->GetActorLocation() - Point).Rotation().Yaw;
			}
		}
	}
	else
	{
		FireAge += Seconds;
	}
	bShooting = Target != 0;
	Hit = Health > 0 && Health < LastHealth ? 1. : FMath::Max(0., Hit - 3. * Seconds);
	LastHealth = Health;
	Phase = FMath::Fmod(Phase + Seconds * 2., UE_DOUBLE_TWO_PI);
	const double Raise = FMath::SmoothStep(0., .22, FireAge) * (1. - FMath::SmoothStep(.22, .42, FireAge));
	const double Press = FMath::SmoothStep(.25, .46, FireAge) * (1. - FMath::SmoothStep(.46, .87, FireAge));
	const double Flight = FMath::Clamp((FireAge - .22) / .45, 0., 1.);
	const double Arc = 4. * Flight * (1. - Flight);
	const double Scale = 1. - FMath::SmoothStep(.51, .67, FireAge) + FMath::SmoothStep(.67, .99, FireAge);
	SetRelativeLocationAndRotation({0.,0.,10. + 5. * FMath::Sin(Phase)}, FRotator(0.,Heading,0.));
	Body->SetRelativeRotation(FRotator(8. * Hit - 4. * Speed,0.,0.));
	Hem->SetRelativeRotation(FRotator(-23. * Speed,0.,5. * FMath::Sin(Phase * 2.) * Speed));
	for (auto& Sleeve : Sleeves)
	{
		Sleeve->SetRelativeRotation(FRotator(25. * Raise - 36. * Press,0.,0.));
	}
	// Return the pivot to the hands while the spent ember is invisible.
	const double Offset = FireAge < .67 ? 320. * Flight : 0.;
	Core->SetRelativeLocationAndRotation(Socket + FVector(Offset,0.,
		46. * Raise + 232. * Arc + 7. * FMath::Sin(Phase * 2.)), FRotator(0., Phase * (360. / UE_DOUBLE_TWO_PI),0.));
	Core->SetRelativeScale3D(FVector(FMath::Max(.001, Scale * (1. - .28 * Hit))));
}

void URealmPyromancerVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(Seconds, TickType, Tick);
	if (Fall >= 0.)
	{
		Collapse(Fall + Seconds);
		return;
	}
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Player || GetOwner()->IsHidden())
	{
		return;
	}
	const auto* Unit = CastChecked<ARealmUnit>(GetOwner());
	const uint32 Id = Unit->GetEntityId();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto* Shot = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Event)
		{
			return Event.Source == Id && Fog->CanObserve(Player->GetSeatId(), Event.Target);
		}) : nullptr;
		const auto* Orders = GetWorld()->GetSubsystem<URealmOrderRouter>();
		const int32 Cooldown = Orders && Orders->Civilization.IsValid() ? Orders->Civilization->Elements.Cooldown(Id) : -1;
		Present(Seconds, Cooldown, Shot ? Shot->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->AbilityCooldown, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmPyromancerVisual::Wreck()
{
	const auto* Unit = Cast<ARealmEntity>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Unit || bReleased || Unit->IsHidden() || !GetWorld()->IsGameWorld() || GetNetMode() == NM_DedicatedServer
		|| (Player && !Unit->IsVisibleTo(Player->GetSeatId()))
		|| ARealmBridgeVisual::OnOtherLevel(*Unit, ARealmBridgeVisual::WantsLower(GetWorld())))
	{
		return;
	}
	auto* Shell = GetWorld()->SpawnActor<AActor>();
	if (!Shell)
	{
		return;
	}
	auto* Anchor = NewObject<USceneComponent>(Shell);
	Shell->SetRootComponent(Anchor);
	Anchor->RegisterComponent();
	Shell->SetActorTransform(Unit->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Team);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("PyromancerRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->Heading = Heading;
	Rig->Present(0.f, -1, 0, 1);
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmPyromancerVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Drop = FMath::Square(FMath::Clamp(Seconds / .52, 0., 1.));
	const double Sink = FMath::SmoothStep(.7, 1.45, Seconds);
	Core->SetRelativeScale3D(FVector(FMath::Max(.001, 1. - Seconds * 3.)));
	Body->SetRelativeScale3D(FVector(1. - .86 * Drop));
	Body->SetRelativeLocation({-35.,0.,83. - 67. * Drop});
	for (int32 I = 0; I < Slabs.Num(); ++I)
	{
		const double Side = I ? 1. : -1.;
		Slabs[I]->SetRelativeLocationAndRotation({0.,Side * (108. + 69. * Drop),45. + 26. * Drop},
			FRotator(0.,Side * 12. * Drop,Side * 14. * Drop));
	}
	SetRelativeLocation({0.,0.,10. * (1. - Drop) - 208. * Sink});
}
