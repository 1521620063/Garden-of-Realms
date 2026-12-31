#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Buildings/RealmPlacement.h"
#include "Art/RealmWorkshopVisual.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RealmBlockout.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmResearchMatch.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmWorkshopAssets, "GardenOfRealms.Art.WorkshopAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmWorkshopAssets::RunTest(const FString& Parameters)
{
	const auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Civilizations/Emerald/EMR_B03_Mesh.EMR_B03_Mesh"));
	if (!TestNotNull(TEXT("Full workshop"), Mesh))
	{
		return false;
	}
	TestEqual(TEXT("Three detail levels"), Mesh->GetNumLODs(), 3);
	const auto Bounds = Mesh->GetBoundingBox();
	TestTrue(TEXT("Skids on the ground, canopy above frame"), FMath::Abs(Bounds.Min.Z) < .2 && Bounds.Max.Z > 421.);
	TestTrue(TEXT("Four by three cells"), Bounds.Min.X >= -400.1 && Bounds.Max.X <= 400.1
		&& Bounds.Min.Y >= -300.1 && Bounds.Max.Y <= 300.1 && Bounds.GetSize().X > 780. && Bounds.GetSize().Y > 590.);
	TestTrue(TEXT("Canvas trim"), Mesh->GetMaterialIndex(TEXT("moss")) != INDEX_NONE);
	const auto* Deck = LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Civilizations/Emerald/Workshop/EMR_B03_Deck.EMR_B03_Deck"));
	for (FName Name : {FName(TEXT("Exit")), FName(TEXT("Lift_L")), FName(TEXT("Lift_R"))})
	{
		const auto* Whole = Mesh->FindSocket(Name);
		const auto* Piece = Deck ? Deck->FindSocket(Name) : nullptr;
		const FVector Expected = Name == TEXT("Exit") ? FVector(0., 550., 0.)
			: FVector(0., Name == TEXT("Lift_L") ? -272. : 272., 136.);
		TestTrue(Name.ToString(), Whole && Piece && Whole->RelativeLocation.Equals(Expected, .1)
			&& Piece->RelativeLocation.Equals(Expected, .1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmCarrierArt, "GardenOfRealms.Art.Carrier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmCarrierArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FResearchMatch M(Data, TEXT("EMR"));
	auto& Camps = M.Civ->Workshops;
	const auto ShopId = M.Building(TEXT("_B03"), FVector(1700,1000,0));
	auto* Shop = M.Registry->Find(ShopId);
	auto* Other = M.Registry->Find(M.Building(TEXT("_B03"), FVector(3100,1000,0)));
	auto* Beast = M.World->SpawnActor<ARealmUnit>(FVector(2400,1000,0), FRotator::ZeroRotator);
	const auto Id = Beast->Initialize(0, TEXT("EMR_U09"));
	FRealmBlockout::Dress(Shop, Data);
	FRealmBlockout::Dress(Other, Data);
	FRealmBlockout::Dress(Beast, Data);
	auto* Skin = Beast->FindComponentByClass<UPoseableMeshComponent>();
	auto Piece = [](ARealmEntity* Actor, FName Tag)
	{
		const auto Parts = Actor->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag);
		return Parts.Num() == 1 ? Cast<UStaticMeshComponent>(Parts[0]) : nullptr;
	};
	auto* Ground = Piece(Shop, TEXT("CampDeck"));
	auto* Standby = Piece(Other, TEXT("CampDeck"));
	auto* Load = Piece(Beast, TEXT("CampDeck"));
	auto* Rope = Piece(Beast, TEXT("CampRopeL"));
	auto* Canvas = Piece(Shop, TEXT("CampCanvas"));
	if (!TestTrue(TEXT("Rig, workshop, winch and stowed copy"), Skin && Ground && Standby && Load && Rope && Canvas))
	{
		return false;
	}
	const auto& Definition = Data->GetCatalog().GetBuildings().FindChecked(TEXT("EMR_B03"));
	auto ExitMatches = [&]()
	{
		return Ground->DoesSocketExist(TEXT("Exit")) && Ground->GetSocketLocation(TEXT("Exit")).Equals(
			FRealmPlacement::ExitPoint(Definition, Shop->GetActorLocation(), false), .1);
	};
	TestTrue(TEXT("Deployed workshop exit matches production"), ExitMatches());
	for (auto* Deck : {Ground, Load})
	{
		TestTrue(TEXT("Workshop deck has both lifting lugs"), Deck->DoesSocketExist(TEXT("Lift_L"))
			&& Deck->DoesSocketExist(TEXT("Lift_R")));
	}
	TestTrue(TEXT("Empty saddle"), Ground->IsVisible() && !Load->IsVisible() && !Rope->IsVisible());
	TestTrue(TEXT("Physical rig"), Skin->GetBoneIndex(TEXT("Workshop")) >= 0 && Skin->GetBoneIndex(TEXT("Winch_R")) >= 0);
	auto* WorkshopVisual = Shop->FindComponentByClass<URealmWorkshopVisual>();
	TestTrue(TEXT("Workshop production visual"), WorkshopVisual != nullptr);
	auto* Curtain = Piece(Shop, TEXT("CampCurtain"));
	auto* Hem = Piece(Shop, TEXT("CampHem"));
	auto* Front = Piece(Shop, TEXT("CampCurtainFront"));
	if (!TestTrue(TEXT("Visible roll at camera-facing gable"), Front && Front->GetRelativeLocation().X < -320.
		&& Front->GetRelativeRotation().RotateVector(FVector::RightVector).X < -.99))
	{
		return false;
	}
	if (!TestTrue(TEXT("Curtain and roller independent of roof"), Curtain && Hem && Piece(Shop, TEXT("CampTieL")) && Piece(Shop, TEXT("CampTieR"))))
	{
		return false;
	}
	TestTrue(TEXT("Closed curtain while idle, no phantom cargo"), Curtain->IsVisible() && !Hem->IsVisible()
		&& Curtain->GetRelativeScale3D().Equals(FVector::OneVector)
		&& !Piece(Beast, TEXT("CampCurtain"))->IsVisible());
	const auto* Ladder = Piece(Shop, TEXT("CampLadder"));
	const auto FootPoint = Ladder->GetRelativeTransform().TransformPosition({0.,110.,0.});
	TestTrue(TEXT("Ladder descends to exit"), FootPoint.Y > 270. && FMath::Abs(FootPoint.Z) < 10.);
	for (ARealmEntity* Actor : {Shop, static_cast<ARealmEntity*>(Beast)})
	{
		for (auto* Part : TInlineComponentArray<UPrimitiveComponent*>(Actor))
		{
			TestTrue(TEXT("No visual pick obstacles"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			if (auto* PieceMesh = Cast<UStaticMeshComponent>(Part))
			{
				TestTrue(TEXT("Three detail levels"), PieceMesh->GetStaticMesh() && PieceMesh->GetStaticMesh()->GetNumLODs() == 3);
			}
		}
	}
	auto Step = [&](int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			M.Civ->AdvanceOneStep();
			M.Lines->AdvanceOneStep();
		}
	};
	auto Bone = [&](FName Name) { return Skin->GetBoneLocationByName(Name, EBoneSpaces::WorldSpace); };
	const auto Home = Shop->GetActorLocation();
	const uint32 JobId = M.Lines->Queue(0, ShopId, TEXT("EMR_U03"));
	TestTrue(TEXT("Queue workshop production"), JobId != 0);
	M.Lines->AdvanceOneStep();
	const double Opening = Curtain->GetRelativeScale3D().Z;
	TestTrue(TEXT("Only curtain lifts while producing"), Hem->IsVisible() && Opening < 1.
		&& FMath::IsNearlyEqual(Front->GetRelativeScale3D().Z, Opening)
		&& Canvas->GetRelativeScale3D().Equals(FVector::OneVector) && !Piece(Shop, TEXT("CampRoll"))->IsVisible());
	TestTrue(TEXT("Pause production"), M.Lines->SetPaused(0, ShopId, true));
	const int32 PausedSteps = M.Lines->GetJobs(ShopId)[0].Steps;
	M.Lines->AdvanceOneStep();
	TestTrue(TEXT("Paused production holds progress"), M.Lines->GetJobs(ShopId)[0].Steps == PausedSteps
		&& Hem->IsVisible() && FMath::IsNearlyEqual(Curtain->GetRelativeScale3D().Z, Opening));
	TestTrue(TEXT("Resume production"), M.Lines->SetPaused(0, ShopId, false));
	Step(60);
	TestTrue(TEXT("Resumed curtain rolls to lintel"), Curtain->GetRelativeScale3D().Z < .15 && Hem->IsVisible());
	const int32 Balance = M.Wallet->GetBalance();
	if (!TestTrue(TEXT("Choose first workshop"), Camps.Pack(Id, ShopId)))
	{
		return false;
	}
	Step(20);
	TestTrue(TEXT("Canvas rolls before lifting"), Canvas->GetRelativeScale3D().Y < .7
		&& Ground->GetComponentLocation().Equals(Home) && Piece(Shop, TEXT("CampRoll"))->IsVisible());
	Step(40);
	TestTrue(TEXT("Suspended load"), !Canvas->IsVisible() && !Front->IsVisible() && !Curtain->IsVisible() && !Hem->IsVisible() && !Piece(Shop, TEXT("CampLadder"))->IsVisible()
		&& Ground->GetComponentLocation().Z > 200. && !Load->IsVisible());
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Cable = I ? Piece(Beast, TEXT("CampRopeR")) : Rope;
		const auto Start = Bone(I ? TEXT("Winch_R") : TEXT("Winch_L"));
		const auto End = Ground->GetComponentTransform().TransformPosition({0., I ? 272. : -272., 136.});
		TestTrue(TEXT("Both winches meet their lugs"), Cable && Cable->IsVisible()
			&& Ground->GetSocketLocation(I ? TEXT("Lift_R") : TEXT("Lift_L")).Equals(End, .1)
			&& Cable->GetComponentLocation().Equals(Start, .1)
			&& Cable->GetComponentTransform().TransformPosition({0.,0.,100.}).Equals(End, .1));
	}
	TestTrue(TEXT("Neighbour unaffected"), Standby->GetComponentLocation().Equals(Other->GetActorLocation())
		&& Piece(Other, TEXT("CampCanvas"))->IsVisible());
	Step(59);
	TestTrue(TEXT("Original deck reaches saddle before transfer"), !Shop->IsHidden() && !Load->IsVisible()
		&& Ground->GetComponentLocation().Equals(Bone(TEXT("Workshop")), .1));
	Step(1);
	TestTrue(TEXT("One visible workshop after confirmation"), Shop->IsHidden() && !M.Registry->Find(ShopId)
		&& Load->IsVisible() && !Rope->IsVisible() && Load->GetComponentLocation().Equals(Bone(TEXT("Workshop")), .1));
	Beast->AddActorWorldOffset(FVector(19.,0.,0.));
	Step(1);
	const auto Foot = Bone(TEXT("Fore_LFoot"));
	Beast->AddActorWorldOffset(FVector(19.,0.,0.));
	Step(1);
	TestTrue(TEXT("Planted forefoot and moving saddle"), Bone(TEXT("Fore_LFoot")).Equals(Foot, .1)
		&& Load->GetComponentLocation().Equals(Bone(TEXT("Workshop")), .1));
	Beast->SetActorLocation(FVector(6000,1000,0));
	Step(1);
	M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	const FIntPoint Cell(34,5);
	TestFalse(TEXT("Invalid drop"), Camps.Deploy(Id, {30,5}));
	if (!TestTrue(TEXT("Deploy"), Load->IsVisible() && Camps.Deploy(Id, Cell)))
	{
		return false;
	}
	Step(60);
	auto* Spotter = M.World->SpawnActor<ARealmUnit>(FVector(6000,2000,0), FRotator::ZeroRotator);
	Spotter->Initialize(1, TEXT("FED_U03"));
	M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	const auto Owner = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto Enemy = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	const auto* Own = Owner.Own(TEXT("EMR_U09"));
	const auto* Seen = Enemy.Entities.FindByPredicate([Id](const auto& Item) { return Item.Id == Id; });
	TestTrue(TEXT("Deployment stays private"), Own && Own->CampWorkshop == ShopId && Own->CampCell == Cell
		&& Seen && Seen->CampWorkshop == 0 && Seen->CampCell == FIntPoint::ZeroValue && Seen->CampPhase == MAX_uint8);
	Step(34);
	auto* Blocker = M.World->SpawnActor<ARealmUnit>(FRealmPlacement::Center(Cell), FRotator::ZeroRotator);
	Blocker->Initialize(0, TEXT("EMR_U02"));
	Step(1);
	TestTrue(TEXT("Keep the deck clear of a new obstruction"), Load->GetComponentLocation().Z > 300.);
	M.World->GetSubsystem<URealmFogOfWarSubsystem>()->Advance();
	const auto Blocked = FRealmSeatView::Build(0, *M.Harvest, *M.Lines);
	const auto Spy = FRealmSeatView::Build(1, *M.Harvest, *M.Lines);
	TestTrue(TEXT("Only owner gets obstruction"), Blocked.Own(TEXT("EMR_U09")) && Blocked.Own(TEXT("EMR_U09"))->bCampBlocked
		&& !Spy.Entities.ContainsByPredicate([](const auto& Item) { return Item.bCampBlocked; }));
	Step(24);
	TestTrue(TEXT("Early return while deployment remains pending"), Camps.Busy(Id) && Shop->IsHidden() && Load->IsVisible()
		&& Load->GetComponentLocation().Equals(Bone(TEXT("Workshop")), .1));
	Step(1);
	TestTrue(TEXT("Obstruction restores cargo"), Shop->IsHidden() && Load->IsVisible()
		&& Load->GetComponentLocation().Equals(Bone(TEXT("Workshop")), .1));
	Blocker->Destroy();
	TestTrue(TEXT("Retry"), Camps.Deploy(Id, Cell));
	Step(120);
	TestTrue(TEXT("Original workshop re-registered"), Shop == M.Registry->Find(ShopId) && Shop->IsVisibleTo(0)
		&& Canvas->IsVisible() && !Load->IsVisible() && Ground->GetComponentLocation().Equals(Shop->GetActorLocation()));
	TestTrue(TEXT("Exit follows deployed workshop"), ExitMatches());
	TestTrue(TEXT("Same payment"), M.Wallet->GetBalance() == Balance && M.Lines->GetJobs(ShopId).Num() == 1);
	Step(60);
	TestTrue(TEXT("Queue resumes once"), M.Lines->GetJobs(ShopId).IsEmpty() && M.Wallet->GetBalance() == Balance - 50);
	TestTrue(TEXT("Finished queue closes curtain"), Curtain->IsVisible() && !Hem->IsVisible()
		&& Curtain->GetRelativeScale3D().Equals(FVector::OneVector));
	TestTrue(TEXT("Pack again"), Camps.Pack(Id, ShopId));
	Step(66);
	Camps.Remove(Id);
	Step(1);
	TestTrue(TEXT("Interrupted hoist resets deck"), Ground->GetComponentLocation().Equals(Shop->GetActorLocation())
		&& Canvas->IsVisible() && !Load->IsVisible() && !Rope->IsVisible());
	return true;
}

#endif
