#include "Art/RealmMemoryGalleryVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmMemoryGalleryVisual::URealmMemoryGalleryVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmMemoryGalleryVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmMemoryGalleryVisual>() || Assemble(Site, Color));
}

URealmMemoryGalleryVisual* URealmMemoryGalleryVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Arch1"), TEXT("Arch2"), TEXT("Arch3"), TEXT("Arch4"), TEXT("Arch5"),
		TEXT("Light1"), TEXT("Light2"), TEXT("Light3"), TEXT("Light4"), TEXT("Light5"),
		TEXT("Scroll"), TEXT("Roller"), TEXT("Seal")
	};
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/MemoryGallery/NGT_B06_%s.NGT_B06_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (!Meshes.IsEmpty() && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name)))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	if (!Meshes.FindChecked(TEXT("Base"))->FindSocket(TEXT("Lab")))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmMemoryGalleryVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Mount = [&](const TCHAR* Name)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		if (Rig->Base)
		{
			const FVector Pivot = Rig->Base->GetSocketTransform(Name, RTS_Component).GetLocation();
			Part->SetRelativeLocation(Pivot);
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("MemoryGallery")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Mount(TEXT("Base"));
	Rig->Base->SetMaterialByName(TEXT("lamp"), Color);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		Rig->Arches.Add(Mount(Names[Index + 1]));
		Rig->Lights.Add(Mount(Names[Index + 6]));
	}
	Rig->Scroll = Mount(TEXT("Scroll"));
	Rig->Roller = Mount(TEXT("Roller"));
	Rig->Seal = Mount(TEXT("Seal"));
	Rig->Start = Rig->Scroll->GetRelativeLocation();
	Rig->End = Rig->Roller->GetRelativeLocation();
	Rig->Lab = Rig->Base->GetSocketTransform(TEXT("Lab"), RTS_Component).GetLocation();
	Rig->SetScroll(0.);
	return Rig;
}

void URealmMemoryGalleryVisual::SetScroll(double Progress, double StampTime)
{
	const bool bOpen = Progress > 0.;
	Scroll->SetVisibility(bOpen);
	Roller->SetVisibility(bOpen);
	Seal->SetVisibility(bOpen && StampTime >= 0. && StampTime < .70);
	if (bOpen)
	{
		Scroll->SetRelativeScale3D({1., Progress, 1.});
		Roller->SetRelativeLocation(FMath::Lerp(Start, End, Progress));
		if (Seal->IsVisible())
		{
			const double Drop = FMath::SmoothStep(0., .25, StampTime);
			Seal->SetRelativeLocation(Lab + FVector::UpVector * (76. * (1. - Drop)));
		}
	}
}

void URealmMemoryGalleryVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = GetWorld()->GetFirstPlayerController<ARealmPlayerController>();
	if (!Site || !Player || bReleased || Site->IsHidden())
	{
		Study = NAME_None;
		Stamp = -1.;
		SetScroll(0.);
		return;
	}
	const uint8 Seat = Player->GetSeatId();
	const bool bOwner = Site->GetOwnerSeat() == Seat;
	const uint32 Id = Site->GetEntityId();
	const FRealmProductionJob* Job = nullptr;
	int32 Health = Site->GetHealth();
	int32 Tier = 0;
	bool bLearned = false;
	if (GetNetMode() == NM_Standalone)
	{
		if (const auto* Lines = bOwner ? Player->GetProduction() : nullptr)
		{
			const auto& Jobs = Lines->GetJobs(Id);
			Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
			Tier = Lines->Age(Seat);
			bLearned = !Study.IsNone() && Lines->HasTechnology(Seat, Study);
		}
	}
	else
	{
		const auto& View = Player->BattleView();
		const auto* Row = View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id && !Item.bRemembered; });
		if (!Row)
		{
			Study = NAME_None;
			Stamp = -1.;
			SetScroll(0.);
			return;
		}
		Health = Row->Health;
		if (bOwner)
		{
			Job = Row->Jobs.IsEmpty() ? nullptr : &Row->Jobs[0];
			Tier = View.Age;
			bLearned = !Study.IsNone() && View.Technologies.Contains(Study);
		}
	}

	Age += Seconds;
	Shake = Health < LastHealth ? .55 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	for (int32 Index = 0; Index < Arches.Num(); ++Index)
	{
		const double Rise = bOwner ? FMath::SmoothStep(0., .78, Age - .18 * Index) : 1.;
		Arches[Index]->SetRelativeScale3D({1., 1., FMath::Max(.001, Rise)});
		Arches[Index]->SetRelativeRotation(FRotator(0., 0., 10. * Shake * FMath::Cos(35. * Shake - Index)));
		const double Pulse = .5 + .5 * FMath::Cos(UE_TWO_PI * (Age / 2.5 - Index / 5.));
		Lights[Index]->SetVisibility(Rise >= 1.);
		Lights[Index]->SetRelativeScale3D(FVector(.35 + .85 * Pulse * Pulse));
	}

	// A disappearing order is also possible on cancellation. Only a newly learned
	// technology or a confirmed age change can close the register with a seal.
	if (Stamp >= 0.)
	{
		Stamp += Seconds;
		if (Stamp >= 1.20)
		{
			Stamp = -1.;
		}
	}
	const FName Next = Job ? Job->Definition : NAME_None;
	if (bOwner && Study != Next && (bLearned || (Study == TEXT("Age2") && Tier >= 2) || (Study == TEXT("Age3") && Tier >= 3)))
	{
		Stamp = 0.;
	}
	Study = Next;
	if (!bOwner)
	{
		Stamp = -1.;
	}
	if (Stamp >= 0.)
	{
		SetScroll(1. - FMath::SmoothStep(.70, 1.20, Stamp), Stamp);
	}
	else
	{
		SetScroll(Job ? FMath::Clamp(double(Job->Steps) / FMath::Max(1, Job->Duration), .01, 1.) : 0.);
	}
}

void URealmMemoryGalleryVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Crack = FMath::SmoothStep(0., .50, Fall);
	const double Falloff = FMath::SmoothStep(.21, 1.13, Fall);
	for (int32 Index = 0; Index < Arches.Num(); ++Index)
	{
		const double Side = Index % 2 ? 1. : -1.;
		const double Offset = Index - 2.;
		const double Drop = FMath::SmoothStep(.13 + Index * .05, .84 + Index * .05, Fall);
		const FVector Pivot(128. + Side * 63. * Crack, (136. + 42. * Crack) * Offset, 24. - 72. * Drop);
		Arches[Index]->SetRelativeLocationAndRotation(Pivot, FRotator(17. * Drop, 12. * Side * Crack, 51. * Side * Drop));
		Arches[Index]->SetRelativeScale3D({1., 1., 1. - .47 * Falloff});
		Lights[Index]->SetVisibility(Fall < .14 * Index);
	}
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.20, 1.75, Fall)));
}

void URealmMemoryGalleryVisual::Wreck()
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
	for (int32 Index = 0; Index < Lights.Num(); ++Index)
	{
		Rig->Lights[Index]->SetRelativeScale3D(Lights[Index]->GetRelativeScale3D());
	}
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("MemoryGalleryRemnant"));
	Shell->SetLifeSpan(1.85f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
