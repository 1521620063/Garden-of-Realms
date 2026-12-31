#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmObservatoryVisual.h"
#include "Combat/RealmAbilityResolver.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmObservatoryRig, "GardenOfRealms.Art.ObservatoryRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmObservatoryRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("ARC"));
	const FVector Center(4400.,-8600.,0.);
	auto* Site = Match.World->SpawnActor<ARealmBuilding>(Center, FRotator::ZeroRotator);
	Site->Initialize(0, TEXT("ARC_B12"));
	Site->SetMaxHealth(2500);
	FRealmBlockout::Dress(Site, Data);
	FRealmBlockout::Dress(Site, Data);
	auto Part = [Site](FName Tag)
	{
		const auto Found = Site->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Found.Num() == 1 ? Cast<UStaticMeshComponent>(Found[0]) : nullptr;
	};
	auto* Base = Part(TEXT("ObservatoryBase"));
	auto* Orbit = Part(TEXT("ObservatoryOrbit"));
	auto* Dial = Part(TEXT("ObservatoryDial"));
	auto* Fork = Part(TEXT("ObservatoryFork"));
	auto* Scope = Part(TEXT("ObservatoryScope"));
	if (!TestTrue(TEXT("One assembled observatory with both tracks and optical mount"), Base && Orbit && Dial && Fork && Scope))
	{
		return false;
	}
	const int32 LampSlot = Base->GetMaterialIndex(TEXT("lamp"));
	TestTrue(TEXT("Pedestal carries the seat colour"), LampSlot != INDEX_NONE && Base->GetMaterial(LampSlot)
		&& Base->GetMaterial(LampSlot) != Base->GetStaticMesh()->GetMaterial(LampSlot));
	for (const auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Site))
	{
		TestTrue(TEXT("Optics do not obstruct navigation or selection"), Piece->GetStaticMesh()
			&& !Piece->CanEverAffectNavigation() && Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	TestTrue(TEXT("Tracks rotate independently of the fork"), Orbit->GetAttachParent() == Dial->GetAttachParent()
		&& Dial->GetAttachParent() == Fork->GetAttachParent() && Scope->GetAttachParent() == Fork
		&& Orbit->GetComponentLocation().Equals(Center + FVector(0.,0.,130.), .1)
		&& Dial->GetComponentLocation().Equals(Center + FVector(0.,0.,148.), .1));
	const FVector Pivot = Center + FVector(0.,0.,534.);
	TestTrue(TEXT("Optical origin agrees with authored rest pose"),
		Scope->GetComponentLocation().Equals(Pivot,.1)
		&& Scope->GetSocketLocation(TEXT("Emitter")).Equals(Center + FVector(312.,0.,950.),.1));
	Fork->SetRelativeRotation(FRotator(0.,90.,0.));
	Scope->SetRelativeRotation(FRotator(-13.,0.,0.));
	const FVector Axis = FRotator(0.,90.,0.).RotateVector(FRotator(-13.,0.,0.).RotateVector(FVector(.6,0.,.8)));
	TestTrue(TEXT("Azimuth and elevation carry the emitter"), Scope->GetSocketLocation(TEXT("Emitter")).Equals(
		Pivot + Axis * 520., .1));
	for (int32 I = 0; I < 4; ++I)
	{
		const auto* Lens = Part(FName(*FString::Printf(TEXT("ObservatoryLens%d"), I)));
		TestTrue(TEXT("Lens quadrant rides the optical centre"), Lens && Lens->GetAttachParent() == Scope
			&& Lens->GetComponentLocation().Equals(Pivot + Axis * 481., .1));
	}
	for (int32 I = 0; I < 6; ++I)
	{
		const auto* Mark = Part(FName(*FString::Printf(TEXT("ObservatoryMark%d"), I)));
		TestTrue(TEXT("Independent batch indicators stay dark at rest"), Mark && Mark->GetAttachParent() == Dial
			&& !Mark->IsVisible() && FMath::IsNearlyEqual(Mark->GetRelativeLocation().Size2D(),284.,.1));
	}
	auto* Rig = Site->FindComponentByClass<URealmObservatoryVisual>();
	if (!TestNotNull(TEXT("Presentation component"), Rig))
	{
		return false;
	}
	auto Lit = [&]()
	{
		int32 Count = 0;
		for (int32 I = 0; I < 6; ++I)
		{
			const auto* Mark = Part(FName(*FString::Printf(TEXT("ObservatoryMark%d"), I)));
			Count += Mark && Mark->IsVisible() ? 1 : 0;
		}
		return Count;
	};
	Rig->Present(.1, {}, false);
	TestTrue(TEXT("Folded scope starts low"), Scope->GetComponentLocation().Z < 370.);
	Rig->Present(2.3, {}, false);
	const auto Idle = Scope->GetSocketLocation(TEXT("Emitter"));
	Rig->Present(.9, {}, false);
	TestTrue(TEXT("Idle telescope sweeps the sky after rising"), Scope->GetComponentLocation().Equals(Pivot,.1)
		&& FVector::Dist(Idle, Scope->GetSocketLocation(TEXT("Emitter"))) > 12.);
	FRealmAreaCue Other;
	Other.Ability = TEXT("TAI_A17");
	Other.Pulses = 4;
	Other.Center = Center + FVector(1500.,0.,0.);
	Rig->Present(.1, {Other}, false);
	TestEqual(TEXT("Unrelated cues cannot engage optics"), Lit(), 0);
	for (int32 Count : {5,6})
	{
		FRealmAreaCue Stars;
		Stars.Ability = TEXT("ARC_A17");
		Stars.Center = Center + FVector(0.,1750.,0.);
		Stars.Pulses = Count;
		Stars.Radius = 1200;
		Stars.Steps = 160;
		Rig->Present(1., {Other, Stars}, false);
		const FVector Locked = Scope->GetSocketLocation(TEXT("Emitter"));
		TestTrue(TEXT("Telescope trains on the public bearing"), Locked.Y > Center.Y + 200.
			&& FMath::Abs(Locked.X - Center.X) < 1.);
		const auto* Last = Part(FName(*FString::Printf(TEXT("ObservatoryMark%d"), Count - 1)));
		const auto* Second = Part(TEXT("ObservatoryMark1"));
		if (!Last || !Second)
		{
			return false;
		}
		const FVector Slot = Second->GetRelativeLocation();
		TestTrue(TEXT("Full ring spaced by initial salvo size"), FMath::IsNearlyEqual(
			FMath::RadiansToDegrees(FMath::Atan2(Slot.Y,Slot.X)), 360. / Count, .1));
		for (int32 Left = Count; Left > 0; --Left)
		{
			Stars.Pulses = Left;
			Stars.Steps = 20;
			Rig->Present(.5, {Stars, Other}, false);
			TestEqual(TEXT("Only remaining batches are lit"), Lit(), Left);
			TestTrue(TEXT("Indicators extinguish in place without changing aim"),
				Slot.Equals(Second->GetRelativeLocation(),.1) && Last->IsVisible() == (Left == Count)
				&& Locked.Equals(Scope->GetSocketLocation(TEXT("Emitter")),.1));
		}
		Rig->Present(.05, {Other}, false);
		TestEqual(TEXT("Final pulse clears every lamp"), Lit(), 0);
	}
	Rig->Present(.2, {}, true);
	TestTrue(TEXT("Damaged scope slips off elevation"), Scope->GetRelativeRotation().Pitch < -10.);
	return true;
}

#endif
