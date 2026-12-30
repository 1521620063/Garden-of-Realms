#include "Art/RealmSanctumVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"

URealmSanctumVisual::URealmSanctumVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmSanctumVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	if (!Site || Site->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Site->FindComponentByClass<URealmSanctumVisual>())
	{
		return true;
	}
	auto* Visual = Assemble(Site, Color, Site->GetDefinitionId());
	if (Visual)
	{
		Visual->Present(Site->GetHealth(), Site->GetMaxHealth(), {});
	}
	return Visual != nullptr;
}

URealmSanctumVisual* URealmSanctumVisual::Assemble(AActor* Owner, UMaterialInterface* Color, FName CoreType)
{
	const bool bMountain = CoreType == TEXT("TAI_B01");
	const bool bCourt = CoreType == TEXT("NGT_B01");
	const FString Folder = bCourt ? TEXT("EternalNight") : bMountain ? TEXT("Taixu") : TEXT("Arcane");
	const FString Prefix = bCourt ? TEXT("NightCourt") : bMountain ? TEXT("MountainGate") : TEXT("Sanctum");
	const FString BasePath = TEXT("/Game/Civilizations/") + Folder + TEXT("/");
	const FString Core = CoreType.ToString();
	auto Load = [&](const FString& Path, const FString& Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *(Path + Name + TEXT(".") + Name));
	};
	const auto* Hull = Load(BasePath, Core + TEXT("_Mesh"));
	const auto* Gate = Hull ? Hull->FindSocket(TEXT("Exit")) : nullptr;
	const auto* Crest = Hull ? Hull->FindSocket(TEXT("Beacon")) : nullptr;
	auto* Pet = Load(BasePath, Core.Left(3) + TEXT("_U02_Mesh"));
	if (!Gate || !Crest || !Pet)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	const TArray<FString> Parts = bCourt
		? TArray<FString>{TEXT("Base"), TEXT("Hall"), TEXT("Arch"), TEXT("Glass"), TEXT("Door"), TEXT("Beacon"),
			TEXT("Keeper"), TEXT("Page"), TEXT("Crack")}
		: bMountain
		? TArray<FString>{TEXT("Base"), TEXT("Upper"), TEXT("Lower"), TEXT("Door"), TEXT("Bell"), TEXT("Sweeper"),
			TEXT("Jade"), TEXT("Beacon"), TEXT("Crack"), TEXT("Thread")}
		: TArray<FString>{TEXT("Base"), TEXT("Dome"), TEXT("Door"), TEXT("Step"), TEXT("Beacon"), TEXT("Ring"),
			TEXT("Crack"), TEXT("Scribe")};
	for (const FString& Name : Parts)
	{
		auto* Mesh = Load(BasePath + Prefix + TEXT("/"), Core + TEXT("_") + Name);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(FName(*Name), Mesh);
	}
	const TCHAR* Recruit = bCourt ? TEXT("WraithScout") : bMountain ? TEXT("Disciple") : TEXT("Familiar");
	Assets.Add(Recruit, Pet);
	auto* Root = NewObject<URealmSanctumVisual>(Owner);
	Root->SetupAttachment(Owner->GetRootComponent());
	Root->SetRelativeRotation(FRotator(0., -90., 0.));
	Root->RegisterComponent();
	Root->Exit = Gate->RelativeLocation;
	Root->Team = Color;
	auto Piece = [&](USceneComponent* Parent, const TCHAR* Name, FVector Location)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Assets.FindChecked(Name));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->ComponentTags.Add(FName(*(Prefix + Name)));
		Mesh->SetRelativeLocation(Location);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Root->Base = Piece(Root, TEXT("Base"), FVector::ZeroVector);
	Root->Preview = Piece(Root, Recruit, FVector::ZeroVector);
	Root->Preview->SetVisibility(false);
	Root->Preview->SetMaterialByName(TEXT("lamp"), Color);
	for (double Side : {-1., 1.})
	{
		auto* Door = Piece(Root, TEXT("Door"), {314., Side * 59., bMountain ? 246. : 213.});
		Door->SetRelativeScale3D({1., -Side, 1.});
		Root->Doors.Add(Door);
	}
	if (bCourt)
	{
		const FVector Pivot(-265.,0.,86.);
		Root->Base->SetMaterialByName(TEXT("lamp"), Color);
		Root->Hall = Piece(Root, TEXT("Hall"), Pivot);
		Root->Beacon = Piece(Root->Hall, TEXT("Beacon"), Crest->RelativeLocation - Pivot);
		Root->Beacon->SetMaterialByName(TEXT("lamp"), Color);
		Root->Glass = Piece(Root->Hall, TEXT("Glass"), {141.,0.,319.});
		Root->Crack = Piece(Root->Hall, TEXT("Crack"), FVector::ZeroVector);
		Root->Keeper = Piece(Root, TEXT("Keeper"), {16.,-228.,92.});
		Root->Page = Piece(Root, TEXT("Page"), {83.,-228.,194.});
		for (double Side : {-1., 1.})
		{
			auto* Arch = Piece(Root, TEXT("Arch"), {-155.,346. * Side,86.});
			Arch->SetRelativeScale3D({1.,-Side,1.});
			Root->Arches.Add(Arch);
		}
		return Root;
	}
	if (bMountain)
	{
		const FVector UpperPivot(-300.,0.,200.);
		Root->Upper = Piece(Root, TEXT("Upper"), UpperPivot);
		Root->Lower = Piece(Root, TEXT("Lower"), {260.,0.,120.});
		Root->Beacon = Piece(Root->Upper, TEXT("Beacon"), Crest->RelativeLocation - UpperPivot);
		Root->Beacon->SetMaterialByName(TEXT("lamp"), Color);
		Root->Crack = Piece(Root->Upper, TEXT("Crack"), FVector::ZeroVector);
		Root->Sweeper = Piece(Root, TEXT("Sweeper"), {35.,221.,120.});
		Root->Jade = Piece(Root, TEXT("Jade"), {0.,0.,73.});
		Root->Thread = Piece(Root, TEXT("Thread"), {0.,0.,100.});
		for (double Side : {-1., 1.})
		{
			Root->Bells.Add(Piece(Root->Lower, TEXT("Bell"), {121.,Side * 352.,310.}));
		}
		return Root;
	}
	const FVector Mount(-64.,0.,375.);
	Root->Dark = Root->Base->GetMaterial(Root->Base->GetMaterialIndex(TEXT("graphite")));
	Root->Dome = Piece(Root, TEXT("Dome"), Mount);
	Root->Crack = Piece(Root->Dome, TEXT("Crack"), FVector::ZeroVector);
	Root->Beacon = Piece(Root->Dome, TEXT("Beacon"), Crest->RelativeLocation - Mount);
	Root->Ring = Piece(Root, TEXT("Ring"), {-64.,0.,521.});
	Root->Scribe = Piece(Root->Dome, TEXT("Scribe"), FVector::ZeroVector);
	Root->Base->SetMaterialByName(TEXT("lamp"), Color);
	for (int32 I = 0; I < 6; ++I)
	{
		Root->Steps.Add(Piece(Root, TEXT("Step"), {340. + 46. * I,0.,114. - 18. * I}));
	}
	return Root;
}

void URealmSanctumVisual::Present(int32 Health, int32 MaxHealth, const TArray<FRealmProductionJob>& Jobs)
{
	if (bReleased || CollapseTime >= 0.)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	bDamaged = MaxHealth > 0 && Health <= MaxHealth / 2;
	const auto* Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
	const FName Recruit = Hall ? TEXT("NGT_U02") : Upper ? TEXT("TAI_U02") : TEXT("ARC_U02");
	const int32 Left = Job && Job->Definition == Recruit && Job->Duration > 0 ? Job->Duration - Job->Steps : 100;
	if (Left <= 44)
	{
		CloseStart = -1.;
		Opening = FMath::SmoothStep(0., 16., 44. - Left);
	}
	else if (Opening > 0. && CloseStart < 0.)
	{
		ClosingFrom = Opening;
		CloseStart = Now;
	}
	// This mesh stays local to the producing seat. Only production spawns a selectable unit.
	Preview->SetVisibility(Left <= 28);
	if (Left <= 28)
	{
		const double Travel = FMath::Clamp((28. - Left) / 28., 0., 1.);
		double X = FMath::Lerp(231., Exit.X, Travel);
		// Wait inside the arcade if a visible unit occupies the lane. A completed job
		// still at the head of the queue also means deployment has been deferred.
		constexpr double Hold = 411.;
		if (X > Hold)
		{
			const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
			const auto* Site = CastChecked<ARealmBuilding>(GetOwner());
			const FVector Point = LaunchPoint();
			if (Left <= 0 || Registry->VisibleIds(Site->GetOwnerSeat()).ContainsByPredicate([&](uint32 Id)
			{
				const auto* Other = Registry->Find(Id);
				return Other && Other != Site && FMath::Abs(Other->GetActorLocation().Z - Point.Z) < 150.
					&& FVector::DistSquared2D(Other->GetActorLocation(), Point)
						< FMath::Square(Other->GetPickRadius() + FRealmPlacement::ExitRadius);
			}))
			{
				X = Hold;
			}
		}
		const double Progress = (X - 231.) / (Exit.X - 231.);
		const double Hop = (Upper ? 8. : 29.) * FMath::Abs(FMath::Sin(Progress * 3. * UE_DOUBLE_PI));
		const double Ground = Upper ? FMath::Clamp((586. - X) / 252., 0., 1.) * 120.
			: 124. * (1. - FMath::SmoothStep(335., 608., X));
		if (Hall)
		{
			const double Drift = 1. - FMath::SmoothStep(231., 545., X);
			const double Height = 92. * (1. - FMath::SmoothStep(370., 602., X));
			Preview->SetRelativeLocation({X,48. * Drift,Height + 12. * FMath::Sin(Progress * UE_DOUBLE_PI)});
		}
		else
		{
			Preview->SetRelativeLocation({X,0.,Ground + Hop});
		}
	}
	Animate(Now);
}

void URealmSanctumVisual::Animate(double Time)
{
	const double Fall = CollapseTime < 0. ? 0. : FMath::SmoothStep(0., 1.55, Time - CollapseTime);
	if (CloseStart >= 0.)
	{
		Opening = ClosingFrom * (1. - FMath::SmoothStep(0., .65, Time - CloseStart));
	}
	for (int32 I = 0; I < Doors.Num(); ++I)
	{
		Doors[I]->SetRelativeLocation({314.,(I ? 1. : -1.) * (59. + 122. * Opening),Upper ? 246. : 213.});
	}
	if (Hall)
	{
		AnimateCourt(Time, Fall);
		return;
	}
	if (Upper)
	{
		AnimateMountain(Time, Fall);
		return;
	}
	for (int32 I = 0; I < Steps.Num(); ++I)
	{
		const double Lift = FMath::SmoothStep(0., 1., Opening * 7. - I);
		Steps[I]->SetVisibility(Lift > .05);
		Steps[I]->SetRelativeLocation({340. + 46. * I,0.,108. - 18. * I + 12. * Lift});
	}
	const double Orbit = FMath::Fmod(Time, 40.) * 9.;
	Ring->SetRelativeLocationAndRotation({-64.,0.,521. - 390. * Fall},
		FRotator(0.,Orbit + 35. * Fall,32. * (1. - Fall)));
	Scribe->SetRelativeRotation(FRotator(0.,-Orbit * 2. + 4. * FMath::Sin(Time * 3.),0.));
	Scribe->SetVisibility(CollapseTime < 0.);
	Crack->SetVisibility(bDamaged);
	Dome->SetRelativeLocationAndRotation({-64.,0.,375. - 295. * Fall}, FRotator(-13. * Fall,0.,0.));
	Beacon->SetVisibility(Fall < .4);
	if (Fall > .25 && Base->GetMaterial(Base->GetMaterialIndex(TEXT("lamp"))) != Dark.Get())
	{
		Base->SetMaterialByName(TEXT("lamp"), Dark);
	}
}

void URealmSanctumVisual::AnimateCourt(double Time, double Fall)
{
	const double Turn = .5 + .5 * FMath::Sin(Time * 2.8);
	Page->SetRelativeRotation(FRotator(0.,0.,155. * Turn));
	Keeper->SetRelativeRotation(FRotator(-5. * Turn, 17. * FMath::Sin(Time * 2.8 - .6), 0.));
	Keeper->SetVisibility(CollapseTime < 0.);
	Page->SetVisibility(CollapseTime < 0.);
	Crack->SetVisibility(bDamaged && Fall < .2);
	Glass->SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.01, .2, Fall)));
	Glass->SetVisibility(Fall < .2);
	for (int32 I = 0; I < Arches.Num(); ++I)
	{
		const double Drop = FMath::SmoothStep(.05 + .24 * I, .55 + .24 * I, Fall);
		const double Side = I ? 1. : -1.;
		Arches[I]->SetRelativeLocationAndRotation({-155.,346. * Side,86. - 447. * Drop},
			FRotator(0.,0.,-Side * 14. * Drop));
	}
	const double Sink = FMath::SmoothStep(.51, 1., Fall);
	Hall->SetRelativeLocationAndRotation({-265.,0.,86. - 535. * Sink}, FRotator(-12. * Sink,0.,0.));
	Beacon->SetVisibility(Fall < .78);
}

void URealmSanctumVisual::AnimateMountain(double Time, double Fall)
{
	const double Back = FMath::SmoothStep(.17, 1., Fall);
	const double Front = FMath::SmoothStep(0., .8, Fall);
	Upper->SetRelativeLocationAndRotation({-300. + 125. * Back,0.,200. - 255. * Back}, FRotator(-31. * Back,0.,0.));
	Lower->SetRelativeLocationAndRotation({260. - 92. * Front,0.,120. - 210. * Front}, FRotator(34. * Front,0.,0.));
	for (const auto& Door : Doors)
	{
		Door->SetVisibility(Fall < .15);
	}
	for (int32 I = 0; I < Bells.Num(); ++I)
	{
		Bells[I]->SetRelativeRotation(FRotator(0.,0.,(10. + Opening * 14.) * FMath::Sin(Time * 4. + I)));
	}
	Sweeper->SetRelativeRotation(FRotator(0.,26. * FMath::Sin(Time * 3.),0.));
	Sweeper->SetVisibility(CollapseTime < 0.);
	Thread->SetRelativeLocation({0.,0.,100. + 4. * FMath::Sin(Time * 5.)});
	Thread->SetVisibility(Fall < .06);
	Jade->SetRelativeLocation({0.,0.,73. - 108. * Fall});
	Crack->SetVisibility(bDamaged);
	Beacon->SetVisibility(Fall < .4);
}

void URealmSanctumVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);
	if (bReleased || GetOwner()->IsHidden())
	{
		return;
	}
	if (CollapseTime >= 0. || GetNetMode() == NM_Client)
	{
		Animate(GetWorld()->GetTimeSeconds());
		return;
	}
	const auto* Site = CastChecked<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	const auto* Lines = GetWorld()->GetSubsystem<URealmOrderRouter>()->Production.Get();
	if (Lines && Player && Player->GetSeatId() == Site->GetOwnerSeat())
	{
		Present(Site->GetHealth(), Site->GetMaxHealth(), Lines->GetJobs(Site->GetEntityId()));
	}
	else
	{
		Present(Site->GetHealth(), Site->GetMaxHealth(), {});
	}
}

void URealmSanctumVisual::Extinguish()
{
	if (bReleased || GetOwner()->IsHidden() || !GetWorld()->IsGameWorld())
	{
		return;
	}
	auto* Prop = GetWorld()->SpawnActor<AActor>();
	if (!Prop)
	{
		return;
	}
	auto* Anchor = NewObject<USceneComponent>(Prop);
	Prop->SetRootComponent(Anchor);
	Anchor->RegisterComponent();
	Prop->SetActorTransform(GetOwner()->GetActorTransform());
	Prop->SetActorEnableCollision(false);
	auto* Visual = Assemble(Prop, Team, CastChecked<ARealmBuilding>(GetOwner())->GetDefinitionId());
	if (!Visual)
	{
		Prop->Destroy();
		return;
	}
	Prop->Tags.Add(Hall ? TEXT("NightCourtRemnant") : Upper ? TEXT("MountainGateRemnant") : TEXT("SanctumRemnant"));
	Prop->SetLifeSpan(2.6f);
	Visual->CollapseTime = GetWorld()->GetTimeSeconds();
	Visual->bDamaged = true;
	Visual->Opening = 0.;
	Visual->Animate(Visual->CollapseTime);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
