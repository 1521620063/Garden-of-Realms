#include "Art/RealmFamiliarVisual.h"
#include "Art/RealmSanctumVisual.h"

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
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

URealmFamiliarVisual::URealmFamiliarVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmFamiliarVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmFamiliarVisual>())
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
			if (Site && Site->GetDefinitionId() == TEXT("ARC_B01"))
			{
				const auto* Sanctum = Site->FindComponentByClass<URealmSanctumVisual>();
				if (Sanctum && Sanctum->LaunchPoint().Equals(Unit->GetActorLocation(), 1.))
				{
					Rig->Heading = Sanctum->GetComponentRotation().Yaw;
				}
				break;
			}
		}
		Rig->Present(0.f, false, false, 0);
	}
	return Rig != nullptr;
}

URealmFamiliarVisual* URealmFamiliarVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Arcane/ARC_U02_Mesh.ARC_U02_Mesh"));
	const auto* Sensor = Hull ? Hull->FindSocket(TEXT("Sensor")) : nullptr;
	const auto* Muzzle = Hull ? Hull->FindSocket(TEXT("Muzzle")) : nullptr;
	if (!Sensor || !Muzzle)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Ear"), TEXT("Paw"), TEXT("Tail"), TEXT("Eye"), TEXT("Spark")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Arcane/Familiar/ARC_U02_%s.ARC_U02_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Rig = NewObject<URealmFamiliarVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Familiar")) + Name)));
		Mesh->SetRelativeLocation(Offset);
		Mesh->RegisterComponent();
		return Mesh;
	};
	const FVector Pivot(0.,0.,81.);
	Rig->Body = Piece(Rig, TEXT("Body"), Pivot);
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Eye = Piece(Rig->Body, TEXT("Eye"), Sensor->RelativeLocation - Pivot);
	Rig->Spark = Piece(Rig->Eye, TEXT("Spark"), Muzzle->RelativeLocation - Sensor->RelativeLocation);
	Rig->Spark->SetVisibility(false);
	Rig->Tail = Piece(Rig->Body, TEXT("Tail"), {-76.,0.,9.});
	for (double Side : {-1., 1.})
	{
		auto* Ear = Piece(Rig->Body, TEXT("Ear"), {64., Side * 32., 62.});
		Ear->SetRelativeScale3D({1.,-Side,1.});
		Rig->Ears.Add(Ear);
		for (double X : {50., -54.})
		{
			auto* Paw = Piece(Rig, TEXT("Paw"), {X,Side * 32.,74.});
			Paw->SetRelativeScale3D({1.,-Side,1.});
			Rig->Paws.Add(Paw);
		}
	}
	return Rig;
}

void URealmFamiliarVisual::Present(float Seconds, bool bIlluminating, bool bShot, int32 Health)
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
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 285., UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - Seconds * 5.);
	}
	Flinch = Health > 0 && Health < PreviousHealth ? 1. : FMath::Max(0., Flinch - Seconds * 3.);
	PreviousHealth = Health;
	Spread = FMath::FInterpConstantTo(Spread, bIlluminating ? 1. : 0., Seconds, 5.);
	Phase = FMath::Fmod(Phase + Seconds * 2.6, UE_DOUBLE_TWO_PI);
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	auto Ground = [&](const FVector& Offset)
	{
		return Road * FRealmRoadGraph::SurfaceZ(Point.Y + GetComponentQuat().RotateVector(Offset).Y) - Point.Z;
	};
	const double Front = Ground({50.,0.,0.});
	const double Back = Ground({-54.,0.,0.});
	const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Front - Back, 104.));
	const double Hop = Speed * FMath::Max(0., FMath::Sin(Stride));
	Body->SetRelativeLocationAndRotation({0.,0.,81. + (Front + Back) * .5 + Hop * 24. + 2. * FMath::Sin(Phase) - Flinch * 12.},
		FRotator(Pitch + 7. * Speed * FMath::Cos(Stride) - Flinch * 12., 0., 0.));
	Tail->SetRelativeRotation(FRotator(16. * Hop, 14. * FMath::Sin(Phase) + Speed * 16. * FMath::Sin(Stride), 0.));
	for (int32 I = 0; I < Paws.Num(); ++I)
	{
		const double Cycle = Stride + (I % 2 ? 1.35 : 0.) + (I >= 2 ? .32 : 0.);
		const double Forward = 26. * Speed * FMath::Cos(Cycle);
		const double Up = Speed * FMath::Max(0., FMath::Sin(Cycle)) * 33.;
		FVector Foot((I % 2 ? -54. : 50.) + Forward, I >= 2 ? 32. : -32., 74.);
		Foot.Z += Ground(Foot) + Up;
		Paws[I]->SetRelativeLocationAndRotation(Foot, FRotator(Forward * .5, 0., 0.));
	}
	const double Fan = 4. * FMath::Sin(Phase * 2.) + 49. * Spread;
	for (int32 I = 0; I < 2; ++I)
	{
		Ears[I]->SetRelativeRotation(FRotator(Flinch * 55., 0., (I ? 1. : -1.) * Fan));
	}
	Eye->SetRelativeRotation(FRotator(bShot ? -13. : -26. * Spread, bShot ? 0. : 29. * FMath::Sin(Phase), 0.));
	Spark->SetVisibility(bShot || Spread > .1);
	Spark->SetRelativeScale3D(FVector(bShot ? 1.6 : .9 * Spread));
	Spark->SetRelativeRotation(FRotator(0.,0.,Phase * 120.));
}

void URealmFamiliarVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(Seconds, TickType, Tick);
	if (Fall >= 0.)
	{
		Curl(Fall + Seconds);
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
		const bool bShot = Combat && Combat->RecentShots().ContainsByPredicate([&](const FRealmShot& Shot)
		{
			return Shot.Source == Id && Fog->CanObserve(Player->GetSeatId(), Shot.Target);
		});
		Present(Seconds, Civ && Civ->Abilities.DetectionRadius(Id) > 0, bShot, Unit->GetHealth());
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->bIlluminating, !Row->ShotTargets.IsEmpty(), Row->Health);
	}
}

void URealmFamiliarVisual::Wreck()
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
	Shell->Tags.Add(TEXT("FamiliarRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	for (int32 I = 0; I < 9; ++I)
	{
		auto* Star = NewObject<UStaticMeshComponent>(Shell);
		Star->SetupAttachment(Rig);
		Star->SetStaticMesh(Spark->GetStaticMesh());
		Star->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Star->SetCanEverAffectNavigation(false);
		Star->ComponentTags.Add(TEXT("FamiliarStar"));
		Star->RegisterComponent();
		Rig->Stars.Add(Star);
	}
	Rig->Curl(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmFamiliarVisual::Curl(double Seconds)
{
	Fall = Seconds;
	const double Fold = FMath::SmoothStep(0., .45, Seconds);
	const double Dust = FMath::SmoothStep(.32, 1.32, Seconds);
	Body->SetRelativeLocationAndRotation({0.,0.,81. - 32. * Fold}, FRotator(-20. * Fold,0.,46. * Fold));
	Tail->SetRelativeRotation(FRotator(22. * Fold, 116. * Fold, 0.));
	Body->SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.38, .76, Seconds)));
	for (const auto& Ear : Ears)
	{
		Ear->SetRelativeRotation(FRotator(71. * Fold, 0., 0.));
	}
	for (const auto& Paw : Paws)
	{
		Paw->SetRelativeScale3D(FVector(1. - Fold));
	}
	for (int32 I = 0; I < Stars.Num(); ++I)
	{
		const double Angle = I * UE_DOUBLE_TWO_PI / Stars.Num() + Dust;
		const double Radius = Dust * (93. + 28. * (I % 3));
		Stars[I]->SetRelativeLocationAndRotation({Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle),
			61. + Dust * (86. + 29. * (I % 4))}, FRotator(57., 23. * I, 270. * Dust));
		Stars[I]->SetRelativeScale3D(FVector(.48 * FMath::Sin(Dust * UE_DOUBLE_PI)));
	}
}
