#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace
{
TArray<FName> NightWingParts(bool bStone)
{
	TArray<FName> Parts = {TEXT("Body"), TEXT("Head"), TEXT("Tail"), TEXT("TailTip"),
		TEXT("WingL"), TEXT("WingR"), TEXT("FingerL"), TEXT("FingerR")};
	if (bStone)
	{
		Parts.Append({TEXT("ArmL"), TEXT("ArmR"), TEXT("ClawL"), TEXT("ClawR")});
	}
	else
	{
		Parts.Append({TEXT("Throat"), TEXT("Jaw")});
	}
	return Parts;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightWingsAssets, "GardenOfRealms.Art.NightWingsAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightWingsAssets::RunTest(const FString& Parameters)
{
	double ShortSpan = 0.;
	for (bool bStone : {true, false})
	{
		const FString Prefix = bStone ? TEXT("NGT_U10_") : TEXT("NGT_U11_");
		auto Load = [&](FName Name)
		{
			const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("NightWings/");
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
		if (!Hull || !Body || !TestNotNull(Prefix + TEXT(" origin"), Hull->FindSocket(TEXT("Body"))))
		{
			continue;
		}
		const auto Bounds = Hull->GetBoundingBox();
		const double Span = Bounds.GetSize().Y;
		if (bStone)
		{
			ShortSpan = Span;
			TestTrue(TEXT("Short angular wings"), Span > 620. && Span < 820.);
		}
		else
		{
			TestTrue(TEXT("Broad canopy and long tail"), ShortSpan > 0. && Span > ShortSpan * 1.3 && Bounds.Min.X < -400.);
		}
		TestTrue(Prefix + TEXT(" seat bands and dark wreck"), Body->GetMaterialIndex(TEXT("lamp")) >= 0
			&& Body->GetMaterialIndex(TEXT("graphite")) >= 0);
		const FVector Origin = Hull->FindSocket(TEXT("Body"))->RelativeLocation;
		for (FName Name : NightWingParts(bStone))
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
				TestTrue(Prefix + Socket.ToString(), Local && Whole
					&& Whole->RelativeLocation.Equals(Pivot->RelativeLocation + Local->RelativeLocation, .2));
			};
			if (Name == TEXT("FingerL") || Name == TEXT("FingerR"))
			{
				Check(Name == TEXT("FingerL") ? TEXT("WingTipL") : TEXT("WingTipR"));
			}
			if (Name == TEXT("ClawR") || (!bStone && Name == TEXT("Head")))
			{
				Check(bStone ? TEXT("Claw") : TEXT("Mouth"));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightWingsRig, "GardenOfRealms.Art.NightWingsRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightWingsRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"));
	for (bool bStone : {true, false})
	{
		const FName Id = bStone ? TEXT("NGT_U10") : TEXT("NGT_U11");
		auto* Unit = M.World->SpawnActor<ARealmUnit>(FVector(bStone ? -700. : 700., -8000., 1200.), FRotator::ZeroRotator);
		Unit->Initialize(0, Id);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Id).Health);
		FRealmBlockout::Dress(Unit, Data);
		FRealmBlockout::Dress(Unit, Data);
		TMap<FName, const UStaticMeshComponent*> Parts;
		for (FName Name : NightWingParts(bStone))
		{
			const FName Tag(*(TEXT("NightWings") + Name.ToString()));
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
			if (Name == TEXT("Body") || Name == TEXT("WingL") || Name == TEXT("WingR"))
			{
				const int32 Slot = Part->GetMaterialIndex(TEXT("lamp"));
				TestTrue(Tag.ToString() + TEXT(" seat trim"), Slot >= 0 && Part->GetMaterial(Slot)
					&& Part->GetMaterial(Slot) != Mesh->GetMaterial(Slot));
			}
		}
		auto Link = [&](FName Child, FName Parent)
		{
			const auto* Root = Parts.FindChecked(TEXT("Body"));
			const auto* Part = Parts.FindChecked(Child);
			const FVector Bind = Root->GetSocketLocation(Child) - Root->GetSocketLocation(Parent);
			TestTrue(Child.ToString() + TEXT(" articulated"), Part->GetAttachParent() == Parts.FindChecked(Parent)
				&& FMath::Abs(Part->GetRelativeLocation().Size() - Bind.Size()) < .25);
		};
		Link(TEXT("TailTip"), TEXT("Tail"));
		Link(TEXT("FingerL"), TEXT("WingL"));
		Link(TEXT("FingerR"), TEXT("WingR"));
		if (bStone)
		{
			Link(TEXT("ClawL"), TEXT("ArmL"));
			Link(TEXT("ClawR"), TEXT("ArmR"));
		}
		else
		{
			Link(TEXT("Jaw"), TEXT("Head"));
			Link(TEXT("Throat"), TEXT("Head"));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightWingsWitnesses, "GardenOfRealms.Art.NightWingsWitnesses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightWingsWitnesses::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"), TEXT("ARC"));
	const FVector Origin(0., -9000., 0.);
	auto Spawn = [&](uint8 Seat, FName Type, FVector Offset)
	{
		auto* Unit = M.World->SpawnActor<ARealmUnit>(Origin + Offset, FRotator::ZeroRotator);
		Unit->Initialize(Seat, Type);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		return Unit;
	};
	const uint32 Beast = Spawn(0, TEXT("NGT_U11"), {0., 0., 1200.})->GetEntityId();
	const uint32 Stone = Spawn(0, TEXT("NGT_U10"), {250., 0., 1200.})->GetEntityId();
	Spawn(1, TEXT("FED_U01"), {300., 0., 0.});
	auto* Late = Spawn(2, TEXT("ARC_U01"), {4000., 0., 0.});
	auto* Fog = M.World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Advance();
	auto Cast = [&](uint32 Id, FName Ability, const FVector& Destination)
	{
		FRealmOrder Order;
		Order.Sequence = M.Router->LastConsumed(0) + 1;
		Order.Kind = ERealmOrderKind::Ability;
		Order.UnitIds = {Id};
		Order.DefinitionId = Ability;
		Order.Destination = Destination;
		return M.Router->Submit(0, Order) == ERealmOrderResult::Accepted;
	};
	TestFalse(TEXT("One centimetre too far"), Cast(Beast, TEXT("NGT_A11"), Origin + FVector(0., 1301., 0.)));
	TestTrue(TEXT("No cue for rejected point"), !M.Combat->VisibleCastHeading(Beast, 0) && !M.Combat->VisibleCastHeading(Beast, 1));
	TestTrue(TEXT("Nightfall at thirteen metres"), Cast(Beast, TEXT("NGT_A11"), Origin + FVector(0., 1300., 0.)));
	TestTrue(TEXT("Only witnesses learn the bearing"), M.Combat->VisibleCastHeading(Beast, 0) == 9001
		&& M.Combat->VisibleCastHeading(Beast, 1) == 9001 && !M.Combat->VisibleCastHeading(Beast, 2));
	TestTrue(TEXT("Haste"), Cast(Stone, TEXT("NGT_A10"), FVector::ZeroVector));
	Late->SetActorLocation(Origin + FVector(400., 0., 0.));
	Fog->RefreshCurrent();
	TestTrue(TEXT("Late scout sees the beast without replay"), Fog->CanObserve(2, Beast) && !M.Combat->VisibleCastHeading(Beast, 2));
	for (uint8 Seat : {0, 1, 2})
	{
		const auto View = FRealmSeatView::Build(Seat, *M.Harvest, *M.Lines);
		auto Row = [&](uint32 Id)
		{
			return View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id && !Item.bRemembered; });
		};
		const auto* Wing = Row(Stone);
		const auto* Drake = Row(Beast);
		TestTrue(TEXT("Visible haste, private cooldowns"), Wing && Drake && Wing->MobileSteps == 100
			&& Wing->AbilityCooldown == (Seat ? 0 : 440) && Drake->AbilityCooldown == (Seat ? 0 : 600));
	}
	for (int32 Step = 1; Step <= 6; ++Step)
	{
		M.Combat->ResolveStep(Step);
	}
	TestTrue(TEXT("No persistent bearing"), !M.Combat->VisibleCastHeading(Beast, 0) && !M.Combat->VisibleCastHeading(Beast, 1));
	return true;
}

#endif
