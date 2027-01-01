#include "Art/RealmNetherSteleVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

URealmNetherSteleVisual::URealmNetherSteleVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmNetherSteleVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmNetherSteleVisual>() || Assemble(Site, Color));
}

URealmNetherSteleVisual* URealmNetherSteleVisual::Assemble(AActor* Owner, UMaterialInterface* Color)
{
	const TCHAR* const Names[] = {
		TEXT("Base"), TEXT("Stone"), TEXT("WingL"), TEXT("WingR"), TEXT("Head"), TEXT("Mirror"),
		TEXT("Light"), TEXT("RibbonL"), TEXT("RibbonR"), TEXT("BorderL"), TEXT("BorderR")
	};
	TMap<FName, UStaticMesh*> Meshes;
	for (const auto* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/EternalNight/NetherStele/NGT_B10_%s.NGT_B10_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (!Meshes.IsEmpty() && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name)))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmNetherSteleVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Mount = [&](const TCHAR* Name)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		if (Rig->Base)
		{
			Part->SetRelativeLocation(Rig->Base->GetSocketTransform(Name, RTS_Component).GetLocation());
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("NetherStele")) + Name)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Mount(TEXT("Base"));
	Rig->Base->SetMaterialByName(TEXT("lamp"), Color);
	Rig->Stone = Mount(TEXT("Stone"));
	Rig->WingL = Mount(TEXT("WingL"));
	Rig->WingR = Mount(TEXT("WingR"));
	Rig->Head = Mount(TEXT("Head"));
	Rig->Mirror = Mount(TEXT("Mirror"));
	Rig->Light = Mount(TEXT("Light"));
	Rig->RibbonL = Mount(TEXT("RibbonL"));
	Rig->RibbonR = Mount(TEXT("RibbonR"));
	Rig->BorderL = Mount(TEXT("BorderL"));
	Rig->BorderR = Mount(TEXT("BorderR"));
	Rig->SetBorder(false, 0.);
	return Rig;
}

void URealmNetherSteleVisual::SetBorder(bool bSelected, double Seconds)
{
	// A local highlight inside the base. Neither placement nor detection uses this scale.
	Spread = bSelected ? FMath::Min(1., Spread + Seconds / .45) : 0.;
	const double Scale = .15 + .85 * FMath::SmoothStep(0., 1., Spread);
	for (auto* Border : {BorderL.Get(), BorderR.Get()})
	{
		Border->SetVisibility(bSelected);
		Border->SetRelativeScale3D({Scale, Scale, 1.});
	}
}

void URealmNetherSteleVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
		return;
	}
	const auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || !Site->IsVisibleTo(Player->GetSeatId()) || bReleased)
	{
		SetBorder(false, 0.);
		LastHealth = 0;
		return;
	}
	const uint32 Id = Site->GetEntityId();
	int32 Health = Site->GetHealth();
	if (GetNetMode() != NM_Standalone)
	{
		const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			SetBorder(false, 0.);
			LastHealth = 0;
			return;
		}
		Health = Row->Health;
	}
	const bool bOwner = Player->GetSeatId() == Site->GetOwnerSeat();
	SetBorder(bOwner && Player->GetSelectedIds().Contains(Id), Seconds);
	Age = FMath::Max(Age + Seconds, bOwner ? 0. : 1.8);
	Shake = Health < LastHealth ? .55 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;

	const double Rise = .04 + .96 * FMath::SmoothStep(0., 1., Age);
	const double Wings = .04 + .96 * FMath::SmoothStep(1., 1.8, Age);
	const double Kick = 7. * Shake * FMath::Sin(32. * Shake);
	Stone->SetRelativeScale3D({1., 1., Rise});
	Stone->SetRelativeRotation(FRotator(0., 0., Kick));
	WingL->SetRelativeScale3D({1., 1., Wings});
	WingR->SetRelativeScale3D(WingL->GetRelativeScale3D());

	// Carry the crown with the shaft while the lens keeps its original proportions.
	const FTransform Shaft = Stone->GetRelativeTransform();
	const FVector Top = Shaft.TransformPosition({0., 0., 434.});
	const FQuat Tilt = Shaft.GetRotation();
	Head->SetRelativeLocationAndRotation(Top, Tilt);
	const FVector Sensor = Top + Tilt.RotateVector({0., 0., 118.});
	const FQuat Yaw = FRotator(0., Age * 57., 0.).Quaternion();
	Mirror->SetRelativeLocationAndRotation(Sensor, Tilt * Yaw);
	Light->SetRelativeLocationAndRotation(Sensor, Tilt * Yaw);
	const double Swing = 6. * FMath::Sin(3.4 * Age) + 5. * Kick;
	RibbonL->SetVisibility(Age >= 1.);
	RibbonR->SetVisibility(Age >= 1.);
	RibbonL->SetRelativeLocationAndRotation(Shaft.TransformPosition({-76., -113., 371.}), FRotator(0., 0., Swing));
	RibbonR->SetRelativeLocationAndRotation(Shaft.TransformPosition({-76., 113., 371.}), FRotator(0., 0., -Swing));
}

void URealmNetherSteleVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double Break = FMath::SmoothStep(0., .89, Fall);
	const double Drop = FMath::SmoothStep(.16, 1.16, Fall);
	const double Sink = FMath::SmoothStep(.29, 1.26, Fall);
	Light->SetVisibility(false);
	RibbonL->SetVisibility(false);
	RibbonR->SetVisibility(false);
	const FVector Top(-191. * Break, 42. * Break, 457. + 42. * Break - 433. * Drop);
	const FQuat Roll = FRotator(54. * Break, 11. * Break, 62. * Break).Quaternion();
	Head->SetRelativeLocationAndRotation(Top, Roll);
	Mirror->SetRelativeLocationAndRotation(Top + Roll.RotateVector({0., 0., 118.}),
		Roll * FRotator(0., Age * 57., 0.).Quaternion());
	Stone->SetRelativeScale3D({1., 1., 1. - .96 * Drop});
	WingL->SetRelativeScale3D({1., 1., 1. - .94 * Sink});
	WingR->SetRelativeScale3D(WingL->GetRelativeScale3D());
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.24, 1.76, Fall)));
}

void URealmNetherSteleVisual::Wreck()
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
	Rig->Age = Age;
	Rig->Fall = 0.;
	Rig->Collapse(0.);
	Shell->Tags.Add(TEXT("NetherSteleRemnant"));
	Shell->SetLifeSpan(1.85f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
