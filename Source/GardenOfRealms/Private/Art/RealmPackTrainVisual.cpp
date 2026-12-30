#include "Art/RealmPackTrainVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"

URealmPackTrainVisual::URealmPackTrainVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmPackTrainVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmPackTrainVisual>())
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

URealmPackTrainVisual* URealmPackTrainVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_U01_Mesh.EMR_U01_Mesh"));
	const auto* Left = Hull ? Hull->FindSocket(TEXT("Cargo_L")) : nullptr;
	const auto* Right = Hull ? Hull->FindSocket(TEXT("Cargo_R")) : nullptr;
	if (!Left || !Right)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Body"), TEXT("Head"), TEXT("Ear"), TEXT("Tail"), TEXT("Thigh"), TEXT("Hoof"),
		TEXT("Bag"), TEXT("Buckle"), TEXT("Cargo")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/PackTrain/EMR_U01_%s.EMR_U01_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmPackTrainVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("PackTrain")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	const FVector Spine(0.,0.,136.);
	Rig->Body = Piece(Rig, TEXT("Body"), Spine);
	Rig->Body->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Head = Piece(Rig->Body, TEXT("Head"), {98.,0.,30.});
	Rig->Tail = Piece(Rig->Body, TEXT("Tail"), {-108.,0.,22.});
	for (double Side : {-1., 1.})
	{
		auto* Ear = Piece(Rig->Head, TEXT("Ear"), {34.,Side * 23.,58.});
		Ear->SetRelativeScale3D({1.,Side,1.});
		Rig->Ears.Add(Ear);
		const FVector Mount = (Side < 0. ? Left : Right)->RelativeLocation;
		auto* Bag = Piece(Rig->Body, TEXT("Bag"), Mount - Spine);
		Bag->SetRelativeScale3D({1.,Side,1.});
		Rig->Bags.Add(Bag);
		Rig->Buckles.Add(Piece(Bag, TEXT("Buckle"), {0.,40.,-21.}));
		auto* Load = Piece(Bag, TEXT("Cargo"), FVector::ZeroVector);
		Load->SetVisibility(false);
		Rig->Cargo.Add(Load);
	}
	for (double X : {78., -78.})
	{
		for (double Y : {-36., 36.})
		{
			Rig->Thighs.Add(Piece(Rig, TEXT("Thigh"), {X,Y,126.}));
			Rig->Hooves.Add(Piece(Rig, TEXT("Hoof"), {X,Y,64.}));
		}
	}
	return Rig;
}

void URealmPackTrainVisual::Present(int32 Health, int32 Amount, bool bFull, int32 Progress)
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
	Unload = Amount > 0 ? Phase : 0.;
	Animate(Now);
}

void URealmPackTrainVisual::Animate(double Now)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Delta = Point - Previous;
	Previous = Point;
	const double Distance = Delta.Size2D();
	if (Distance > .1 && Distance < 300. && FallTime < 0.)
	{
		Heading = Delta.Rotation().Yaw;
		// Distance includes woodland speed bonuses and any slow effects.
		Stride = FMath::Fmod(Stride + UE_DOUBLE_TWO_PI * Distance / 265., UE_DOUBLE_TWO_PI);
		MoveTime = Now;
	}
	SetRelativeRotation(FRotator(0.,Heading,0.));
	const double Fall = FallTime < 0. ? 0. : FMath::SmoothStep(0., .68, Now - FallTime);
	const double Walk = (1. - FMath::SmoothStep(.06, .28, Now - MoveTime)) * (1. - Fall);
	const double Hit = 1. - FMath::SmoothStep(0., .45, Now - HitTime);
	const double Wave = FMath::Sin(Stride) * Walk;
	const double Bob = 5. * FMath::Abs(Wave) - 7. * Weight - 76. * Fall;
	const double Tip = FMath::SmoothStep(.1, .76, Unload);
	Body->SetRelativeLocationAndRotation({0.,0.,136. + Bob}, FRotator(-3. * Weight - 6. * Fall,0.,3. * Wave));
	Head->SetRelativeRotation(FRotator(17. * Hit - 20. * Tip - 26. * Fall + 4. * Wave,0.,0.));
	Tail->SetRelativeRotation(FRotator(0.,17. * FMath::Sin(4. * Now) + 25. * Wave,0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Flick = FMath::Pow(FMath::Max(0., FMath::Sin(Now * 5. + Side)), 4.);
		Ears[I]->SetRelativeRotation(FRotator(0.,Side * (24. * Flick - 33. * Fall),0.));
		const double Swing = 1.6 * FMath::Sin(Now * 2.) + 9. * Side * Wave;
		Bags[I]->SetRelativeRotation(FRotator(Swing,0.,Side * (68. * Tip + 19. * Hit + 44. * Fall)));
		Buckles[I]->SetRelativeRotation(FRotator(0.,0.,81. * FMath::SmoothStep(0., .38, Unload)));
		const double Fraction = FMath::Clamp(2. * Fill - I, 0., 1.);
		const double Released = FMath::SmoothStep(.23 + I * .17, .72 + I * .17, Unload);
		const double Size = Fraction * (1. - Released);
		Cargo[I]->SetVisibility(Size > 0.);
		Cargo[I]->SetRelativeScale3D(FVector(FMath::Max(.12, FMath::Sqrt(Size))));
		Cargo[I]->SetRelativeLocation({0.,62. * Released,38. * Released});
	}

	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	for (int32 I = 0; I < 4; ++I)
	{
		const double End = I < 2 ? 1. : -1.;
		const double Y = I % 2 ? 36. : -36.;
		const double Phase = Stride + (I % 2 ? UE_DOUBLE_PI : 0.) + (I >= 2 ? UE_DOUBLE_PI * .5 : 0.);
		const double Swing = FMath::Sin(Phase) * Walk;
		const double Lift = 24. * FMath::Max(0., FMath::Cos(Phase)) * Walk;
		const FVector Hip(End * 78.,Y,126. + Bob);
		const double Toe = Hip.X + 39. * Swing - End * 5. * Fall;
		const double WorldY = Point.Y + GetComponentQuat().RotateVector({Toe,Y,0.}).Y;
		const double Floor = Road * FRealmRoadGraph::SurfaceZ(WorldY) - Point.Z;
		const FVector Ankle(Toe,Y,Floor + Lift);
		const FVector Axis = Ankle - Hip;
		const double Bend = FMath::Sqrt(FMath::Max(0., FMath::Square(63.) - .25 * Axis.SizeSquared()));
		const FVector Knee = (Hip + Ankle) * .5 + FVector(-Axis.Z,0.,Axis.X).GetSafeNormal() * End * Bend;
		auto Leg = [](UStaticMeshComponent* Mesh, FVector Start, FVector TipPoint, double Length)
		{
			const FVector Segment = TipPoint - Start;
			Mesh->SetRelativeLocationAndRotation(Start, FRotator(FMath::RadiansToDegrees(
				FMath::Atan2(Segment.X, -Segment.Z)),0.,0.));
			Mesh->SetRelativeScale3D({1.,1.,Segment.Size() / Length});
		};
		Leg(Thighs[I], Hip, Knee, 62.);
		Leg(Hooves[I], Knee, Ankle, 64.);
	}
}

void URealmPackTrainVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);
	if (!bReleased && !GetOwner()->IsHidden())
	{
		Animate(GetWorld()->GetTimeSeconds());
	}
}

void URealmPackTrainVisual::Wreck()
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
	Shell->Tags.Add(TEXT("PackTrainRemnant"));
	Shell->SetLifeSpan(1.8f);
	Rig->FallTime = GetWorld()->GetTimeSeconds();
	Rig->Heading = Heading;
	Rig->Animate(Rig->FallTime);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
