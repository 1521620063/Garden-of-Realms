#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AI/RealmTacticsPlanner.h"
#include "Buildings/RealmPlacement.h"
#include "Core/RealmCatalogAsset.h"
#include "Core/RealmLayout.h"
#include "Core/RealmMatchTravel.h"
#include "Misc/AutomationTest.h"
#include "Navigation/RealmRoadGraph.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealmOpenGuardPosts, "GardenOfRealms.AI.OpenGuardPosts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRealmOpenGuardPosts::RunTest(const FString& Parameters)
{
	using K = ERealmOrderKind;
	TArray<FString> Errors;
	const auto* Data = URealmCatalogAsset::LoadValidated(Errors);
	const auto Config = URealmMatchTravel::Skirmish(TEXT("OPEN"), 4, TEXT("FED"), 0, 2);
	FRealmLayoutData Layout;
	if (!TestNotNull(TEXT("Catalog"), Data) || !TestNotNull(TEXT("OPEN layout"), URealmLayout::LoadForMatch(Config, Layout)))
	{
		return false;
	}
	FRealmRoadGraph Graph;
	Graph.ConfigureLayout(Layout);
	TArray<FVector> FirstWave;
	for (int32 Spawn : {0, 2})
	{
		const FVector Home = Layout.Starts[Spawn];
		const double Forward = Home.Y < 0. ? 1. : -1.;
		const FVector Preferred = Home + FVector(-1050. * Layout.MineSide(Spawn), Forward * 3200., 0.);
		FRealmSeatView View;
		View.Seat = 1;
		View.Core = 7;
		View.Civilization = TEXT("FED");
		auto& Core = View.Entities.AddDefaulted_GetRef();
		Core.Id = View.Core;
		Core.Owner = View.Seat;
		Core.Definition = TEXT("FED_B01");
		Core.bBuilding = true;
		Core.Location = Home;
		Core.Health = 5514;
		auto Add = [&](uint32 Id, FName Type, int32 Health)
		{
			auto& Guard = View.Entities.AddDefaulted_GetRef();
			Guard.Id = Id;
			Guard.Owner = View.Seat;
			Guard.Definition = Type;
			Guard.Health = Health;
			Guard.MaxHealth = Data->GetCatalog().GetUnits().FindChecked(Type).Health;
			Guard.Targets = TEXT("地");
			Guard.bIdle = true;
			Guard.Location = Home + FVector(0., 900. * Forward, 0.);
		};
		FRealmTacticsPlanner Planner;
		const TArray<FVector> Sites{Layout.Starts[1], Layout.Starts[3], Layout.Starts[(Spawn + 2) % 4]};
		auto Decide = [&]() { return Planner.Choose(View, 72000, 2, 0, &Data->GetCatalog(), Sites, &Graph); };

		// OPEN_4_004.2, seat 1. All four IDs selected the same post.
		Add(98, TEXT("FED_U06"), 215);
		Add(287, TEXT("FED_U06"), 208);
		Add(469, TEXT("FED_U03"), 135);
		Add(476, TEXT("FED_U04"), 125);
		const auto Wave = Decide();
		if (!TestEqual(TEXT("All four can take posts"), Wave.Num(), 4))
		{
			return false;
		}
		TestTrue(TEXT("The first choice is unchanged"), Wave[0].Destination.Equals(Preferred, 1.));
		TArray<FVector> Taken;
		for (int32 I = 0; I < Wave.Num(); ++I)
		{
			const FVector P = Wave[I].Destination;
			TestTrue(TEXT("Distinct ground posts outside the rally and inside the defense radius"),
				Wave[I].Kind == K::Move && Wave[I].UnitIds.Contains(View.Entities[I + 1].Id)
				&& FVector::Dist2D(P, Home) >= 3000. && FVector::Dist2D(P, Home) < 4200.
				&& !Taken.ContainsByPredicate([&](FVector Q) { return FVector::Dist2D(Q, P) < 2. * FRealmPlacement::ExitRadius; }));
			Taken.Add(P);
			if (!Spawn)
			{
				FirstWave.Add(P - Home);
			}
			else
			{
				TestTrue(TEXT("The formation rotates with the home"), (Home - P).Equals(FirstWave[I], 1.));
			}
			View.Entities[I + 1].Location = P;
		}
		TestTrue(TEXT("No further orders after arrival"), Decide().IsEmpty());
		for (int32 I = 1; I < View.Entities.Num(); ++I)
		{
			View.Entities[I].Location = Preferred;
		}
		const auto Old = Decide();
		TestTrue(TEXT("Separate a restored stack and leave the first guard in place"), Old.Num() == 3
			&& !Old.ContainsByPredicate([](const auto& Order) { return Order.UnitIds.Contains(98); }));

		View.Entities.SetNum(3);
		auto& Inbound = View.Entities[2];
		Inbound.bIdle = false;
		Inbound.OrderKind = K::Move;
		Inbound.Goal = Taken[1];
		Inbound.Location = Home;
		Add(469, TEXT("FED_U03"), 135);
		const auto Late = Decide();
		TestTrue(TEXT("A later arrival respects both the occupied and the reserved post"), Late.Num() == 1
			&& Late[0].UnitIds.Contains(469) && Late[0].Destination.Equals(Taken[2], 1.)
			&& !Late[0].Destination.Equals(Preferred, 1.) && !Late[0].Destination.Equals(Taken[1], 1.));

		View.Entities.SetNum(1);
		for (uint32 I = 0; I < 29; ++I)
		{
			Add(98 + 7 * I, TEXT("FED_U03"), 135);
		}
		const auto Full = Decide();
		Taken.Reset();
		bool bDistinct = Full.Num() == 28;
		for (const auto& Order : Full)
		{
			const FVector P = Order.Destination;
			bDistinct &= FVector::Dist2D(P, Home) >= 3000. && FVector::Dist2D(P, Home) < 4200.
				&& !Taken.ContainsByPredicate([&](FVector Q) { return FVector::Dist2D(Q, P) < 2. * FRealmPlacement::ExitRadius; });
			Taken.Add(P);
		}
		TestTrue(TEXT("Use four rows and leave the last unit waiting when full"), bDistinct
			&& !Full.ContainsByPredicate([](const auto& Order) { return Order.UnitIds.Contains(294); }));

		auto& Plant = View.Entities.AddDefaulted_GetRef();
		Plant.Id = 300;
		Plant.Owner = View.Seat;
		Plant.bBuilding = true;
		Plant.Definition = TEXT("FED_B03");
		Plant.Location = FVector(19900., -45800., 0.) * Forward;
		Plant.Health = 1100;
		const auto& Barracks = Data->GetCatalog().GetBuildings().FindChecked(Plant.Definition);
		const FVector Exit = FRealmPlacement::ExitPoint(Barracks, Plant.Location, false, &Graph);
		View.Entities[29].Location = Exit;
		auto& Job = Plant.Jobs.AddDefaulted_GetRef();
		Job.Definition = TEXT("FED_U03");
		Job.bReserved = true;
		Job.Duration = Job.Steps = 120;
		Job.Cost = Job.Paid = Data->GetCatalog().GetUnits().FindChecked(Job.Definition).Cost;
		const auto Deploy = Decide();
		TestTrue(TEXT("A full guard line does not block the next paid recruit"), Deploy.Num() == 29
			&& Deploy.Last().UnitIds.Contains(294) && Deploy.Last().Kind == K::Move
			&& FVector::Dist2D(Deploy.Last().Destination, Exit) >= 2. * FRealmPlacement::ExitRadius);

		View.Entities.SetNum(2);
		View.Entities[1].Location = Home;
		View.Construction = TEXT("FED_B05");
		View.BuildCell = FRealmPlacement::Snap(Preferred);
		const auto Avoid = Decide();
		TestTrue(TEXT("A new guard avoids construction on the first post"), Avoid.Num() == 1
			&& !Avoid[0].Destination.Equals(Preferred, 1.));
		View.Construction = NAME_None;
		View.Entities[1].Location = Preferred;
		auto& Raider = View.Entities.AddDefaulted_GetRef();
		Raider.Id = 500;
		Raider.Owner = 0;
		Raider.Definition = TEXT("NGT_U03");
		Raider.Location = Home + FVector(0., 3700. * Forward, 0.);
		Raider.Health = 100;
		const auto Defend = Decide();
		TestTrue(TEXT("A raid takes precedence over station keeping"), Defend.Num() == 1
			&& Defend[0].Kind == K::Attack && Defend[0].TargetEntityId == Raider.Id);

		// OPEN_4_034.1. A relocated workshop can put the exit beyond the guard line.
		View.Entities.SetNum(1);
		View.Civilization = TEXT("EMR");
		View.Entities[0].Definition = TEXT("EMR_B01");
		Add(434, TEXT("EMR_U04"), 131);
		auto& Workshop = View.Entities.AddDefaulted_GetRef();
		Workshop.Id = 500;
		Workshop.Owner = View.Seat;
		Workshop.bBuilding = true;
		Workshop.Definition = TEXT("EMR_B03");
		Workshop.Location = FVector(14100., -42800., 0.) * Forward;
		Workshop.Health = 1100;
		const auto& Site = Data->GetCatalog().GetBuildings().FindChecked(Workshop.Definition);
		const FVector Remote = FRealmPlacement::ExitPoint(Site, Workshop.Location, false, &Graph);
		View.Entities[1].Location = Remote;
		auto& Next = Workshop.Jobs.AddDefaulted_GetRef();
		Next.Definition = TEXT("EMR_U03");
		Next.bReserved = true;
		Next.Duration = Next.Steps = 120;
		Next.Cost = Data->GetCatalog().GetUnits().FindChecked(Next.Definition).Cost;
		Next.Paid = Next.Cost - 1;
		TestTrue(TEXT("No recall from an unpaid remote exit"), FVector::Dist2D(Remote, Home) > 4200. && Decide().IsEmpty());
		Next.Paid = Next.Cost;
		const auto Clear = Decide();
		TestTrue(TEXT("Clear a paid remote exit without recalling the guard"), Clear.Num() == 1
			&& Clear[0].Kind == K::Move && Clear[0].UnitIds.Contains(434)
			&& FVector::Dist2D(Clear[0].Destination, Remote) >= 2. * FRealmPlacement::ExitRadius
			&& FVector::Dist2D(Clear[0].Destination, Remote) <= 700.);
	}
	return true;
}

#endif
