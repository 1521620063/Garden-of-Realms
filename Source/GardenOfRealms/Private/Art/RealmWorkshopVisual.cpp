#include "Art/RealmWorkshopVisual.h"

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

bool URealmWorkshopVisual::Attach(ARealmEntity* Entity, UMaterialInterface* Color)
{
	if (Entity->FindComponentByClass<URealmWorkshopVisual>())
	{
		return true;
	}
	const bool bCarrier = Entity->GetDefinitionId() == TEXT("EMR_U09");
	auto* Rig = bCarrier ? LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Civilizations/Emerald/EMR_U09_Mesh.EMR_U09_Mesh")) : nullptr;
	if (bCarrier && !Rig)
	{
		return false;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const auto* Key : {TEXT("Deck"), TEXT("Frame"), TEXT("Canvas"), TEXT("Ladder"), TEXT("Roll"), TEXT("Rope")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Emerald/Workshop/EMR_B03_%s.EMR_B03_%s"), Key, Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return false;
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
	Root->Fold(0., !bCarrier);
	if (!bCarrier)
	{
		if (Entity->GetWorld()->GetNetMode() != NM_Client)
		{
			if (auto* Lines = Entity->GetWorld()->GetSubsystem<URealmOrderRouter>()->Production.Get())
			{
				Lines->OnLinesAdvanced.AddUObject(Root, &URealmWorkshopVisual::ReadProduction);
				Root->ReadProduction();
			}
		}
		return true;
	}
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
	if (Entity->GetWorld()->GetNetMode() != NM_Client)
	{
		if (auto* Lines = Entity->GetWorld()->GetSubsystem<URealmOrderRouter>()->Production.Get())
		{
			Lines->OnLinesAdvanced.AddUObject(Root, &URealmWorkshopVisual::ReadCamp);
			Root->ReadCamp();
		}
	}
	return true;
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
		ProductionJobId = 0;
	}
	else
	{
		// The curtain starts rolling with the first paid simulation step and
		// stays at its current opening while the job is paused.
		const double Target = FMath::Clamp(Job->Steps / 20., 0.05, 1.);
		if (!Job->bPaused || ProductionJobId != Job->Id)
		{
			ProductionOpen = Target;
		}
		ProductionJobId = Job->Id;
	}
	Canvas->SetRelativeLocation({0.,0.,45.});
	Canvas->SetRelativeScale3D({1.,1. - .94 * ProductionOpen,1. - .88 * ProductionOpen});
	Roll->SetVisibility(ProductionOpen > .01);
	Roll->SetRelativeLocation({0.,0.,393. - 278. * ProductionOpen});
	Roll->SetRelativeScale3D({1.,FMath::Max(.01, ProductionOpen),FMath::Max(.01, ProductionOpen)});
	Roll->SetRelativeRotation(FRotator(0.,0.,ProductionOpen * 360.));
}

void URealmWorkshopVisual::ReleaseShop()
{
	if (auto* Shop = MovingShop.Get())
	{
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
	Ladder->SetRelativeLocationAndRotation({0.,270.,46.}, FRotator(0.,0.,-20. + 180. * Stow));
	Frame->SetVisibility(bShown && Flatten < 1.);
	Frame->SetRelativeLocation({0.,0.,45.});
	Frame->SetRelativeScale3D({1.,1.,1. - .88 * Flatten});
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
