#include "Art/RealmNamePriestVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

namespace NamePriest
{
	enum EPart
	{
		Body, Head, ArmL, ArmR, BracerL, BracerR, ThighL, ThighR, BootL, BootR, Mantle,
		Staff, Wick, Book, Cover, Page, Ink, Count
	};
	const TCHAR* const Names[] = {
		TEXT("Body"), TEXT("Head"), TEXT("ArmL"), TEXT("ArmR"), TEXT("BracerL"), TEXT("BracerR"),
		TEXT("ThighL"), TEXT("ThighR"), TEXT("BootL"), TEXT("BootR"), TEXT("Mantle"), TEXT("Staff"),
		TEXT("Wick"), TEXT("Book"), TEXT("Cover"), TEXT("Page"), TEXT("Ink")
	};
	static_assert(UE_ARRAY_COUNT(Names) == Count);
}

URealmNamePriestVisual::URealmNamePriestVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmNamePriestVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmNamePriestVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Color);
	if (Rig)
	{
		Rig->PreviousHealth = CastChecked<ARealmUnit>(Unit)->GetHealth();
		Rig->Pose();
	}
	return Rig != nullptr;
}

URealmNamePriestVisual* URealmNamePriestVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	using namespace NamePriest;
	UStaticMesh* Meshes[Count] = {};
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Key = FString(TEXT("NGT_U09_")) + Names[I];
		const FString Path = TEXT("/Game/Civilizations/EternalNight/NamePriest/") + Key + TEXT(".") + Key;
		Meshes[I] = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Meshes[I] || !Meshes[Body]->FindSocket(Names[I]))
		{
			return nullptr;
		}
	}
	const auto* Palm = Meshes[BracerL]->FindSocket(TEXT("Hand_L"));
	const auto* Grip = Meshes[BracerR]->FindSocket(TEXT("Hand_R"));
	if (!Palm || !Grip || !Meshes[Staff]->FindSocket(TEXT("Lantern")) || !Meshes[Book]->FindSocket(TEXT("Hand_L")))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmNamePriestVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	Rig->Previous = Owner->GetActorLocation();
	Rig->Hands[0] = Palm->RelativeLocation;
	Rig->Hands[1] = Grip->RelativeLocation;
	Rig->Pieces.Reserve(Count);
	Rig->Bind.Reserve(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes[I]);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("NamePriest")) + Names[I])));
		Part->RegisterComponent();
		Rig->Pieces.Add(Part);
		Rig->Bind.Add(Meshes[Body]->FindSocket(Names[I])->RelativeLocation);
	}
	Rig->Pieces[Wick]->ComponentTags.Add(TEXT("NamePriestCargo"));
	Rig->Pieces[Body]->SetMaterialByName(TEXT("lamp"), Color);
	return Rig;
}

void URealmNamePriestVisual::StepLegs(double Swing)
{
	using namespace NamePriest;
	const FVector Point = GetOwner()->GetActorLocation();
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	const auto& Torso = Pieces[Body]->GetRelativeTransform();
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Bend = Speed * (13. + 31. * FMath::Max(0., Side * FMath::Cos(Stride)));
		const FRotator Upper(32. * Side * Swing + 8. * Speed, 0., 0.);
		const FRotator Lower(Upper.Pitch - Bend, 0., 0.);
		const FVector Knee = Upper.RotateVector(Bind[BootL + I] - Bind[ThighL + I]);
		const auto Box = Pieces[BootL + I]->GetStaticMesh()->GetBoundingBox();
		const FVector Sole = Knee + Lower.RotateVector({Lower.Pitch < 0. ? Box.Max.X : Box.Min.X, 0., Box.Min.Z});
		FVector Hip = Torso.TransformPosition(Bind[ThighL + I]);
		const double Y = Point.Y + GetComponentQuat().RotateVector(Hip + Sole).Y;
		Hip.Z = FMath::Max(Hip.Z, Road * FRealmRoadGraph::SurfaceZ(Y) - Point.Z - Sole.Z);
		Pieces[ThighL + I]->SetRelativeLocationAndRotation(Hip, Upper);
		Pieces[BootL + I]->SetRelativeLocationAndRotation(Hip + Knee, Lower);
	}
}

void URealmNamePriestVisual::Pose()
{
	using namespace NamePriest;
	const double Swing = FMath::Sin(Stride) * Speed;
	const double Breath = FMath::Sin(Clock * 2.6);
	const double Reach = FMath::SmoothStep(0., .1, ReachAge) * (1. - FMath::SmoothStep(.39, .64, ReachAge));
	const double Fold = FMath::SmoothStep(0., 1., Closed);
	const double Pass = FMath::SmoothStep(0., .14, EntryAge) * (1. - FMath::SmoothStep(.16, .5, EntryAge));
	const double Read = (1. - Speed) * (1. - Fold);
	const double Line = FMath::Fmod(Clock, 3.);
	const double Leaf = FMath::SmoothStep(2.2, 2.85, Line);
	const double Turn = Fold + (1. - Fold) * Leaf * Read;
	const double Hips = 108. + 1.3 * Breath - 4. * FMath::Abs(Swing);
	Pieces[Body]->SetRelativeLocationAndRotation({-7. * Hit, 0., Hips},
		FRotator(-4. * Speed - 8. * Reach + 11. * Hit, 2. * Swing, -12. * Hit));
	const auto& Torso = Pieces[Body]->GetRelativeTransform();
	Pieces[Head]->SetRelativeLocationAndRotation(Torso.TransformPosition(Bind[Head]),
		Torso.GetRotation() * FRotator((-13. - 3. * FMath::Min(Line, 2.)) * Read,
			(-29. + 6. * FMath::Sin(Clock * 11.)) * Read + 13. * Reach, 0.).Quaternion());
	Pieces[Mantle]->SetRelativeLocationAndRotation(Torso.TransformPosition(Bind[Mantle]),
		FRotator(-11. * Speed + 3. * Breath, 5. * Swing, 6. * Hit));
	StepLegs(Swing);

	// Rotate the arm and forearm in sequence. Each prop follows its hand socket.
	auto Hand = [&](int32 I, double Lift, double Curl)
	{
		const FVector Shoulder = Torso.TransformPosition(Bind[ArmL + I]);
		const FQuat Upper = Torso.GetRotation() * FRotator(Lift, 0., 0.).Quaternion();
		const FVector Elbow = Shoulder + Upper.RotateVector(Bind[BracerL + I] - Bind[ArmL + I]);
		const FQuat Lower = Torso.GetRotation() * FRotator(Curl, 0., 0.).Quaternion();
		Pieces[ArmL + I]->SetRelativeLocationAndRotation(Shoulder, Upper);
		Pieces[BracerL + I]->SetRelativeLocationAndRotation(Elbow, Lower);
		return Elbow + Lower.RotateVector(Hands[I]);
	};
	const FVector Right = Hand(1, 27. * Reach + 14. * Pass - 8. * Swing, -7. * Reach + 7. * Speed + 5. * Swing + 3. * Breath);
	const FRotator Tilt(-52. * Reach - 20. * Pass + 7. * Swing + 3. * Breath, 0., -4. * Hit);
	Pieces[Staff]->SetRelativeLocationAndRotation(Right, Tilt);
	Pieces[Wick]->SetRelativeLocationAndRotation(Right + Tilt.RotateVector(Bind[Wick] - Bind[Staff]), Tilt);
	Pieces[Wick]->SetVisibility(bCarrying);

	const FVector Left = Hand(0, -10. * Fold + 3. * Swing, 14. * Fold + 6. * Speed + 5. * Hit);
	const FQuat Angle = FRotator(9. + 3. * Breath + 17. * Fold, -6. * Fold, 6. * Hit).Quaternion();
	const FVector Spine = Left + Angle.RotateVector(Bind[Book] - Bind[BracerL] - Hands[0]);
	Pieces[Book]->SetRelativeLocationAndRotation(Spine, Angle);
	Pieces[Cover]->SetRelativeLocationAndRotation(Spine, Angle * FRotator(0., 0., -179. * Fold).Quaternion());
	Pieces[Page]->SetRelativeLocationAndRotation(Spine, Angle * FRotator(0., 0., -179. * Turn).Quaternion());
	Pieces[Ink]->SetRelativeLocationAndRotation(Spine, Angle);
	Pieces[Ink]->SetVisibility(!bCarrying && EntryAge >= .32 && EntryAge < 1.55);
}

void URealmNamePriestVisual::Present(float Seconds, int32 Health, uint16 CastHeading, bool bHasLamp)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = bObserved ? Point - Previous : FVector::ZeroVector;
	Previous = Point;
	Clock += Seconds;
	ReachAge += Seconds;
	EntryAge += Seconds;
	if (CastHeading && CastHeading != LastCast)
	{
		Heading = (CastHeading - 1) * .01;
		ReachAge = 0.;
	}
	LastCast = CastHeading;
	if (!bObserved)
	{
		Closed = bHasLamp && !CastHeading ? 1. : 0.;
		EntryAge = 2.;
		ReachAge = CastHeading ? ReachAge : 1.;
		Speed = 0.;
	}
	else if (bCarrying && !bHasLamp)
	{
		EntryAge = 0.;
		Clock = 0.;
	}
	bCarrying = bHasLamp;
	Closed = FMath::Clamp(Closed + (bCarrying ? 1. : -1.) * Seconds / .32, 0., 1.);
	const double Distance = Travel.Size2D();
	StillTime = Distance > .1 ? 0. : StillTime + Seconds;
	if (Distance > .1 && Distance < 260.)
	{
		if (ReachAge > .5)
		{
			Heading = Travel.Rotation().Yaw;
		}
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / 204., UE_DOUBLE_TWO_PI);
		Speed = 1.;
	}
	else if (StillTime > .065 || Distance >= 260.)
	{
		Speed = FMath::Max(0., Speed - Seconds * 5.);
	}
	Hit = bObserved && Health < PreviousHealth ? 1. : FMath::Max(0., Hit - Seconds * 3.);
	PreviousHealth = Health;
	bObserved = true;
	SetWorldRotation(FRotator(0., Heading, 0.));
	Pose();
}

void URealmNamePriestVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Collapse(Fall + Seconds);
		return;
	}
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (bReleased || !Player || GetOwner()->IsHidden())
	{
		bObserved = false;
		return;
	}
	const auto* Unit = CastChecked<ARealmUnit>(GetOwner());
	const uint32 Id = Unit->GetEntityId();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		if (Civ)
		{
			const uint16 Bearing = Civ->Combat.IsValid() ? Civ->Combat->VisibleCastHeading(Id, Player->GetSeatId()) : 0;
			Present(Seconds, Unit->GetHealth(), Bearing, Civ->Souls.Carrying(Id));
		}
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item)
	{
		return Item.Id == Id && !Item.bRemembered;
	});
	if (Row)
	{
		Present(Seconds, Row->Health, Row->CastHeading, Row->bCarryingSoul);
	}
	else
	{
		bObserved = false;
	}
}

void URealmNamePriestVisual::Wreck()
{
	using namespace NamePriest;
	const auto* Unit = Cast<ARealmEntity>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Unit || bReleased || Unit->IsHidden() || !Player || !Unit->IsVisibleTo(Player->GetSeatId())
		|| ARealmBridgeVisual::OnOtherLevel(*Unit, ARealmBridgeVisual::WantsLower(GetWorld())))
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
	Shell->SetActorTransform(Unit->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Pieces[Body]->GetMaterial(Pieces[Body]->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Shell->Tags.Add(TEXT("NamePriestRemnant"));
	Shell->SetLifeSpan(1.5f);
	Rig->SetRelativeRotation(GetRelativeRotation());
	for (const auto& Part : Pieces)
	{
		Rig->LastPose.Add(Part->GetRelativeTransform());
	}
	Rig->Collapse(0.);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmNamePriestVisual::Collapse(double Seconds)
{
	using namespace NamePriest;
	Fall = Seconds;
	Pieces[Wick]->SetVisibility(false);
	Pieces[Ink]->SetVisibility(false);
	auto Drop = [&](int32 Index, FVector End, FRotator Angle, double Delay)
	{
		const double T = FMath::Clamp((Fall - Delay) / .57, 0., 1.);
		const double Slide = FMath::SmoothStep(0., 1., T);
		const auto& Start = LastPose[Index];
		const FQuat Spin = FQuat::Slerp(Start.GetRotation(), Angle.Quaternion(), Slide);
		FVector Place = FMath::Lerp(Start.GetLocation(), End, Slide);
		Place.Z = FMath::Max(1. - Pieces[Index]->GetStaticMesh()->GetBoundingBox().TransformBy(FTransform(Spin)).Min.Z,
			FMath::Lerp(Start.GetLocation().Z, End.Z, T * T));
		Pieces[Index]->SetRelativeLocationAndRotation(Place, Spin);
	};
	Drop(Body, {14., 0., 0.}, FRotator(-81., 0., 9.), 0.);
	Drop(Head, {98., -8., 0.}, FRotator(-65., -8., 35.), .045);
	Drop(Mantle, {42., 0., 0.}, FRotator(-77., 0., 4.), .085);
	Drop(Staff, {54., 108., 0.}, FRotator(-89., 11., 0.), .04);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Drop(ArmL + I, {55., Side * 45., 0.}, FRotator(-54., 12. * Side, 18. * Side), .025);
		Drop(BracerL + I, {43., Side * 69., 0.}, FRotator(-15., 34. * Side, 0.), .055);
		Drop(ThighL + I, {-7., Side * 18., 0.}, FRotator(-77., Side * 11., 0.), .02);
		Drop(BootL + I, {-63., Side * 34., 0.}, FRotator(-68., Side * 16., 0.), .03);
	}
	// The book opens as it lands. The loose page turns once more before settling.
	Drop(Book, {104., -102., 0.}, FRotator(0., -14., 0.), .08);
	const auto& Spine = Pieces[Book]->GetRelativeTransform();
	const double Unfold = FMath::SmoothStep(.08, .6, Fall);
	const FQuat Start = LastPose[Book].GetRotation().Inverse();
	const FQuat CoverAngle = FQuat::Slerp(Start * LastPose[Cover].GetRotation(), FQuat::Identity, Unfold);
	const FQuat PageAngle = FQuat::Slerp(Start * LastPose[Page].GetRotation(), FQuat::Identity, Unfold);
	const double Flutter = -118. * FMath::Sin(UE_DOUBLE_PI * FMath::SmoothStep(.6, .98, Fall));
	Pieces[Cover]->SetRelativeLocationAndRotation(Spine.GetLocation(), Spine.GetRotation() * CoverAngle);
	Pieces[Page]->SetRelativeLocationAndRotation(Spine.GetLocation(),
		Spine.GetRotation() * PageAngle * FRotator(0., 0., Flutter).Quaternion());
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1., 1.44, Seconds)));
}
