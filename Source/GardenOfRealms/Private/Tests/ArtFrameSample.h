#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"

struct FArtFrameSample
{
	bool bEnabled = FParse::Param(FCommandLine::Get(), TEXT("RealmArtTiming"));
	double Previous = 0.;
	uint64 LastFrame = 0;
	int32 Skipped = 0;
	TArray<double> Times;

	FDelegateHandle Handle;

	~FArtFrameSample()
	{
		Stop();
	}

	void Stop()
	{
		if (Handle.IsValid())
		{
			FCoreDelegates::OnBeginFrame.Remove(Handle);
			Handle.Reset();
		}
	}

	void Start()
	{
		if (bEnabled && !Handle.IsValid())
		{
			Handle = FCoreDelegates::OnBeginFrame.AddRaw(this, &FArtFrameSample::Measure);
		}
	}

	void Measure()
	{
		const double Now = FPlatformTime::Seconds();
		if (Previous > 0.)
		{
			if (LastFrame + 1 == GFrameCounter)
			{
				Times.Add((Now - Previous) * 1000.);
			}
			else
			{
				++Skipped;
			}
		}
		Previous = Now;
		LastFrame = GFrameCounter;
	}

	void Report(FAutomationTestBase* Test, const TCHAR* Asset)
	{
		if (!bEnabled || !Test->TestTrue(TEXT("Contiguous frame samples"), Times.Num() >= 20 && !Skipped))
		{
			return;
		}
		Times.Sort();
		double Total = 0.;
		double Slow = 0.;
		const int32 Count = Times.Num();
		const int32 Tail = FMath::DivideAndRoundUp(Count, 100);
		for (int32 I = 0; I < Count; ++I)
		{
			Total += Times[I];
			if (I >= Count - Tail)
			{
				Slow += Times[I];
			}
		}
		Test->AddInfo(FString::Printf(TEXT("Art timing %s frames=%d seconds=%.3f mean_ms=%.3f p95_ms=%.3f slow1_ms=%.3f avg_fps=%.2f low1_fps=%.2f"),
			Asset, Count, Total / 1000., Total / Count, Times[FMath::CeilToInt(Count * .95) - 1],
			Slow / Tail, 1000. * Count / Total, 1000. * Tail / Slow));
	}
};

#endif
