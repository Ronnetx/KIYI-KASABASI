#include "Business/KDBizData.h"
#include "Business/KDMoney.h"
#include "KDRules.h"
#include "NPC/KDNpcData.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

int32 FKDJobDef::Wage(int32 RankPay, int32 Done, int32 Target) const
{
	const int32 T = FMath::Max(1, Target), D = FMath::Clamp(Done, 0, T);
	// Gorev basi toplam, rutbe ucretini asamaz.
	const int32 Piece = FMath::Min(PerTask * T, RankPay);
	return D == T ? RankPay : (RankPay - Piece) * D / T + Piece * D / T;
}

int32 FKDJobDef::BonusFor(int32 Done, int32 Target, int32 Q, int32 Band) const { return Done >= Target && Q >= BonusAt && Band < 2 ? Bonus : 0; }

const FKDBizData& FKDBizData::Get()
{
	static FKDBizData D = []() { FKDBizData N; N.Load(); N.Verify(); return N; }();
	return D;
}

const FKDJobDef& FKDBizData::Job(FName Id) const
{
	static const FKDJobDef None;
	const FKDJobDef* J = Jobs.FindByPredicate([Id](const FKDJobDef& D) { return D.Id == Id; });
	return J ? *J : None;
}

FString FKDBizData::ItemName(FName Id) const
{
	if (const FKDMaterialDef* M = Material(Id)) { return M->Name; }
	if (const FKDProductDef* P = Product(Id)) { return P->Name; }
	if (const FKDEquipDef* E = Equip(Id)) { return E->Name; }
	return Id.ToString();
}

int32 FKDBizData::CostOf(const FKDProductDef& P) const
{
	float Sum = 0.f;
	for (const FKDNeed& N : P.Materials) { if (const FKDMaterialDef* M = Material(N.Id)) { Sum += float(N.Count * M->Price) / FMath::Max(1, M->Units); } }
	return FMath::CeilToInt(Sum - 0.001f);
}

int32 FKDBizData::ShiftsFor(int32 Start, int32 Pay, int32 Living, int32 Need)
{
	if (Start >= Need) { return 0; }
	if (Pay <= Living) { return Start + Pay >= Need ? 1 : -1; }
	return FMath::Max(1, FMath::DivideAndRoundUp(Need - Start - Living, Pay - Living));
}

void FKDBizData::Load()
{
	FString Text;
	FText Why;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/Ekonomi.json"))) || !FJsonObjectConverter::JsonObjectStringToUStruct(Text, static_cast<FKDBizTable*>(this), 0, 0, false, &Why))
	{
		Errors.Add(TEXT("Ekonomi.json okunamadi: ") + Why.ToString());
	}
	WorkFrom = FKDNpcData::ParseTime(WorkerFrom);
	WorkUntil = FKDNpcData::ParseTime(WorkerUntil);
	for (FKDJobDef& J : Jobs) { if (!J.Opens.IsEmpty()) { J.OpenMinute = FKDNpcData::ParseTime(J.Opens); J.LateMinute = FKDNpcData::ParseTime(J.Late); J.CloseMinute = FKDNpcData::ParseTime(J.Closes); } }
	for (FKDBizOrderDef& O : Orders) { O.DueMinute = FKDNpcData::ParseTime(O.Due); }
	if (Levels.IsEmpty()) { Levels.AddDefaulted(); }
}

void FKDBizData::Verify()
{
	auto Bad = [this](FName Where, const FString& What) { Errors.Add(Where.ToString() + TEXT(": ") + What); };
	for (const TCHAR* J : { TEXT("depo"), TEXT("tamirhane"), TEXT("restoran"), TEXT("kurye"), TEXT("kacak") }) { if (Job(J).Id.IsNone()) { Bad(J, TEXT("meslek yok")); } }
	for (const FKDJobDef& J : Jobs) { if (J.OpenMinute < 0.f || J.LateMinute < J.OpenMinute || J.CloseMinute < J.LateMinute || J.Ranks.IsEmpty()) { Bad(J.Id, TEXT("saat veya rutbe bozuk")); } }
	if (Faults.Num() < 2 || Dishes.Num() < 2) { Bad(TEXT("meslek"), TEXT("ariza veya yemek eksik")); }
	for (const FKDFaultDef& F : Faults) { if (F.Part.IsEmpty() || F.Symptoms.IsEmpty() || F.Seconds <= 0.f) { Bad(F.Id, TEXT("parca, belirti veya sure yok")); } }
	for (const FKDProductDef& P : Products)
	{
		if (P.Materials.IsEmpty() || P.Seconds <= 0.f) { Bad(P.Id, TEXT("malzeme veya sure yok")); }
		for (const FKDNeed& N : P.Materials) { if (!Material(N.Id) || N.Count < 1) { Bad(P.Id, TEXT("malzeme yok ") + N.Id.ToString()); } }
		if (!P.Equipment.IsNone() && !Equip(P.Equipment)) { Bad(P.Id, TEXT("ekipman yok")); }
		if (P.Price <= CostOf(P)) { Bad(P.Id, TEXT("zararina satiliyor")); }
	}
	for (const FKDEquipDef& E : Equipment) { if (E.Price <= 0 || E.Max.Num() != Levels.Num()) { Bad(E.Id, TEXT("fiyat veya adet siniri eksik")); } }
	for (const FKDBizOrderDef& O : Orders)
	{
		// Musteri adi birim testinde sinanir: NPC verisi de bu tabloyu dogrular, burada cagirmak kilitlenir.
		const FKDProductDef* P = Product(O.Product);
		if (!P || O.Count < 1 || O.DueMinute < 0.f) { Bad(O.Id, TEXT("urun, adet veya saat bozuk")); }
		else if (O.Pay <= CostOf(*P) * O.Count) { Bad(O.Id, TEXT("odemesi maliyeti karsilamiyor")); }
	}
	for (const FString& E : Errors) { UE_LOG(LogTemp, Error, TEXT("EKONOMI VERI %s"), *E); }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKDEconomyTest, "KiyiDefteri.Ekonomi", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FKDEconomyTest::RunTest(const FString&)
{
	const FKDBizData& D = FKDBizData::Get();
	const UKDRules& R = UKDRules::Get();
	for (const FString& E : D.Errors) { AddError(E); }
	for (const FKDBizOrderDef& O : D.Orders) { TestNotNull(*(O.Id.ToString() + TEXT(" musterisi")), FKDNpcData::Get().Npc(O.Customer)); }
	const FKDJobDef& J = D.Job(TEXT("depo"));
	TestEqual(TEXT("tam vardiya"), J.Wage(90, 3, 3), 90);
	TestEqual(TEXT("yarim vardiya"), J.Wage(90, 1, 3), 30);
	TestEqual(TEXT("bos vardiya"), J.Wage(90, 0, 3), 0);
	TestEqual(TEXT("temiz ve dinc: prim"), J.BonusFor(3, 3, 100, 0), J.Bonus);
	TestEqual(TEXT("yorgun: prim yok"), J.BonusFor(3, 3, 100, 2), 0);
	TestEqual(TEXT("hatali: prim yok"), J.BonusFor(3, 3, 90, 0), 0);
	TestEqual(TEXT("depo ucreti iki dosyada ayni"), J.Ranks.Num() ? J.Ranks[0].Pay : 0, FKDNpcData::Get().Rank(0).Pay);
	const int32 Kit = D.Equip(TEXT("masa"))->Price + D.Material(TEXT("ambalaj"))->Price + D.Material(TEXT("gida"))->Price;
	TestEqual(TEXT("masa ve ilk malzeme"), Kit, 200);
	const int32 Rent = FKDBizData::ShiftsFor(R.StartMoney, 90, R.FoodPerDay, R.Deposit[0]), Open = FKDBizData::ShiftsFor(R.StartMoney, 90, R.FoodPerDay, R.Deposit[0] + Kit);
	const int32 BriefRent = FKDBizData::ShiftsFor(50, 100, 30, 500), BriefOpen = FKDBizData::ShiftsFor(50, 100, 30, 700);
	UE_LOG(LogTemp, Display, TEXT("EKONOMI HESAP oyundaki denge: %d vardiyada kira, %d vardiyada masa ve malzemeyle acilis. Onerilen denge: %d ve %d"), Rent, Open, BriefRent, BriefOpen);
	TestEqual(TEXT("4 vardiyada kira"), Rent, 4);
	TestEqual(TEXT("7 vardiyada acilis"), Open, 7);
	TestEqual(TEXT("onerilen degerlerle kira"), BriefRent, 6);
	TestEqual(TEXT("onerilen degerlerle acilis"), BriefOpen, 9);
	TestEqual(TEXT("kuru gida maliyeti"), D.CostOf(*D.Product(TEXT("kuru"))), 15);
	FKDDaySum S; S.By.SetNumZeroed(int32(EKDMoney::Sayi));
	S.By[int32(EKDMoney::Satis)] = 100; S.By[int32(EKDMoney::Malzeme)] = -30; S.By[int32(EKDMoney::Yatirim)] = 500;
	TestTrue(TEXT("gunluk net"), S.Net() == 70 && S.Income() == 100 && S.Expense() == -30);
	return true;
}
#endif
