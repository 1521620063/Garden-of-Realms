#include "Art/RealmWraithScoutVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Art/RealmSanctumVisual.h"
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
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

URealmWraithScoutVisual::URealmWraithScoutVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmWraithScoutVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmWraithScoutVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color);
	if (Rig)
	{
		const auto* Registry = Unit->GetWorld()->GetSubsystem<URealmEntityRegistry>();
		for (uint32 Id : Registry->OwnedIds(Unit->GetOwnerSeat()))
		{
			const auto* Site = Registry->Find(Id);
			if (Site && Site->GetDefinitionId() == TEXT("NGT_B01"))
			{
				const auto* Sanctum = Site->FindComponentByClass<URealmSanctumVisual>();
				if (Sanctum && Sanctum->LaunchPoint().Equals(Unit->GetActorLocation(), 1.))
				{
					Rig->Heading = Sanctum->GetComponentRotation().Yaw;
				}
				break;
			}
		}
		Rig->Present(0.f, false, 0, 0);
	}
	return Rig != nullptr;
}

URealmWraithScoutVisual* URealmWraithScoutVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/EternalNight/NGT_U02_Mesh.NGT_U02_Mesh"));
	const auto* Sensor = Hull ? Hull->FindSocket(TEXT("Sensor")) : nullptr;
	const auto* Palm = Hull ? Hull->FindSocket(TEXT("Hand_R")) : nullptr;
	if (!Sensor || !Palm)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Hood"), TEXT("Lantern"), TEXT("Hand"),
		TEXT("Bolt"), TEXT("Sleeve"), TEXT("Hem")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/WraithScout/NGT_U02_%s.NGT_U02_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmWraithScoutVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("WraithScout")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	const FVector Spine(0.,0.,120.);
	Rig->Body = Piece(Rig, TEXT("Body"), Spine);
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Hood = Piece(Rig->Body, TEXT("Hood"), {4.,0.,69.});
	Rig->Grip = Palm->RelativeLocation - Spine;
	Rig->Light = Sensor->RelativeLocation - Spine;
	Rig->Lantern = Piece(Rig->Body, TEXT("Lantern"), Rig->Light);
	Rig->Hand = Piece(Rig->Body, TEXT("Hand"), Rig->Grip);
	Rig->Bolt = Piece(Rig, TEXT("Bolt"), Palm->RelativeLocation);
	Rig->Bolt->SetVisibility(false);
	for (double Side : {-1.,1.})
	{
		Rig->Sleeves.Add(Piece(Rig->Body, TEXT("Sleeve"), {0.,Side * 44.,57.}));
	}
	for (int32 I = 0; I < 6; ++I)
	{
		Rig->Panels.Add(Piece(Rig, TEXT("Hem"), FVector::ZeroVector));
	}
	return Rig;
}

void URealmWraithScoutVisual::Present(float Seconds, bool bScanning, uint32 Target, int32 Health)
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
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 311., UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - Seconds * 5.);
	}
	ShotAge += Seconds;
	if (Target && Target != LastTarget)
	{
		bHasAim = false;
		if (const auto* Victim = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Aim = Victim->GetActorLocation() + FVector(0.,0.,98.);
			Heading = (Aim - Point).Rotation().Yaw;
			bHasAim = true;
		}
		ShotAge = 0.;
	}
	LastTarget = Target;
	Flinch = Health > 0 && Health < PreviousHealth ? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	PreviousHealth = Health;
	Scan = FMath::FInterpConstantTo(Scan, bScanning ? 1. : 0., Seconds, 5.);
	Phase = FMath::Fmod(Phase + Seconds * 2.6, UE_DOUBLE_TWO_PI);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Sway = FMath::Sin(Phase);
	Body->SetRelativeLocationAndRotation({0.,0.,120. + 4. * Sway}, FRotator(-10. * Speed,0.,23. * Flinch));
	Hood->SetRelativeRotation(FRotator(15. * Scan + 9. * Speed, 26. * Sway * (1. - Speed),0.));
	Lantern->SetRelativeLocation(Light + FVector(15. * Scan, 18. * Sway * Scan, 93. * Scan + 3. * Sway));
	const double Thrust = FMath::SmoothStep(0., .11, ShotAge) * (1. - FMath::SmoothStep(.21, .48, ShotAge));
	Hand->SetRelativeLocation(Grip + FVector(27. * Thrust, -26. * Thrust, 18. * Thrust));
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Sleeve = Sleeves[I].Get();
		const FVector End = I ? Hand->GetRelativeLocation() : Lantern->GetRelativeLocation() + FVector(0.,0.,47.);
		const FVector Reach = End - Sleeve->GetRelativeLocation();
		const FVector Bind(65.,-35.,-3.);
		Sleeve->SetRelativeRotation(FQuat::FindBetweenNormals(Bind.GetSafeNormal(), Reach.GetSafeNormal()));
		Sleeve->SetRelativeScale3D(FVector(Reach.Size() / Bind.Size()));
	}
	if (ShotAge < .13)
	{
		Release = Hand->GetComponentLocation();
	}
	Bolt->SetVisibility(bHasAim && ShotAge < .47);
	if (Bolt->IsVisible())
	{
		const double Flight = FMath::Clamp((ShotAge - .13) / .34, 0., 1.);
		Bolt->SetWorldLocation(FMath::Lerp(Release, Aim, Flight));
	}
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < Panels.Num(); ++I)
	{
		const FQuat Turn(FVector::UpVector, I * UE_DOUBLE_TWO_PI / 6.);
		const FVector Root = Body->GetRelativeTransform().TransformPosition(Turn.RotateVector({32.,0.,0.}));
		FVector Tip = Turn.RotateVector({67.5,0.,0.});
		Tip.X -= Speed * 88. + 9. * FMath::Sin(Stride + I);
		const double Y = Point.Y + GetComponentQuat().RotateVector(Tip).Y;
		Tip.Z = Road * FRealmRoadGraph::SurfaceZ(Y) - Point.Z + 9. + 3. * FMath::Sin(Phase + I);
		const FVector Bind(35.5,0.,-117.);
		const FVector Span = Tip - Root;
		const FQuat Align = FQuat::FindBetweenNormals(Turn.RotateVector(Bind).GetSafeNormal(), Span.GetSafeNormal());
		Panels[I]->SetRelativeLocationAndRotation(Root, Align * Turn);
		Panels[I]->SetRelativeScale3D(FVector(Span.Size() / Bind.Size()));
	}
}

void URealmWraithScoutVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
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
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto* Hit = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Shot)
		{
			return Shot.Source == Id && Fog->CanObserve(Player->GetSeatId(), Shot.Target);
		}) : nullptr;
		Present(Seconds, Civ && Civ->Abilities.DetectionRadius(Id) > 0, Hit ? Hit->Target : 0, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->bIlluminating, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->Health);
	}
}

void URealmWraithScoutVisual::Wreck()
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
	Shell->Tags.Add(TEXT("WraithScoutRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->Present(0.f, false, 0, 1);
	Rig->SetRelativeRotation(GetRelativeRotation());
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmWraithScoutVisual::Collapse(double Seconds)
{
	Fall = Seconds;
	const double Burst = FMath::SmoothStep(0., .46, Seconds);
	const double Fade = FMath::SmoothStep(.24, 1.16, Seconds);
	Bolt->SetVisibility(false);
	Body->SetRelativeScale3D(FVector(1. - Fade));
	Body->SetRelativeLocation({0.,0.,120. - 95. * Fade});
	for (int32 I = 0; I < Panels.Num(); ++I)
	{
		const FQuat Turn(FVector::UpVector, I * UE_DOUBLE_TWO_PI / 6. + .71 * Burst);
		Panels[I]->SetRelativeLocationAndRotation(Turn.RotateVector({32. + 92. * Burst,0.,120. - 84. * Fade}), Turn);
		Panels[I]->SetRelativeScale3D(FVector(1. - Fade));
	}
}
