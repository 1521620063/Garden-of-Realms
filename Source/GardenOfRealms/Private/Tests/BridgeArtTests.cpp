#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Art/RealmBridgeVisual.h"
#include "Tests/BridgeMarch.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Tests/RealmOfflineWorld.h"
#include "Core/RealmMatchTravel.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmBridgeArt, "GardenOfRealms.Art.Bridge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmBridgeArt::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	if (!TestNotNull(TEXT("Catalog"), Data))
	{
		return false;
	}
	FOfflineWorld Battle(*Data);
	if (!TestTrue(TEXT("Start BAY"), Battle.Start(URealmMatchTravel::Duel(false, 0, 791))))
	{
		return false;
	}
	auto* World = Battle.World;
	AActor* Span = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("BayBridgeSpan")))
		{
			TestNull(TEXT("Only one crossing"), Span);
			Span = *It;
		}
	}
	if (!TestNotNull(TEXT("Playable layered crossing"), Span))
	{
		return false;
	}
	auto Pieces = [Span](FName Tag) { return Span->GetComponentsByTag(UStaticMeshComponent::StaticClass(), Tag); };
	TestTrue(TEXT("Separate deck, shade, old road and signals"), Pieces(TEXT("BayDeck")).Num() == 1
		&& Pieces(TEXT("BayArch")).Num() == 1 && Pieces(TEXT("BayLower")).Num() == 1 && Pieces(TEXT("BaySignal")).Num() == 2);
	auto* Visual = CastChecked<ARealmBridgeVisual>(Span);
	auto* Bay = Battle.Nav->Bay();
	auto Part = [&Pieces](FName Tag)
	{
		return CastChecked<UStaticMeshComponent>(Pieces(Tag)[0]);
	};
	auto* Deck = Part(TEXT("BayDeck"));
	auto* Road = Part(TEXT("BayLower"));
	auto* Signal = Part(TEXT("BaySignal"));
	auto* Stop = Signal->GetMaterial(Signal->GetMaterialIndex(TEXT("amber")));
	for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Span))
	{
		TestTrue(TEXT("Separate visual LODs"), Mesh->GetStaticMesh()->GetNumLODs() == 3
			&& Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	Visual->Refresh(true);
	TestTrue(TEXT("Closed road cannot cut away the bridge"), Deck->IsVisible());
	FBridgeMarch March;
	if (!TestTrue(TEXT("Accept orders on both roads"), March.Begin(World, Data)))
	{
		return false;
	}
	Visual->Refresh(true);
	TestTrue(TEXT("Old road exposed and entrance changed"), !Deck->IsVisible() && !Part(TEXT("BayArch"))->IsVisible()
		&& Road->IsVisible() && Stop != Signal->GetMaterial(Signal->GetMaterialIndex(TEXT("amber"))));
	const FRay Ray(FVector(-840.,0.,1600.), FVector(.7,0.,-1.).GetSafeNormal());
	for (uint8 Layer : {0, 1})
	{
		const auto Hit = Bay->TraceLayer(Ray, Layer);
		const auto Shapes = Span->GetComponentsByTag(UBoxComponent::StaticClass(), Layer ? TEXT("LowerSurface") : TEXT("DeckSurface"));
		FHitResult Contact;
		TestTrue(TEXT("Slab agrees with graph"), Shapes.Num() == 1 && Hit.bHit && Hit.Layer == Layer
			&& CastChecked<UBoxComponent>(Shapes[0])->LineTraceComponent(Contact, Ray.Origin, Ray.PointAt(3000.), FCollisionQueryParams())
			&& Hit.Position.Equals(Contact.ImpactPoint, .1));
	}
	Visual->Refresh(false);
	TestTrue(TEXT("Return to deck"), Deck->IsVisible() && Part(TEXT("BayArch"))->IsVisible());
	for (int32 I = 0; I < 450 && March.Arrived(World) != 20; ++I)
	{
		Battle.Nav->Step();
	}
	const int32 Count = March.Arrived(World);
	if (!TestEqual(TEXT("Ten scouts on each level"), Count, 20))
	{
		for (const auto& Pair : March.Goals)
		{
			const auto* Unit = World->GetSubsystem<URealmEntityRegistry>()->Find(Pair.Key);
			if (Unit && !Unit->GetActorLocation().Equals(Pair.Value, .5))
			{
				AddInfo(FString::Printf(TEXT("March %u at %s goal %s"), Pair.Key, *Unit->GetActorLocation().ToString(), *Pair.Value.ToString()));
			}
		}
		return false;
	}
	auto* Witness = World->SpawnActor<ARealmUnit>(FVector(-920,-3200,0), FRotator::ZeroRotator);
	Witness->Initialize(1, TEXT("ARC_U01"));
	Witness->SetMaxHealth(1000);
	auto* Router = World->GetSubsystem<URealmOrderRouter>();
	FRealmOrder Below;
	Below.Kind = ERealmOrderKind::Move;
	Below.UnitIds = {Witness->GetEntityId()};
	Below.Sequence = Router->LastConsumed(1) + 1;
	Below.RoadLayer = 1;
	Below.Destination = FVector::ZeroVector;
	TestTrue(TEXT("Independent lower observer"), Router->Submit(1, Below) == ERealmOrderResult::Accepted);
	for (int32 I = 0; I < 250 && IsValid(Witness) && Witness->GetActorLocation().Size2D() > 230.; ++I)
	{
		Battle.Nav->Step();
	}
	if (!TestTrue(TEXT("Observer reached the underpass center"), IsValid(Witness)
		&& Battle.Nav->GetLayer(Witness->GetEntityId()) == 1 && Witness->GetActorLocation().Size2D() <= 230.))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("Lower observer %s"), *Witness->GetActorLocation().ToString()));
	// Add the source after the lower observer arrives to avoid an earlier auto-attack.
	auto* Attacker = World->SpawnActor<ARealmBuilding>(FVector(0,0,800), FRotator::ZeroRotator);
	Attacker->Initialize(1, TEXT("ARC_B03"));
	Attacker->SetMaxHealth(1000);
	auto* Fog = World->GetSubsystem<URealmFogOfWarSubsystem>();
	Fog->Refresh(Battle.State->Step(), Battle.Nav->RoadLayers());
	auto* Registry = World->GetSubsystem<URealmEntityRegistry>();
	for (const auto& Pair : March.Goals)
	{
		TestTrue(FString::Printf(TEXT("Attacker sees %u at %s"), Pair.Key, *Pair.Value.ToString()), Fog->CanObserve(1, Pair.Key));
		TestEqual(TEXT("Unhurt before blast"), CastChecked<ARealmUnit>(Registry->Find(Pair.Key))->GetHealth(), 125);
	}
	TestTrue(TEXT("Upper blast"), Battle.Match.Combat.GroundBurst(*Attacker, {TEXT("Test"), 1200, 35, 0, false}));
	Battle.Nav->Step();
	for (uint32 Id : March.Upper)
	{
		TestEqual(TEXT("Upper damage"), CastChecked<ARealmUnit>(Registry->Find(Id))->GetHealth(), 90);
	}
	for (uint32 Id : March.Lower)
	{
		TestEqual(TEXT("Lower safe"), CastChecked<ARealmUnit>(Registry->Find(Id))->GetHealth(), 125);
	}
	Bay->SetOldRoad(false);
	Visual->Refresh(true);
	TestTrue(TEXT("Closing restores deck and signal"), Deck->IsVisible() && Stop == Signal->GetMaterial(Signal->GetMaterialIndex(TEXT("amber"))));
	return true;
}

#endif
