#include "Art/RealmRefineryVisual.h"

#include "Buildings/RealmBuilding.h"
#include "Buildings/RealmProductionComponent.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Economy/RealmHarvestComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"

URealmRefineryVisual::URealmRefineryVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmRefineryVisual::Attach(ARealmBuilding* Site, UMaterialInterface* Color)
{
	return Site && Site->GetNetMode() != NM_DedicatedServer
		&& (Site->FindComponentByClass<URealmRefineryVisual>() || Assemble(Site, Color, Site->GetDefinitionId()));
}

URealmRefineryVisual* URealmRefineryVisual::Assemble(AActor* Owner, UMaterialInterface* Color, FName Definition)
{
	const bool bNight = Definition == TEXT("NGT_B02");
	const bool bKiln = Definition == TEXT("TAI_B02");
	const bool bShed = Definition == TEXT("EMR_B02");
	TMap<FName, UStaticMesh*> Meshes;
	const TArray<const TCHAR*> Parts = bNight
		? TArray<const TCHAR*>{TEXT("Base"), TEXT("Frame"), TEXT("Door"), TEXT("Stack"), TEXT("Bricks"), TEXT("Vent"),
			TEXT("Lid"), TEXT("RailL"), TEXT("RailR"), TEXT("Lift"), TEXT("Tray"), TEXT("Crystals")}
		: bShed
		? TArray<const TCHAR*>{TEXT("Base"), TEXT("Frame"), TEXT("Lashings"), TEXT("Roof"), TEXT("Streamers"),
			TEXT("Door"), TEXT("Beam"), TEXT("Weight"), TEXT("Ropes"), TEXT("Pan"), TEXT("Sacks")}
		: bKiln
		? TArray<const TCHAR*>{TEXT("Base"), TEXT("Frame"), TEXT("Roof"), TEXT("Furnace"), TEXT("Bricks"),
			TEXT("Lid"), TEXT("Bucket"), TEXT("Cable"), TEXT("Crystals"), TEXT("Door")}
		: TArray<const TCHAR*>{TEXT("Base"), TEXT("Ramp"), TEXT("Hopper"), TEXT("Hook"), TEXT("Gate"), TEXT("Garage"), TEXT("Vent")};
	for (const TCHAR* Name : Parts)
	{
		const auto Path = bNight
			? FString::Printf(TEXT("/Game/Civilizations/EternalNight/NightFurnace/NGT_B02_%s.NGT_B02_%s"), Name, Name)
			: bShed
			? FString::Printf(TEXT("/Game/Civilizations/Emerald/CrystalShed/EMR_B02_%s.EMR_B02_%s"), Name, Name)
			: bKiln
			? FString::Printf(TEXT("/Game/Civilizations/Taixu/CrystalKiln/TAI_B02_%s.TAI_B02_%s"), Name, Name)
			: FString::Printf(TEXT("/Game/Civilizations/Federation/Refinery/FED_B02_%s.FED_B02_%s"), Name, Name);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh || (bNight && !Meshes.IsEmpty() && !Meshes.FindChecked(TEXT("Base"))->FindSocket(Name)))
		{
			return nullptr;
		}
		Meshes.Add(Name, Mesh);
	}
	auto* Rig = NewObject<URealmRefineryVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->RegisterComponent();
	auto Piece = [&](const TCHAR* Name, FVector Pivot)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Rig);
		Part->SetStaticMesh(Meshes.FindChecked(Name));
		Part->SetRelativeLocation(Pivot);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(bNight ? TEXT("Furnace") : bShed ? TEXT("Shed") : bKiln ? TEXT("Kiln") : TEXT("Refinery")) + Name)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Base = Piece(TEXT("Base"), FVector::ZeroVector);
	if (bNight)
	{
		auto Mount = [&](const TCHAR* Name)
		{
			return Piece(Name, Rig->Base->GetSocketTransform(Name, RTS_Component).GetLocation());
		};
		Rig->Frame = Mount(TEXT("Frame"));
		Rig->Garage = Mount(TEXT("Door"));
		Rig->Stack = Mount(TEXT("Stack"));
		Rig->Bricks = Mount(TEXT("Bricks"));
		Rig->Vent = Mount(TEXT("Vent"));
		Rig->Lid = Mount(TEXT("Lid"));
		Rig->RailL = Mount(TEXT("RailL"));
		Rig->RailR = Mount(TEXT("RailR"));
		Rig->OreLift = Mount(TEXT("Lift"));
		Rig->OreTray = Mount(TEXT("Tray"));
		Rig->Crystals = Mount(TEXT("Crystals"));
		Rig->Crystals->SetVisibility(false);
		return Rig;
	}
	if (bShed)
	{
		Rig->Frame = Piece(TEXT("Frame"), {0., 0., 30.});
		Rig->Lashings = Piece(TEXT("Lashings"), {0., 0., 30.});
		Rig->Roof = Piece(TEXT("Roof"), {0., -160., 362.});
		Rig->Streamers = Piece(TEXT("Streamers"), {0., 49., 363.});
		Rig->Garage = Piece(TEXT("Door"), {85., -20., 162.});
		Rig->Beam = Piece(TEXT("Beam"), {-88., 266., 482.});
		Rig->Weight = Piece(TEXT("Weight"), {-314., 266., 482.});
		Rig->Ropes = Piece(TEXT("Ropes"), {151., 266., 482.});
		Rig->Pan = Piece(TEXT("Pan"), {151., 266., 228.});
		Rig->Sacks = Piece(TEXT("Sacks"), {151., 266., 126.});
		Rig->Sacks->SetVisibility(false);
		return Rig;
	}
	if (bKiln)
	{
		Rig->Frame = Piece(TEXT("Frame"), {0.,0.,38.});
		Rig->Roof = Piece(TEXT("Roof"), {0.,-182.,410.});
		Rig->Furnace = Piece(TEXT("Furnace"), {-174.,173.,38.});
		Rig->Bricks = Piece(TEXT("Bricks"), {-174.,173.,38.});
		Rig->Lid = Piece(TEXT("Lid"), {-174.,63.,337.});
		Rig->Garage = Piece(TEXT("Door"), {134.,4.,165.});
		Rig->Cable = Piece(TEXT("Cable"), {0.,349.,509.});
		Rig->Bucket = Piece(TEXT("Bucket"), {0.,349.,175.});
		Rig->Crystals = Piece(TEXT("Crystals"), {0.,349.,153.});
		Rig->Crystals->SetVisibility(false);
		return Rig;
	}
	Rig->Hopper = Piece(TEXT("Hopper"), {-80.,-152.,318.});
	Rig->Ramp = Piece(TEXT("Ramp"), {0.,88.,271.});
	Rig->Hook = Piece(TEXT("Hook"), {0.,352.,402.});
	Rig->Gate = Piece(TEXT("Gate"), {0.,335.,254.});
	Rig->Garage = Piece(TEXT("Garage"), {0.,267.,121.});
	Rig->Vent = Piece(TEXT("Vent"), {248.,-175.,501.});
	return Rig;
}

void URealmRefineryVisual::AnimateNightFurnace(int32 Unload)
{
	const double Walls = FMath::SmoothStep(0., .54, Clock);
	const double Masonry = FMath::SmoothStep(.23, .91, Clock);
	const double Track = FMath::SmoothStep(.72, 1.31, Clock);
	const double Rattle = Shake * FMath::Cos(Clock * 39.);
	Frame->SetRelativeScale3D({1., 1., FMath::Max(.001, Walls)});
	Stack->SetRelativeScale3D({1., 1., FMath::Max(.001, Masonry)});
	Bricks->SetRelativeScale3D(Stack->GetRelativeScale3D());
	// Slip the jacket away from the cold seams on impact, keeping the hearth fixed.
	Bricks->SetRelativeLocationAndRotation(Stack->GetRelativeLocation() + FVector(19. * Rattle, 0., 24. * Shake),
		FRotator(-8. * Rattle, 0., 4. * Shake));
	Garage->SetRelativeLocation({144., 29., 32. + Walls * (136. + 128. * Opening)});
	Garage->SetRelativeScale3D({1., 1., FMath::Max(.001, Walls * (1. - .95 * Opening))});
	Vent->SetVisibility(Walls >= 1.);
	const double Flame = FMath::Sin(Clock * 3.6) + .32 * FMath::Sin(Clock * 8.7);
	Vent->SetRelativeScale3D({1., 1., 1. + .19 * Flame + .45 * Exhaust});
	Vent->SetRelativeLocation({284., -244., 436. + 5. * Flame + 15. * Exhaust});
	RailL->SetRelativeScale3D({FMath::Max(.001, Track), 1., 1.});
	RailR->SetRelativeScale3D(RailL->GetRelativeScale3D());
	OreLift->SetVisibility(Track >= 1.);
	OreTray->SetVisibility(Track >= 1.);
	Lid->SetVisibility(Masonry >= 1.);

	// Bring the ore clear of the cart before traversing the rails. The empty carriage
	// retraces its path without simulating another delivery when the job disappears.
	const double T = HoistPhase;
	const double Reach = FMath::SmoothStep(.02, .23, T) * (1. - FMath::SmoothStep(.41, .56, T));
	const double Slide = FMath::SmoothStep(.47, .68, T);
	const double Rise = FMath::SmoothStep(.56, .76, T);
	const double Tip = FMath::SmoothStep(.73, .89, T);
	const double Pour = FMath::SmoothStep(.75, .92, T);
	const FVector Mouth = Base->GetSocketTransform(TEXT("Mouth"), RTS_Component).GetLocation();
	const FVector Pivot(Mouth.X * Slide, 277. + 67. * Reach, 126. + 341. * Rise);
	Lid->SetRelativeRotation(FRotator(0., 0., -98. * FMath::SmoothStep(.41, .73, T)));
	OreLift->SetRelativeLocation({Pivot.X, Pivot.Y, 100.});
	OreLift->SetRelativeScale3D({1., 1., (Pivot.Z - 100.) / 26.});
	OreTray->SetRelativeLocationAndRotation(Pivot, FRotator(0., 0., -110. * Tip));
	const double Handoff = FMath::SmoothStep(.21, .48, T);
	const FVector Load = FMath::Lerp(FVector(0., 505., 142.), Pivot + FVector(0., 0., 24.), Handoff);
	const double Arc = 54. * FMath::Sin(UE_DOUBLE_PI * Handoff) + 92. * FMath::Sin(UE_DOUBLE_PI * Pour);
	Crystals->SetRelativeLocation(FMath::Lerp(Load, Mouth, Pour) + FVector(0., 0., Arc));
	Crystals->SetRelativeScale3D(FVector(FMath::Max(.01, Handoff * (1. - FMath::SmoothStep(.89, .99, T)))));
	Crystals->SetVisibility(Track >= 1. && Unload > 0 && T > .21 && T < .99);
}

void URealmRefineryVisual::BreakRails(double T)
{
	const double Split = FMath::SmoothStep(.05, .81, Fall);
	RailL->SetRelativeRotation(FRotator(-15. * Split, 29. * Split, 0.));
	RailR->SetRelativeRotation(FRotator(15. * Split, 23. * Split, 0.));
	OreTray->SetRelativeLocationAndRotation({-64. * Split, 277. + 59. * Split, 126. - 65. * Split},
		FRotator(31. * Split, 0., 63. * Split));
	OreLift->SetRelativeLocation({45. * Split, 277., 100. - 50. * Split});
	Frame->SetRelativeScale3D({1., 1., 1. - .49 * T});
	Garage->SetRelativeLocationAndRotation({144., 29., 168. - 75. * T}, FRotator(-38. * T, 0., 0.));
	Bricks->SetRelativeLocationAndRotation({-172. - 54. * T, -91. + 89. * T, 32.}, FRotator(17. * T, 12. * T, -45. * T));
	Stack->SetRelativeScale3D({1., 1., 1. - .61 * T});
	Lid->SetRelativeLocationAndRotation({-172. + 72. * T, -244. + 45. * T, 390. - 217. * T}, FRotator(-31. * T, 0., -65. * T));
}

void URealmRefineryVisual::PositionScale(double Pitch, double Reach, double Drop)
{
	Beam->SetRelativeLocationAndRotation({-88., 266., 482. - 102. * Drop}, FRotator(Pitch, 0., 0.));
	const FTransform Bar = Beam->GetRelativeTransform();
	Weight->SetRelativeLocation(Bar.TransformPosition({-226., 0., 0.}));
	const FVector HookPoint = Bar.TransformPosition({239., 0., 0.});
	// Swing the pan out to the pack train without stretching its suspension.
	const double Angle = Reach * .48;
	const FVector Line(0., 254. * FMath::Sin(Angle), -254. * FMath::Cos(Angle));
	FVector Pivot = HookPoint + Line;
	Pivot.Z = FMath::Max(152., Pivot.Z);
	const FVector Span = Pivot - HookPoint;
	Ropes->SetRelativeLocationAndRotation(HookPoint, FQuat::FindBetweenNormals(FVector::DownVector, Span.GetSafeNormal()));
	Ropes->SetRelativeScale3D({1., 1., Span.Size() / 254.});
	Pan->SetRelativeLocationAndRotation(Pivot, FRotator(0., 0., 18. * Drop));
}

void URealmRefineryVisual::AnimateShed(int32 Unload)
{
	const double Rise = FMath::SmoothStep(0., .48, Clock);
	const double Bind = FMath::SmoothStep(.41, .81, Clock);
	const double Spread = FMath::SmoothStep(.73, 1.31, Clock);
	Frame->SetRelativeScale3D({1., 1., FMath::Max(.001, Rise)});
	Lashings->SetRelativeScale3D({1., 1., FMath::Max(.001, Bind)});
	Lashings->SetRelativeRotation(FRotator(Shake * 5. * FMath::Sin(41. * Clock), 0., 0.));
	Roof->SetRelativeScale3D({1., FMath::Max(.001, Spread), FMath::Max(.001, Spread)});
	Roof->SetRelativeLocation({0., -160., 30. + 332. * Rise});
	Streamers->SetRelativeLocation({0., -160. + 209. * Spread, 30. + 333. * Rise});
	Streamers->SetRelativeScale3D({1., 1., FMath::Max(.001, Spread)});
	Streamers->SetRelativeRotation(FRotator(0., 0., 5. * FMath::Sin(3. * Clock) + 18. * Shake));
	Garage->SetRelativeLocation({85., -20., 30. + Rise * (132. + 125. * Opening)});
	Garage->SetRelativeScale3D({1., 1., FMath::Max(.001, Rise * (1. - .95 * Opening))});
	for (auto* Piece : {Beam.Get(), Weight.Get(), Ropes.Get(), Pan.Get()})
	{
		Piece->SetVisibility(Bind >= 1.);
	}
	const double T = Unload / 100.;
	const double Reach = FMath::SmoothStep(0., .31, T) * (1. - FMath::SmoothStep(.42, .66, T));
	const double Load = FMath::SmoothStep(.35, .62, T) * (1. - FMath::SmoothStep(.8, 1., T));
	const double Release = FMath::SmoothStep(.68, .94, T);
	const double Sway = .7 * FMath::Sin(Clock * 2.4) * (1. - Load);
	PositionScale(Sway - 13. * Load + 4. * Shake * FMath::Sin(29. * Clock), Reach, 0.);
	const FVector Tray = Pan->GetRelativeLocation() - FVector(0., 0., 102.);
	const double Handoff = FMath::SmoothStep(.19, .47, T);
	const FVector Pickup = FMath::Lerp(FVector(0., 500., 127.), Tray, Handoff);
	Sacks->SetRelativeLocation(FMath::Lerp(Pickup, FVector(92., 49., 48.), Release)
		+ FVector(0., 0., 51. * FMath::Sin(UE_DOUBLE_PI * Handoff)));
	Sacks->SetRelativeScale3D(FVector(FMath::Max(.01, Handoff * (1. - Release))));
	Sacks->SetVisibility(Bind >= 1. && T > .19 && T < .94);
}

void URealmRefineryVisual::PositionBucket(FVector Pivot, double Tip)
{
	Bucket->SetRelativeLocationAndRotation(Pivot, FRotator(-Tip,0.,0.));
	const FVector Span = Pivot - Cable->GetRelativeLocation();
	Cable->SetRelativeRotation(FQuat::FindBetweenNormals(FVector::DownVector, Span.GetSafeNormal()));
	Cable->SetRelativeScale3D({1.,1.,Span.Size() / 334.});
}

void URealmRefineryVisual::AnimateKiln(int32 Unload)
{
	const double Timber = FMath::SmoothStep(0.,.43,Clock);
	const double Stove = FMath::SmoothStep(.38,.87,Clock);
	const double Tile = FMath::SmoothStep(.85,1.31,Clock);
	Frame->SetRelativeScale3D({1.,1.,FMath::Max(.001, Timber)});
	Furnace->SetRelativeScale3D({1.,1.,FMath::Max(.001, Stove)});
	Bricks->SetRelativeScale3D(Furnace->GetRelativeScale3D());
	Roof->SetRelativeScale3D(FVector(FMath::Max(.001, Tile)));
	Garage->SetRelativeLocation({134.,4.,38. + Timber * (127. + 117. * Opening)});
	Garage->SetRelativeScale3D({1.,1.,FMath::Max(.001, Timber * (1. - .95 * Opening))});
	Bricks->SetRelativeRotation(FRotator(Shake * 8. * FMath::Sin(Clock * 39.),0.,0.));
	Lid->SetRelativeLocation({-174.,63.,38. + Stove * 299.});
	Lid->SetRelativeRotation(FRotator(0.,0.,-9. - 3. * FMath::Sin(Clock * 2.7)
		- 68. * FMath::SmoothStep(.12,.55,HoistPhase)));
	Cable->SetVisibility(Timber >= 1.);
	Bucket->SetVisibility(Timber >= 1.);
	Lid->SetVisibility(Stove > .95);

	// Receive at the basket, clear the rim vertically, then swing across and pour.
	const double T = HoistPhase;
	const double Reach = Unload ? FMath::SmoothStep(0.,.19,T) * (1. - FMath::SmoothStep(.38,.59,T)) : 0.;
	const double Lift = FMath::SmoothStep(.37,.64,T);
	const double Swing = FMath::SmoothStep(.61,.81,T);
	const double Pour = FMath::SmoothStep(.79,.96,T);
	const FVector Pivot(-102. * Swing,349. + 53. * Reach - 148. * Swing,175. + 24. * Reach + 283. * Lift);
	PositionBucket(Pivot, 110. * Pour);
	Crystals->SetVisibility(Unload && T > .22 && T < .96);
	Crystals->SetRelativeScale3D(FVector(FMath::Max(.001, FMath::SmoothStep(.22,.39,T) * (1. - Pour))));
	Crystals->SetRelativeLocation(FMath::Lerp(Pivot - FVector(0.,0.,22.), FVector(-174.,173.,324.), Pour));
}

void URealmRefineryVisual::Animate(double Seconds, int32 Health, int32 Unload, int32 StepsLeft)
{
	Clock += Seconds;
	Shake = Health < LastHealth ? .55 : FMath::Max(0., Shake - Seconds);
	LastHealth = Health;
	Opening = StepsLeft <= 36 ? FMath::SmoothStep(0.,24.,36. - StepsLeft) : FMath::Max(0., Opening - Seconds * 1.65);
	if (Stack)
	{
		HoistPhase = Unload ? Unload / 100. : FMath::Max(0., HoistPhase - Seconds * 1.65);
		Exhaust = Unload > 74 ? 1. : FMath::Max(0., Exhaust - Seconds * 1.9);
		AnimateNightFurnace(Unload);
		return;
	}
	if (Beam)
	{
		AnimateShed(Unload);
		return;
	}
	if (Furnace)
	{
		// The job disappears on delivery. Reverse the empty hoist independently of the economy.
		HoistPhase = Unload ? Unload / 100. : FMath::Max(0., HoistPhase - Seconds * 1.4);
		AnimateKiln(Unload);
		return;
	}
	const double Receive = FMath::Sin(UE_DOUBLE_PI * Unload / 100.);
	Exhaust = Unload > 65 ? .85 : FMath::Max(0., Exhaust - Seconds);
	const double Rise = FMath::SmoothStep(.35,1.24,Clock);
	Ramp->SetRelativeScale3D({1.,FMath::Max(.01, FMath::SmoothStep(0.,.48,Clock)),1.});
	Hopper->SetRelativeScale3D({1.,1.,FMath::Max(.01, Rise)});
	Hopper->SetRelativeRotation(FRotator(Shake * 9. * FMath::Sin(Clock * 37.),0.,Shake * 7. * FMath::Cos(Clock * 29.)));
	Hook->SetRelativeLocation({0.,352. + Receive * 49.,402. + 7. * FMath::Sin(Clock * 2.7) - Receive * 56.});
	Gate->SetRelativeLocation({0.,335.,254. - 69. * Receive});
	Vent->SetRelativeLocation({248.,-175.,501. + 46. * FMath::Sin(UE_DOUBLE_PI * Exhaust)});
	Garage->SetRelativeLocation({0.,267.,121. + 100. * Opening});
	Garage->SetRelativeScale3D({1.,1.,1. - .95 * Opening});
}

void URealmRefineryVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds, Tick, Function);
	if (Fall >= 0.)
	{
		Fall += Seconds;
		const double T = FMath::SmoothStep(0.,1.3,Fall);
		if (Stack)
		{
			BreakRails(T);
		}
		else if (Beam)
		{
			PositionScale(-37. * T, 0., T);
			Frame->SetRelativeScale3D({1., 1., 1. - .42 * T});
			Lashings->SetRelativeScale3D(Frame->GetRelativeScale3D());
			Roof->SetRelativeLocationAndRotation({0., -160. + 126. * T, 362. - 218. * T}, FRotator(0., 0., 19. * T));
			Streamers->SetRelativeLocation(Roof->GetRelativeTransform().TransformPosition({0., 209., 1.}));
			Streamers->SetRelativeRotation(Roof->GetRelativeRotation());
			Garage->SetRelativeScale3D({1., 1., 1. - .87 * T});
		}
		else if (Furnace)
		{
			Bricks->SetRelativeLocationAndRotation({-174.,173. + 68. * T,38.}, FRotator(9. * T,0.,-61. * T));
			Frame->SetRelativeScale3D({1.,1.,1. - .28 * T});
			Cable->SetRelativeLocation({0.,349.,509. - 131.88 * T});
			Roof->SetRelativeLocation({0.,-182.,410. - 104.16 * T});
			Lid->SetRelativeRotation(FRotator(0.,0.,-88. * T));
			PositionBucket({0.,349.,175. - 46. * T}, 56. * T);
		}
		else
		{
			Ramp->SetRelativeRotation(FRotator(0.,0.,-142. * T));
			Hopper->SetRelativeLocationAndRotation({-80.,-152.,318. - 247. * T}, FRotator(26. * T,0.,11. * T));
			Hook->SetRelativeLocation({0.,352.,402. - 274. * T});
		}
		SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.95,1.55,Fall)));
		return;
	}
	auto* Site = Cast<ARealmBuilding>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Site || !Player || Site->IsHidden() || bReleased)
	{
		return;
	}
	const uint32 Id = Site->GetEntityId();
	const bool bOwner = Site->GetOwnerSeat() == Player->GetSeatId();
	const FVector Dock = Base->GetSocketLocation(TEXT("Dock"));
	int32 Health = Site->GetHealth();
	int32 Progress = 0;
	const FRealmProductionJob* Job = nullptr;
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Harvest = Mode && bOwner ? Mode->FindComponentByClass<URealmHarvestComponent>() : nullptr;
		const auto* Lines = Mode && bOwner ? Mode->FindComponentByClass<URealmProductionComponent>() : nullptr;
		if (Lines && !Lines->GetJobs(Id).IsEmpty())
		{
			Job = &Lines->GetJobs(Id)[0];
		}
		if (Harvest)
		{
			const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
			for (uint32 Worker : Harvest->GetWorkers(Site->GetOwnerSeat()))
			{
				const auto* Truck = Registry->Find(Worker);
				if (Truck && Truck->GetActorLocation().Equals(Dock, 1.) && Harvest->Cargo(Worker) > 0)
				{
					Progress = Harvest->HaulProgress(Worker);
					break;
				}
			}
		}
	}
	else
	{
		for (const auto& Row : Player->BattleView().Entities)
		{
			if (Row.bRemembered)
			{
				continue;
			}
			if (Row.Id == Id)
			{
				Health = Row.Health;
				Job = bOwner && !Row.Jobs.IsEmpty() ? &Row.Jobs[0] : nullptr;
			}
			if (bOwner && Row.Owner == Site->GetOwnerSeat() && Row.CarriedCrystals && Row.Location.Equals(Dock, 1.))
			{
				Progress = Row.HaulProgress;
			}
		}
	}
	const FName WorkerId = Stack ? TEXT("NGT_U01") : Beam ? TEXT("EMR_U01") : Furnace ? TEXT("TAI_U01") : TEXT("FED_U01");
	Animate(Seconds, Health, Progress, Job && Job->Definition == WorkerId ? Job->Duration - Job->Steps : 100);
}

void URealmRefineryVisual::Wreck()
{
	auto* Site = Cast<ARealmBuilding>(GetOwner());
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
	Shell->SetActorLocation(Site->GetActorLocation());
	Shell->SetActorEnableCollision(false);
	auto* Dark = Beam ? Base->GetMaterial(Base->GetMaterialIndex(TEXT("earth")))
		: Furnace ? Furnace->GetMaterial(Furnace->GetMaterialIndex(TEXT("graphite")))
		: Base->GetMaterial(Base->GetMaterialIndex(TEXT("graphite")));
	auto* Rig = Assemble(Shell, Dark, Site->GetDefinitionId());
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Fall = 0.;
	if (Stack)
	{
		Rig->Vent->SetVisibility(false);
		Rig->Stack->SetMaterialByName(TEXT("coldwick"), Dark);
	}
	Shell->Tags.Add(Stack ? TEXT("FurnaceRemnant") : Beam ? TEXT("ShedRemnant") : Furnace ? TEXT("KilnRemnant") : TEXT("RefineryRemnant"));
	Shell->SetLifeSpan(1.65f);
	bReleased = true;
	SetVisibility(false, true);
	SetComponentTickEnabled(false);
}
