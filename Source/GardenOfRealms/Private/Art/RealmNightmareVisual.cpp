#include "Art/RealmNightmareVisual.h"

#include "Art/RealmBridgeVisual.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

namespace Nightmare
{
	constexpr double SaddleHeight = 168.;
	enum EPart
	{
		Body, Neck, Rider, Tail, Arm, Lance, Javelin, ManeL, ManeR,
		ThighFL, ThighFR, ThighBL, ThighBR, HoofFL, HoofFR, HoofBL, HoofBR, Count
	};
	const TCHAR* const Names[] = {
		TEXT("Body"), TEXT("Neck"), TEXT("Rider"), TEXT("Tail"), TEXT("Arm"), TEXT("Lance"), TEXT("Javelin"),
		TEXT("ManeL"), TEXT("ManeR"), TEXT("ThighFL"), TEXT("ThighFR"), TEXT("ThighBL"), TEXT("ThighBR"),
		TEXT("HoofFL"), TEXT("HoofFR"), TEXT("HoofBL"), TEXT("HoofBR")
	};
	static_assert(UE_ARRAY_COUNT(Names) == Count);
}

URealmNightmareVisual::URealmNightmareVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmNightmareVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (!Unit || Unit->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Unit->FindComponentByClass<URealmNightmareVisual>())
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

URealmNightmareVisual* URealmNightmareVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	using namespace Nightmare;
	UStaticMesh* Meshes[Count] = {};
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Key = FString(TEXT("NGT_U07_")) + Names[I];
		const FString Path = TEXT("/Game/Civilizations/EternalNight/Nightmare/") + Key + TEXT(".") + Key;
		Meshes[I] = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Meshes[I] || !Meshes[Body]->FindSocket(Names[I]))
		{
			return nullptr;
		}
	}
	const auto* GripSocket = Meshes[Arm]->FindSocket(TEXT("Hand_R"));
	if (!GripSocket || !Meshes[Javelin]->FindSocket(TEXT("Hand_R")) || !Meshes[Lance]->FindSocket(TEXT("LanceTip")))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmNightmareVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	Rig->Previous = Owner->GetActorLocation();
	Rig->Grip = GripSocket->RelativeLocation;
	Rig->Pieces.Reserve(Count);
	Rig->Bind.Reserve(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes[I]);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Nightmare")) + Names[I])));
		Part->RegisterComponent();
		Rig->Pieces.Add(Part);
		Rig->Bind.Add(Meshes[Body]->FindSocket(Names[I])->RelativeLocation);
	}
	Rig->Pieces[Body]->SetMaterialByName(TEXT("lamp"), Color);
	return Rig;
}

void URealmNightmareVisual::Gallop(double Charge)
{
	using namespace Nightmare;
	const FVector Point = GetOwner()->GetActorLocation();
	const double Road = FRealmRoadGraph::RaisedRoadScale(Point);
	const double Run = FMath::Max(Speed, Charge);
	// Wait for the last stride to plant the opposite hoof before pawing.
	const double Paw = Run > 0. ? 0. : FMath::Pow(FMath::Max(0., FMath::Sin(IdleTime * 2.8)), 4.);
	const auto& Saddle = Pieces[Body]->GetRelativeTransform();
	// Front pair leads by a quarter cycle. Keep each supporting hoof on its own road surface.
	for (int32 I = 0; I < 4; ++I)
	{
		const double Phase = Stride + I * UE_DOUBLE_PI + (I >= 2 ? UE_DOUBLE_PI * .58 : 0.);
		const FVector Hip = Saddle.TransformPosition(Bind[ThighFL + I]);
		const FVector Rest = Bind[HoofFL + I] - Bind[ThighFL + I];
		const double Lift = FMath::Max(0., FMath::Cos(Phase)) * Run;
		const double Scrape = I == 0 ? Paw : 0.;
		FVector Knee = Hip + Rest;
		Knee.X += 47. * Run * FMath::Sin(Phase) + 27. * Scrape;
		const double Y = Point.Y + GetComponentQuat().RotateVector(Knee).Y;
		Knee.Z = SaddleHeight + Bind[HoofFL + I].Z + 43. * Lift + 25. * Scrape
			+ Road * FRealmRoadGraph::SurfaceZ(Y) - Point.Z;
		const FVector Leg = Knee - Hip;
		Pieces[ThighFL + I]->SetRelativeLocationAndRotation(Hip, FQuat::FindBetweenVectors(Rest, Leg));
		Pieces[ThighFL + I]->SetRelativeScale3D(FVector(1., 1., Leg.Size() / Rest.Size()));
		Pieces[HoofFL + I]->SetRelativeLocationAndRotation(Knee, FRotator(-30. * Lift - 20. * Scrape, 0., 0.));
	}
}

void URealmNightmareVisual::Pose()
{
	using namespace Nightmare;
	const double Charge = FMath::SmoothStep(0., .075, DashAge) * (1. - FMath::SmoothStep(.34, .61, DashAge));
	const double Run = FMath::Max(Speed, Charge);
	const double Swing = Run * FMath::Sin(Stride);
	const double Breath = FMath::Sin(Clock * 2.9);
	const double Windup = FMath::SmoothStep(0., .11, ShotAge) * (1. - FMath::SmoothStep(.11, .21, ShotAge));
	const double Throw = FMath::SmoothStep(.12, .21, ShotAge) * (1. - FMath::SmoothStep(.23, .5, ShotAge));
	const double Rise = 1.6 * Breath + 9. * FMath::Abs(Swing) - 6. * Hit;
	Pieces[Body]->SetRelativeLocationAndRotation({0., 0., SaddleHeight + Rise}, FRotator(9. * Hit - 3. * Charge, 0., 3. * Swing));
	const auto& Torso = Pieces[Body]->GetRelativeTransform();
	Pieces[Neck]->SetRelativeLocationAndRotation(Torso.TransformPosition(Bind[Neck]),
		FRotator(3. * Breath - 10. * Run - 6. * Charge + 3. * Swing, 0., 0.));
	Pieces[Tail]->SetRelativeLocationAndRotation(Torso.TransformPosition(Bind[Tail]),
		FRotator(-24. * Run + 5. * Swing, 13. * FMath::Sin(Clock * 3.6), 0.));
	const auto& Crest = Pieces[Neck]->GetRelativeTransform();
	for (int32 I = 0; I < 2; ++I)
	{
		const FVector Root = Crest.TransformPosition(Bind[ManeL + I] - Bind[Neck]);
		const double Wave = FMath::Sin(Clock * 7. + I * 1.5);
		Pieces[ManeL + I]->SetRelativeLocationAndRotation(Root,
			FRotator(-33. * Run + 4. * Wave, (I ? -1. : 1.) * (11. * Run + 3. * Wave), 0.));
	}
	Gallop(Charge);

	const double Lean = -16. * Run - 14. * Charge - 4. * Swing + 16. * Hit;
	Pieces[Rider]->SetRelativeLocationAndRotation(Torso.TransformPosition(Bind[Rider]) + FVector(-13. * Hit, 18. * Hit, 0.),
		FRotator(Lean, 0., 19. * Hit - 3. * Swing));
	const auto& Seat = Pieces[Rider]->GetRelativeTransform();
	const FVector Shoulder = Seat.TransformPosition(Bind[Arm] - Bind[Rider]);
	const FQuat Elbow = Seat.GetRotation() * FRotator(45. * Windup - 18. * Throw, -27. * Windup + 26. * Throw, 0.).Quaternion();
	Pieces[Arm]->SetRelativeLocationAndRotation(Shoulder, Elbow);
	// The lance shaft is authored twelve degrees above the grip. Level it during the charge.
	Pieces[Lance]->SetRelativeLocationAndRotation(Seat.TransformPosition(Bind[Lance] - Bind[Rider]),
		FRotator(FMath::Lerp(1.8 * Breath + 2. * Swing, -12.5, Charge), 0., 0.));
	const FVector Hand = Shoulder + Elbow.RotateVector(Grip);
	const double Flight = ShotAge < .48 ? FMath::Clamp((ShotAge - .185) / .295, 0., 1.) : 0.;
	Pieces[Javelin]->SetRelativeLocationAndRotation(Hand + FVector(534. * Flight, 0., 95. * Flight * (1. - Flight)),
		FRotator(6. * Windup - 9. * Flight, 0., 0.));
	Pieces[Javelin]->SetVisibility(ShotAge < .48 || ShotAge > .64);
}

void URealmNightmareVisual::Present(float Seconds, int32 Health, uint16 CastHeading, uint32 Target, const FVector& Aim)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	const double Distance = Travel.Size2D();
	Clock += Seconds;
	ShotAge += Seconds;
	DashAge += Seconds;
	if (CastHeading && CastHeading != LastCast)
	{
		DashAge = 0.;
		Heading = (CastHeading - 1) * .01;
		ShotAge = 1.;
	}
	// Simulation positions arrive at 20 Hz. Do not brake between consecutive movement samples.
	StillTime = Distance > .1 || DashAge < .4 ? 0. : StillTime + Seconds;
	if (DashAge < .4)
	{
		Stride += Seconds * 21.;
		Speed = 1.;
	}
	else if (Distance > .1 && Distance < 300.)
	{
		if (ShotAge > .48)
		{
			Heading = Travel.Rotation().Yaw;
		}
		Stride += Distance * UE_DOUBLE_TWO_PI / 352.;
		Speed = 1.;
	}
	else if (Distance >= 300. || StillTime > .065)
	{
		Speed = Distance >= 300. ? 0. : FMath::Max(0., Speed - Seconds * 5.);
	}
	IdleTime = Speed > 0. ? 0. : IdleTime + Seconds;
	if (Target && Target != LastTarget && DashAge > .45)
	{
		Heading = (Aim - Point).Rotation().Yaw;
		ShotAge = 0.;
	}
	LastCast = CastHeading;
	LastTarget = Target;
	Hit = Health < PreviousHealth ? 1. : FMath::Max(0., Hit - Seconds * 3.);
	PreviousHealth = Health;
	Stride = FMath::Fmod(Stride, UE_DOUBLE_TWO_PI);
	SetWorldRotation(FRotator(0., Heading, 0.));
	Pose();
}

void URealmNightmareVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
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
		return;
	}
	const auto* Unit = CastChecked<ARealmUnit>(GetOwner());
	const uint32 Id = Unit->GetEntityId();
	uint32 Target = 0;
	FVector Aim = FVector::ZeroVector;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		if (Combat)
		{
			for (const auto& Shot : Combat->RecentShots())
			{
				if (Shot.Source == Id)
				{
					if (const auto Point = Fog->CuePosition(Player->GetSeatId(), Shot.Target))
					{
						Target = Shot.Target;
						Aim = Point.GetValue();
						break;
					}
				}
			}
		}
		Present(Seconds, Unit->GetHealth(), Combat ? Combat->VisibleCastHeading(Id, Player->GetSeatId()) : 0, Target, Aim);
		return;
	}
	const auto& Rows = Player->BattleView().Entities;
	auto Visible = [&](uint32 Key)
	{
		return Rows.FindByPredicate([Key](const auto& Item) { return Item.Id == Key && !Item.bRemembered; });
	};
	const auto* Row = Visible(Id);
	if (!Row)
	{
		return;
	}
	if (!Row->ShotTargets.IsEmpty())
	{
		if (const auto* Victim = Visible(Row->ShotTargets[0]))
		{
			Target = Victim->Id;
			Aim = Victim->Location;
		}
	}
	Present(Seconds, Row->Health, Row->CastHeading, Target, Aim);
}

void URealmNightmareVisual::Wreck()
{
	using namespace Nightmare;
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
	Shell->Tags.Add(TEXT("NightmareRemnant"));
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

void URealmNightmareVisual::Collapse(double Seconds)
{
	using namespace Nightmare;
	Fall = Seconds;
	Pieces[Javelin]->SetVisibility(false);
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
	// Pitch forward, then settle onto the flank. A diagonal resting pose props the saddle up on a box corner.
	const double Tumble = FMath::SmoothStep(0., .29, Fall) * (1. - FMath::SmoothStep(.29, .57, Fall));
	Drop(Body, {22., 0., 0.}, FRotator(-2. - 14. * Tumble, 0., -88.), 0.);
	Drop(Neck, {126., -12., 0.}, FRotator(-62., 0., 14.), .045);
	Drop(Tail, {-128., 19., 0.}, FRotator(-32., 5., 21.), .02);
	Drop(Rider, {118., 115., 0.}, FRotator(-78., 28., 25.), .12);
	Drop(Arm, {178., 178., 0.}, FRotator(-48., 65., 4.), .16);
	Drop(Lance, {99., -138., 0.}, FRotator(-12., -9., 0.), .095);
	for (int32 I = 0; I < 2; ++I)
	{
		Drop(ManeL + I, {209., I ? 17. : -56., 0.}, FRotator(-24., 0., 0.), .055);
	}
	for (int32 I = 0; I < 4; ++I)
	{
		const double Side = I % 2 ? 1. : -1.;
		const double X = I < 2 ? 109. : -85.;
		Drop(ThighFL + I, {X, 49. * Side, 0.}, FRotator(-75., 18. * Side, 0.), .01);
		Drop(HoofFL + I, {X - 90., 76. * Side, 0.}, FRotator(78., 19. * Side, 0.), .03);
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95, 1.44, Seconds)));
}
