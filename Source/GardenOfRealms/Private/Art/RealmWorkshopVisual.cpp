#include "Art/RealmWorkshopVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmWorkshopVisual::URealmWorkshopVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
}

bool URealmWorkshopVisual::Attach(ARealmEntity* Entity, UMaterialInterface* Color)
{
	if (Entity->FindComponentByClass<URealmWorkshopVisual>())
	{
		return true;
	}
	const bool bCarrier = Entity->GetDefinitionId() == TEXT("EMR_U09");
	auto* Root = Assemble(Entity, Color, bCarrier);
	if (!Root)
	{
		return false;
	}
	if (Entity->GetWorld()->GetNetMode() != NM_Client)
	{
		if (auto* Lines = Entity->GetWorld()->GetSubsystem<URealmOrderRouter>()->Production.Get())
		{
			if (bCarrier)
			{
				Lines->OnLinesAdvanced.AddUObject(Root, &URealmWorkshopVisual::ReadCamp);
				Root->ReadCamp();
			}
			else
			{
				Lines->OnLinesAdvanced.AddUObject(Root, &URealmWorkshopVisual::ReadProduction);
				Root->ReadProduction();
			}
		}
	}
	return true;
}

URealmWorkshopVisual* URealmWorkshopVisual::Assemble(AActor* Entity, UMaterialInterface* Color, bool bCarrier)
{
	auto* Rig = bCarrier ? LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Civilizations/Emerald/EMR_U09_Mesh.EMR_U09_Mesh")) : nullptr;
	if (bCarrier && !Rig)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const auto* Key : {TEXT("Deck"), TEXT("Frame"), TEXT("Canvas"), TEXT("Ladder"), TEXT("Roll"),
		TEXT("Rope"), TEXT("Curtain"), TEXT("Hem"), TEXT("Tie")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/Workshop/EMR_B03_%s.EMR_B03_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Key, Mesh);
	}
	auto* Root = NewObject<URealmWorkshopVisual>(Entity);
	Root->SetupAttachment(Entity->GetRootComponent());
	Root->RegisterComponent();
	auto Part = [&](USceneComponent* Parent, const TCHAR* Key, const TCHAR* Suffix = TEXT(""))
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Entity);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Key));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Camp")) + Key + Suffix)));
		Mesh->RegisterComponent();
		return Mesh;
	};
	Root->Deck = Part(Root, TEXT("Deck"));
	Root->Frame = Part(Root->Deck, TEXT("Frame"));
	Root->Canvas = Part(Root->Deck, TEXT("Canvas"));
	Root->Canvas->SetMaterialByName(TEXT("moss"), Color);
	Root->Ladder = Part(Root->Deck, TEXT("Ladder"));
	Root->Roll = Part(Root->Deck, TEXT("Roll"));
	for (const auto* Suffix : {TEXT(""), TEXT("Front")})
	{
		Root->Curtains.Add(Part(Root->Deck, TEXT("Curtain"), Suffix));
		Root->Hems.Add(Part(Root->Deck, TEXT("Hem"), Suffix));
	}
	Root->Ties.Add(Part(Root->Deck, TEXT("Tie"), TEXT("L")));
	Root->Ties.Add(Part(Root->Deck, TEXT("Tie"), TEXT("R")));
	Root->Fold(0., !bCarrier);
	if (!bCarrier)
	{
		return Root;
	}
	Root->SetComponentTickEnabled(false);
	Root->Previous = Entity->GetActorLocation();
	Root->Skin = NewObject<UPoseableMeshComponent>(Entity);
	Root->Skin->SetupAttachment(Root);
	Root->Skin->SetSkinnedAssetAndUpdate(Rig);
	Root->Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Root->Skin->SetCanEverAffectNavigation(false);
	Root->Skin->SetMaterialByName(TEXT("leaf"), Color);
	Root->Skin->RegisterComponent();
	for (int32 I = 0; I < Root->Skin->GetNumBones(); ++I)
	{
		const auto Bone = Root->Skin->GetBoneName(I);
		Root->Rest.Add(Bone, Root->Skin->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace));
	}
	for (const auto* Side : {TEXT("L"), TEXT("R")})
	{
		auto* Rope = Part(Root, TEXT("Rope"), Side);
		Rope->SetVisibility(false);
		Root->Ropes.Add(Rope);
	}
	return Root;
}

void URealmWorkshopVisual::ReadCamp()
{
	const auto* Beast = CastChecked<ARealmEntity>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	const auto* Lines = GetWorld()->GetSubsystem<URealmOrderRouter>()->Production.Get();
	const auto Seat = Beast->GetOwnerSeat();
	const auto* Camp = Lines && Lines->Civilization.IsValid() && Seat == (Player ? Player->GetSeatId() : 0)
		? Lines->Civilization->Workshops.Find(Beast->GetEntityId()) : nullptr;
	Present(Camp ? uint8(Camp->Phase) : MAX_uint8, Camp ? Camp->Remaining : 0, Camp ? Camp->Id : 0,
		Camp ? Camp->Cell : FIntPoint::ZeroValue, Camp && Lines->HasTechnology(Seat, TEXT("EMR_T11")),
		Camp && Camp->Phase == ERealmCampPhase::Deploying && !Lines->Civilization->Workshops.CanDeploy(Beast->GetEntityId(), Camp->Cell));
}

void URealmWorkshopVisual::ReadProduction()
{
	const auto* Site = CastChecked<ARealmEntity>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	const auto* Lines = GetWorld()->GetSubsystem<URealmOrderRouter>()->Production.Get();
	if (!Lines || !Lines->Civilization.IsValid()
		|| Site->GetOwnerSeat() != (Player ? Player->GetSeatId() : 0))
	{
		static const TArray<FRealmProductionJob> Empty;
		PresentProduction(Empty);
		return;
	}
	PresentProduction(Lines->GetJobs(Site->GetEntityId()));
}

void URealmWorkshopVisual::PresentProduction(const TArray<FRealmProductionJob>& Jobs)
{
	const auto* Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
	if (!Job)
	{
		ProductionOpen = 0.;
	}
	else
	{
		// The curtain starts rolling with the first paid simulation step and
		// stays at its current opening while the job is paused.
		const double Target = FMath::Clamp(Job->Steps / 20., 0., 1.);
		ProductionOpen = Target;
	}
	if (!bMoving && !bReleased && (Clock == 0. || Clock >= 1.32))
	{
		SetCurtain(ProductionOpen, true);
	}
}

void URealmWorkshopVisual::SetCurtain(double Open, bool bShown)
{
	const double Length = 1. - .94 * Open;
	const double Radius = FMath::Sqrt(Open);
	for (int32 Index = 0; Index < Curtains.Num(); ++Index)
	{
		// The stair entrance faces +Y. The second opening faces the fixed battle camera.
		const FVector Lintel = Index ? FVector(-335.,0.,252.) : FVector(-108.,222.,252.);
		const double Yaw = Index ? 90. : 0.;
		Curtains[Index]->SetVisibility(bShown);
		Curtains[Index]->SetRelativeLocationAndRotation(Lintel, FRotator(0.,Yaw,0.));
		Curtains[Index]->SetRelativeScale3D({1.,1.,Length});
		Hems[Index]->SetVisibility(bShown && Open > .01);
		Hems[Index]->SetRelativeLocationAndRotation(Lintel - FVector(0.,0.,198. * Length), FRotator(0.,Yaw,Open * 720.));
		Hems[Index]->SetRelativeScale3D({1.,Radius,Radius});
	}
}

void URealmWorkshopVisual::RaiseFrame(double Rise)
{
	Frame->SetRelativeLocation({0.,0.,45.});
	Frame->SetRelativeScale3D({1.,1.,.12 + .88 * Rise});
	for (int32 Index = 0; Index < Ties.Num(); ++Index)
	{
		Ties[Index]->SetRelativeLocation({Index ? 347. : -347.,0.,45.});
		Ties[Index]->SetRelativeScale3D(Frame->GetRelativeScale3D());
	}
}

void URealmWorkshopVisual::ObserveHealth(int32 Health)
{
	if (Health < LastHealth)
	{
		Shake = .6;
	}
	LastHealth = Health;
}

void URealmWorkshopVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		const double Snap = FMath::SmoothStep(0.,.54,Fall);
		const double FoldDown = FMath::SmoothStep(.22,1.28,Fall);
		for (int32 Index = 0; Index < Ties.Num(); ++Index)
		{
			Ties[Index]->SetRelativeRotation(FRotator((Index ? -78. : 78.) * Snap,0.,0.));
		}
		Frame->SetRelativeScale3D({1.,1.,1. - .81 * FoldDown});
		Frame->SetRelativeRotation(FRotator(0.,-18. * FoldDown,0.));
		Canvas->SetRelativeLocationAndRotation({78. * FoldDown,112. * FoldDown,45. - 96. * FoldDown},
			FRotator(0.,21. * FoldDown,14. * FoldDown));
		Canvas->SetRelativeScale3D({1.,1. - .46 * FoldDown,1. - .42 * FoldDown});
		for (UStaticMeshComponent* Curtain : Curtains)
		{
			auto Position = Curtain->GetRelativeLocation();
			Position.Z = 252. - 175. * FoldDown;
			Curtain->SetRelativeLocation(Position);
			Curtain->SetRelativeScale3D({1.,1.,1. - .9 * FoldDown});
		}
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.12,1.68,Fall)));
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	if (!Site || Site->IsHidden() || bMoving || bReleased)
	{
		return;
	}
	if (GetNetMode() != NM_Client)
	{
		ObserveHealth(Site->GetHealth());
	}
	Clock += Seconds;
	Shake = FMath::Max(0., Shake - Seconds);
	const double Kick = Shake * 9. * FMath::Sin(Shake * 31.);
	const double Wind = .86 * FMath::Sin(Clock * 2.8) + .32 * FMath::Sin(Clock * 5.);
	Frame->SetRelativeRotation(FRotator(Kick,0.,0.));
	Canvas->SetRelativeRotation(FRotator(Kick,0.,Wind));
	if (Clock < 1.32 + Seconds)
	{
		const double Rise = FMath::SmoothStep(.28,1.32,Clock);
		Deck->SetRelativeLocation({0.,0.,32. * (1. - FMath::SmoothStep(0.,.28,Clock))});
		RaiseFrame(Rise);
		Canvas->SetRelativeScale3D(Frame->GetRelativeScale3D());
		SetCurtain(ProductionOpen, Rise >= 1.);
	}
}

void URealmWorkshopVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || bReleased || !Player || Site->IsHidden() || !Site->IsVisibleTo(Player->GetSeatId()))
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
	Shell->SetActorLocation(Site->GetActorLocation());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Deck->GetMaterial(Deck->GetMaterialIndex(TEXT("earth"))), false);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Fall = 0.;
	Shell->Tags.Add(TEXT("WorkshopRemnant"));
	Shell->SetLifeSpan(1.75f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}

void URealmWorkshopVisual::ReleaseShop()
{
	if (auto* Shop = MovingShop.Get())
	{
		Shop->bMoving = false;
		Shop->Deck->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		Shop->Fold(0., true);
	}
	MovingShop.Reset();
}

void URealmWorkshopVisual::EndPlay(const EEndPlayReason::Type Reason)
{
	ReleaseShop();
	Super::EndPlay(Reason);
}

void URealmWorkshopVisual::Fold(double Progress, bool bShown)
{
	const double Stow = FMath::SmoothStep(.03, .25, Progress);
	const double Flatten = FMath::SmoothStep(.12, .32, Progress);
	const double Pack = FMath::SmoothStep(.21, .38, Progress);
	Deck->SetVisibility(bShown);
	Deck->SetRelativeScale3D({1. - .46 * Pack, 1. - .49 * Pack, 1. - .21 * Pack});
	Ladder->SetVisibility(bShown && Stow < 1.);
	Ladder->SetRelativeLocationAndRotation({-108.,185.,46.}, FRotator(0.,0.,20. - 200. * Stow));
	Frame->SetVisibility(bShown && Flatten < 1.);
	RaiseFrame(1. - Flatten);
	for (UStaticMeshComponent* Tie : Ties)
	{
		Tie->SetVisibility(bShown && Stow < 1.);
	}
	SetCurtain(FMath::Max(ProductionOpen, Stow), bShown && Stow < 1.);
	Frame->SetRelativeRotation(FRotator::ZeroRotator);
	Canvas->SetRelativeRotation(FRotator::ZeroRotator);
	Canvas->SetVisibility(bShown && Stow < 1.);
	Canvas->SetRelativeLocation({0.,0.,45.});
	Canvas->SetRelativeScale3D({1.,1. - .94 * Stow,1. - .88 * Flatten});
	Roll->SetVisibility(bShown && Stow > 0.);
	Roll->SetRelativeLocation({0.,0.,393. - 278. * Flatten});
	Roll->SetRelativeScale3D({1.,FMath::Max(.01, Stow),FMath::Max(.01, Stow)});
	Roll->SetRelativeRotation(FRotator(0.,0.,Stow * 360.));
}

void URealmWorkshopVisual::Pose(double Crouch, bool bLoaded)
{
	const auto Position = GetOwner()->GetActorLocation();
	const auto Delta = Position - Previous;
	Previous = Position;
	const double Distance = Delta.Size2D();
	const bool bWalking = Distance > .1 && Distance < 300.;
	if (bWalking)
	{
		SetRelativeRotation(FRotator(0., Delta.Rotation().Yaw, 0.));
		Stride = FMath::Fmod(Stride + Distance / (bLoaded ? 152. : 198.), 1.);
	}
	const double Drop = 34. * Crouch + (bLoaded ? 6. : 0.);
	auto SetPose = [&](FName Bone, const FVector& Offset)
	{
		auto Pose = Rest.FindChecked(Bone);
		Pose.AddToTranslation(Offset);
		Skin->SetBoneTransformByName(Bone, Pose, EBoneSpaces::ComponentSpace);
	};
	SetPose(TEXT("Body"), {0.,0.,-Drop});
	int32 Index = 0;
	for (const auto* Limb : {TEXT("Hind_L"), TEXT("Fore_L"), TEXT("Hind_R"), TEXT("Fore_R")})
	{
		const double Phase = FMath::Fmod(Stride + Index++ * .25, 1.);
		const double Swing = FMath::Clamp(Phase * 4., 0., 1.);
		const double Reach = bLoaded ? 57. : 74.25;
		const double Along = !bWalking ? 0. : Phase < .25 ? FMath::Lerp(-Reach, Reach, FMath::SmoothStep(0.,1.,Swing))
			: FMath::Lerp(Reach, -Reach, (Phase - .25) / .75);
		const double Lift = bWalking ? 32. * FMath::Sin(Swing * UE_DOUBLE_PI) : 0.;
		const double Bend = (Index % 2 ? 1. : -1.) * (Drop + Lift) * .85;
		SetPose(FName(*(FString(Limb) + TEXT("Shin"))), {.45 * Along + Bend,0.,.5 * (Lift - Drop)});
		SetPose(FName(*(FString(Limb) + TEXT("Foot"))), {Along,0.,Lift});
	}
}

void URealmWorkshopVisual::Present(uint8 Phase, int32 Remaining, uint32 Workshop, FIntPoint Cell, bool bFast, bool bBlocked)
{
	const bool bPacking = Phase == uint8(ERealmCampPhase::Packing);
	const bool bDeploying = Phase == uint8(ERealmCampPhase::Deploying);
	// A guest recreates the ground actor on handoff. The carrier already raised the frame.
	if (DeployingId && !bDeploying && GetNetMode() == NM_Client)
	{
		auto* Deployed = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(DeployingId);
		if (auto* Visual = Deployed ? Deployed->FindComponentByClass<URealmWorkshopVisual>() : nullptr)
		{
			Visual->Clock = 1.5;
		}
	}
	DeployingId = bDeploying ? Workshop : 0;
	const bool bLoaded = bDeploying || Phase == uint8(ERealmCampPhase::Travelling);
	const bool bHoist = bPacking || bDeploying;
	if (PreviousPhase != Phase)
	{
		Duration = bFast && Remaining <= 80 ? 80 : 120;
		ReturnStart = 0;
		PreviousPhase = Phase;
	}
	auto* Actor = bPacking ? GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Workshop) : nullptr;
	auto* Site = Actor ? Actor->FindComponentByClass<URealmWorkshopVisual>() : nullptr;
	if (MovingShop.Get() != Site)
	{
		ReleaseShop();
		MovingShop = Site;
	}
	const double T = bHoist ? FMath::Clamp(double(Remaining) / Duration, 0., 1.) : 0.;
	double Progress = bPacking ? 1. - T : bDeploying ? T : bLoaded ? 1. : 0.;
	// Clear the footprint immediately. The simulation still rechecks it at the deadline.
	if (bDeploying && bBlocked)
	{
		if (!ReturnStart)
		{
			ReturnStart = Remaining;
		}
		const double Retract = FMath::SmoothStep(0., double(FMath::Clamp(ReturnStart - 1, 1, 24)), double(ReturnStart - Remaining));
		Progress = FMath::Lerp(FMath::Max(.59, double(ReturnStart) / Duration), 1., Retract);
	}
	else
	{
		ReturnStart = 0;
	}
	const double Kneel = FMath::SmoothStep(0., .18, Progress) - FMath::SmoothStep(.84, 1., Progress);
	Pose(Kneel, bLoaded);
	Fold(Progress, bLoaded);
	for (UStaticMeshComponent* Rope : Ropes)
	{
		Rope->SetVisibility(false);
	}
	if (!Site && !bLoaded)
	{
		return;
	}
	// The ground actor keeps its identity until packing commits. Only the visual deck moves.
	auto* Cargo = Site ? Site->Deck.Get() : Deck.Get();
	if (Site)
	{
		Site->bMoving = true;
		Site->Clock = FMath::Max(1.5, Site->Clock);
		Site->Fold(Progress, true);
	}
	const auto Space = GetComponentTransform();
	auto Socket = [&](FName Bone)
	{
		return Space.TransformPosition(Skin->GetBoneLocationByName(Bone, EBoneSpaces::ComponentSpace));
	};
	const FVector Saddle = Socket(TEXT("Workshop"));
	const FVector Origin = Site ? Actor->GetActorLocation() : FRealmPlacement::FootprintCenter(Cell, {4,3});
	const double Across = FMath::SmoothStep(.59, .84, Progress);
	const double Rise = FMath::SmoothStep(.36, .59, Progress);
	const double Settle = FMath::SmoothStep(.84, .98, Progress);
	FVector Point = FMath::Lerp(Origin, Saddle, Across);
	Point.Z = FMath::Lerp(Origin.Z, Saddle.Z + 120., Rise) - 120. * Settle;
	Cargo->SetWorldLocationAndRotation(Point, FQuat::Slerp(FQuat::Identity, Space.GetRotation(), Across));
	for (int32 I = 0; I < Ropes.Num(); ++I)
	{
		auto* Rope = Ropes[I].Get();
		const auto Start = Socket(I ? TEXT("Winch_R") : TEXT("Winch_L"));
		const auto End = Cargo->GetSocketLocation(I ? TEXT("Lift_R") : TEXT("Lift_L"));
		const auto Span = End - Start;
		Rope->SetVisibility(Progress >= .29 && Progress <= .98);
		Rope->SetWorldLocationAndRotation(Start, FRotationMatrix::MakeFromZ(Span).ToQuat());
		Rope->SetWorldScale3D({1.,1.,Span.Size() / 100.});
	}
}
