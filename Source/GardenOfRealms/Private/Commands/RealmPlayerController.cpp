#include "Commands/RealmPlayerController.h"

#include "Core/RealmEntity.h"
#include "Camera/RealmCameraPawn.h"
#include "Core/RealmTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "InputKeyEventArgs.h"

void ARealmPlayerController::BeginPlay()
{
	Super::BeginPlay();
	Selection = FRealmSelection(GetWorld()->GetSubsystem<URealmEntityRegistry>());
	Selection.Replace(Seat, {});
}

void ARealmPlayerController::AssignSeat(uint8 InSeat)
{
	if (HasAuthority() && InSeat < MaxRealmSeats)
	{
		Seat = InSeat;
		Selection.Replace(Seat, {});
		FlushPressedKeys();
	}
}

void ARealmPlayerController::FlushPressedKeys()
{
	Press.Reset();
	LastClickTime = LastGroupTime = -1.;
	GroupMessage.Reset();
	Super::FlushPressedKeys();
}

bool ARealmPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	const bool bHandled = Super::InputKey(Params);
	if (Seat >= MaxRealmSeats || !IsLocalController() || !FSlateApplication::IsInitialized())
	{
		return bHandled;
	}
	const auto Modifiers = FSlateApplication::Get().GetModifierKeys();
	const double Now = GetWorld()->GetRealTimeSeconds();
	const bool bDown = Params.Event == IE_Pressed || Params.Event == IE_DoubleClick;
	if (Params.Key == EKeys::LeftMouseButton)
	{
		FVector2D Mouse;
		if (!GetMousePosition(Mouse.X, Mouse.Y))
		{
			Press.Reset();
			return bHandled;
		}
		if (bDown)
		{
			Press = Mouse;
			return true;
		}
		if (Params.Event == IE_Released && Press)
		{
			const bool bClick = (*Press - Mouse).SizeSquared() <= 25.;
			const bool bDouble = bClick && Now - LastClickTime <= .25 && (Mouse - PreviousClick).SizeSquared() <= 36.;
			SelectScreen(*Press, Mouse, Modifiers.IsShiftDown(), bDouble);
			LastClickTime = bClick && !bDouble ? Now : -1.;
			PreviousClick = Mouse;
			Press.Reset();
			return true;
		}
	}
	if (bDown)
	{
		static const TArray<FKey> Numbers{EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four,
			EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
		const int32 Index = Numbers.IndexOfByKey(Params.Key);
		if (Index != INDEX_NONE)
		{
			UseGroup(Index, Modifiers.IsControlDown(), Now);
			return true;
		}
	}
	return bHandled;
}

TOptional<FBox2D> ARealmPlayerController::GetDragRect() const
{
	FVector2D Mouse;
	if (!Press || !GetMousePosition(Mouse.X, Mouse.Y) || (*Press - Mouse).SizeSquared() <= 25.)
	{
		return {};
	}
	return FBox2D(Press->ComponentMin(Mouse), Press->ComponentMax(Mouse));
}

void ARealmPlayerController::SelectScreen(FVector2D Start, FVector2D End, bool bToggle, bool bSameType)
{
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	const FBox2D Bounds(Start.ComponentMin(End), Start.ComponentMax(End));
	const bool bBox = (End - Start).SizeSquared() > 25.;
	TArray<uint32> Candidates;
	TMultiMap<FName, uint32> OnScreen;
	const ARealmEntity* Closest = nullptr;
	double Best = TNumericLimits<double>::Max();
	int32 Width, Height;
	GetViewportSize(Width, Height);
	for (uint32 Id : Registry->VisibleIds(Seat))
	{
		const ARealmEntity* Entity = Registry->Find(Id);
		FVector2D Pixel;
		if (!Entity || Entity->GetOwnerSeat() != Seat ||
			!ProjectWorldLocationToScreen(Entity->GetActorLocation(), Pixel)
			|| Pixel.X < 0 || Pixel.Y < 0 || Pixel.X >= Width || Pixel.Y >= Height)
		{
			continue;
		}
		if (bBox)
		{
			if (Bounds.IsInsideOrOn(Pixel))
			{
				Candidates.Add(Id);
			}
			continue;
		}
		if (bSameType)
		{
			OnScreen.Add(Entity->GetDefinitionId(), Id);
		}
		FVector2D Top;
		ProjectWorldLocationToScreen(Entity->GetActorLocation() + FVector(0., 0., Entity->GetPickHeight()), Top);
		FVector2D Side;
		ProjectWorldLocationToScreen(Entity->GetActorLocation() + FVector(0., Entity->GetPickRadius(), 0.), Side);
		const double Radius = FMath::Max(8., (Pixel - Side).Size());
		const double Distance = FMath::PointDistToSegment(FVector(End, 0.), FVector(Pixel, 0.), FVector(Top, 0.));
		if (Distance <= Radius && Distance < Best)
		{
			Closest = Entity;
			Best = Distance;
		}
	}
	if (Closest && bSameType)
	{
		OnScreen.MultiFind(Closest->GetDefinitionId(), Candidates);
	}
	else if (Closest)
	{
		Candidates.Add(Closest->GetEntityId());
	}
	if (bToggle)
	{
		Selection.Toggle(Candidates);
	}
	else
	{
		Selection.Replace(Seat, Candidates);
	}
	GroupMessage.Reset();
	LastGroupTime = -1.;
}

void ARealmPlayerController::UseGroup(uint8 Index, bool bStore, double Time)
{
	if (bStore)
	{
		Selection.StoreGroup(Index);
		GroupMessage = FString::Printf(TEXT("已编入 %d 组"), Index);
		LastGroupTime = -1.;
		return;
	}
	Selection.RecallGroup(Index);
	GroupMessage = FString::Printf(TEXT("第 %d 组"), Index);
	if (Index == LastGroup && Time - LastGroupTime <= .35)
	{
		auto* Camera = Cast<ARealmCameraPawn>(GetPawn());
		const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
		const TArray<uint32> Live = GetSelectedIds();
		if (Camera && !Live.IsEmpty())
		{
			FVector Center = FVector::ZeroVector;
			for (uint32 Id : Live)
			{
				Center += Registry->Find(Id)->GetActorLocation();
			}
			Camera->FocusGround(Center / Live.Num());
		}
	}
	LastGroup = Index;
	LastGroupTime = Time;
}

FString ARealmPlayerController::GetSelectionMessage() const
{
	const int32 Count = GetSelectedIds().Num();
	if (Count == 0 && GroupMessage.IsEmpty())
	{
		return TEXT("左键点选或框选　·　双击同类　·　Shift 增减");
	}
	return FString::Printf(TEXT("%s　已选 %d　·　Ctrl + 数字编组　·　双按数字定位"), *GroupMessage, Count);
}
