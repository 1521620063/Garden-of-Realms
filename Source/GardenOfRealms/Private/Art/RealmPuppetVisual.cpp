#include "Art/RealmPuppetVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"

URealmPuppetVisual::URealmPuppetVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmPuppetVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmPuppetVisual>())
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

URealmPuppetVisual* URealmPuppetVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Taixu/TAI_U01_Mesh.TAI_U01_Mesh"));
	const auto* Mount = Hull ? Hull->FindSocket(TEXT("Cargo")) : nullptr;
	if (!Mount)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Basket"), TEXT("Arm"), TEXT("Hand"),
		TEXT("Thigh"), TEXT("Foot"), TEXT("Latch"), TEXT("Cargo")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/Puppet/TAI_U01_%s.TAI_U01_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmPuppetVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Socket = Mount->RelativeLocation;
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("Puppet")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Body = Piece(Rig, TEXT("Body"), {0.,0.,124.});
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Basket = Piece(Rig->Body, TEXT("Basket"), {-86.,0.,22.});
	Rig->Latch = Piece(Rig->Basket, TEXT("Latch"), {-66.,0.,72.});
	Rig->Cargo = Piece(Rig->Basket, TEXT("Cargo"), Rig->Socket - FVector(-86.,0.,146.));
	Rig->Cargo->SetVisibility(false);
	for (double Side : {-1., 1.})
	{
		auto* Arm = Piece(Rig->Body, TEXT("Arm"), {16.,Side * 74.,80.});
		Arm->SetMaterialByName(TEXT("lamp"), Color);
		Arm->SetRelativeScale3D({1.,-Side,1.});
		Rig->Arms.Add(Arm);
		Rig->Hands.Add(Piece(Arm, TEXT("Hand"), {29.,-4.,-86.}));
		Rig->Thighs.Add(Piece(Rig, TEXT("Thigh"), {0.,Side * 38.,123.}));
		Rig->Feet.Add(Piece(Rig, TEXT("Foot"), {9.,Side * 38.,68.}));
	}
	return Rig;
}

void URealmPuppetVisual::Present(int32 Health, int32 Amount, bool bFull, int32 Progress)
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
	Load = Amount ? 0. : Phase;
	Unload = Amount ? FMath::SmoothStep(.08, .83, Phase) : 0.;
	Weight = Amount ? (bFull ? 1. : FMath::Clamp(Amount / 100., .25, .95)) : 0.;
	const double Capture = Weight > 0. ? Weight : FMath::SmoothStep(.08, .38, Load);
	Cargo->SetVisibility(Capture > .01);
	Cargo->SetRelativeScale3D(FVector(FMath::Max(.001, Capture * (1. - .82 * Unload))));
	Animate(Now);
}

void URealmPuppetVisual::Animate(double Now)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Delta = Point - Previous;
	Previous = Point;
	const double Distance = Delta.Size2D();
	if (Distance > .1 && Distance < 300. && FallTime < 0.)
	{
		Heading = Delta.Rotation().Yaw;
		Stride = FMath::Fmod(Stride + UE_DOUBLE_TWO_PI * Distance / 255., UE_DOUBLE_TWO_PI);
		MoveTime = Now;
	}
	// All unloading lanes lie on the station's +Y side. Back the basket toward the hoist.
	if (Unload > 0.)
	{
		Heading = 90.;
	}
	SetRelativeRotation(FRotator(0.,Heading,0.));
	const double Fall = FallTime < 0. ? 0. : FMath::SmoothStep(0., .68, Now - FallTime);
	const double Walk = (1. - FMath::SmoothStep(.06, .28, Now - MoveTime)) * (1. - Fall);
	const double Wave = FMath::Sin(Stride) * Walk;
	const double Bob = 7. * FMath::Abs(Wave);
	const double Hit = 1. - FMath::SmoothStep(0., .45, Now - HitTime);
	const double Lift = FMath::SmoothStep(.19, .68, Load) * (1. - FMath::SmoothStep(.71, .99, Load));
	const double Bend = 15. * Weight + 26. * Unload + 17. * FMath::Sin(UE_DOUBLE_PI * Load);
	Body->SetRelativeLocationAndRotation({-40. * Fall,0.,124. + Bob - 87. * Fall},
		FRotator(15. * Hit - Bend - 27. * Fall,0.,3. * Wave));
	Basket->SetRelativeRotation(FRotator(96. * Unload + 32. * Fall,0.,14. * Hit));
	Latch->SetRelativeRotation(FRotator(-80. * Unload - 5. * FMath::Sin(Now * 3.),0.,0.));
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Swing = Side * Wave;
		const double Knee = FMath::Max(0., Swing);
		const double Pitch = 31. * Swing + 18. * Knee + 83. * Fall;
		Thighs[I]->SetRelativeLocationAndRotation({-38. * Fall,Side * (38. + 11. * Fall),123. + Bob - 84. * Fall},
			FRotator(Pitch,0.,0.));
		const FVector Joint = Thighs[I]->GetRelativeTransform().TransformPosition({9.,0.,-55.});
		const double Y = Point.Y + GetComponentQuat().RotateVector(Joint).Y;
		const double Floor = Road * FRealmRoadGraph::SurfaceZ(Y) - Point.Z;
		Feet[I]->SetRelativeLocationAndRotation({Joint.X,Joint.Y,68. + Floor + 29. * Knee - 31. * Fall},
			FRotator(8. * Knee + 56. * Fall,0.,0.));
		const double Idle = 4. * FMath::Sin(Now * 2. + Side);
		Arms[I]->SetRelativeRotation(FRotator(Idle - 21. * Swing + 104. * Lift + 32. * Unload - 39. * Fall,0.,0.));
		Hands[I]->SetRelativeRotation(FRotator(12. * Lift + 9. * FMath::Sin(Now * 3.) + 24. * Fall,0.,0.));
	}
	const FVector Seat = Socket - FVector(-86.,0.,146.);
	if (Load > 0.)
	{
		const FVector Palms = (Hands[0]->GetComponentTransform().TransformPosition({85.,30.,55.})
			+ Hands[1]->GetComponentTransform().TransformPosition({85.,30.,55.})) * .5;
		const double Drop = FMath::SmoothStep(.6, .91, Load);
		const FVector Start = Basket->GetComponentTransform().InverseTransformPosition(Palms);
		Cargo->SetRelativeLocation(FMath::Lerp(Start, Seat, Drop) + FVector(0.,0.,320. * Drop * (1. - Drop)));
	}
	else
	{
		Cargo->SetRelativeLocation(Seat + FVector(-62. * Unload,0.,55. * Unload));
	}
}

void URealmPuppetVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);
	if (!bReleased && !GetOwner()->IsHidden())
	{
		Animate(GetWorld()->GetTimeSeconds());
	}
}

void URealmPuppetVisual::Wreck()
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
	Shell->Tags.Add(TEXT("PuppetRemnant"));
	Shell->SetLifeSpan(1.8f);
	Rig->FallTime = GetWorld()->GetTimeSeconds();
	Rig->Heading = Heading;
	Rig->Animate(Rig->FallTime);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
