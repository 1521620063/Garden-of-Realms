#include "Art/RealmFactoryVisual.h"

#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/RealmRoadGraph.h"
#include "Units/RealmUnit.h"

URealmDroneHull::URealmDroneHull()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

URealmDroneHull* URealmDroneHull::Assemble(AActor* Owner, UStaticMesh* Mesh, UMaterialInterface* Color)
{
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("ArmL"), TEXT("ArmR"), TEXT("ToolL"), TEXT("ToolR"), TEXT("Rotor"), TEXT("Shadow")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Drone/FED_U09_%s.FED_U09_%s"), Name, Name);
		auto* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Asset)
		{
			return nullptr;
		}
		Assets.Add(Name, Asset);
	}
	auto* Hull = NewObject<URealmDroneHull>(Owner);
	Hull->SetupAttachment(Owner->GetRootComponent());
	Hull->SetStaticMesh(Mesh);
	Hull->SetMaterialByName(TEXT("ceramic"), Color);
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hull->SetCanEverAffectNavigation(false);
	Hull->ComponentTags.Add(TEXT("DroneBody"));
	Hull->Previous = Owner->GetActorLocation();
	Hull->RegisterComponent();
	auto Part = [&](USceneComponent* Parent, const TCHAR* Name, FVector Pivot)
	{
		auto* Piece = NewObject<UStaticMeshComponent>(Owner);
		Piece->SetupAttachment(Parent);
		Piece->SetStaticMesh(Assets.FindChecked(Name));
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->ComponentTags.Add(FName(*(FString(TEXT("Drone")) + Name)));
		Piece->SetRelativeLocation(Pivot);
		Piece->RegisterComponent();
		return Piece;
	};
	for (bool bRight : {false, true})
	{
		const double Side = bRight ? 1. : -1.;
		for (double X : {83.,-83.})
		{
			Hull->Rotors.Add(Part(Hull, TEXT("Rotor"), {X,Side * 102.,71.}));
		}
		auto* Arm = Part(Hull, bRight ? TEXT("ArmR") : TEXT("ArmL"), {26.,Side * 69.,16.});
		Hull->Arms.Add(Arm);
		Hull->Tools.Add(Part(Arm, bRight ? TEXT("ToolR") : TEXT("ToolL"), {84.,0.,0.}));
	}
	Hull->Shadow = Part(Owner->GetRootComponent(), TEXT("Shadow"), FVector::ZeroVector);
	Hull->Shadow->SetCastShadow(false);
	Hull->Shadow->SetRelativeScale3D({1.18,1.48,1.});
	Hull->SetRelativeRotation(FRotator(0.,90.,0.));
	Hull->Pose(0., nullptr);
	return Hull;
}

void URealmDroneHull::Launch(ARealmEntity* Unit, UStaticMesh* Mesh, UMaterialInterface* Color)
{
	if (Unit->FindComponentByClass<URealmDroneHull>())
	{
		return;
	}
	auto* Hull = Assemble(Unit, Mesh, Color);
	const auto* Local = Cast<ARealmPlayerController>(Unit->GetWorld()->GetFirstPlayerController());
	if (!Hull || Unit->GetOwnerSeat() != (Local ? Local->GetSeatId() : 0))
	{
		return;
	}
	const auto* Registry = Unit->GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Registry->OwnedIds(Unit->GetOwnerSeat()))
	{
		const auto* Site = Registry->Find(Id);
		const auto* Factory = Site ? Site->FindComponentByClass<URealmFactoryVisual>() : nullptr;
		if (Factory && Factory->ReadyForLaunch(Unit->GetActorLocation()))
		{
			Hull->Start = Factory->LaunchPosition();
			Hull->LaunchAge = 0.;
			Hull->SetWorldLocation(Hull->Start);
			Hull->Shadow->SetVisibility(false);
			break;
		}
	}
}

void URealmDroneHull::Pose(double Seconds, const ARealmEntity* Target)
{
	Phase = FMath::Fmod(Phase + Seconds, UE_DOUBLE_TWO_PI);
	for (int32 I = 0; I < Rotors.Num(); ++I)
	{
		const double Sign = I == 0 || I == 3 ? 1. : -1.;
		Rotors[I]->SetRelativeRotation(FRotator(0., Sign * FMath::RadiansToDegrees(Phase * 26.), 0.));
	}
	Reach = FMath::FInterpConstantTo(Reach, Target ? 1. : 0., Seconds, 4.);
	const FVector Aim = Target ? Target->GetActorLocation() - GetComponentLocation() : FVector::ZeroVector;
	const double Down = Target ? FMath::Clamp(Aim.Rotation().Pitch, -80., 0.) : -35.;
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Sweep = Side * FMath::Sin(Phase * 7.) * Reach;
		Arms[I]->SetRelativeRotation(FRotator(FMath::Lerp(-28., Down + 14., Reach),
			Side * FMath::Lerp(54., 10., Reach), 0.));
		Tools[I]->SetRelativeRotation(FRotator(FMath::Lerp(-129., -22., Reach) + 8. * Sweep,
			Side * -15. * Reach + 7. * Sweep, 0.));
	}
	const FVector Point = GetComponentLocation();
	const double Surface = FRealmRoadGraph::RaisedRoadScale(Point) * FRealmRoadGraph::SurfaceZ(Point.Y);
	Shadow->SetWorldLocation({Point.X,Point.Y,Surface + 4.});
	Shadow->SetVisibility(LaunchAge >= .65 && Point.Z > Surface + 50. && WreckAge < 1.);
}

void URealmDroneHull::TickComponent(float DeltaTime, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(DeltaTime, Tick, Function);
	if (WreckAge >= 0.)
	{
		WreckAge += DeltaTime;
		const double Fade = 1. - FMath::SmoothStep(.95, 1.35, WreckAge);
		const double Drop = FMath::Square(FMath::Min(1., WreckAge / 1.25));
		SetRelativeLocationAndRotation({0.,0.,-Drop * FMath::Min(1080., FMath::Max(0., Start.Z - 60.))},
			FRotator(-20. * Drop, Heading + WreckAge * 265., 52. * FMath::SmoothStep(0., .5, WreckAge)));
		SetRelativeScale3D(FVector(Fade));
		Pose(DeltaTime, nullptr);
		return;
	}
	const auto* Unit = Cast<ARealmUnit>(GetOwner());
	if (!Unit || Unit->IsHidden())
	{
		return;
	}
	const FVector Point = Unit->GetActorLocation();
	const FVector Travel = Point - Previous;
	Previous = Point;
	if (LaunchAge < .65)
	{
		LaunchAge += DeltaTime;
		SetWorldLocation(FMath::Lerp(Start, Point, FMath::SmoothStep(0., .65, LaunchAge)));
		Pose(DeltaTime, nullptr);
		return;
	}
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	const uint32 Id = Unit->GetEntityId();
	uint32 TargetId = 0;
	int32 Health = Unit->GetHealth();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Router = GetWorld()->GetSubsystem<URealmOrderRouter>();
		const auto& Queue = Router->GetQueue(Id);
		if (Player && Player->GetSeatId() == Unit->GetOwnerSeat() && Router->Civilization.IsValid()
			&& !Queue.IsEmpty() && Router->Civilization->Support.State(Id) == ERealmSupportState::Working)
		{
			TargetId = Queue[0].TargetEntityId;
		}
	}
	else if (Player)
	{
		const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (Row && !Row->bRemembered)
		{
			Health = Row->Health;
			if (Row->Owner == Player->GetSeatId() && Row->SupportState == static_cast<uint8>(ERealmSupportState::Working))
			{
				TargetId = Row->Target;
			}
		}
	}
	const auto* Target = TargetId ? GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(TargetId) : nullptr;
	const bool bTravel = Travel.SizeSquared2D() > .01 && Travel.SizeSquared2D() < 90000.;
	if (bTravel || Target)
	{
		Heading = (Target ? Target->GetActorLocation() - Point : Travel).Rotation().Yaw;
	}
	// A resting render frame between 20 Hz moves is not a stop.
	StillSeconds = bTravel ? 0. : FMath::Min(1., StillSeconds + DeltaTime);
	if (bTravel)
	{
		bMoving = true;
		Lean = -13.;
	}
	else if (bMoving && StillSeconds >= .095)
	{
		bMoving = false;
		Lean = 9.;
	}
	else if (!bMoving)
	{
		Lean = FMath::FInterpTo(Lean, 0., DeltaTime, 6.);
	}
	Hit = Health < LastHealth ? 1. : FMath::Max(0., Hit - DeltaTime * 3.);
	LastHealth = Health;
	SetRelativeLocationAndRotation({0.,0.,10. * FMath::Sin(Phase * 3.)}, FRotator(Lean,Heading,Hit * 26.));
	Pose(DeltaTime, Target);
}

void URealmDroneHull::Wreck()
{
	auto* Unit = Cast<ARealmUnit>(GetOwner());
	auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Unit || bReleased || Unit->IsHidden() || !Player || !Unit->IsVisibleTo(Player->GetSeatId()))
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
	Shell->SetActorLocation(GetComponentLocation());
	Shell->SetActorEnableCollision(false);
	auto* Dark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/RealmPalette/MI_Realm_graphite.MI_Realm_graphite"));
	auto* Hull = Assemble(Shell, GetStaticMesh(), Dark);
	if (!Hull)
	{
		Shell->Destroy();
		return;
	}
	Hull->Heading = Heading;
	Hull->Start = GetComponentLocation();
	Hull->Reach = Reach;
	Hull->Phase = Phase;
	Hull->WreckAge = 0.;
	Hull->SetRelativeRotation(GetRelativeRotation());
	Hull->SetMaterialByName(TEXT("lamp"), Dark);
	Shell->Tags.Add(TEXT("DroneRemnant"));
	Shell->SetLifeSpan(1.5f);
	bReleased = true;
	SetVisibility(false, true);
	Shadow->SetVisibility(false);
	SetComponentTickEnabled(false);
}
