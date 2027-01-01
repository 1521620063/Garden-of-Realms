#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Tests/RealmResearchMatch.h"

namespace
{
TArray<FName> NightBoneParts(bool bGiant)
{
	TArray<FName> Parts = {TEXT("Body"), TEXT("Head")};
	if (bGiant)
	{
		Parts.Append({TEXT("Spine"), TEXT("ShoulderL"), TEXT("ShoulderR"), TEXT("ArmL"), TEXT("ArmR"),
			TEXT("BracerL"), TEXT("BracerR"), TEXT("Stake"), TEXT("ThighL"), TEXT("ThighR"), TEXT("BootL"), TEXT("BootR")});
	}
	else
	{
		Parts.Append({TEXT("Neck"), TEXT("Jaw"), TEXT("Tail"), TEXT("TailMid"), TEXT("TailTip"),
			TEXT("WingL"), TEXT("WingR"), TEXT("FingerL"), TEXT("FingerR"), TEXT("TipL"), TEXT("TipR"),
			TEXT("RibBack"), TEXT("RibFront"), TEXT("FireBack"), TEXT("FireFront")});
	}
	return Parts;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightBoneAssets, "GardenOfRealms.Art.NightBoneAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightBoneAssets::RunTest(const FString& Parameters)
{
	double ShortSpan = 0.;
	for (bool bGiant : {true, false})
	{
		const FString Prefix = bGiant ? TEXT("NGT_U14_") : TEXT("NGT_U15_");
		auto Load = [&](FName Name)
		{
			const FString Folder = Name == TEXT("Mesh") ? TEXT("") : TEXT("NightBone/");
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
		if (bGiant)
		{
			ShortSpan = Span;
			TestTrue(TEXT("High spine and broad shoulders"), Span > 320. && Span < 500. && Bounds.GetSize().Z > 400.);
		}
		else
		{
			TestTrue(TEXT("Serrated wings and long vertebrae"), ShortSpan > 0. && Span > ShortSpan * 3.
				&& Bounds.Min.X < -610. && Bounds.Max.X > 440.);
		}
		TestTrue(Prefix + TEXT(" seat bands and dark wreck"), Body->GetMaterialIndex(TEXT("lamp")) >= 0
			&& Body->GetMaterialIndex(TEXT("graphite")) >= 0);
		const FVector Origin = Hull->FindSocket(TEXT("Body"))->RelativeLocation;
		for (FName Name : NightBoneParts(bGiant))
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
			if (Name == TEXT("TipL") || Name == TEXT("TipR"))
			{
				Check(Name == TEXT("TipL") ? TEXT("WingTipL") : TEXT("WingTipR"));
			}
			if (Name == TEXT("BracerL") || Name == TEXT("BracerR"))
			{
				Check(Name == TEXT("BracerL") ? TEXT("FistL") : TEXT("FistR"));
			}
			if (Name == TEXT("BracerR"))
			{
				Check(TEXT("Fist"));
			}
			if (Name == TEXT("Stake"))
			{
				Check(TEXT("StakeTip"));
			}
			if (Name == TEXT("TailTip"))
			{
				Check(TEXT("TailEnd"));
			}
			if (!bGiant && Name == TEXT("Head"))
			{
				Check(TEXT("Mouth"));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightBoneRig, "GardenOfRealms.Art.NightBoneRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightBoneRig::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("NGT"));
	for (bool bGiant : {true, false})
	{
		const FName Id = bGiant ? TEXT("NGT_U14") : TEXT("NGT_U15");
		auto* Unit = M.World->SpawnActor<ARealmUnit>(FVector(bGiant ? -700. : 700., -8000., bGiant ? 0. : 1200.), FRotator::ZeroRotator);
		Unit->Initialize(0, Id);
		Unit->SetMaxHealth(Data->GetCatalog().GetUnits().FindChecked(Id).Health);
		FRealmBlockout::Dress(Unit, Data);
		FRealmBlockout::Dress(Unit, Data);
		TMap<FName, const UStaticMeshComponent*> Parts;
		for (FName Name : NightBoneParts(bGiant))
		{
			const FName Tag(*(TEXT("NightBone") + Name.ToString()));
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
			if (Name == TEXT("Body") || Name == TEXT("WingL") || Name == TEXT("WingR")
				|| Name == TEXT("ShoulderL") || Name == TEXT("ShoulderR"))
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
		if (bGiant)
		{
			Link(TEXT("Head"), TEXT("Spine"));
			Link(TEXT("ArmL"), TEXT("Spine"));
			Link(TEXT("BracerR"), TEXT("ArmR"));
			Link(TEXT("BootL"), TEXT("ThighL"));
			Link(TEXT("Stake"), TEXT("BracerR"));
			TestTrue(TEXT("Spike seated in the throwing hand"), Parts.FindChecked(TEXT("Stake"))->GetComponentLocation().Equals(
				Parts.FindChecked(TEXT("BracerR"))->GetSocketLocation(TEXT("Fist")), .25));
		}
		else
		{
			Link(TEXT("TailTip"), TEXT("TailMid"));
			Link(TEXT("TailMid"), TEXT("Tail"));
			Link(TEXT("FingerL"), TEXT("WingL"));
			Link(TEXT("TipL"), TEXT("FingerL"));
			Link(TEXT("TipR"), TEXT("FingerR"));
			Link(TEXT("Jaw"), TEXT("Head"));
			Link(TEXT("Head"), TEXT("Neck"));
			Link(TEXT("FireFront"), TEXT("RibFront"));
			Link(TEXT("FireBack"), TEXT("RibBack"));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmNightBoneWitnesses, "GardenOfRealms.Art.NightBoneWitnesses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmNightBoneWitnesses::RunTest(const FString& Parameters)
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
		// Keep both observers alive through the two weapons' first volley and the slam.
		Unit->SetMaxHealth(Seat ? 5000 : Data->GetCatalog().GetUnits().FindChecked(Type).Health);
		return Unit;
	};
	const uint32 Dragon = Spawn(0, TEXT("NGT_U15"), {0., 0., 1200.})->GetEntityId();
	const uint32 Giant = Spawn(0, TEXT("NGT_U14"), {250., 0., 0.})->GetEntityId();
	auto* Witness = Spawn(1, TEXT("FED_U01"), {300., 0., 0.});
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
	TestFalse(TEXT("No zero heading"), Cast(Dragon, TEXT("NGT_A15"), Origin));
	TestFalse(TEXT("No blind cast"), Cast(Dragon, TEXT("NGT_A15"), Origin + FVector(0., 5000., 0.)));
	TestTrue(TEXT("No cue for rejected point"), !M.Combat->VisibleCastHeading(Dragon, 0) && !M.Combat->VisibleCastHeading(Dragon, 1));
	TestTrue(TEXT("Breath along negative Y"), Cast(Dragon, TEXT("NGT_A15"), Origin - FVector(0., 1400., 0.)));
	TestFalse(TEXT("Cooldown cannot redirect the flame"), Cast(Dragon, TEXT("NGT_A15"), Origin + FVector(0., 600., 0.)));
	TestTrue(TEXT("Slam accepted"), Cast(Giant, TEXT("NGT_A14"), FVector::ZeroVector));
	TestTrue(TEXT("Only witnesses learn the bearing"), M.Combat->VisibleCastHeading(Dragon, 0) == 27001
		&& M.Combat->VisibleCastHeading(Dragon, 1) == 27001 && !M.Combat->VisibleCastHeading(Dragon, 2));
	TestTrue(TEXT("Slam broadcasts a non-directional cue"), M.Combat->VisibleCastHeading(Giant, 0) == 1
		&& M.Combat->VisibleCastHeading(Giant, 1) == 1 && !M.Combat->VisibleCastHeading(Giant, 2));
	Late->SetActorLocation(Origin + FVector(400., 0., 0.));
	Fog->RefreshCurrent();
	TestTrue(TEXT("Late scout sees both units without replay"), Fog->CanObserve(2, Dragon) && Fog->CanObserve(2, Giant)
		&& !M.Combat->VisibleCastHeading(Dragon, 2) && !M.Combat->VisibleCastHeading(Giant, 2));
	for (uint8 Seat : {0, 1, 2})
	{
		const auto View = FRealmSeatView::Build(Seat, *M.Harvest, *M.Lines);
		auto Row = [&](uint32 Id)
		{
			return View.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id && !Item.bRemembered; });
		};
		const auto* Heavy = Row(Giant);
		const auto* Drake = Row(Dragon);
		TestTrue(TEXT("Private cooldowns"), Heavy && Drake && Heavy->AbilityCooldown == (Seat ? 0 : 640)
			&& Drake->AbilityCooldown == (Seat ? 0 : 900));
		TestTrue(TEXT("Visible residual fire has a fixed origin and direction"), View.Areas.Num() == 1
			&& View.Areas[0].Pulses == 5 && View.Areas[0].Center.Equals(Origin, .01)
			&& View.Areas[0].Forward.Equals(FVector(0., -1., 0.), .01));
	}
	for (int32 Step = 1; Step <= 6; ++Step)
	{
		M.Combat->ResolveStep(Step);
	}
	TestTrue(TEXT("Both observers survive the cue window"), IsValid(Witness) && IsValid(Late)
		&& Witness->GetHealth() > 0 && Late->GetHealth() > 0);
	TestTrue(TEXT("No persistent bearing"), !M.Combat->VisibleCastHeading(Dragon, 0) && !M.Combat->VisibleCastHeading(Dragon, 1)
		&& !M.Combat->VisibleCastHeading(Giant, 0) && !M.Combat->VisibleCastHeading(Giant, 1));
	return true;
}

#endif
