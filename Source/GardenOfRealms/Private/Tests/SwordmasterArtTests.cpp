#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Art/RealmSwordmasterVisual.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmSwordmasterArt, "GardenOfRealms.Art.TaixuSwordmaster",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmSwordmasterArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("TAI"));
	auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector::ZeroVector, FRotator::ZeroRotator);
	Unit->Initialize(0, TEXT("TAI_U06"));
	Unit->SetMaxHealth(713);
	FRealmBlockout::Dress(Unit, Data);
	auto Parts = [Unit](FName Tag) { return Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	if (!TestTrue(TEXT("Two heavy shoulders, five flying blades and a shield pearl"),
		Parts(TEXT("SwordmasterShoulder")).Num() == 2 && Parts(TEXT("SwordmasterBlade")).Num() == 5
		&& Parts(TEXT("SwordmasterPearl")).Num() == 1 && Parts(TEXT("SwordmasterBoot")).Num() == 2))
	{
		return false;
	}
	for (auto* Piece : TInlineComponentArray<UStaticMeshComponent*>(Unit))
	{
		TestTrue(TEXT("Three LODs without collision"), Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision
			&& Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetNumLODs() == 3);
	}
	const auto* Hull = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Taixu/TAI_U06_Mesh.TAI_U06_Mesh"));
	const auto* Root = Hull ? Hull->FindSocket(TEXT("SwordRoot")) : nullptr;
	const auto* Shield = Hull ? Hull->FindSocket(TEXT("Shield")) : nullptr;
	TestTrue(TEXT("Fan behind shoulders, pearl at breastplate"), Root && Shield
		&& Root->RelativeLocation.Equals({-64.,0.,168.}, .1) && Shield->RelativeLocation.Equals({48.,0.,211.}, .1));
	auto* Rig = Unit->FindComponentByClass<URealmSwordmasterVisual>();
	if (!TestNotNull(TEXT("Swordmaster rig"), Rig))
	{
		return false;
	}
	const auto* Pearl = CastChecked<UStaticMeshComponent>(Parts(TEXT("SwordmasterPearl"))[0]);
	TestFalse(TEXT("No pearl before casting"), Pearl->IsVisible());
	Rig->Present(.1f, 180, 120, 0, 713);
	TestTrue(TEXT("Pearl emerges from chest"), Pearl->IsVisible()
		&& Pearl->GetRelativeLocation().Equals(FVector(48.,0.,211.), .1));
	Rig->Present(.4f, 180, 112, 0, 713);
	const FVector Before = Pearl->GetRelativeLocation();
	Rig->Present(.1f, 100, 110, Match.Harvest->GetCore(1), 713);
	Rig->Present(.2f, 100, 106, 0, 713);
	int32 Drawn = 0;
	for (const auto* Blade : Parts(TEXT("SwordmasterBlade")))
	{
		Drawn += CastChecked<UStaticMeshComponent>(Blade)->GetRelativeLocation().X > 0.;
	}
	TestEqual(TEXT("Exactly one sword drawn"), Drawn, 1);
	TestTrue(TEXT("Pearl continues orbit during attack"), Pearl->IsVisible()
		&& FVector::Dist(Before, Pearl->GetRelativeLocation()) > 80.);
	Rig->Present(.4f, 100, 1, 0, 713);
	TestTrue(TEXT("Returns to chest on expiry"), FVector::Dist(Pearl->GetRelativeLocation(), FVector(48.,0.,211.)) < 32.);
	Rig->Present(.05f, 0, 0, 0, 713);
	TestFalse(TEXT("Natural expiry clears pearl"), Pearl->IsVisible());
	Rig->Present(.5f, 180, 110, 0, 713);
	Rig->Present(.05f, 0, 0, 0, 713);
	TestFalse(TEXT("Depletion clears pearl even without HP loss"), Pearl->IsVisible());
	const auto* Body = CastChecked<UStaticMeshComponent>(Parts(TEXT("SwordmasterBody"))[0]);
	TestTrue(TEXT("Depletion deflects torso"), Body->GetRelativeRotation().Pitch > 8.);
	return true;
}

#endif
