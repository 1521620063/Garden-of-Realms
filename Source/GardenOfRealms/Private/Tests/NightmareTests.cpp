#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

namespace
{
const TCHAR* const NightmareParts[] = {
	TEXT("Body"), TEXT("Neck"), TEXT("Rider"), TEXT("Arm"), TEXT("Lance"), TEXT("Javelin"), TEXT("Tail"),
	TEXT("ManeL"), TEXT("ManeR"), TEXT("ThighFL"), TEXT("ThighFR"), TEXT("ThighBL"), TEXT("ThighBR"),
	TEXT("HoofFL"), TEXT("HoofFR"), TEXT("HoofBL"), TEXT("HoofBR")
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightmareAssets, "GardenOfRealms.Art.NightmareAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightmareAssets::RunTest(const FString& Parameters)
{
	auto Load = [&](FName Name)
	{
		const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("Nightmare/");
		const FString Key = TEXT("NGT_U07_") + Name.ToString();
		const FString Path = TEXT("/Game/Civilizations/EternalNight/") + Folder + Key + TEXT(".") + Key;
		const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (TestNotNull(Key, Mesh))
		{
			TestEqual(Key + TEXT(" LODs"), Mesh->GetNumLODs(), 3);
		}
		return Mesh;
	};
	const auto* Hull = Load(TEXT("Mesh"));
	const auto* Body = Load(TEXT("Body"));
	if (!Hull || !Body)
	{
		return false;
	}
	const FBox Bounds = Hull->GetBoundingBox();
	TestTrue(TEXT("Grounded horse and raised rider"), FMath::Abs(Bounds.Min.Z) < .7 && Bounds.Max.Z > 300.
		&& Bounds.GetSize().X > Bounds.GetSize().Y * 1.6);
	TestTrue(TEXT("Seat stripe and neutral remnant"), Body->GetMaterialIndex(TEXT("lamp")) != INDEX_NONE
		&& Body->GetMaterialIndex(TEXT("graphite")) != INDEX_NONE);
	const auto* Origin = Hull->FindSocket(TEXT("Body"));
	const auto* Hand = Hull->FindSocket(TEXT("Hand_R"));
	const auto* Grip = Body->FindSocket(TEXT("Hand_R"));
	if (!TestTrue(TEXT("Right hand on saddle reference"), Origin && Hand && Grip
		&& Hand->RelativeLocation.Equals(Origin->RelativeLocation + Grip->RelativeLocation, .2)))
	{
		return false;
	}
	for (FName Name : NightmareParts)
	{
		const auto* Part = Name == TEXT("Body") ? Body : Load(Name);
		const auto* Joint = Body->FindSocket(Name);
		const auto* Full = Hull->FindSocket(Name);
		if (!TestTrue(Name.ToString() + TEXT(" pivot"), Part && Joint && Full
			&& Full->RelativeLocation.Equals(Origin->RelativeLocation + Joint->RelativeLocation, .2)))
		{
			continue;
		}
		if (Name == TEXT("Arm") || Name == TEXT("Rider") || Name == TEXT("Javelin"))
		{
			const auto* Socket = Part->FindSocket(TEXT("Hand_R"));
			TestTrue(Name.ToString() + TEXT(" grip"), Socket
				&& Hand->RelativeLocation.Equals(Full->RelativeLocation + Socket->RelativeLocation, .2));
		}
		if (Name == TEXT("Lance"))
		{
			const FVector Size = Part->GetBoundingBox().GetSize();
			TestTrue(TEXT("Slender shoulder lance"), Size.X > 240. && Size.X > 4. * Size.Y);
		}
		if (Name.ToString().StartsWith(TEXT("Hoof")))
		{
			TestTrue(Name.ToString() + TEXT(" at ground"), FMath::Abs(Full->RelativeLocation.Z + Part->GetBoundingBox().Min.Z) < .6);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightmareRig, "GardenOfRealms.Art.NightmareRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightmareRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Knight catalog"), Data))
	{
		return false;
	}
	FResearchMatch Match(Data, TEXT("NGT"));
	auto* Unit = Match.World->SpawnActor<ARealmUnit>(FVector(-450., -8000., 0.), FRotator::ZeroRotator);
	Unit->Initialize(0, TEXT("NGT_U07"));
	Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(TEXT("NGT_U07")).Health);
	FRealmBlockout::Dress(Unit, Data);
	FRealmBlockout::Dress(Unit, Data);
	const UStaticMeshComponent* Arm = nullptr;
	const UStaticMeshComponent* Javelin = nullptr;
	for (FName Name : NightmareParts)
	{
		const FName Tag(*(TEXT("Nightmare") + Name.ToString()));
		const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		if (!TestEqual(Tag.ToString() + TEXT(" single component"), Pieces.Num(), 1))
		{
			return false;
		}
		const auto* Piece = CastChecked<UStaticMeshComponent>(Pieces[0]);
		const UStaticMesh* Mesh = Piece->GetStaticMesh();
		TestTrue(Tag.ToString() + TEXT(" visual only"), Mesh && Mesh->GetName() == TEXT("NGT_U07_") + Name.ToString()
			&& Piece->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Piece->CanEverAffectNavigation());
		if (Name == TEXT("Body") && Mesh)
		{
			const int32 Slot = Mesh->GetMaterialIndex(TEXT("lamp"));
			TestTrue(TEXT("Seat colour assigned"), Slot >= 0 && Piece->GetMaterial(Slot)
				&& Piece->GetMaterial(Slot) != Mesh->GetMaterial(Slot));
		}
		if (Name == TEXT("Arm"))
		{
			Arm = Piece;
		}
		if (Name == TEXT("Javelin"))
		{
			Javelin = Piece;
		}
	}
	TestTrue(TEXT("Javelin starts in the throwing hand"), Arm && Javelin && Javelin->IsVisible()
		&& Arm->GetSocketLocation(TEXT("Hand_R")).Equals(Javelin->GetSocketLocation(TEXT("Hand_R")), .25));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightmareWitnesses, "GardenOfRealms.Art.NightmareWitnesses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightmareWitnesses::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Knight catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"), TEXT("ARC"));
	const FVector Start(0., -8000., 0.);
	auto Spawn = [&](uint8 Seat, FName Type, FVector Point)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(Point, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(1000);
		return Unit;
	};
	auto* Knight = Spawn(0, TEXT("NGT_U07"), Start);
	const uint32 Id = Knight->GetEntityId();
	Spawn(1, TEXT("FED_U01"), Start + FVector(400., 240., 0.));
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	auto Charge = [&](double Distance, uint8 Layer)
	{
		FRealmOrder Order;
		Order.Kind = ERealmOrderKind::Ability;
		Order.Sequence = M.Router->LastConsumed(0) + 1;
		Order.UnitIds = {Id};
		Order.DefinitionId = TEXT("NGT_A07");
		Order.Destination = Start + FVector(0., Distance, 0.);
		Order.RoadLayer = Layer;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	TestTrue(TEXT("Only two witnesses at the start"), Fog->CanObserve(1, Id) && !Fog->CanObserve(2, Id));
	TestTrue(TEXT("Invalid charge cannot signal or move"), !Charge(701., 0) && !Charge(700., 1)
		&& !M.Combat->VisibleCastHeading(Id, 0) && !M.Combat->VisibleCastHeading(Id, 1)
		&& Knight->GetActorLocation().Equals(Start) && !Knight->CombatSkillCooldown());
	TestTrue(TEXT("Legal full charge"), Charge(700., 0) && Knight->CombatSkillCooldown() == 380);
	TestTrue(TEXT("Witnesses get the forward bearing"), M.Combat->VisibleCastHeading(Id, 0) == 9001
		&& M.Combat->VisibleCastHeading(Id, 1) == 9001);
	Spawn(2, TEXT("ARC_U02"), Start + FVector(-400., 750., 0.));
	Fog->Advance();
	TestTrue(TEXT("A late observer cannot recover the charge"), Fog->CanObserve(2, Id) && !M.Combat->VisibleCastHeading(Id, 2));
	for (int32 I = 0; I < 6; ++I)
	{
		M.Combat->ResolveStep(M.State->Step() + 1);
	}
	TestTrue(TEXT("Cue expires independently of cooldown"), !M.Combat->VisibleCastHeading(Id, 0)
		&& !M.Combat->VisibleCastHeading(Id, 1) && Knight->CombatSkillCooldown() > 0);
	return true;
}

#endif
