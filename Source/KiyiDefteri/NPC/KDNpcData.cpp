#include "NPC/KDNpcData.h"
#include "NPC/KDTalk.h"
#include "HAL/FileManager.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

bool FKDRoutineRow::Fits(int32 Day) const
{
	static const TCHAR* Names[] = { TEXT("pazartesi"), TEXT("sali"), TEXT("carsamba"), TEXT("persembe"), TEXT("cuma"), TEXT("cumartesi"), TEXT("pazar") };
	const int32 W = (FMath::Max(Day, 1) - 1) % 7;
	return Days == TEXT("hepsi") || (Days == TEXT("haftaici") && W < 5) || (Days == TEXT("haftasonu") && W >= 5) || Days == Names[W];
}

bool FKDWorldEvent::IsOn(int32 InDay, float InMinute) const
{
	const bool bDay = Every > 0 ? InDay >= Day && (InDay - Day) % Every == 0 : InDay == Day;
	return bDay && InMinute >= Minute && InMinute < Minute + Minutes;
}

float FKDNpcData::ParseTime(const FString& T)
{
	FString H, M;
	if (!T.Split(TEXT("."), &H, &M)) { return -1.f; }
	const float V = FCString::Atoi(*H) * 60.f + FCString::Atoi(*M);
	return V < 420.f ? V + 1440.f : V;
}

const FKDNpcData& FKDNpcData::Get()
{
	static FKDNpcData D = []() { FKDNpcData N; N.Load(); N.Verify(); return N; }();
	return D;
}

void FKDNpcData::Load()
{
	const FString Dir = FPaths::ProjectContentDir() / TEXT("Data/NPC");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*.json")), true, false);
	Files.Sort();
	for (const FString& F : Files)
	{
		FString Text;
		FText Why;
		const bool bCity = F == TEXT("Kurallar.json");
		bool bOk = FFileHelper::LoadFileToString(Text, *(Dir / F));
		if (bOk && bCity) { bOk = FJsonObjectConverter::JsonObjectStringToUStruct(Text, &City, 0, 0, false, &Why); }
		else if (bOk)
		{
			FKDNpcDef D;
			bOk = FJsonObjectConverter::JsonObjectStringToUStruct(Text, &D, 0, 0, false, &Why);
			if (bOk) { Npcs.Add(MoveTemp(D)); }
		}
		if (!bOk) { Errors.Add(FString::Printf(TEXT("%s okunamadi: %s"), *F, *Why.ToString())); }
	}
	for (FKDNpcDef& D : Npcs)
	{
		for (FKDRoutineRow& R : D.Routine) { R.Minute = ParseTime(R.At); }
		D.Routine.StableSort([](const FKDRoutineRow& A, const FKDRoutineRow& B) { return A.Minute < B.Minute; });
	}
	for (FKDOrderDef& O : City.Orders) { O.DueMinute = ParseTime(O.Due); }
	for (FKDWorldEvent& E : City.WorldEvents) { E.Minute = ParseTime(E.At); }
	if (City.Ranks.IsEmpty()) { City.Ranks.AddDefaulted(); }
}

void FKDNpcData::Verify()
{
	auto Bad = [this](const FString& Where, const FString& What) { Errors.Add(Where + TEXT(": ") + What); };
	auto NeedPlace = [&](const FString& W, FName P) { if (!Place(P)) { Bad(W, TEXT("yer yok ") + P.ToString()); } };
	auto NeedIf = [&](const FString& W, const TArray<FString>& If) { for (const FString& C : If) { if (!KDTalk::IsKnownKey(KDTalk::KeyOf(C))) { Bad(W, TEXT("bilinmeyen kosul ") + C); } } };
	auto NeedDo = [&](const FString& W, const TArray<FString>& Do) { for (const FString& A : Do) { if (!KDTalk::IsKnownAction(A)) { Bad(W, TEXT("bilinmeyen eylem ") + A); } } };

	if (!Npc(City.Manager)) { Bad(TEXT("Kurallar"), TEXT("yonetici yok")); }
	for (const FKDPlaceDef& P : City.Places) { if (P.Spots.IsEmpty()) { Bad(P.Id.ToString(), TEXT("nokta yok")); } if (!P.Alt.IsNone()) { NeedPlace(P.Id.ToString(), P.Alt); } }
	for (const FKDDecision& D : City.Decisions) { NeedIf(D.Id.ToString(), D.If); NeedDo(D.Id.ToString(), D.Do); }
	for (const FKDRank& R : City.Ranks) { for (const FKDLine& L : R.Needs) { NeedIf(R.Name, L.If); } }
	for (const FKDOrderDef& O : City.Orders)
	{
		if (!Npc(O.Giver) || !Npc(O.To)) { Bad(O.Id.ToString(), TEXT("NPC yok")); }
		NeedPlace(O.Id.ToString(), O.From);
		if (O.DueMinute < 0.f) { Bad(O.Id.ToString(), TEXT("saat bozuk")); }
	}
	for (const FKDWorldEvent& E : City.WorldEvents) { NeedPlace(E.Id.ToString(), E.Place); if (!Npc(E.Npc)) { Bad(E.Id.ToString(), TEXT("NPC yok")); } }
	for (const FKDNpcDef& D : Npcs)
	{
		const FString W = D.Id.ToString();
		NeedPlace(W, D.Home); NeedPlace(W, D.Shelter);
		if (D.Routine.IsEmpty()) { Bad(W, TEXT("program yok")); }
		for (int32 Day = 1; Day <= 7; ++Day) { if (!D.Routine.ContainsByPredicate([Day](const FKDRoutineRow& R) { return R.Fits(Day); })) { Bad(W, FString::Printf(TEXT("%d. gun bos"), Day)); } }
		for (const FKDRoutineRow& R : D.Routine) { NeedPlace(W, R.Place); if (R.Minute < 0.f) { Bad(W, TEXT("saat bozuk ") + R.At); } }
		for (const FKDLine& L : D.Greet) { NeedIf(W, L.If); }
		if (D.Greet.IsEmpty() || !D.Greet.Last().If.IsEmpty()) { Bad(W, TEXT("son selamlama kosulsuz olmali")); }
		for (const FKDChoice& C : D.Choices)
		{
			NeedIf(W, C.If); NeedDo(W, C.Do);
			for (const FKDLine& L : C.Say) { NeedIf(W, L.If); }
			if (C.Goto != TEXT("bitir") && !D.Choices.ContainsByPredicate([&](const FKDChoice& O) { return O.Node == C.Goto; })) { Bad(W, TEXT("dal yok ") + C.Goto.ToString()); }
		}
		for (const FKDReact& R : D.React) { if (!Event(R.Event)) { Bad(W, TEXT("olay yok ") + R.Event.ToString()); } }
	}
	for (const FString& E : Errors) { UE_LOG(LogTemp, Error, TEXT("NPC VERI %s"), *E); }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKDNpcDataTest, "KiyiDefteri.NpcVeri", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FKDNpcDataTest::RunTest(const FString&)
{
	const FKDNpcData& D = FKDNpcData::Get();
	for (const FString& E : D.Errors) { AddError(E); }
	TestEqual(TEXT("bes NPC"), D.Npcs.Num(), 5);
	TestEqual(TEXT("gece yarisi sonrasi"), FKDNpcData::ParseTime(TEXT("00.30")), 1470.f);
	FKDRoutineRow R; R.Days = TEXT("haftasonu");
	TestTrue(TEXT("6. gun cumartesi"), R.Fits(6) && R.Fits(7) && !R.Fits(5) && !R.Fits(8));
	auto V = [](const FString& K) { return K == TEXT("guven") ? 55.f : 0.f; };
	TestTrue(TEXT("kosullar"), KDTalk::Check({ TEXT("guven>=55"), TEXT("!gun"), TEXT("guven<56") }, V));
	TestFalse(TEXT("tutmayan kosul"), KDTalk::Check({ TEXT("guven>55") }, V));
	return true;
}
#endif
