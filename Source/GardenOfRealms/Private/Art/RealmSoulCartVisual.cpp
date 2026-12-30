#include "Art/RealmSoulCartVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"

URealmSoulCartVisual::URealmSoulCartVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSoulCartVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmSoulCartVisual>())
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

URealmSoulCartVisual* URealmSoulCartVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/EternalNight/NGT_U01_Mesh.NGT_U01_Mesh"));
	const auto* Mount = Hull ? Hull->FindSocket(TEXT("Cargo")) : nullptr;
	if (!Mount)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Wheel"), TEXT("Chest"), TEXT("Wick"),
		TEXT("Lid"), TEXT("Lock"), TEXT("Cargo")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/SoulCart/NGT_U01_%s.NGT_U01_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmSoulCartVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	Rig->Previous = Owner->GetActorLocation();
	auto Piece = [&](USceneComponent* Parent, const TCHAR* Name, FVector Pivot)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetRelativeLocation(Pivot);
		Part->SetStaticMesh(Assets.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("SoulCart")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	const FVector Axle(0.,0.,88.);
	const FVector Hinge(-20.,0.,95.);
	Rig->Body = Piece(Rig, TEXT("Body"), Axle);
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Wick = Piece(Rig->Body, TEXT("Wick"), {145.,0.,48.});
	Rig->Chest = Piece(Rig->Body, TEXT("Chest"), Hinge - Axle);
	Rig->Lid = Piece(Rig->Chest, TEXT("Lid"), {-72.,0.,71.});
	Rig->Lid->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Lock = Piece(Rig->Chest, TEXT("Lock"), {73.,0.,59.});
	Rig->CargoMount = Mount->RelativeLocation - Hinge;
	Rig->Cargo = Piece(Rig->Chest, TEXT("Cargo"), Rig->CargoMount);
	Rig->Cargo->SetVisibility(false);
	for (double Side : {-1., 1.})
	{
		auto* Wheel = Piece(Rig, TEXT("Wheel"), {0.,Side * 184.,81.});
		Wheel->SetRelativeScale3D({1.,-Side,1.});
		Rig->Wheels.Add(Wheel);
	}
	return Rig;
}

void URealmSoulCartVisual::Present(int32 Health, int32 Amount, bool bFull, int32 Progress)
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
	Weight = Amount > 0 ? (bFull ? 1. : FMath::Clamp(Amount / 100., 0., 1.)) : 0.;
	Fill = Amount > 0 ? Weight : Phase;
	bLocked = Amount > 0 && bFull;
	Unload = Amount > 0 ? Phase : 0.;
	Animate(Now);
}

void URealmSoulCartVisual::Animate(double Now)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Delta = Point - Previous;
	Previous = Point;
	const double Distance = Delta.Size2D();
	if (Distance > .1 && Distance < 300. && FallTime < 0.)
	{
		Heading = Delta.Rotation().Yaw;
		Stride = FMath::Fmod(Stride + Distance / 81., UE_DOUBLE_TWO_PI);
	}
	SetRelativeRotation(FRotator(0.,Heading,0.));
	const double Fall = FallTime < 0. ? 0. : FMath::SmoothStep(0., .68, Now - FallTime);
	const double Hit = 1. - FMath::SmoothStep(0., .45, Now - HitTime);
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	auto Ground = [&](double X, double Y)
	{
		const double WorldY = Point.Y + GetComponentQuat().RotateVector({X,Y,0.}).Y;
		return Road * FRealmRoadGraph::SurfaceZ(WorldY) - Point.Z;
	};
	const double Left = Ground(0., -184.);
	const double Right = Ground(0., 184.);
	const double Slope = FMath::RadiansToDegrees(FMath::Atan2(Ground(80.,0.) - Ground(-80.,0.), 160.));
	const double Bank = FMath::RadiansToDegrees(FMath::Atan2(Left - Right, 368.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Wheels[I]->SetRelativeLocationAndRotation({0.,Side * (184. + 31. * Hit + 59. * Fall),
			81. + (I ? Right : Left) - 51. * Fall},
			FRotator(-FMath::RadiansToDegrees(Stride),0.,Side * (10. * Hit + 72. * Fall)));
	}
	Body->SetRelativeLocationAndRotation({0.,0.,88. + (Left + Right) * .5 - 13. * Weight - 59. * Fall},
		FRotator(Slope,0.,Bank + 7. * Hit));
	Wick->SetRelativeRotation(FRotator(9. * FMath::Sin(Now * 4.),0.,7. * FMath::Cos(Now * 5.)));
	Wick->SetVisibility(Fall < .49);
	const double Loading = Weight == 0. ? FMath::SmoothStep(0., .21, Fill) * (1. - FMath::SmoothStep(.8, 1., Fill)) : 0.;
	const double Open = FMath::SmoothStep(0., .28, Unload) * (1. - FMath::SmoothStep(.81, 1., Unload));
	const double Dump = FMath::SmoothStep(.18, .62, Unload) * (1. - FMath::SmoothStep(.73, 1., Unload));
	const double Release = FMath::SmoothStep(.42, .79, Unload);
	Chest->SetRelativeLocationAndRotation({-20. - 48. * Fall,0.,7. - 29. * Fall + 43. * Dump},
		FRotator(-49. * Dump,0.,0.));
	Lid->SetRelativeRotation(FRotator(84. * FMath::Max(Loading, Open),0.,0.));
	Lock->SetRelativeRotation(FRotator(bLocked && Unload == 0. ? 0. : -76.,0.,0.));
	const double Size = Fill * (1. - Release);
	Cargo->SetVisibility(Size > 0.);
	Cargo->SetRelativeScale3D(FVector(FMath::Max(.12, FMath::Sqrt(Size))));
	Cargo->SetRelativeLocation(CargoMount + FVector(110. * Release,0.,57. * Release));
}

void URealmSoulCartVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);
	if (!bReleased && !GetOwner()->IsHidden())
	{
		Animate(GetWorld()->GetTimeSeconds());
	}
}

void URealmSoulCartVisual::Wreck()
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
	Shell->Tags.Add(TEXT("SoulCartRemnant"));
	Shell->SetLifeSpan(1.8f);
	Rig->FallTime = GetWorld()->GetTimeSeconds();
	Rig->Heading = Heading;
	Rig->Animate(Rig->FallTime);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
