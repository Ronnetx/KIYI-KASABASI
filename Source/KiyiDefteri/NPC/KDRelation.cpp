#include "NPC/KDRelation.h"
#include "NPC/KDNpcData.h"
#include "Misc/AutomationTest.h"

const FKDMemory* FKDRel::Recall(FName Event) const
{
	const FKDMemory* Best = nullptr;
	for (const FKDMemory& M : Memory) { if (M.Event == Event && (!Best || M.Day >= Best->Day)) { Best = &M; } }
	return Best;
}

int32 FKDRel::Learn(const FKDEventDef& E, EKDHow How, int32 Day, int32 DailyCap)
{
	// Baskasindan goren veya duyan yarim etkilenir (sifira dogru yuvarlanir).
	int32 T = How == EKDHow::Yasadi ? E.Trust : E.Trust / 2;
	if (T > 0)
	{
		if (GainDay != Day) { GainDay = Day; Gain = 0; }
		T = FMath::Clamp(T, 0, FMath::Max(0, DailyCap - Gain));
		Gain += T;
	}
	const int32 Before = Trust;
	Trust = FMath::Clamp(Trust + T, 0, 100);
	Respect = FMath::Clamp(Respect + (How == EKDHow::Yasadi ? E.Respect : E.Respect / 2), 0, 100);
	// Ayni olay yeniden olursa eski kayit tazelenir, liste sismez.
	if (FKDMemory* Old = Memory.FindByPredicate([&](const FKDMemory& M) { return M.Event == E.Id; }))
	{
		Old->Day = Day;
		if (How == EKDHow::Yasadi) { Old->How = How; }
		return Trust - Before;
	}
	if (Memory.Num() >= MaxMemory)
	{
		int32 Drop = INDEX_NONE;
		for (int32 i = 0; i < Memory.Num(); ++i)
		{
			if (Memory[i].Weight >= 5) { continue; }
			if (Drop == INDEX_NONE || Memory[i].Weight < Memory[Drop].Weight || (Memory[i].Weight == Memory[Drop].Weight && Memory[i].Day < Memory[Drop].Day)) { Drop = i; }
		}
		if (Drop != INDEX_NONE) { Memory.RemoveAt(Drop); }
	}
	FKDMemory& M = Memory.AddDefaulted_GetRef();
	M.Event = E.Id; M.Day = Day; M.Weight = E.Weight; M.How = How;
	return Trust - Before;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKDRelationTest, "KiyiDefteri.Iliski", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FKDRelationTest::RunTest(const FString&)
{
	auto Ev = [](const TCHAR* Id, int32 Trust, int32 Weight) { FKDEventDef E; E.Id = Id; E.Trust = Trust; E.Weight = Weight; return E; };
	FKDRel R;
	TestEqual(TEXT("yasanan tam etki"), R.Learn(Ev(TEXT("a"), 5, 2), EKDHow::Yasadi, 1, 15), 5);
	TestEqual(TEXT("duyulan yarim etki"), R.Learn(Ev(TEXT("b"), -7, 3), EKDHow::Duydu, 1, 15), -3);
	TestEqual(TEXT("gunluk tavan"), R.Learn(Ev(TEXT("c"), 50, 1), EKDHow::Yasadi, 1, 15), 10);
	TestEqual(TEXT("yeni gun tavani sifirlar"), R.Learn(Ev(TEXT("c"), 6, 1), EKDHow::Yasadi, 2, 15), 6);
	R.Learn(Ev(TEXT("unutulmaz"), 0, 5), EKDHow::Yasadi, 1, 15);
	for (int32 i = 0; i < 20; ++i) { R.Learn(Ev(*FString::Printf(TEXT("x%d"), i), 0, 2), EKDHow::Yasadi, 3 + i, 15); }
	TestTrue(TEXT("hafiza sinirli, agir olay kalir"), R.Memory.Num() == FKDRel::MaxMemory && R.Recall(TEXT("unutulmaz")) && !R.Recall(TEXT("x0")) && R.Recall(TEXT("x19")));
	for (int32 i = 0; i < 40; ++i) { R.Learn(Ev(TEXT("kotu"), -7, 3), EKDHow::Yasadi, 50, 15); }
	TestEqual(TEXT("guven sifirin altina inmez"), R.Trust, 0);
	return true;
}
#endif
