#include "Art/RealmAerieVisual.h"

#include "Art/RealmArcaneSkyVisual.h"
#include "Buildings/RealmBuilding.h"
#include "Combat/RealmCombatComponent.h"
#include "EngineUtils.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmEntity.h"
#include "Engine/StaticMesh.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

URealmAerieVisual::URealmAerieVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmAerieVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (Unit->FindComponentByClass<URealmAerieVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Unit->GetDefinitionId() == TEXT("ARC_U11"), Color, false);
	if (!Rig)
	{
		return false;
	}
	const auto* Player = Cast<ARealmPlayerController>(Unit->GetWorld()->GetFirstPlayerController());
	if (Player && Unit->GetOwnerSeat() == Player->GetSeatId())
	{
		for (TActorIterator<ARealmBuilding> It(Unit->GetWorld()); It; ++It)
		{
			auto* Altar = It->FindComponentByClass<URealmArcaneSkyVisual>();
			if (Altar && It->GetOwnerSeat() == Unit->GetOwnerSeat()
				&& Altar->BeginTakeoff(Unit->GetActorLocation(), Rig->LaunchStart))
			{
				Rig->LaunchAge = 0.;
				Rig->Heading = 90.;
				Rig->SetWorldLocationAndRotation(Rig->LaunchStart, FRotator(0.,90.,0.));
				break;
			}
		}
	}
	return true;
}

URealmAerieVisual* URealmAerieVisual::Assemble(AActor* Owner, bool bDragon, UMaterialInterface* Color, bool bShell)
{
	const TCHAR* Folder = bDragon ? TEXT("Wyvern") : TEXT("Griffin");
	const TCHAR* Code = bDragon ? TEXT("ARC_U11") : TEXT("ARC_U10");
	TMap<FName,UStaticMesh*> Assets;
	for (const TCHAR* Key : {TEXT("Body"),TEXT("WingL"),TEXT("WingR"),TEXT("TipL"),TEXT("TipR"),TEXT("Tail"),
		bDragon ? TEXT("Head") : TEXT("Talons"), bDragon ? TEXT("Neck") : TEXT("")})
	{
		if (!*Key)
		{
			continue;
		}
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Arcane/%s/%s_%s.%s_%s"),Folder,Code,Key,Code,Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr,*Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Key,Mesh);
	}
	auto* Rig = NewObject<URealmAerieVisual>(Owner);
	Rig->SetupAttachment(Owner->GetRootComponent());
	Rig->Previous = Owner->GetActorLocation();
	Rig->RegisterComponent();
	auto Piece = [&](USceneComponent* Parent, const TCHAR* Key, FVector Pivot)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Assets.FindChecked(Key));
		Part->SetRelativeLocation(Pivot);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->ComponentTags.Add(FName(*(FString(TEXT("Aerie")) + Key)));
		Part->RegisterComponent();
		return Part;
	};
	Rig->Body = Piece(Rig,TEXT("Body"),FVector::ZeroVector);
	Rig->Body->SetMaterialByName(TEXT("lamp"),Color);
	Rig->Tail = Piece(Rig->Body,TEXT("Tail"),{-83.,0.,83.});
	for (bool bRight : {false,true})
	{
		auto* Wing = Piece(Rig->Body,bRight ? TEXT("WingR") : TEXT("WingL"),{32.,bRight ? 35. : -35.,102.});
		Rig->Wings.Add(Wing);
		Rig->Tips.Add(Piece(Wing,bRight ? TEXT("TipR") : TEXT("TipL"),
			Wing->GetSocketTransform(TEXT("Wrist"),RTS_Component).GetLocation()));
	}
	if (bDragon)
	{
		Rig->Neck = Piece(Rig->Body,TEXT("Neck"),{57.,0.,102.});
		Rig->Emitter = Piece(Rig->Neck,TEXT("Head"),{133.,0.,54.});
	}
	else
	{
		Rig->Emitter = Piece(Rig->Body,TEXT("Talons"),{55.,0.,70.});
	}
	// Reuse the one-metre tapered mesh. Transform each stroke between its two endpoints.
	if (!bShell)
	{
		auto* Stroke = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Civilizations/Arcane/Healer/ARC_U09_Link.ARC_U09_Link"));
		if (Stroke)
		{
			Assets.Add(TEXT("Trail"),Stroke);
			auto* Tint = LoadObject<UMaterialInterface>(nullptr, bDragon
				? TEXT("/Game/Environment/RealmPalette/MI_Realm_orange.MI_Realm_orange")
				: TEXT("/Game/Environment/RealmPalette/MI_Realm_crystal.MI_Realm_crystal"));
			auto* Light = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/RealmPalette/MI_Realm_amber.MI_Realm_amber"));
			for (int32 I = 0; I < (bDragon ? 5 : 2); ++I)
			{
				auto* Line = Piece(Rig,TEXT("Trail"),FVector::ZeroVector);
				Line->SetMaterialByName(TEXT("mint"),Tint);
				if (bDragon)
				{
					Line->SetMaterialByName(TEXT("white"),Light);
				}
				Line->SetCastShadow(false);
				Line->SetVisibility(false);
				Rig->Trails.Add(Line);
			}
		}
	}
	return Rig;
}

void URealmAerieVisual::Strike()
{
	const FVector Start = Emitter->GetSocketLocation(Neck ? TEXT("Mouth") : TEXT("Claw"));
	const double T = (Attack - .16) / .36;
	const FVector Across = FRotator(0.,Heading + 90.,0.).Vector();
	for (int32 I = 0; I < Trails.Num(); ++I)
	{
		auto* Line = Trails[I].Get();
		const bool bShow = T >= 0. && T < 1. && (bBreathing || !Neck || I == 2);
		Line->SetVisibility(bShow);
		if (!bShow)
		{
			continue;
		}
		FVector A, B;
		const double Pulse = FMath::Sin(T * UE_DOUBLE_PI);
		if (Neck)
		{
			const double Angle = Heading + (I - 2) * 22.5;
			const FVector Goal = bBreathing ? Origin + FRotator(0.,Angle,0.).Vector() * (150. + 850. * T) : Aim;
			A = Start;
			B = FMath::Lerp(Start,Goal,FMath::SmoothStep(0.,.23,T));
		}
		else
		{
			const double Side = I ? 1. : -1.;
			A = FMath::Lerp(Start,Aim,T);
			B = A - (Aim - Start).GetSafeNormal() * (72. * Pulse) + Across * (Side * 135. * Pulse);
		}
		const double Width = (Neck ? 8. : 2.7) * Pulse;
		Line->SetWorldLocationAndRotation(A,(B-A).Rotation());
		Line->SetRelativeScale3D({(B-A).Size()/100.,Width,Width});
	}
}

void URealmAerieVisual::Present(double Seconds, int32 Health, uint32 Target, uint16 Breath)
{
	const FVector Point = GetOwner()->GetActorLocation();
	const FVector Delta = Point - Previous;
	Previous = Point;
	const bool bMoving = Delta.SizeSquared2D() > 1. && Delta.SizeSquared2D() < 160000.;
	// Position changes at 20 Hz. Keep the stroke through the intervening render frames.
	MotionRemaining = bMoving ? .1 : FMath::Max(0.,MotionRemaining - Seconds);
	Speed = FMath::FInterpTo(Speed,MotionRemaining > 0. ? 1. : 0.,Seconds,5.);
	Bank = FMath::FInterpTo(Bank,0.,Seconds,4.);
	Hit = Health < LastHealth ? 1. : FMath::Max(0.,Hit - Seconds * 3.);
	LastHealth = Health;
	Attack = FMath::Min(1.,Attack + Seconds);
	if (Neck && Breath && !LastBreath)
	{
		bBreathing = true;
		Attack = 0.;
		Heading = (Breath - 1) * .01;
		Origin = {Point.X,Point.Y,0.};
	}
	else if (Target && Target != LastTarget && (!bBreathing || Attack >= .68))
	{
		const auto* Enemy = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target);
		if (Enemy)
		{
			Aim = Enemy->GetActorLocation() + FVector(0.,0.,60.);
			Heading = (Aim - Point).Rotation().Yaw;
			Attack = 0.;
			bBreathing = false;
		}
	}
	else if (bMoving && Attack >= .68)
	{
		const double Yaw = Delta.Rotation().Yaw;
		const double Turn = FMath::FindDeltaAngleDegrees(Heading,Yaw);
		if (FMath::Abs(Turn) > 2.)
		{
			Bank = FMath::Clamp(Turn,-28.,28.);
		}
		Heading = Yaw;
	}
	LastTarget = Target;
	LastBreath = Breath;
	Cycle = FMath::Fmod(Cycle + Seconds * ((Neck ? 3.8 : 5.6) + 3. * Speed),UE_DOUBLE_TWO_PI);
	const double Beat = FMath::Sin(Cycle);
	const double Reach = FMath::SmoothStep(.09,.22,Attack) - FMath::SmoothStep(.45,.68,Attack);
	SetRelativeRotation(FRotator(0.,Heading,Bank));
	double Fold = 0.;
	if (LaunchAge >= 0.)
	{
		// The simulated unit stays at its authoritative exit while the visual catches up.
		LaunchAge += Seconds;
		const double T = FMath::Min(1., LaunchAge / 1.46);
		Fold = 1. - FMath::SmoothStep(.07,.48,T);
		const double Turn = FMath::SmoothStep(.42,1.,T);
		FVector Pose = FMath::Lerp(LaunchStart, Point, FMath::SmoothStep(.17,1.,T));
		Pose.Z = FMath::Lerp(LaunchStart.Z, Point.Z, FMath::SmoothStep(.06,.94,T));
		SetWorldLocationAndRotation(Pose, FRotator(19. * FMath::Sin(T * UE_DOUBLE_PI),
			90. + Turn * FMath::FindDeltaAngleDegrees(90., Heading), Turn * Bank));
		if (T >= 1.)
		{
			LaunchAge = -1.;
			SetRelativeLocation(FVector::ZeroVector);
		}
	}
	Body->SetRelativeLocationAndRotation({0.,0.,-12. * Beat},FRotator(-6. * Speed,0.,-16. * Hit));
	Tail->SetRelativeRotation(FRotator(7. * FMath::Sin(Cycle - .6),-.86 * Bank + (Neck ? 9. : 3.) * Beat,0.));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Stroke = FMath::Lerp(Beat * ((Neck ? 15. : 6.) + 22. * Speed), -54., Fold);
		Wings[I]->SetRelativeRotation(FRotator(0.,0.,Side * (Stroke + (I ? 40. * Hit : 0.))));
		const double Tip = FMath::Lerp((Neck ? 19. : 13.) * FMath::Sin(Cycle - .82), 69., Fold);
		Tips[I]->SetRelativeRotation(FRotator(0.,Side * (8. * Speed + 26. * Fold),Side * Tip));
	}
	if (Neck)
	{
		const double Draw = FMath::Sin(UE_DOUBLE_PI * FMath::Min(1.,Attack / .18));
		Neck->SetRelativeRotation(FRotator(4. * Beat + 30. * Draw - 37. * Reach,0.,0.));
		Emitter->SetRelativeRotation(FRotator(-18. * Draw - 19. * Reach,0.,0.));
	}
	else
	{
		Emitter->SetRelativeRotation(FRotator(-25. + 84. * Reach,0.,0.));
	}
	Strike();
}

void URealmAerieVisual::Descend(double Seconds)
{
	Fall += Seconds;
	const double T = FMath::Min(1.,Fall / 1.3);
	const double Curl = FMath::SmoothStep(0.,.67,T);
	const FVector Drift = FRotator(0.,Heading,0.).Vector() * (185. * T);
	SetRelativeLocationAndRotation(Drift - FVector(0.,0.,1150. * T * T),
		FRotator(-46. * T,Heading + 32. * T,(Neck ? 39. : 98.) * T));
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.84,1.,T)));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Roll = (I ? 1. : -1.) * Curl;
		Wings[I]->SetRelativeRotation(FRotator(0.,35. * Roll,56. * Roll));
		Tips[I]->SetRelativeRotation(FRotator(0.,0.,96. * Roll));
	}
	if (Neck)
	{
		Neck->SetRelativeRotation(FRotator(60. * Curl,0.,0.));
		Emitter->SetRelativeRotation(FRotator(-82. * Curl,0.,0.));
	}
}

void URealmAerieVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds,Tick,Function);
	if (Fall >= 0.)
	{
		Descend(Seconds);
		return;
	}
	const auto* Unit = Cast<ARealmUnit>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Unit || !Player || bReleased || Unit->IsHidden())
	{
		return;
	}
	const uint32 Id = Unit->GetEntityId();
	if (GetNetMode() == NM_Standalone)
	{
		const auto* Mode = GetWorld()->GetAuthGameMode();
		const auto* Combat = Mode ? Mode->FindComponentByClass<URealmCombatComponent>() : nullptr;
		const auto* Fog = GetWorld()->GetSubsystem<URealmFogOfWarSubsystem>();
		const auto* Shot = Combat ? Combat->RecentShots().FindByPredicate([&](const FRealmShot& Item)
		{
			return Item.Source == Id && Fog->CanObserve(Player->GetSeatId(),Item.Target);
		}) : nullptr;
		Present(Seconds,Unit->GetHealth(),Shot ? Shot->Target : 0,Combat ? Combat->VisibleCastHeading(Id,Player->GetSeatId()) : 0);
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds,Row->Health,Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0],Row->CastHeading);
	}
}

void URealmAerieVisual::Wreck()
{
	auto* Unit = Cast<ARealmUnit>(GetOwner());
	const auto* Player = Cast<ARealmPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Unit || bReleased || Unit->IsHidden() || !Player || !Unit->IsVisibleTo(Player->GetSeatId()))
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
	Shell->SetActorLocation(Unit->GetActorLocation());
	Shell->SetActorEnableCollision(false);
	auto* Dark = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/RealmPalette/MI_Realm_graphite.MI_Realm_graphite"));
	auto* Rig = Assemble(Shell,Neck != nullptr,Dark,true);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Heading = Heading;
	Rig->Fall = 0.;
	Rig->SetRelativeRotation(GetRelativeRotation());
	Shell->Tags.Add(TEXT("AerieRemnant"));
	Shell->SetLifeSpan(1.45f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
