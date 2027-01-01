#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace
{
TArray<FName> NightVeilParts(bool bAssassin)
{
	TArray<FName> Parts = {TEXT("Body"), TEXT("Head"), TEXT("ThighL"), TEXT("ThighR"),
		TEXT("BootL"), TEXT("BootR"), TEXT("ArmL"), TEXT("ArmR"), TEXT("BracerL"), TEXT("BracerR"),
		TEXT("CloakL"), TEXT("CloakR")};
	if (bAssassin)
	{
		Parts.Append({TEXT("BladeL"), TEXT("BladeR")});
	}
	else
	{
		Parts.Append({TEXT("Staff"), TEXT("Window"), TEXT("Petal")});
	}
	return Parts;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightVeilAssets, "GardenOfRealms.Art.NightVeilAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightVeilAssets::RunTest(const FString& Parameters)
{
	for (bool bAssassin : {true, false})
	{
		const FString Prefix = bAssassin ? TEXT("NGT_U12_") : TEXT("NGT_U13_");
		auto Load = [&](FName Name)
		{
			const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("NightVeil/");
			const FString Key = Prefix + Name.ToString();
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
		if (!Hull || !Body || !TestNotNull(Prefix + TEXT(" hip"), Hull->FindSocket(TEXT("Body"))))
		{
			continue;
		}
		const auto Bounds = Hull->GetBoundingBox();
		TestTrue(Prefix + TEXT(" grounded"), FMath::Abs(Bounds.Min.Z) < 1.);
		TestTrue(Prefix + TEXT(" hood or tall staff"), bAssassin ? Bounds.Max.Z < 315. : Bounds.Max.Z > 315.);
		TestTrue(Prefix + TEXT(" seat bands and dark wreck"), Body->GetMaterialIndex(TEXT("lamp")) >= 0
			&& Body->GetMaterialIndex(TEXT("graphite")) >= 0);
		const FVector Origin = Hull->FindSocket(TEXT("Body"))->RelativeLocation;
		for (FName Name : NightVeilParts(bAssassin))
		{
			const auto* Piece = Name == TEXT("Body") ? Body : Load(Name);
			const auto* Joint = Body->FindSocket(Name);
			const auto* Pivot = Hull->FindSocket(Name);
			if (!TestTrue(Prefix + Name.ToString() + TEXT(" bind"), Piece && Joint && Pivot
				&& Pivot->RelativeLocation.Equals(Origin + Joint->RelativeLocation, .2)))
			{
				continue;
			}
			auto Check = [&](FName Socket)
			{
				const auto* Local = Piece->FindSocket(Socket);
				const auto* Whole = Hull->FindSocket(Socket);
				TestTrue(Prefix + Name.ToString() + Socket.ToString(), Local && Whole
					&& Whole->RelativeLocation.Equals(Pivot->RelativeLocation + Local->RelativeLocation, .2));
			};
			if (Name == TEXT("BracerL") || Name == TEXT("BladeL"))
			{
				Check(TEXT("Hand_L"));
			}
			if (Name == TEXT("BracerR") || Name == TEXT("BladeR") || Name == TEXT("Staff"))
			{
				Check(TEXT("Hand_R"));
			}
			if (Name == TEXT("Staff") || Name == TEXT("Window") || Name == TEXT("Petal"))
			{
				Check(TEXT("StaffTip"));
			}
			if (Name == TEXT("BladeL") || Name == TEXT("BladeR"))
			{
				TestTrue(TEXT("Reversed blade extends behind the grip"), Piece->GetBoundingBox().Min.X < -90.);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightVeilRig, "GardenOfRealms.Art.NightVeilRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightVeilRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"));
	for (bool bAssassin : {true, false})
	{
		const FName Id = bAssassin ? TEXT("NGT_U12") : TEXT("NGT_U13");
		auto* Unit = M.World->SpawnActor<ARealmUnit>(FVector(bAssassin ? -600. : 600., -8000., 0.), FRotator::ZeroRotator);
		Unit->Initialize(0, Id);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Id).Health);
		FRealmBlockout::Dress(Unit, Data);
		FRealmBlockout::Dress(Unit, Data);
		TMap<FName, const UStaticMeshComponent*> Parts;
		for (FName Name : NightVeilParts(bAssassin))
		{
			const FName Tag(*(TEXT("NightVeil") + Name.ToString()));
			const auto Pieces = Unit->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
			if (!TestEqual(Id.ToString() + Tag.ToString(), Pieces.Num(), 1))
			{
				return false;
			}
			const auto* Part = CastChecked<UStaticMeshComponent>(Pieces[0]);
			Parts.Add(Name, Part);
			const UStaticMesh* Mesh = Part->GetStaticMesh();
			TestTrue(Tag.ToString() + TEXT(" visual only"), Mesh && Mesh->GetName() == Id.ToString() + TEXT("_") + Name.ToString()
				&& Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->CanEverAffectNavigation());
			if (Name == TEXT("Body"))
			{
				const int32 Slot = Part->GetMaterialIndex(TEXT("lamp"));
				TestTrue(Tag.ToString() + TEXT(" seat trim"), Slot >= 0 && Part->GetMaterial(Slot)
					&& Part->GetMaterial(Slot) != Mesh->GetMaterial(Slot));
			}
		}
		auto Joined = [&](FName A, FName B, FName Socket)
		{
			TestTrue(A.ToString() + TEXT(" follows ") + B.ToString(), Parts.FindChecked(A)->GetSocketLocation(Socket).Equals(
				Parts.FindChecked(B)->GetSocketLocation(Socket), .25));
		};
		if (bAssassin)
		{
			Joined(TEXT("BladeL"), TEXT("BracerL"), TEXT("Hand_L"));
			Joined(TEXT("BladeR"), TEXT("BracerR"), TEXT("Hand_R"));
		}
		else
		{
			Joined(TEXT("Staff"), TEXT("BracerR"), TEXT("Hand_R"));
			Joined(TEXT("Window"), TEXT("Staff"), TEXT("StaffTip"));
			Joined(TEXT("Petal"), TEXT("Staff"), TEXT("StaffTip"));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightVeilWitnesses, "GardenOfRealms.Art.NightVeilWitnesses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightVeilWitnesses::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"), TEXT("ARC"));
	const FVector Origin(0., -9000., 0.);
	auto Spawn = [&](uint8 Seat, FName Type, double X)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(Origin + FVector(X, 0., 0.), FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(5000);
		return Unit;
	};
	const uint32 Mage = Spawn(0, TEXT("NGT_U13"), 0.)->GetEntityId();
	const uint32 Spy = Spawn(0, TEXT("NGT_U12"), 200.)->GetEntityId();
	auto* Worker = Spawn(1, TEXT("FED_U01"), 700.);
	auto* Scout = Spawn(2, TEXT("ARC_U02"), 500.);
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	auto Cast = [&](uint32 Id, FName Ability)
	{
		FRealmOrder Order;
		Order.Sequence = M.Router->LastConsumed(0) + 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Id};
		Order.DefinitionId = Ability;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	TestTrue(TEXT("Both spells start"), Cast(Spy, TEXT("NGT_A12")) && Cast(Mage, TEXT("NGT_A13")));
	TestFalse(TEXT("Cooldown blocks repeated Wither"), Cast(Mage, TEXT("NGT_A13")));
	Fog->RefreshCurrent();
	for (uint8 Seat : {0, 1, 2})
	{
		const auto View = FRealmSeatView::Build(Seat, *M.Harvest, *M.Lines);
		auto Row = [&](uint32 Id)
		{
			return View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id && !Item.bRemembered; });
		};
		const auto* Caster = Row(Mage);
		const auto* Agent = Row(Spy);
		TestTrue(TEXT("Observers see Wither without a private clock"), Caster && Caster->bFieldPose
			&& Caster->FieldSteps == (Seat ? 0 : 160) && Caster->AbilityCooldown == (Seat ? 0 : 700));
		TestTrue(TEXT("Only owner and detector see the cloak"), Seat == 1 ? !Agent : Agent && Agent->bConcealed
			&& Agent->AbilityCooldown == (Seat ? 0 : 700) && Agent->ReconSteps == (Seat ? 0 : 180));
	}
	auto Weakened = [&]() { return (M.Civ->Abilities.FieldEffects(*Worker) & FRealmAbilityResolver::Wither) != 0; };
	TestTrue(TEXT("Seven metre edge"), Weakened());
	Worker->SetActorLocation(Origin + FVector(701., 0., 0.));
	TestFalse(TEXT("One centimetre outside"), Weakened());
	Worker->SetActorLocation(Origin + FVector(700., 0., 0.));
	Scout->SetActorLocation(Origin + FVector(5000., 0., 0.));
	Fog->RefreshCurrent();
	TestTrue(TEXT("Leaving detection hides the assassin again"), !Fog->CanObserve(2, Spy) && Weakened());
	for (int32 Step = 1; Step <= 160; ++Step)
	{
		M.Civ->Abilities.FinishFields();
	}
	const auto After = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Visible = After.Entities.FindByPredicate([Mage](const auto& Row) { return Row.Id == Mage; });
	TestTrue(TEXT("Field pose and debuff end together"), Visible && !Visible->bFieldPose && !Weakened());
	return true;
}

#endif
