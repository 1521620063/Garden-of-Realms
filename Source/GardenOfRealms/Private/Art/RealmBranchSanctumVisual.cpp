#include "Art/RealmBranchSanctumVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Civilizations/RealmCivilizationComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmBranchSanctumVisual::URealmBranchSanctumVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmBranchSanctumVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmBranchSanctumVisual>() || Assemble(Site, Color));
}

URealmBranchSanctumVisual* URealmBranchSanctumVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	TArray<FString> Names = {TEXT("Base"),TEXT("Mast"),TEXT("Cord"),TEXT("Banner"),TEXT("Chamber"),
		TEXT("Seal"),TEXT("DoorL"),TEXT("DoorR"),TEXT("DiscL"),TEXT("DiscR")};
	for (int32 I = 0; I < 4; ++I)
	{
		Names.Add(FString::Printf(TEXT("Post%d"),I));
	}
	TMap<FString,UStaticMesh*> Meshes;
	for (const auto& Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Taixu/BranchSanctum/TAI_B10_%s.TAI_B10_%s"), *Name, *Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Mark = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!Mark)
	{
		return nullptr;
	}
	Meshes.Add(TEXT("Mark"),Mark);
	auto* Rig = NewObject<URealmBranchSanctumVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, FVector Pivot, USceneComponent* Parent = nullptr)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent ? Parent : Rig);
		Part->SetRelativeLocation(Pivot);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Branch")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"),FVector::ZeroVector);
	Rig->Base->SetMaterialByName(TEXT("lamp"),Color);
	Rig->Mast = Piece(TEXT("Mast"),{0.,-191.,54.});
	Rig->Cord = Piece(TEXT("Cord"),{0.,-191.,714.});
	Rig->Banner = Piece(TEXT("Banner"),{0.,-191.,691.});
	Rig->Chamber = Piece(TEXT("Chamber"),{151.,52.,54.});
	Rig->Seal = Piece(TEXT("Seal"),Rig->Base->GetSocketTransform(TEXT("Formation"),RTS_Component).GetLocation());
	Rig->Seal->SetVisibility(false);
	for (int32 I = 0; I < 4; ++I)
	{
		Rig->Posts.Add(Piece(FString::Printf(TEXT("Post%d"),I),{I % 2 ? 243. : -243.,I > 1 ? -243. : 243.,54.}));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		const FString Side = I ? TEXT("R") : TEXT("L");
		Rig->Doors.Add(Piece(TEXT("Door") + Side,{61.,52. + (I ? 113. : -113.),72.}));
		Rig->Discs.Add(Piece(TEXT("Disc") + Side,{-94.,55.,54.}));
	}
	auto* Ink = Rig->Base->GetStaticMesh()->GetMaterial(Rig->Base->GetMaterialIndex(TEXT("lamp")));
	Rig->Progress = Piece(TEXT("Mark"),{40.,52.,212.});
	Rig->Progress->ComponentTags.Add(TEXT("BranchProgress"));
	Rig->Progress->SetMaterial(0,Ink);
	Rig->Progress->SetVisibility(false);
	// Draw the sword, shield and spiral in the same plane as the formation disc.
	auto Stroke = [&](int32 Kind, FVector2D A, FVector2D B)
	{
		const FVector2D Mid = (A + B) * .5;
		auto* Bar = Piece(TEXT("Mark"),{Mid.X,Mid.Y,15.},Rig->Seal);
		Bar->ComponentTags.Add(*FString::Printf(TEXT("BranchGlyph%d"),Kind));
		Bar->SetRelativeScale3D({((B - A).Size() + 6.) / 100.,.145,.09});
		Bar->SetRelativeRotation(FRotator(0.,FMath::RadiansToDegrees(FMath::Atan2(B.Y - A.Y,B.X - A.X)),0.));
		Bar->SetMaterial(0,Ink);
		Bar->SetVisibility(false);
		Rig->Glyphs.Add(Bar);
	};
	Stroke(0,{-72.,0.},{75.,0.});
	Stroke(0,{-32.,-40.},{-32.,40.});
	Stroke(0,{48.,-17.},{75.,0.});
	Stroke(0,{48.,17.},{75.,0.});
	const FVector2D Rim[] = {{55.,-52.},{55.,52.},{-12.,52.},{-69.,0.},{-12.,-52.},{55.,-52.}};
	for (int32 I = 1; I < UE_ARRAY_COUNT(Rim); ++I)
	{
		Stroke(1,Rim[I - 1],Rim[I]);
	}
	FVector2D Previous(9.,0.);
	for (int32 I = 1; I <= 16; ++I)
	{
		const double Phase = I * .56;
		const FVector2D End = FVector2D(FMath::Cos(Phase),FMath::Sin(Phase)) * (9. + 4.45 * I);
		Stroke(2,Previous,End);
		Previous = End;
	}
	return Rig;
}

void URealmBranchSanctumVisual::Animate(double Seconds, int32 Health, ERealmFormationKind Formation, int32 Remaining)
{
	// Keep a slow first frame from consuming the entire construction sequence.
	const bool bActive = Formation != ERealmFormationKind::None;
	Age += Age < 2.4 ? FMath::Min(Seconds,.085) : Seconds;
	if (bActive || Remaining != 0)
	{
		Age = FMath::Max(Age,2.4);
	}
	const double Built = Age;
	for (int32 I = 0; I < Posts.Num(); ++I)
	{
		const double Rise = FMath::SmoothStep(.08 * I,.44 + .08 * I,Built);
		Posts[I]->SetRelativeScale3D({1.,1.,FMath::Max(.01,Rise)});
	}
	const double Unfold = FMath::SmoothStep(.76,1.22,Built);
	const double Room = FMath::SmoothStep(1.22,1.9,Built);
	const double Hoist = FMath::SmoothStep(.62,1.61,Built);
	Mast->SetRelativeScale3D({1.,1.,FMath::Max(.01,Hoist)});
	Chamber->SetRelativeScale3D({1.,1.,FMath::Max(.01,Room)});
	Chamber->SetVisibility(Room > 0.);
	const double Sweep = FMath::UnwindDegrees(Age * 31.);
	const double Cloth = FMath::Max(.01,FMath::SmoothStep(1.61,2.16,Built));
	for (auto* Part : {Banner.Get(),Cord.Get()})
	{
		Part->SetVisibility(Cloth > .01);
		Part->SetRelativeRotation(FRotator(0.,Sweep,0.));
		Part->SetRelativeScale3D({1.,Cloth,1.});
	}
	// A negative timer means the disciple is waiting for a legal exit.
	Closure = FMath::FInterpConstantTo(Closure,Remaining ? 1. : 0.,Seconds,2.5);
	const double Closed = FMath::SmoothStep(0.,1.,Closure);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Doors[I]->SetVisibility(Room > 0.);
		Doors[I]->SetRelativeLocation({61.,52. + Side * (113. - 54. * Closed),54. + 18. * Room});
		Doors[I]->SetRelativeScale3D({1.,.09 + .91 * Closed,FMath::Max(.01,Room)});
		Discs[I]->SetVisibility(Unfold > 0.);
		Discs[I]->SetRelativeScale3D({1.,FMath::Max(.01,Unfold),1.});
		Discs[I]->SetRelativeRotation(FRotator(0.,0.,I && Health < 725 ? 11. : 0.));
	}
	InitialSteps = Remaining ? FMath::Max(InitialSteps,Remaining) : 0;
	const double Fraction = Remaining < 0 ? 1. : 1. - double(Remaining) / FMath::Max(1,InitialSteps);
	Progress->SetVisibility(Remaining != 0);
	Progress->SetRelativeLocation({40.,-45. + 97. * Fraction,212.});
	Progress->SetRelativeScale3D({.1,FMath::Max(.02,1.94 * Fraction),.16});
	const double Speed = Formation == ERealmFormationKind::Sword ? 64. :
		Formation == ERealmFormationKind::Defense ? -32. : 38.;
	Angle = bActive ? FMath::UnwindDegrees(Angle + Seconds * Speed) : 0.;
	Seal->SetVisibility(bActive);
	Seal->SetRelativeRotation(FRotator(0.,Angle,0.));
	const FName Glyph = Formation == ERealmFormationKind::Sword ? TEXT("BranchGlyph0") :
		Formation == ERealmFormationKind::Defense ? TEXT("BranchGlyph1") : TEXT("BranchGlyph2");
	for (auto& Bar : Glyphs)
	{
		Bar->SetVisibility(bActive && Bar->ComponentHasTag(Glyph));
	}
}

void URealmBranchSanctumVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double T = FMath::Min(1.,Fall / 1.1);
	const double Split = FMath::SmoothStep(.12,.76,Fall);
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Discs[I]->SetRelativeLocationAndRotation({-94.,55. + Side * 78. * Split,54. + 48. * FMath::Sin(UE_DOUBLE_PI * Split)},
			FRotator(0.,Side * 22. * Split,-Side * 38. * Split));
		Doors[I]->SetVisibility(false);
	}
	for (auto* Part : {Banner.Get(),Cord.Get()})
	{
		const double Height = Part == Cord.Get() ? 714. : 691.;
		Part->SetRelativeLocationAndRotation({-140. * T,-191. + 106. * T,Height - 579. * T * T},
			FRotator(74. * T,Angle + 42. * T,0.));
	}
	Mast->SetRelativeRotation(FRotator(-38. * Split,0.,0.));
	Chamber->SetRelativeScale3D({1.,1.,1. - .78 * Split});
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.11,1.69,Fall)));
}

void URealmBranchSanctumVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds,Tick,Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const uint32 Id = Site->GetEntityId();
	const bool bOwner = Site->GetOwnerSeat() == Player->GetSeatId();
	int32 Health = Site->GetHealth();
	int32 Remaining = 0;
	auto Formation = ERealmFormationKind::None;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Civ = GetWorld()->GetSubsystem<URealmOrderRouter>()->Civilization.Get();
		if (bOwner && Civ)
		{
			Formation = Civ->Cultivation.Formation(Id);
			Remaining = Civ->Cultivation.Remaining(Id);
		}
	}
	else
	{
		const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			return;
		}
		Health = Row->Health;
		if (bOwner)
		{
			Formation = static_cast<ERealmFormationKind>(Row->Formation);
			Remaining = Row->RetreatSteps;
		}
	}
	Animate(Seconds,Health,Formation,Remaining);
}

void URealmBranchSanctumVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Site || Site->IsHidden() || !Player || !Site->IsVisibleTo(Player->GetSeatId()))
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
	Shell->SetActorTransform(Site->GetActorTransform());
	Shell->SetActorEnableCollision(false);
	auto* Rig = Assemble(Shell, Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite"))));
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Angle = Cord->GetRelativeRotation().Yaw;
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("BranchRemnant"));
	Shell->SetLifeSpan(1.75f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
