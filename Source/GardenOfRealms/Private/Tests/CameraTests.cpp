#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/RealmCameraPawn.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "SceneView.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCameraTest, "GardenOfRealms.Camera.ClampView",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCameraTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ARealmCameraPawn* Pawn = World->SpawnActor<ARealmCameraPawn>();
	UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>();
	constexpr double HalfMap = 26000.;
	double MaxError = 0.;
	int32 Samples = 0;
	for (const FIntPoint Size : {FIntPoint(1920, 1080), FIntPoint(2560, 1440)})
	{
		const FIntRect Rect(FIntPoint::ZeroValue, Size);
		const FVector2D Pixels(Size);
		for (float Input : {10.f, 100.f, 250.f})
		{
			Pawn->SetViewWidth(Input);
			const float Width = Camera->OrthoWidth / 100.f;
			TestEqual(TEXT("Width"), Width, FMath::Clamp(Input, 45.f, 180.f));
			for (double North : {-1., 1.})
			{
				for (double East : {-1., 1.})
				{
					const FVector Corner(North * HalfMap, East * HalfMap, 0.);
					const FVector2D UV((East + 1.) / 2., (1. - North) / 2.);
					TestTrue(TEXT("Minimap orientation"), Pawn->GroundToMap(Corner).Equals(UV, 1.e-5));
					TestTrue(TEXT("Minimap destination"), Pawn->MapToGround(UV).Equals(Corner, 1.));
					Pawn->FocusGround(Corner);
					FMinimalViewInfo POV;
					Camera->GetCameraView(0.f, POV);
					TestTrue(TEXT("Pitch"), FMath::IsNearlyEqual(POV.Rotation.Pitch, -55., 0.001));
					if (FMath::IsNearlyZero(POV.Rotation.Pitch))
					{
						continue;
					}
					FMatrix View, Projection, VP;
					UGameplayStatics::CalculateViewProjectionMatricesFromMinimalView(POV, {}, View, Projection, VP);
					const double HalfY = Width * 50.;
					const double HalfX = HalfY * Size.Y / Size.X / FMath::Sin(FMath::DegreesToRadians(55.));
					const FVector Center(North * (HalfMap - HalfX), East * (HalfMap - HalfY), 0.);
					FVector2D Screen;
					TestTrue(TEXT("Projected"), FSceneView::ProjectWorldToScreen(Center, Rect, VP, Screen));
					TestTrue(TEXT("Centered"), Screen.Equals(Pixels * .5, 1.));
					for (FVector2D P : {FVector2D(0,0), FVector2D(1,0), FVector2D(0,1), FVector2D(1,1), FVector2D(.5,.5)})
					{
						FVector Origin, Direction;
						FSceneView::DeprojectScreenToWorld(P * Pixels, Rect, VP.Inverse(), Origin, Direction);
						const FVector Ground = Origin - Direction * (Origin.Z / Direction.Z);
						const FVector Expected = Center + FVector((1. - 2. * P.Y) * HalfX, (2. * P.X - 1.) * HalfY, 0.);
						MaxError = FMath::Max(MaxError, FVector::Dist(Ground, Expected));
						TestTrue(TEXT("Inside map"), Ground.GetAbsMax() <= HalfMap + 1.);
						++Samples;
					}
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Ground samples: %d, max error %.5f cm"), Samples, MaxError));
	TestEqual(TEXT("Projection samples"), Samples, 120);
	TestTrue(TEXT("Less than one building cell"), MaxError < 200.);
	Pawn->SetViewWidth(45.f);
	Pawn->FocusGround(FVector(HalfMap, HalfMap, 800.));
	Pawn->SetViewWidth(180.f);
	const FVector2D Edge = FVector2D(Pawn->GetActorLocation()) + Pawn->GetViewExtent();
	TestTrue(TEXT("Zoom reclamps at corner"), Edge.Equals(FVector2D(HalfMap, HalfMap), 1.));
	TestEqual(TEXT("Focus stays on ground"), Pawn->GetActorLocation().Z, 0.);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCameraBindingsTest, "GardenOfRealms.Camera.DefaultBindings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRealmCameraBindingsTest::RunTest(const FString& Parameters)
{
	const auto* Context = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Realm.IMC_Realm"));
	if (!TestNotNull(TEXT("Camera controls"), Context))
	{
		return false;
	}
	const TMap<FKey, FName> Expected{
		{EKeys::W, TEXT("IA_North")}, {EKeys::Up, TEXT("IA_North")},
		{EKeys::S, TEXT("IA_South")}, {EKeys::Down, TEXT("IA_South")},
		{EKeys::A, TEXT("IA_West")}, {EKeys::Left, TEXT("IA_West")},
		{EKeys::D, TEXT("IA_East")}, {EKeys::Right, TEXT("IA_East")},
		{EKeys::MouseWheelAxis, TEXT("IA_Zoom")}};
	for (const auto& Pair : Expected)
	{
		TestTrue(Pair.Key.ToString(), Context->GetMappings().ContainsByPredicate([&](const FEnhancedActionKeyMapping& Mapping)
		{
			return Mapping.Action && Mapping.Key == Pair.Key && Mapping.Action->GetFName() == Pair.Value
				&& (Pair.Key != EKeys::MouseWheelAxis || Mapping.Action->ValueType == EInputActionValueType::Axis1D);
		}));
	}
	return true;
}

#endif
