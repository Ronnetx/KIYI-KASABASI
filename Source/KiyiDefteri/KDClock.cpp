#include "KDClock.h"
#include "Misc/AutomationTest.h"

namespace
{
	struct FPhaseRow { float From, To, RealSeconds; const TCHAR* Name; };
	const FPhaseRow Rows[] = {
		{ 420.f, 480.f, 180.f, TEXT("Sabah") },
		{ 480.f, 960.f, 480.f, TEXT("Vardiya") },
		{ 960.f, 1320.f, 420.f, TEXT("Akşam") },
		{ 1320.f, 1740.f, 420.f, TEXT("Gece") },
	};
	const TCHAR* DayNames[] = { TEXT("Pazartesi"), TEXT("Salı"), TEXT("Çarşamba"), TEXT("Perşembe"), TEXT("Cuma"), TEXT("Cumartesi"), TEXT("Pazar") };
}

EKDPhase FKDClock::Phase() const
{
	for (int32 i = 0; i < 4; ++i) { if (Minute < Rows[i].To) { return EKDPhase(i); } }
	return EKDPhase::Gece;
}

float FKDClock::PhaseEnd() const { return Rows[int32(Phase())].To; }

void FKDClock::Advance(float RealSeconds)
{
	while (RealSeconds > 0.f)
	{
		const FPhaseRow& Row = Rows[int32(Phase())];
		const float Rate = (Row.To - Row.From) / Row.RealSeconds;
		const float Needed = (Row.To - Minute) / Rate;
		if (RealSeconds < Needed) { Minute += RealSeconds * Rate; return; }
		RealSeconds -= Needed;
		SkipPhase();
	}
}

void FKDClock::SkipPhase()
{
	Minute = PhaseEnd();
	if (Minute >= DayEnd) { ++Day; Minute = DayStart; }
}

FString FKDClock::TimeText() const
{
	const int32 M = FMath::FloorToInt(Minute) % 1440;
	return FString::Printf(TEXT("%02d.%02d"), M / 60, M % 60);
}

FString FKDClock::DayText() const { return DayNames[(FMath::Max(Day, 1) - 1) % 7]; }
FString FKDClock::PhaseText() const { return Rows[int32(Phase())].Name; }

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKDClockTest, "KiyiDefteri.Saat", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FKDClockTest::RunTest(const FString&)
{
	FKDClock C;
	TestEqual(TEXT("Baslangic"), C.TimeText(), FString(TEXT("07.00")));
	C.Advance(180.f);
	TestEqual(TEXT("Sabah 3 dakika"), C.TimeText(), FString(TEXT("08.00")));
	TestTrue(TEXT("Vardiya basladi"), C.Phase() == EKDPhase::Vardiya);
	C.Advance(480.f);
	TestEqual(TEXT("Vardiya 8 dakika"), C.TimeText(), FString(TEXT("16.00")));
	C.Advance(420.f);
	TestEqual(TEXT("Aksam 7 dakika"), C.TimeText(), FString(TEXT("22.00")));
	C.Advance(180.5f);
	TestEqual(TEXT("Gecede 1 dk = 1 saat"), C.TimeText(), FString(TEXT("01.00")));
	TestEqual(TEXT("Gece yarisi gunu degistirmez"), C.Day, 1);
	C.Advance(239.5f);
	TestEqual(TEXT("Yeni gun"), C.Day, 2);
	TestEqual(TEXT("Yeni sabah"), C.TimeText(), FString(TEXT("07.00")));

	FKDClock Big, Small;
	Big.Advance(1600.f);
	for (int32 i = 0; i < 16000; ++i) { Small.Advance(0.1f); }
	TestEqual(TEXT("Buyuk ve kucuk adim ayni gun"), Big.Day, Small.Day);
	TestTrue(TEXT("Buyuk ve kucuk adim ayni saat"), FMath::Abs(Big.Minute - Small.Minute) < 1.f);
	return true;
}
#endif
