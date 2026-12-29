#include "Art/RealmCollectorVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"

URealmCollectorVisual::URealmCollectorVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmCollectorVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmCollectorVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color);
	if (Rig)
	{
		Rig->Present(0, 0, false, 0);
	}
	return Rig != nullptr;
}

URealmCollectorVisual* URealmCollectorVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Arcane/ARC_U01_Mesh.ARC_U01_Mesh"));
	const auto* Mount = Hull ? Hull->FindSocket(TEXT("Cargo")) : nullptr;
	if (!Mount)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Arc"), TEXT("Base"), TEXT("Dial"), TEXT("Case"), TEXT("Cargo")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Arcane/Collector/ARC_U01_%s.ARC_U01_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmCollectorVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Socket = Mount->RelativeLocation;
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Assets.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Collector")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"));
	Rig->Dial = Piece(TEXT("Dial"));
	Rig->Cargo = Piece(TEXT("Cargo"));
	Rig->Cargo->SetVisibility(false);
	for (int32 I = 0; I < 6; ++I)
	{
		auto* Arc = Piece(TEXT("Arc"));
		Arc->SetMaterialByName(TEXT("lamp"), Color);
		Rig->Arcs.Add(Arc);
	}
	for (int32 I = 0; I < 3; ++I)
	{
		Rig->Leaves.Add(Piece(TEXT("Case")));
	}
	return Rig;
}

void URealmCollectorVisual::Present(int32 Health, int32 Amount, bool bFull, int32 Progress)
{
	if (bReleased || FallTime >= 0.)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Health > 0 && Health < LastHealth)
	{
		HitTime = Now;
	}
	LastHealth = Health;
	const double Phase = FMath::Clamp(Progress / 100., 0., 1.);
	Lift = Amount ? 0. : FMath::Sin(UE_DOUBLE_PI * Phase);
	Opening = Amount ? FMath::SmoothStep(.05, .75, Phase) : 0.;
	const double Capture = Amount ? 1. : FMath::SmoothStep(.15, .98, Phase);
	const double Size = (bFull || !Amount ? 1. : FMath::Clamp(Amount / 100., .35, .95))
		* Capture * (1. - .72 * Opening);
	Cargo->SetVisibility(Size > .01);
	Cargo->SetRelativeScale3D(FVector(Size));
	Cargo->SetRelativeLocation(Socket + FVector(0.,0.,(1. - Capture) * 138. + 75. * Opening));
	Animate(Now);
}

void URealmCollectorVisual::Animate(double Now)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	const double Rise = Road * (FRealmRoadGraph::SurfaceZ(Point.Y + 90.) - FRealmRoadGraph::SurfaceZ(Point.Y - 90.));
	const double Slope = -FMath::RadiansToDegrees(FMath::Atan2(Rise, 180.));
	const double HitAge = Now - HitTime;
	const double Swing = HitAge < .65 ? 17. * FMath::Exp(-5. * HitAge) * FMath::Sin(23. * HitAge) : 0.;
	const double Fall = FallTime < 0. ? 0. : FMath::SmoothStep(0., .64, Now - FallTime);
	const double Hover = (22. + 4. * FMath::Sin(Now * 3.)) * (1. - Fall);
	SetRelativeLocation({0.,0.,Hover});
	Base->SetRelativeLocationAndRotation({0.,0.,31.}, FRotator(0., 0., Slope));
	Dial->SetRelativeLocationAndRotation({0.,0.,139. + 42. * Lift - 116. * Fall},
		FRotator(0., FMath::Fmod(Now * 51., 360.), 0.));
	for (int32 I = 0; I < Arcs.Num(); ++I)
	{
		const FRotator Facing(0., 60. * I, 0.);
		const FVector Shift = Facing.Vector() * ((65. + 12. * (I % 3)) * Fall);
		const double Ground = Road * FRealmRoadGraph::SurfaceZ(Point.Y + Shift.Y) - Point.Z;
		const double Height = FMath::Lerp(133. + 50. * Lift, 23. + Ground, Fall);
		const FQuat Tilt = FRotator(0., 0., Swing + Slope * Fall).Quaternion();
		Arcs[I]->SetRelativeLocationAndRotation({Shift.X,Shift.Y,Height}, Tilt * Facing.Quaternion());
	}
	for (int32 I = 0; I < Leaves.Num(); ++I)
	{
		const FRotator Facing(0., 120. * I + 34. * Opening, 0.);
		Leaves[I]->SetRelativeLocationAndRotation(Socket + Facing.Vector() * (Opening * 31.), Facing);
	}
}

void URealmCollectorVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);
	if (!bReleased && !GetOwner()->IsHidden())
	{
		Animate(GetWorld()->GetTimeSeconds());
	}
}

void URealmCollectorVisual::Wreck()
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
	auto* Dark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/RealmPalette/MI_Realm_graphite.MI_Realm_graphite"));
	auto* Rig = Assemble(Shell, Dark);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("CollectorRemnant"));
	Shell->SetLifeSpan(1.8f);
	Rig->FallTime = GetWorld()->GetTimeSeconds();
	Rig->Base->SetVisibility(false);
	Rig->Dial->SetVisibility(false);
	for (const auto& Leaf : Rig->Leaves)
	{
		Leaf->SetVisibility(false);
	}
	Rig->Animate(Rig->FallTime);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
