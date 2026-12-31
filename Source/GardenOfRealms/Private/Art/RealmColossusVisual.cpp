#include "Art/RealmColossusVisual.h"

#include "Art/RealmArcaneGateVisual.h"
#include "Buildings/RealmBuilding.h"
#include "EngineUtils.h"

#include "Civilizations/RealmCivilizationComponent.h"
#include "Combat/RealmCombatComponent.h"
#include "Commands/RealmOrderRouter.h"
#include "Commands/RealmPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FogOfWar/RealmFogOfWarSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInterface.h"
#include "Units/RealmUnit.h"

URealmColossusVisual::URealmColossusVisual()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool URealmColossusVisual::Attach(ARealmEntity* Unit, UMaterialInterface* Color)
{
	if (Unit->FindComponentByClass<URealmColossusVisual>())
	{
		return true;
	}
	auto* Rig = Assemble(Unit, Unit->GetDefinitionId() == TEXT("ARC_U15"), Color, false);
	if (!Rig)
	{
		return false;
	}
	const auto* Player = Cast<ARealmPlayerController>(Unit->GetWorld()->GetFirstPlayerController());
	if (Player && Unit->GetOwnerSeat() == Player->GetSeatId())
	{
		for (TActorIterator<ARealmBuilding> It(Unit->GetWorld()); It; ++It)
		{
			auto* College = It->FindComponentByClass<URealmArcaneGateVisual>();
			if (College && It->GetOwnerSeat() == Unit->GetOwnerSeat()
				&& College->BeginMarch(Unit->GetActorLocation(), Rig->Doorway))
			{
				Rig->MarchAge = 0.;
				Rig->Previous = Rig->Doorway;
				Rig->Heading = 90.;
				Rig->SetWorldLocationAndRotation(Rig->Doorway, FRotator(0.,90.,0.));
				Rig->SetRelativeScale3D(FVector(.39));
				break;
			}
		}
	}
	return true;
}

URealmColossusVisual* URealmColossusVisual::Assemble(AActor* Owner, bool bTitan, UMaterialInterface* Color, bool bShell)
{
	const TCHAR* Folder = bTitan ? TEXT("Titan") : TEXT("Sentinel");
	const TCHAR* Code = bTitan ? TEXT("ARC_U15") : TEXT("ARC_U14");
	TArray<FName> Keys = {TEXT("Body"), TEXT("FootL"), TEXT("FootR"), TEXT("ArmL"), TEXT("ArmR")};
	if (bTitan)
	{
		Keys.Append({TEXT("Core"), TEXT("Gyro"), TEXT("Waist"), TEXT("CrownA"), TEXT("CrownB")});
	}
	else
	{
		Keys.Append({TEXT("Shield"), TEXT("Spear")});
	}
	TMap<FName, UStaticMesh*> Assets;
	for (FName Name : Keys)
	{
		const FString Key = FString(Code) + TEXT("_") + Name.ToString();
		const FString Path = FString::Printf(TEXT("/Game/Civilizations/Arcane/%s/%s.%s"), Folder, *Key, *Key);
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
		{
			return nullptr;
		}
		Assets.Add(Name, Mesh);
	}
	if (!Assets.FindChecked(TEXT("ArmR"))->FindSocket(bTitan ? TEXT("Emitter") : TEXT("Fist")))
	{
		return nullptr;
	}
	auto* Rig = NewObject<URealmColossusVisual>(Owner);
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
		Part->ComponentTags.Add(FName(*(FString(TEXT("Colossus")) + Key)));
		if (Part->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE)
		{
			Part->SetMaterialByName(TEXT("lamp"), Color);
		}
		Part->RegisterComponent();
		return Part;
	};
	Rig->Body = Piece(Rig, TEXT("Body"), {0.,0.,bTitan ? 395. : 318.});
	for (bool bRight : {false, true})
	{
		const double Side = bRight ? 1. : -1.;
		Rig->Feet.Add(Piece(Rig, bRight ? TEXT("FootR") : TEXT("FootL"),
			{0.,Side * (bTitan ? 80. : 68.),bTitan ? 195. : 161.}));
		Rig->Arms.Add(Piece(Rig->Body, bRight ? TEXT("ArmR") : TEXT("ArmL"),
			{0.,Side * (bTitan ? 183. : 153.),bTitan ? 67. : 35.}));
	}
	if (bTitan)
	{
		Rig->Core = Piece(Rig->Body, TEXT("Core"), FVector::ZeroVector);
		Rig->Gyro = Piece(Rig->Body, TEXT("Gyro"), FVector::ZeroVector);
		Rig->Waist = Piece(Rig, TEXT("Waist"), {0.,0.,247.});
		Rig->CrownA = Piece(Rig->Body, TEXT("CrownA"), {0.,0.,198.});
		Rig->CrownB = Piece(Rig->Body, TEXT("CrownB"), {0.,0.,198.});
	}
	else
	{
		Rig->Shield = Piece(Rig->Body, TEXT("Shield"), {110.,-218.,-73.});
		Rig->Spear = Piece(Rig->Arms[1], TEXT("Spear"),
			Rig->Arms[1]->GetSocketTransform(TEXT("Fist"), RTS_Component).GetLocation());
	}
	if (bShell && Rig->Shield)
	{
		if (auto* Stroke = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Arcane/Healer/ARC_U09_Link.ARC_U09_Link")))
		{
			Assets.Add(TEXT("Fracture"), Stroke);
			for (int32 I = 0; I < 4; ++I)
			{
				const double Angle = I * UE_DOUBLE_HALF_PI + .3;
				const FVector Ray(0., FMath::Cos(Angle), FMath::Sin(Angle));
				auto* Crack = Piece(Rig->Shield, TEXT("Fracture"), FVector(145.,0.,0.) + Ray * 53.);
				Crack->SetRelativeRotation(Ray.Rotation());
				Crack->SetMaterial(0, Color);
				Crack->SetVisibility(false);
				Rig->Fractures.Add(Crack);
			}
		}
	}
	return Rig;
}

void URealmColossusVisual::Present(double Seconds, int32 Health, uint32 Target, bool bField)
{
	FVector Point = GetOwner()->GetActorLocation();
	if (MarchAge >= 0.)
	{
		// Keep selection, orders and combat on the simulated unit at the real exit.
		MarchAge += Seconds;
		const double T = Target ? 1. : FMath::Min(1., MarchAge / 1.79);
		Point = FMath::Lerp(Doorway, Point, T);
		SetWorldLocation(Point);
		SetRelativeScale3D(FVector(.39 + .61 * FMath::SmoothStep(.27, .89, T)));
		if (T >= 1.)
		{
			MarchAge = -1.;
			SetRelativeLocation(FVector::ZeroVector);
		}
	}
	const FVector Travel = Point - Previous;
	Previous = Point;
	const double Distance = Travel.Size2D();
	const bool bMoving = Distance > 1. && Distance < 400.;
	MotionRemaining = bMoving ? .1 : FMath::Max(0., MotionRemaining - Seconds);
	Speed = FMath::FInterpTo(Speed, MotionRemaining > 0. ? 1. : 0., Seconds, 7.);
	Hit = Health < LastHealth ? 1. : FMath::Max(0., Hit - Seconds * 3.);
	LastHealth = Health;
	Spread = FMath::FInterpConstantTo(Spread, bField ? 1. : 0., Seconds, 3.);
	Phase = FMath::Fmod(Phase + Seconds, UE_DOUBLE_TWO_PI);
	const double Before = Attack;
	Attack = FMath::Min(1., Attack + Seconds);
	if (Target && Target != LastTarget)
	{
		if (const auto* Enemy = GetWorld()->GetSubsystem<URealmEntityRegistry>()->Find(Target))
		{
			Aim = Enemy->GetActorLocation() + FVector(0.,0.,80.);
			Heading = (Aim - Point).Rotation().Yaw;
			Attack = 0.;
		}
	}
	LastTarget = Target;
	if (bMoving)
	{
		// Advance the gait by distance so a slowed unit takes fewer steps.
		Stride = FMath::Fmod(Stride + Distance * UE_DOUBLE_TWO_PI / (Core ? 395. : 340.), UE_DOUBLE_TWO_PI);
		if (Attack > .75)
		{
			Heading = Travel.Rotation().Yaw;
		}
	}
	SetRelativeRotation(FRotator(0., Heading, 0.));
	const double Swing = Speed * FMath::Sin(Stride);
	const double Shift = Speed * FMath::Cos(Stride);
	const double Bob = 3. * FMath::Sin(Phase * 2.) - 12. * FMath::Abs(Shift);
	const double Push = FMath::SmoothStep(0.,.24,Attack) - FMath::SmoothStep(.44,.79,Attack);
	Body->SetRelativeLocationAndRotation({0., 11. * Shift, (Core ? 395. : 318.) + Bob},
		FRotator(-5. * Speed + 9. * Hit, -6. * Swing, 4. * Shift + 16. * Hit));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Lift = FMath::Max(0., Side * Shift);
		Feet[I]->SetRelativeLocationAndRotation({Side * Swing * (Core ? 72. : 58.), Side * (Core ? 80. : 68.),
			(Core ? 195. : 161.) + 42. * Lift}, FRotator(9. * Lift, 0., 0.));
		Arms[I]->SetRelativeRotation(FRotator(-Side * 13. * Swing + (I ? 48. : 24.) * Push + 12. * Spread, 0., 0.));
	}
	if (Core)
	{
		Core->SetRelativeLocationAndRotation({195. * Push,0.,0.}, FRotator(0.,Phase * 114.,0.));
		Gyro->SetRelativeRotation(FRotator(0.,-Phase * 114.,0.));
		Waist->SetRelativeLocation({0.,0.,247. + Bob});
		for (auto* Crown : {CrownA.Get(), CrownB.Get()})
		{
			const double Side = Crown == CrownA ? 1. : -1.;
			Crown->SetRelativeLocationAndRotation({0.,Side * 68. * Spread,198. + 48. * Spread},
				FRotator(0.,Side * Phase * 57.29578,Side * 18. * Spread));
		}
		return;
	}
	const double Brace = FMath::Max(Push, Spread);
	Shield->SetRelativeLocationAndRotation({110. + 23. * Brace,-218. + 78. * Brace,-73. + 49. * Brace},
		FRotator(5. * Swing, -28. * (1. - Brace), Phase * 57.29578));
	const FTransform Fist = Arms[1]->GetSocketTransform(TEXT("Fist"));
	if (Before < .24 && Attack >= .24)
	{
		Release = Fist.GetLocation();
	}
	if (Attack >= .24 && Attack < .72)
	{
		const double T = (Attack - .24) / .48;
		const FVector Arc(0.,0.,320. * T * (1. - T));
		const FVector Tangent = Aim - Release + FVector(0.,0.,320. * (1. - 2. * T));
		Spear->SetWorldLocationAndRotation(FMath::Lerp(Release, Aim, T) + Arc, Tangent.Rotation());
	}
	else
	{
		Spear->SetWorldLocationAndRotation(Fist.GetLocation(), Fist.GetRotation());
	}
	Spear->SetRelativeScale3D(FVector(Attack < .72 ? 1. : FMath::SmoothStep(.72,.98,Attack)));
}

void URealmColossusVisual::Collapse(double Seconds)
{
	Fall += Seconds;
	const double T = FMath::Min(1., Fall / 1.3);
	const double Sink = FMath::SmoothStep(.12,.8,T * T);
	SetRelativeScale3D(FVector(1. - FMath::SmoothStep(.82,1.,T)));
	Body->SetRelativeLocation({0.,0., FMath::Lerp(Core ? 395. : 318., 98., Sink)});
	Body->SetRelativeRotation(FRotator(-32. * Sink,0.,17. * Sink));
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		Arms[I]->SetRelativeLocation({0., Side * (Core ? 183. - 95. * Sink : 153. + 104. * Sink), (Core ? 67. : 35.) - 38. * Sink});
		Arms[I]->SetRelativeRotation(FRotator(51. * Sink,0.,Side * 39. * Sink));
		Feet[I]->SetRelativeScale3D({1.,1.,1. - .6 * Sink});
		Feet[I]->SetRelativeLocation({0.,Side * (Core ? 80. : 68.), (Core ? 195. : 161.) * (1. - .6 * Sink)});
	}
	if (Core)
	{
		Core->SetRelativeScale3D(FVector(1. - Sink));
		Waist->SetRelativeLocation({0.,0.,247. - 202. * Sink});
		CrownA->SetRelativeLocation({0.,0.,198. - 184. * Sink});
		CrownB->SetRelativeLocation({0.,0.,198. - 217. * Sink});
	}
	else
	{
		const double Split = FMath::SmoothStep(0.,.25,T);
		for (auto& Crack : Fractures)
		{
			Crack->SetVisibility(true);
			Crack->SetRelativeScale3D({1.31 * Split,8.,8.});
		}
		Shield->SetRelativeLocationAndRotation({110. + 113. * Sink,-218.,-73.}, FRotator(-58. * Sink,-27.,43. * Sink));
	}
}

void URealmColossusVisual::TickComponent(float Seconds, ELevelTick Tick, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Seconds,Tick,Function);
	if (Fall >= 0.)
	{
		Collapse(Seconds);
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
		const auto* Orders = GetWorld()->GetSubsystem<URealmOrderRouter>();
		const auto* Civ = Orders ? Orders->Civilization.Get() : nullptr;
		Present(Seconds, Unit->GetHealth(), Shot ? Shot->Target : 0, Civ && Civ->Abilities.FieldSteps(Id) > 0);
		return;
	}
	const auto* Row = Player->BattleView().Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	if (Row && !Row->bRemembered)
	{
		Present(Seconds, Row->Health, Row->ShotTargets.IsEmpty() ? 0 : Row->ShotTargets[0], Row->bColossusField);
	}
}

void URealmColossusVisual::Wreck()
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
	auto* Rig = Assemble(Shell,Core != nullptr,Dark,true);
	if (!Rig)
	{
		Shell->Destroy();
		return;
	}
	Rig->Heading = Heading;
	Rig->Body->SetRelativeTransform(Body->GetRelativeTransform());
	for (int32 I = 0; I < 2; ++I)
	{
		Rig->Feet[I]->SetRelativeTransform(Feet[I]->GetRelativeTransform());
		Rig->Arms[I]->SetRelativeTransform(Arms[I]->GetRelativeTransform());
	}
	if (Shield)
	{
		Rig->Shield->SetRelativeTransform(Shield->GetRelativeTransform());
		Rig->Spear->SetVisibility(false);
	}
	else
	{
		Rig->Gyro->SetRelativeRotation(Gyro->GetRelativeRotation());
		Rig->CrownA->SetRelativeTransform(CrownA->GetRelativeTransform());
		Rig->CrownB->SetRelativeTransform(CrownB->GetRelativeTransform());
	}
	Rig->Fall = 0.;
	Rig->SetRelativeRotation(GetRelativeRotation());
	Shell->Tags.Add(TEXT("ColossusRemnant"));
	Shell->SetLifeSpan(1.45f);
	bReleased = true;
	SetVisibility(false,true);
	SetComponentTickEnabled(false);
}
