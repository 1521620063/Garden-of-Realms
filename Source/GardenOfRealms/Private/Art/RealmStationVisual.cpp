#include "Art/RealmStationVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"

URealmStationVisual::URealmStationVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmStationVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	if (!Site || Site->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	if (Site->FindComponentByClass<URealmStationVisual>())
	{
		return true;
	}
	auto* Visual = Assemble(Site, Color);
	if (Visual)
	{
		Visual->Present(Site->GetHealth(), Site->GetMaxHealth(), {});
	}
	return Visual != nullptr;
}

URealmStationVisual* URealmStationVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_B01_Mesh.FED_B01_Mesh"));
	const auto* Gate = Hull ? Hull->FindSocket(TEXT("Exit")) : nullptr;
	const auto* Crest = Hull ? Hull->FindSocket(TEXT("Beacon")) : nullptr;
	const auto* Dish = Hull ? Hull->FindSocket(TEXT("Antenna")) : nullptr;
	auto* Car = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Federation/FED_U02_Mesh.FED_U02_Mesh"));
	if (!Gate || !Crest || !Dish || !Car)
	{
		return nullptr;
	}
	TMap<FName, UStaticMesh*> Assets;
	for (const TCHAR* Name : {TEXT("Base"), TEXT("Cabin"), TEXT("Arm"), TEXT("Signal"), TEXT("Beacon"), TEXT("Antenna")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Federation/Station/FED_B01_%s.FED_B01_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	Assets.Add(TEXT("Scout"), Car);
	auto* Root = NewObject<URealmStationVisual>(Owner);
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
		Mesh->ComponentTags.Add(FName(*(FString(TEXT("Station")) + Name)));
		Mesh->SetRelativeLocation(Location);
		Mesh->RegisterComponent();
		return Mesh;
	};
	const FVector Mount(-72.,0.,358.);
	Root->Base = Piece(Root, TEXT("Base"), FVector::ZeroVector);
	Root->Dark = Root->Base->GetMaterial(Root->Base->GetMaterialIndex(TEXT("graphite")));
	Root->Cabin = Piece(Root, TEXT("Cabin"), Mount);
	Root->Beacon = Piece(Root->Cabin, TEXT("Beacon"), Crest->RelativeLocation - Mount);
	Root->Antenna = Piece(Root->Cabin, TEXT("Antenna"), Dish->RelativeLocation - Mount);
	Root->Scout = Piece(Root, TEXT("Scout"), FVector::ZeroVector);
	Root->Scout->SetVisibility(false);
	Root->Scout->SetMaterialByName(TEXT("lamp"), Color);
	Root->Cabin->SetMaterialByName(TEXT("lamp"), Color);
	Root->Base->SetMaterialByName(TEXT("lamp"), Color);
	for (double Side : {-1., 1.})
	{
		auto* Arm = Piece(Root, TEXT("Arm"), {455., Side * 200., 172.});
		Arm->SetRelativeScale3D({1., -Side, 1.});
		Root->Arms.Add(Arm);
	}
	for (int32 I = 0; I < 3; ++I)
	{
		for (double Side : {-1., 1.})
		{
			Root->Signals.Add(Piece(Root, TEXT("Signal"), {498. - 104. * I, Side * 154., 32.}));
		}
	}
	return Root;
}

void URealmStationVisual::Present(int32 Health, int32 MaxHealth, const TArray<FRealmProductionJob>& Jobs)
{
	if (bReleased || CollapseTime >= 0.)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	Broken = MaxHealth > 0 ? FMath::Clamp(3 - FMath::CeilToInt(3. * Health / MaxHealth), 0, 3) : 0;
	const auto* Job = Jobs.IsEmpty() ? nullptr : &Jobs[0];
	const int32 Left = Job && Job->Definition == TEXT("FED_U02") && Job->Duration > 0 ? Job->Duration - Job->Steps : 100;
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
	// This mesh stays local to the producing seat. Only production spawns a selectable scout.
	Scout->SetVisibility(Left <= 28);
	if (Left <= 28)
	{
		const double Travel = FMath::Clamp((28. - Left) / 28., 0., 1.);
		double X = FMath::Lerp(-130., Exit.X, Travel);
		// Wait behind the arms if a visible unit occupies the lane. A completed job
		// still at the head of the queue also means deployment has been deferred.
		constexpr double Hold = 282.;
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
		Scout->SetRelativeLocation({X,0.,32. * (1. - FMath::SmoothStep(520., 740., X))});
	}
	Animate(Now);
}

void URealmStationVisual::Animate(double Time)
{
	const double Fall = CollapseTime < 0. ? 0. : FMath::SmoothStep(0., 1.55, Time - CollapseTime);
	if (CloseStart >= 0.)
	{
		Opening = ClosingFrom * (1. - FMath::SmoothStep(0., .65, Time - CloseStart));
	}
	for (int32 I = 0; I < Arms.Num(); ++I)
	{
		Arms[I]->SetRelativeRotation(FRotator(0.,0.,(I ? 1. : -1.) * Opening * 87.));
	}
	for (int32 I = 0; I < Signals.Num(); ++I)
	{
		const bool bLit = I / 2 >= Broken && Fall < .1 && (Opening > .5 || (I + FMath::FloorToInt(Time * 2.)) % 2 == 0);
		Signals[I]->SetVisibility(bLit);
	}
	Antenna->SetRelativeRotation(FRotator(-62. * Fall, 46. * FMath::Sin(Time * 1.4), 0.));
	Cabin->SetRelativeLocationAndRotation({-72.,0.,358. - 252. * Fall}, FRotator(0.,0.,-8. * Fall));
	Beacon->SetVisibility(Fall < .55);
	if (Fall > .25 && Cabin->GetMaterial(Cabin->GetMaterialIndex(TEXT("lamp"))) != Dark.Get())
	{
		Cabin->SetMaterialByName(TEXT("lamp"), Dark);
		Base->SetMaterialByName(TEXT("lamp"), Dark);
	}
}

void URealmStationVisual::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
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

void URealmStationVisual::Extinguish()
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
	auto* Visual = Assemble(Prop, Team);
	if (!Visual)
	{
		Prop->Destroy();
		return;
	}
	Prop->Tags.Add(TEXT("StationRemnant"));
	Prop->SetLifeSpan(2.6f);
	Visual->CollapseTime = GetWorld()->GetTimeSeconds();
	Visual->Broken = Broken;
	Visual->Opening = Opening;
	Visual->Animate(Visual->CollapseTime);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
