#include "Art/RealmCampusVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmPlacement.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"

URealmCampusVisual::URealmCampusVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmCampusVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmCampusVisual>() || Assemble(Site, Color, Site->GetDefinitionId() == TEXT("ARC_B02"), false));
}

URealmCampusVisual* URealmCampusVisual::Assemble(AActor* Owner, UMaterialInterface* Color, bool bTower, bool bWreck)
{
	const FString Folder = bTower ? TEXT("Purifier") : TEXT("Academy");
	const FString Code = bTower ? TEXT("ARC_B02_") : TEXT("ARC_B03_");
	const FString Root = TEXT("/Game/Civilizations/Arcane/");
	TArray<FString> Names = {TEXT("Base")};
	if (bTower)
	{
		Names.Append({TEXT("Basin"), TEXT("Spindle"), TEXT("Collar"), TEXT("Tray"), TEXT("ClaspL"), TEXT("ClaspR")});
	}
	else
	{
		for (int32 I = 0; I < 3; ++I)
		{
			for (const TCHAR* Part : {TEXT("Tier"), TEXT("Arch"), TEXT("Door")})
			{
				Names.Add(FString(Part) + FString::FromInt(I));
			}
		}
	}
	TMap<FString, UStaticMesh*> Meshes;
	for (const FString& Name : Names)
	{
		const FString Key = Code + Name;
		const FString Path = Root + Folder + TEXT("/") + Key + TEXT(".") + Key;
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	if (bTower)
	{
		auto* Stroke = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Civilizations/Arcane/Healer/ARC_U09_Link.ARC_U09_Link"));
		if (!Stroke)
		{
			return nullptr;
		}
		Meshes.Add(TEXT("Crack"), Stroke);
	}
	auto* Rig = NewObject<URealmCampusVisual>(Owner);
	Rig->Inlay = Color;
	if (!bWreck)
	{
		for (const TCHAR* Id : {TEXT("ARC_U01"), TEXT("ARC_U03"), TEXT("ARC_U04"), TEXT("ARC_U05")})
		{
			if (bTower != (FName(Id) == TEXT("ARC_U01")))
			{
				continue;
			}
			const FString Key = FString(Id) + TEXT("_Mesh");
			auto* Mesh = LoadObject<UStaticMesh>(nullptr, *(Root + Key + TEXT(".") + Key));
			if (!Mesh)
			{
				return nullptr;
			}
			Rig->Recruits.Add(FName(Id), Mesh);
		}
		Meshes.Add(TEXT("Recruit"), Rig->Recruits.FindChecked(bTower ? TEXT("ARC_U01") : TEXT("ARC_U03")));
	}
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const FString& Name, FVector Pivot, USceneComponent* Parent = nullptr)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent ? Parent : Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation(Pivot);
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
	Rig->Base = Piece(TEXT("Base"), FVector::ZeroVector);
	if (!bWreck)
	{
		Rig->Recruit = Piece(TEXT("Recruit"), FVector::ZeroVector);
		Rig->Recruit->SetVisibility(false);
		Rig->Recruit->SetRelativeRotation(FRotator(0.,90.,0.));
	}
	if (bTower)
	{
		Rig->Basin = Piece(TEXT("Basin"), {0.,-72.,52.});
		Rig->Spindle = Piece(TEXT("Spindle"), {0.,-72.,612.});
		Rig->Collar = Piece(TEXT("Collar"), {0.,-72.,616.});
		Rig->Tray = Piece(TEXT("Tray"), {0.,267.,58.});
		Rig->Clasps.Add(Piece(TEXT("ClaspL"), {-108.,301.,79.}));
		Rig->Clasps.Add(Piece(TEXT("ClaspR"), {108.,301.,79.}));
		const FString Fragment = bWreck ? TEXT("Shard") : TEXT("Impurity");
		Meshes.Add(Fragment, Meshes.FindChecked(TEXT("Spindle")));
		for (int32 I = 0; I < 6; ++I)
		{
			// The six facets of the crystal are 62 cm from the spindle axis.
			const double Angle = (I + .5) * UE_DOUBLE_PI / 3.;
			const FVector Normal(FMath::Cos(Angle), FMath::Sin(Angle), 0.);
			const FVector Tangent(-Normal.Y, Normal.X, 0.);
			auto* Crack = Piece(TEXT("Crack"), Normal * 63. - Tangent * 28. + FVector(0.,0.,I % 2 ? -56. : 56.), Rig->Spindle);
			Crack->SetRelativeRotation((Tangent * 56. + FVector(0.,0.,I % 2 ? 112. : -112.)).Rotation());
			Crack->SetRelativeScale3D({1.25,2.1,2.1});
			Crack->SetMaterial(0, Rig->Base->GetMaterial(Rig->Base->GetMaterialIndex(TEXT("indigo"))));
			Crack->SetVisibility(false);
			Rig->Cracks.Add(Crack);
			auto* Chip = Piece(Fragment, FVector::ZeroVector);
			Chip->SetVisibility(false);
			if (!bWreck)
			{
				Chip->SetMaterialByName(TEXT("rune"), Rig->Base->GetMaterial(Rig->Base->GetMaterialIndex(TEXT("indigo"))));
			}
			Rig->Fragments.Add(Chip);
		}
	}
	else
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const FString Index = FString::FromInt(I);
			const double Angle = (I - 1) * .61;
			const FVector Radial(FMath::Sin(Angle), -FMath::Cos(Angle), 0.);
			Rig->Tiers.Add(Piece(TEXT("Tier") + Index, {0.,136.,85. + I * 41.}));
			auto* Arch = Piece(TEXT("Arch") + Index, FVector(0.,136.,50.) + Radial * 374.);
			Rig->Arches.Add(Arch);
			Rig->Doors.Add(Piece(TEXT("Door") + Index, FVector(0.,0.,78.) - Radial * 22., Arch));
		}
	}
	return Rig;
}

void URealmCampusVisual::Purify(double Damage, double Collapse, int32 Unload, int32 Left)
{
	const double Rise = FMath::SmoothStep(0.,.88,Clock);
	const double Lift = FMath::SmoothStep(.44,1.3,Clock);
	const double Catch = FMath::SmoothStep(0.,35.,double(Unload)) * (1. - FMath::SmoothStep(65.,100.,double(Unload)));
	const double Spread = FMath::SmoothStep(0.,22.,22. - Left);
	Basin->SetRelativeScale3D({1.,1.,.04 + .96 * Rise * (1. - .8 * Collapse)});
	Spindle->SetRelativeScale3D(FVector(.02 + .98 * Lift));
	Spindle->SetRelativeLocationAndRotation({0.,-72.,380. + Lift * 232. + Catch * 29. - Collapse * 250.},
		FRotator(Damage * 11. + Collapse * 30., Clock * 22., 0.));
	Collar->SetRelativeLocationAndRotation({0.,-72.,616. - 486. * Collapse},
		FRotator(0.,0.,5. * FMath::Sin(Clock * 1.7) - 26. * Catch + 74. * Collapse));
	Tray->SetRelativeLocation({0.,267. + Catch * 126.,58. + Catch * 23.});
	for (int32 I = 0; I < 2; ++I)
	{
		Clasps[I]->SetRelativeLocation({(I ? 1. : -1.) * (108. - 31. * Catch + 41. * Spread * (1. - Catch)),
			301. + Catch * 126.,79. + Catch * 23.});
	}
	const bool bSplit = Fall >= .18;
	Spindle->SetVisibility(!bSplit);
	const double T = bSplit ? FMath::Clamp((Fall - .18) / 1.1, 0., 1.) : FMath::SmoothStep(25.,98.,double(Unload));
	for (int32 I = 0; I < Fragments.Num(); ++I)
	{
		Cracks[I]->SetVisibility(Damage > 0. && !bSplit);
		auto* Chip = Fragments[I].Get();
		const bool bShow = bSplit || (Unload > 25 && Unload < 98);
		Chip->SetVisibility(bShow);
		if (!bShow)
		{
			continue;
		}
		const double Angle = I * UE_DOUBLE_PI / 3. + Clock * .4;
		const double Radius = bSplit ? 30. + (220. + I * 18.) * T : 50. + 177. * T;
		const double Z = bSplit ? 560. + (I % 3) * 44. + 280. * T - 850. * T * T : 143. + T * (183. + 24. * I);
		Chip->SetRelativeLocationAndRotation({Radius * FMath::Cos(Angle), (bSplit ? -72. : 315.) + Radius * FMath::Sin(Angle), Z},
			FRotator(T * 130., I * 60., (I % 2 ? 1. : -1.) * T * 81.));
		Chip->SetRelativeScale3D(bSplit ? FVector(.39,.39,.29 + .05 * (I % 3)) : FVector(.21,.21,.13) * (1. - T));
	}
}

void URealmCampusVisual::Teach(double Seconds, double Damage, int32 Left)
{
	for (int32 I = 0; I < 3; ++I)
	{
		const double Side = I - 1.;
		const double Rise = FMath::SmoothStep(I * .21,.62 + I * .21,Clock);
		const double Vault = FMath::SmoothStep(.41 + I * .15,1.12 + I * .15,Clock);
		const double Drop = FMath::SmoothStep(.13 * I,1. + .13 * I,Fall);
		const double Height = 35. + I * 41. + FMath::Sin(Clock * 1.9 + I) * 4.;
		Tiers[I]->SetRelativeScale3D({1.,1.,.02 + Rise * .98});
		Tiers[I]->SetRelativeLocationAndRotation({Side * Drop * 111.,136. + Drop * 92.,50. + Rise * Height - Drop * 100.},
			FRotator(Side * Drop * 27.,Side * Drop * 19.,Drop * 22.));
		Arches[I]->SetRelativeScale3D({1.,1.,.02 + Vault * .98});
		Arches[I]->SetRelativeRotation(FRotator(Side * Drop * 18.,0.,Damage * (I == 1 ? 4. : 9.) + Drop * 78.));
		const int32 Start = 50 - 11 * I;
		Opening[I] = Left <= Start ? FMath::SmoothStep(0.,13.,double(Start - Left)) : FMath::Max(0.,Opening[I] - Seconds * 2.6);
		Doors[I]->SetRelativeScale3D({1.,1.,1. - .98 * Opening[I]});
	}
}

void URealmCampusVisual::Deploy(const FRealmProductionJob* Job, int32 Left)
{
	const auto* Mesh = Job ? Recruits.Find(Job->Definition) : nullptr;
	Recruit->SetVisibility(Mesh && Left <= 24);
	if (!Mesh || Left > 24)
	{
		return;
	}
	if (Recruit->GetStaticMesh() != Mesh->Get())
	{
		Recruit->EmptyOverrideMaterials();
		Recruit->SetStaticMesh(Mesh->Get());
		if (Recruit->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Recruit->SetMaterialByName(TEXT("lamp"), Inlay);
		}
	}
	const FVector Exit = Base->GetSocketLocation(TEXT("Exit"));
	const auto* Site = CastChecked<ARealmBuilding>(GetOwner());
	const double Start = Basin ? 230. : -143.;
	const double End = Exit.Y - Site->GetActorLocation().Y;
	double Y = FMath::Lerp(Start, End, 1. - Left / 24.);
	const double Hold = End - 310.;
	if (Y > Hold)
	{
		const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
		if (Left == 0 || Registry->VisibleIds(Site->GetOwnerSeat()).ContainsByPredicate([&](uint32 Id)
		{
			const auto* Unit = Registry->Find(Id);
			return Unit && Unit != Site && FMath::Abs(Unit->GetActorLocation().Z - Exit.Z) < 150.
				&& FVector::DistSquared2D(Unit->GetActorLocation(), Exit) < FMath::Square(Unit->GetPickRadius() + FRealmPlacement::ExitRadius);
		}))
		{
			Y = Hold;
		}
	}
	const double Floor = Basin ? 105. * (1. - FMath::SmoothStep(380.,End,Y))
		: 146. * (1. - FMath::SmoothStep(-103.,365.,Y)) + 6. * FMath::Abs(FMath::Sin((Y - Start) * .038));
	Recruit->SetRelativeLocation({0.,Y,Floor});
}

void URealmCampusVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (bReleased)
	{
		return;
	}
	if (Fall >= 0.)
	{
		Fall += Seconds;
		const double Collapse = FMath::SmoothStep(0.,1.23,Fall);
		if (Basin)
		{
			Purify(1.,Collapse,0,100);
		}
		else
		{
			Teach(Seconds,1.,100);
		}
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(1.15,1.65,Fall)));
		return;
	}
	auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden())
	{
		return;
	}
	const uint32 Id = Site->GetEntityId();
	const bool bOwner = Site->GetOwnerSeat() == Player->GetSeatId();
	const FRealmProductionJob* Job = nullptr;
	int32 Health = Site->GetHealth();
	int32 MaxHealth = Site->GetMaxHealth();
	int32 Unload = 0;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Lines = bOwner ? Player->GetProduction() : nullptr;
		if (Lines && !Lines->GetJobs(Id).IsEmpty())
		{
			Job = &Lines->GetJobs(Id)[0];
		}
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Harvest = Basin && bOwner && Mode ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
		if (Harvest)
		{
			const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
			const FVector Dock = Base->GetSocketLocation(TEXT("Dock"));
			for (uint32 Worker : Harvest->GetWorkers(Site->GetOwnerSeat()))
			{
				const auto* Unit = Registry->Find(Worker);
				if (Unit && Harvest->Cargo(Worker) > 0 && Unit->GetActorLocation().Equals(Dock,1.))
				{
					Unload = Harvest->HaulProgress(Worker);
					break;
				}
			}
		}
	}
	else
	{
		const auto& Rows = Player->BattleView().Entities;
		const auto* Row = Rows.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
		if (!Row || Row->bRemembered)
		{
			return;
		}
		Health = Row->Health;
		MaxHealth = Row->MaxHealth;
		Job = bOwner && !Row->Jobs.IsEmpty() ? &Row->Jobs[0] : nullptr;
		if (Basin && bOwner)
		{
			const FVector Dock = Base->GetSocketLocation(TEXT("Dock"));
			for (const auto& Unit : Rows)
			{
				if (!Unit.bRemembered && Unit.Owner == Player->GetSeatId() && Unit.CarriedCrystals && Unit.Location.Equals(Dock,1.))
				{
					Unload = Unit.HaulProgress;
					break;
				}
			}
		}
	}
	Clock += Seconds;
	const double Damage = MaxHealth > 0 && Health <= MaxHealth / 2 ? 1. : 0.;
	const int32 Left = Job && Job->Duration > 0 ? FMath::Max(0, Job->Duration - Job->Steps) : 100;
	if (Basin)
	{
		Purify(Damage,0.,Unload,Left);
	}
	else
	{
		Teach(Seconds,Damage,Left);
	}
	Deploy(Job,Left);
}

void URealmCampusVisual::Wreck()
{
	auto* Site = Cast<ARealmBuilding>(GetOwner());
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
	auto* Rig = Assemble(Shell, Dark, Basin != nullptr, true);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Clock = Clock;
	Rig->Fall = 0.;
	Shell->Tags.Add(Basin ? TEXT("PurifierRemnant") : TEXT("AcademyRemnant"));
	Shell->SetLifeSpan(1.75f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
