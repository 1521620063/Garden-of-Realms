#include "UI/RealmSelectionHUD.h"

#include "Commands/RealmPlayerController.h"
#include "Core/RealmEntity.h"

void ARealmSelectionHUD::DrawHUD()
{
	Super::DrawHUD();
	auto* Player = Cast<ARealmPlayerController>(GetOwningPlayerController());
	if (!Player)
	{
		return;
	}
	const FLinearColor Mint(.34f, 1.f, .77f);
	if (const auto Drag = Player->GetDragRect())
	{
		const FVector2D A = Drag->Min;
		const FVector2D B = Drag->Max;
		DrawRect({.12f, .85f, .68f, .13f}, A.X, A.Y, B.X - A.X, B.Y - A.Y);
		DrawLine(A.X, A.Y, B.X, A.Y, Mint, 2);
		DrawLine(B.X, A.Y, B.X, B.Y, Mint, 2);
		DrawLine(B.X, B.Y, A.X, B.Y, Mint, 2);
		DrawLine(A.X, B.Y, A.X, A.Y, Mint, 2);
	}
	const TArray<FVector> Path = Player->GetWaypoints();
	for (int32 Index = 1; Index < Path.Num(); ++Index)
	{
		FVector2D A, B;
		if (Player->ProjectWorldLocationToScreen(Path[Index - 1], A) && Player->ProjectWorldLocationToScreen(Path[Index], B))
		{
			DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor::Black, 3.f);
			DrawLine(A.X, A.Y, B.X, B.Y, Mint, 1.5f);
			DrawRect(FLinearColor::Black, B.X - 6, B.Y - 6, 12, 12);
			DrawRect(Mint, B.X - 4, B.Y - 4, 8, 8);
		}
	}
	const auto* Registry = GetWorld()->GetSubsystem<URealmEntityRegistry>();
	for (uint32 Id : Player->GetSelectedIds())
	{
		const ARealmEntity* Entity = Registry->Find(Id);
		const FVector Center = Entity->GetActorLocation();
		const double Radius = Entity->GetPickRadius() + 35.;
		FVector2D Origin, AxisX, AxisY;
		if (!Player->ProjectWorldLocationToScreen(Center, Origin)
			|| !Player->ProjectWorldLocationToScreen(Center + FVector(Radius, 0., 0.), AxisX)
			|| !Player->ProjectWorldLocationToScreen(Center + FVector(0., Radius, 0.), AxisY))
		{
			continue;
		}
		// Fixed orthographic projection is affine. Project three points per ring.
		FVector2D Previous = AxisY;
		for (int32 I = 1; I <= 24; ++I)
		{
			const double Angle = UE_DOUBLE_TWO_PI * I / 24.;
			const FVector2D Pixel = Origin + (AxisX - Origin) * FMath::Sin(Angle) + (AxisY - Origin) * FMath::Cos(Angle);
			DrawLine(Previous.X, Previous.Y, Pixel.X, Pixel.Y, FLinearColor::Black, 4);
			DrawLine(Previous.X, Previous.Y, Pixel.X, Pixel.Y, Mint, 2);
			Previous = Pixel;
		}
	}
}
