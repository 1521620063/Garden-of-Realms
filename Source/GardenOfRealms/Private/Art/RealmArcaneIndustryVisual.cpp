#include "Art/RealmArcaneIndustryVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
// The gameplay camera looks along +X. Tilt the reading face toward the viewer and
// spin about its local Y axis so the pages remain readable throughout a turn.
FQuat BookFacing(double Angle, double Fall)
{
	return FRotator(0., 72., -29. - 49. * Fall).Quaternion()
		* FRotator(Angle, 0., 0.).Quaternion();
}
}

URealmArcaneIndustryVisual::URealmArcaneIndustryVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmArcaneIndustryVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmArcaneIndustryVisual>()
			|| Assemble(Site, Color, Site->GetDefinitionId() == TEXT("ARC_B06")));
}

URealmArcaneIndustryVisual* URealmArcaneIndustryVisual::Assemble(AActor* Owner, UMaterialInterface* Color, bool bArchive)
{
	const FString Folder = bArchive ? TEXT("ArchiveHall") : TEXT("GolemWorks");
	const FString Prefix = bArchive ? TEXT("ARC_B06_") : TEXT("ARC_B07_");
	TArray<FString> Names = {TEXT("Base")};
	if (bArchive)
	{
		Names.Append({TEXT("Wheel"), TEXT("Roof"), TEXT("Bookmark"), TEXT("PageL"), TEXT("PageR"), TEXT("Crack")});
		for (int32 I = 0; I < 8; ++I)
		{
			Names.Add(FString::Printf(TEXT("Shelf%d"), I));
		}
	}
	else
	{
		Names.Append({TEXT("Hoop"), TEXT("Block"), TEXT("FrameL"), TEXT("FrameR"),
			TEXT("HandL"), TEXT("HandR"), TEXT("GateL"), TEXT("GateR")});
	}
	TMap<FString, UStaticMesh*> Meshes;
	for (const FString& Name : Names)
	{
		const FString Key = Prefix + Name;
		const FString Path = Name == TEXT("Crack") ? TEXT("/Game/Civilizations/Arcane/Healer/ARC_U09_Link.ARC_U09_Link")
			: TEXT("/Game/Civilizations/Arcane/") + Folder + TEXT("/") + Key + TEXT(".") + Key;
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmArcaneIndustryVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, USceneComponent* Parent, FVector Offset)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation(Offset);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(Folder + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), Rig, FVector::ZeroVector);
	if (bArchive)
	{
		Rig->Roof = Piece(TEXT("Roof"), Rig, {0.,0.,342.});
		Rig->Wheel = Piece(TEXT("Wheel"), Rig, Rig->Base->GetSocketTransform(TEXT("Lab"), RTS_Component).GetLocation());
		Rig->Wheel->SetRelativeRotation(BookFacing(0., 0.));
		Rig->Bookmark = Piece(TEXT("Bookmark"), Rig->Wheel, {0.,53.,200.});
		Rig->Bookmark->SetVisibility(false);
		Rig->Pages.Add(Piece(TEXT("PageL"), Rig->Wheel, {0.,47.,228.}));
		Rig->Pages.Add(Piece(TEXT("PageR"), Rig->Wheel, {0.,47.,228.}));
		auto* Dark = Rig->Base->GetMaterial(Rig->Base->GetMaterialIndex(TEXT("indigo")));
		for (int32 I = 0; I < 8; ++I)
		{
			const FRotator Bearing(0., -45. * I, 0.);
			Rig->Shelves.Add(Piece(FString::Printf(TEXT("Shelf%d"), I), Rig, Bearing.RotateVector({247.,0.,80.})));
			if (I % 2 == 0)
			{
				// Two connected dark strokes on the annular roof. The reusable link is 100 cm long.
				const FVector Line[] = {{349.,42.,19.}, {312.,19.,19.}, {283.,35.,19.}};
				for (int32 J = 0; J < 2; ++J)
				{
					auto* Crack = Piece(TEXT("Crack"), Rig->Roof, Bearing.RotateVector(Line[J]));
					const FVector Span = Bearing.RotateVector(Line[J + 1] - Line[J]);
					Crack->SetRelativeRotation(Span.Rotation());
					Crack->SetRelativeScale3D({Span.Size() / 100., 3., 2.});
					Crack->SetMaterial(0, Dark);
					Crack->SetVisibility(false);
					Rig->Cracks.Add(Crack);
				}
			}
		}
	}
	else
	{
		// Swivel the assembly only. The base, doors and deployment point keep their world alignment.
		auto* Axle = NewObject<USceneComponent>(Owner);
		Axle->SetupAttachment(Rig);
		Axle->SetRelativeRotation(FRotator(0., 62., 0.));
		Axle->RegisterComponent();
		Rig->Hoop = Piece(TEXT("Hoop"), Axle, {0.,0.,761.});
		Rig->Block = Piece(TEXT("Block"), Axle, {0.,0.,530.});
		for (const int32 Sign : {-1, 1})
		{
			const FString Side = Sign < 0 ? TEXT("L") : TEXT("R");
			Rig->Frames.Add(Piece(TEXT("Frame") + Side, Axle, {Sign*366.,0.,54.}));
			Rig->Hands.Add(Piece(TEXT("Hand") + Side, Axle, {Sign*366.,149.,530.}));
			Rig->Gates.Add(Piece(TEXT("Gate") + Side, Rig, {Sign*82.,202.,164.}));
		}
	}
	return Rig;
}

void URealmArcaneIndustryVisual::Read(double Seconds, const FRealmProductionJob* Job, int32 Age, bool bLearned, bool bDamaged)
{
	const bool bFalling = Fall >= 0.;
	if (!bFalling)
	{
		Signal = FMath::Max(0., Signal - Seconds);
		if (ActiveJob && (!Job || ActiveJob != Job->Id))
		{
			const bool bUpgrade = Study == TEXT("Age2") || Study == TEXT("Age3");
			if (bUpgrade ? Age > PreviousAge : bLearned)
			{
				Signal = 2.1;
			}
		}
		// Only new simulation work turns the loaded wheel, including on a paused or replicated queue.
		if (Job)
		{
			const int32 Delta = ActiveJob == Job->Id ? FMath::Max(0, Job->Steps - PreviousSteps) : 0;
			Angle = FMath::Fmod(Angle + 3.6 * Delta, 360.);
		}
		else
		{
			Angle = FMath::Fmod(Angle + Seconds * 8., 360.);
		}
		PreviousAge = Age;
		ActiveJob = Job ? Job->Id : 0;
		PreviousSteps = Job ? Job->Steps : 0;
		Study = Job ? Job->Definition : NAME_None;
	}
	const double Close = FMath::SmoothStep(0., .68, Fall);
	const double Drop = FMath::SmoothStep(.35, 1.18, Fall);
	for (int32 I = 0; I < Shelves.Num(); ++I)
	{
		const double Rise = FMath::SmoothStep(.1 * I, .52 + .1 * I, Clock);
		Shelves[I]->SetRelativeScale3D({1.,1.,.02 + .98 * Rise * (1. - .81 * Drop)});
	}
	const double Cover = FMath::SmoothStep(.8, 1.54, Clock);
	Roof->SetRelativeLocation({0.,0.,342. + 143. * (1. - Cover) - 205. * Drop});
	Roof->SetRelativeScale3D(FVector(.06 + .94 * Cover));
	Roof->SetRelativeRotation(FRotator(Drop * 19., 40. * (1. - Cover), bDamaged ? 3. : 0.));
	for (auto& Crack : Cracks)
	{
		Crack->SetVisibility(bDamaged);
	}
	const double Lift = FMath::SmoothStep(.97, 1.85, Clock);
	const double Scale = .04 + .96 * Lift;
	Wheel->SetRelativeLocation({0.,0.,588. - 211. * (1. - Lift) - Drop * 332.});
	Wheel->SetRelativeRotation(BookFacing(Angle, Drop));
	Wheel->SetRelativeScale3D({Scale * (1. - .85 * Close), Scale, Scale});
	const double Fold = bFalling ? 78. * Close : 11. + 11. * FMath::Sin(FMath::DegreesToRadians(Angle * 8.));
	Pages[0]->SetRelativeRotation(FRotator(0., -Fold, 0.));
	Pages[1]->SetRelativeRotation(FRotator(0., Fold, 0.));
	Bookmark->SetVisibility(!bFalling && Signal > 0.);
	const double Length = FMath::SmoothStep(0., .35, 2.1 - Signal) * FMath::SmoothStep(0., .32, Signal);
	Bookmark->SetRelativeScale3D({1.,1.,.01 + Length});
}

void URealmArcaneIndustryVisual::Forge(double Seconds, const FRealmProductionJob* Job, bool bDamaged)
{
	const double Rise = FMath::SmoothStep(0., 1.1, Clock);
	const double Lock = FMath::SmoothStep(.62, 1.65, Clock);
	const double Dislodge = FMath::SmoothStep(.03, 1.05, Fall);
	const double Drop = FMath::SmoothStep(.09, 1.14, Fall);
	if (Job && Job->Duration > 0)
	{
		const double Left = FMath::Max(0, Job->Duration - Job->Steps);
		const double Progress = FMath::Clamp(double(Job->Steps) / Job->Duration, 0., 1.);
		Grip = FMath::SmoothStep(0., .38, Progress) * FMath::SmoothStep(16., 54., Left);
		Opening = FMath::SmoothStep(0., 27., 50. - Left);
	}
	else
	{
		Grip = FMath::Max(0., Grip - Seconds * 2.);
		Opening = FMath::Max(0., Opening - Seconds * 2.5);
	}
	const double Lean = bDamaged ? 7. : 0.;
	Hoop->SetRelativeLocationAndRotation({0.,170. * Dislodge,761. - 290. * (1. - Lock) - 466. * Dislodge},
		FRotator(Lean + 24. * Dislodge, 90. * (1. - Lock), 86. * Dislodge));
	Hoop->SetRelativeScale3D(FVector(.02 + .98 * Lock));
	Block->SetRelativeLocationAndRotation({0., 38. * Grip, 530. + 14. * FMath::Sin(Clock * 2.3) * (1. - Grip) - 137. * Drop},
		FRotator(0., Clock * 24., Drop * 61.));
	Block->SetRelativeScale3D(FVector(.01 + .99 * Lock * (1. - .72 * Opening)));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Frames[I]->SetRelativeScale3D({1.,1.,.04 + .96 * Rise * (1. - .68 * Drop)});
		Frames[I]->SetRelativeRotation(FRotator(Side * (Lean + 22. * Drop),0.,0.));
		const double Scatter = FMath::Clamp((Fall - I * .12) / 1.07, 0., 1.);
		Hands[I]->SetRelativeLocationAndRotation({Side * (366. - 48. * Grip + 91. * Scatter),
			149. - 62. * Grip + 214. * Scatter, 54. + 476. * Rise + 54. * Scatter - 456. * Scatter * Scatter},
			FRotator(Side * (Lean + 46. * Scatter), Side * (12. * Grip - 66. * Scatter), Scatter * 84.));
		Hands[I]->SetRelativeScale3D(FVector(.02 + .98 * Rise));
		Gates[I]->SetRelativeLocation({Side * (82. + 160. * Opening),202.,164.});
	}
}

void URealmArcaneIndustryVisual::TickComponent(float Seconds, ELevelTick TickType, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, TickType, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		if (Wheel)
		{
			Read(Seconds, nullptr, 0, false, true);
		}
		else
		{
			Forge(Seconds, nullptr, true);
		}
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.18, 1.68, Fall)));
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const uint32 Id = Site->GetEntityId();
	const uint8 Seat = Player->GetSeatId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	const FRealmProductionJob* Job = nullptr;
	bool bDamaged = Site->GetHealth() < Site->GetMaxHealth();
	bool bLearned = false;
	int32 Age = 0;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		if (Lines)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
			Age = Lines->Age(Seat);
			bLearned = ActiveJob && Lines->HasTechnology(Seat, Study);
		}
	}
	else
	{
		const auto& View = Player->BattleView();
		const auto* Row = View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			return;
		}
		bDamaged = Row->Health < Row->MaxHealth;
		if (bOwner)
		{
			Job = Row->Jobs.IsEmpty() ? nullptr : &Row->Jobs[0];
			Age = View.Age;
			bLearned = ActiveJob && View.Technologies.Contains(Study);
		}
	}
	Clock = bOwner ? Clock + Seconds : FMath::Max(Clock + Seconds, 1.85);
	if (Wheel)
	{
		Read(Seconds, Job, Age, bLearned, bDamaged);
	}
	else
	{
		Forge(Seconds, Job, bDamaged);
	}
}

void URealmArcaneIndustryVisual::Wreck()
{
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bReleased || !Site || !Player || Site->IsHidden() || !Site->IsVisibleTo(Player->GetSeatId()))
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
	auto* Dark = Base->GetMaterial(Base->GetMaterialIndex(TEXT("indigo")));
	auto* Rig = Assemble(Shell, Dark, Wheel != nullptr);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Clock = Clock;
	Rig->Angle = Angle;
	Rig->Opening = Opening;
	Rig->Grip = Grip;
	Rig->Fall = 0.;
	Shell->Tags.Add(Wheel ? TEXT("ArchiveHallRemnant") : TEXT("GolemWorksRemnant"));
	Shell->SetLifeSpan(1.8f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
