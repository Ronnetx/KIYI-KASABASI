#include "NPC/KDTalk.h"
#include "Work/KDTrike.h"
#include "NPC/KDNpcData.h"
#include "NPC/KDNpcDirector.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "KDProps.h"
#include "KDRules.h"
#include "Business/KDBusiness.h"
#include "EngineUtils.h"
#include <utility>

namespace
{
	const TCHAR* Ops[] = { TEXT(">="), TEXT("<="), TEXT("="), TEXT(">"), TEXT("<") };
	const TCHAR* Actions[] = { TEXT("vardiya"), TEXT("mesai"), TEXT("ek_gorev"), TEXT("birak"), TEXT("siparis"), TEXT("musteri"), TEXT("ekipman"), TEXT("borc_al"), TEXT("borc_ode"), TEXT("ise_al"),
		TEXT("isten_cikar"), TEXT("alacak_ode"), TEXT("olay"), TEXT("uyari"), TEXT("uyari_sil"), TEXT("kov"), TEXT("geri_al"), TEXT("terfi"), TEXT("zam"), TEXT("iyi_vardiya"), TEXT("is"), TEXT("arac_al"), TEXT("arac_bakim") };

	using FGet = float (*)(const AKDPlayerState&, const FKDRecord&, const AKDGameState&, const FKDRel*, FName);
#define V(Name, Expr) { TEXT(Name), [](const AKDPlayerState& PS, const FKDRecord& D, const AKDGameState& GS, const FKDRel* R, FName Npc) -> float { return float(Expr); } }
	const TMap<FString, FGet>& Table()
	{
		static const TMap<FString, FGet> T = {
			V("guven", PS.TrustOf(Npc)), V("taniyor", R ? R->Known : 0), V("ilk", !R || R->Known == 0), V("saygi", R ? R->Respect : 40), V("is_sayisi", R ? R->Jobs : 0),
			V("tutulan", R ? R->Kept : 0), V("tutulmayan", R ? R->Broken : 0), V("gorusmeyeli", R && R->LastDay > 0 ? GS.GetClock().Day - R->LastDay : 0),
			V("gun", GS.GetClock().Day), V("saat", GS.GetClock().Minute), V("haftasonu", (GS.GetClock().Day - 1) % 7 >= 5),
			V("yagmur", GS.GetRain()), V("sis", GS.GetFog()),
			V("vardiyada", D.bOnShift && (D.JobId() == TEXT("depo") || FKDBizData::Get().Job(D.JobId()).Boss == Npc)), V("burada_vardiyada", D.bOnShift && FKDBizData::Get().Job(D.JobId()).Boss == Npc), V("depocu", D.JobId() == TEXT("depo")), V("bugun_calisti", D.ShiftDay == GS.GetClock().Day), V("dun_calisti", !D.Shifts.IsEmpty() && D.Shifts.Last().Day == GS.GetClock().Day - 1),
			V("performans", D.Perf), V("kalite", D.Shifts.IsEmpty() ? 0 : D.Shifts.Last().Quality), V("son_hata", D.Shifts.IsEmpty() ? 0 : D.Shifts.Last().Errors),
			V("son_gec", !D.Shifts.IsEmpty() && D.Shifts.Last().bLate), V("son_eksik", !D.Shifts.IsEmpty() && D.Shifts.Last().Done < D.Shifts.Last().Target),
			V("ortalama", D.AverageQuality()), V("vardiya_sayisi", D.ShiftCount), V("yapilan", D.ShiftDone), V("hedef", D.ShiftTarget), V("hata", D.ShiftErrors),
			V("mesai_yapti", D.bOvertime), V("koli", UKDRules::Get().ShiftCrates), V("maas", D.ShiftPay()), V("mesai_koli", UKDRules::Get().OvertimeCrates), V("mesai_maas", UKDRules::Get().OvertimePay),
			V("rutbe", D.Rank), V("terfi_hazir", KDTalk::Value(PS, Npc, TEXT("terfi_eksik")) == 0.f), V("zam", D.Raise), V("zam_gecen", GS.GetClock().Day - D.RaiseDay),
			V("uyari", D.Warnings), V("kovuldu", D.FiredDay > 0), V("kovulali", D.FiredDay > 0 ? GS.GetClock().Day - D.FiredDay : 0),
			V("para", D.Money), V("borc", D.Debt), V("borc_kalan", D.DebtDay - GS.GetClock().Day), V("ekipman", D.Gear),
			V("eldiven_fiyat", UKDRules::Get().GlovesPrice), V("kayis_fiyat", UKDRules::Get().StrapPrice), V("borc_tutar", UKDRules::Get().LoanAmount), V("borc_geri", UKDRules::Get().LoanBack),
			V("kiralandi", GS.bLeased), V("itibar", GS.BizRep), V("asama", GS.BizStage()), V("kasa", GS.Till), V("gunluk_ucret", FKDBizData::Get().WorkerPay),
			V("calisan_yeri", GS.Biz->FreeJobs()), V("calisanim", std::as_const(*GS.Biz).Employee(Npc) != nullptr), V("alacak", std::as_const(*GS.Biz).Employee(Npc) ? std::as_const(*GS.Biz).Employee(Npc)->Owed : 0),
			V("arac", AKDTrike::Get(PS.GetWorld()) != nullptr), V("arac_fiyat", R && R->Trust >= FKDBizData::Get().Trike.FriendTrust ? FKDBizData::Get().Trike.FriendPrice : FKDBizData::Get().Trike.Price),
			V("arac_bakim", AKDTrike::Get(PS.GetWorld()) ? AKDTrike::Get(PS.GetWorld())->CareDay + FKDBizData::Get().Trike.CareDays - GS.GetClock().Day : 99), V("arac_bakim_fiyat", FKDBizData::Get().Trike.Care),
			V("suphe", D.Suspicion), V("yetkili", GS.Biz->Can(PS.GetPlayerName(), EKDBizCmd::Gorev)),
		};
		return T;
	}
#undef V
	const AKDGameState* StateOf(const AKDPlayerState& PS) { return PS.GetWorld() ? PS.GetWorld()->GetGameState<AKDGameState>() : nullptr; }
}

FString KDTalk::KeyOf(const FString& Condition)
{
	FString C = Condition.StartsWith(TEXT("!")) ? Condition.Mid(1) : Condition, L, R;
	for (const TCHAR* Op : Ops) { if (C.Split(Op, &L, &R)) { return L.TrimStartAndEnd(); } }
	return C.TrimStartAndEnd();
}

bool KDTalk::IsKnownKey(const FString& Key)
{
	FString A, B;
	if (!Key.Split(TEXT(":"), &A, &B)) { return Table().Contains(Key) || Key == TEXT("terfi_eksik"); }
	return !B.IsEmpty() && (A == TEXT("hatira") || A == TEXT("bugun") || A == TEXT("siparis") || A == TEXT("sehir") || ((A == TEXT("is") || A == TEXT("maas")) && !FKDBizData::Get().Job(*B).Id.IsNone()) || (A == TEXT("musteri") && FKDBizData::Get().Order(*B)));
}

bool KDTalk::IsKnownAction(const FString& Action)
{
	FString A = Action, B;
	Action.Split(TEXT(":"), &A, &B);
	for (const TCHAR* K : Actions) { if (A == K) { return true; } }
	return false;
}

bool KDTalk::Check(const TArray<FString>& If, TFunctionRef<float(const FString&)> Get)
{
	for (const FString& C : If)
	{
		if (C.StartsWith(TEXT("!"))) { if (Get(KeyOf(C)) != 0.f) { return false; } continue; }
		const float Have = Get(KeyOf(C));
		FString L, R;
		bool bOk = Have != 0.f;
		for (int32 i = 0; i < 5; ++i)
		{
			if (!C.Split(Ops[i], &L, &R)) { continue; }
			const float Want = FCString::Atof(*R);
			bOk = i == 0 ? Have >= Want : i == 1 ? Have <= Want : i == 2 ? FMath::IsNearlyEqual(Have, Want) : i == 3 ? Have > Want : Have < Want;
			break;
		}
		if (!bOk) { return false; }
	}
	return true;
}

float KDTalk::Value(const AKDPlayerState& PS, FName Npc, const FString& Key)
{
	const AKDGameState* GS = StateOf(PS);
	if (!GS) { return 0.f; }
	const FKDRecord& D = PS.Get();
	const FKDRel* R = D.FindRel(Npc);
	const FKDNpcData& Data = FKDNpcData::Get();
	if (Key == TEXT("terfi_eksik"))
	{
		// Sonraki rutbe icin tutmayan kosul sayisi. Son rutbede -1.
		if (D.Rank + 1 >= Data.City.Ranks.Num()) { return -1.f; }
		int32 N = 0;
		for (const FKDLine& L : Data.Rank(D.Rank + 1).Needs) { N += !Check(L.If, PS, Npc); }
		return N;
	}
	FString A, B;
	if (Key.Split(TEXT(":"), &A, &B))
	{
		const FKDClock C = GS->GetClock();
		if (A == TEXT("siparis")) { return GS->OrderState(*B, PS.GetPlayerName()); }
		if (A == TEXT("musteri")) { const FKDBizOrderDef* O = FKDBizData::Get().Order(*B); return O ? GS->Biz->OfferState(*O, PS) : 0.f; }
		if (A == TEXT("sehir")) { return Data.City.WorldEvents.ContainsByPredicate([&](const FKDWorldEvent& E) { return E.Id == *B && E.IsOn(C.Day, C.Minute); }); }
		if (A == TEXT("is")) { return PS.WhyNotWork(*B).IsEmpty(); }
		if (A == TEXT("maas")) { return D.PayFor(*B); }
		const FKDMemory* M = R ? R->Recall(*B) : nullptr;
		if (A == TEXT("bugun")) { return M && M->Day == C.Day; }
		return M ? C.Day - M->Day + 1 : 0.f; // hatira: 1 bugun, 2 dun ...
	}
	const FGet* F = Table().Find(Key);
	return F ? (*F)(PS, D, *GS, R, Npc) : 0.f;
}

bool KDTalk::Check(const TArray<FString>& If, const AKDPlayerState& PS, FName Npc) { return Check(If, [&](const FString& K) { return Value(PS, Npc, K); }); }

FString KDTalk::Pick(const TArray<FKDLine>& Lines, const AKDPlayerState& PS, FName Npc)
{
	for (const FKDLine& L : Lines) { if (Check(L.If, PS, Npc)) { return Fill(L.Text, PS, Npc); } }
	return FString();
}

FString KDTalk::Fill(const FString& Text, const AKDPlayerState& PS, FName Npc)
{
	FString Out = Text;
	int32 From = 0, A;
	while ((A = Out.Find(TEXT("{"), ESearchCase::CaseSensitive, ESearchDir::FromStart, From)) != INDEX_NONE)
	{
		const int32 B = Out.Find(TEXT("}"), ESearchCase::CaseSensitive, ESearchDir::FromStart, A);
		if (B == INDEX_NONE) { break; }
		const FString K = Out.Mid(A + 1, B - A - 1);
		FString To, Id;
		const AKDGameState* GS = StateOf(PS);
		if (K == TEXT("ad")) { To = PS.GetPlayerName(); }
		else if (K == TEXT("rutbe_adi")) { To = FKDNpcData::Get().Rank(PS.Get().Rank).Name; }
		else if (K == TEXT("isletme")) { To = GS && !GS->BusinessName.IsEmpty() ? GS->BusinessName : FString(TEXT("Depo 7")); }
		else if (K.StartsWith(TEXT("ucret:")))
		{
			const FKDOrderDef* O = FKDNpcData::Get().Order(*K.Mid(6)); 
			const FKDJobDef& J = FKDBizData::Get().Job(TEXT("kacak"));
			To = !O ? FString(TEXT("?")) : O->Illegal ? FString::Printf(TEXT("%d-%d"), FMath::RoundToInt(O->Pay * J.PayMin), FMath::RoundToInt(O->Pay * J.PayMax)) : FString::FromInt(O->Pay);
		}
		else if (K.StartsWith(TEXT("musteri:")))
		{
			const FKDBizOrderDef* O = FKDBizData::Get().Order(*K.Mid(8));
			To = O ? FString::Printf(TEXT("%d x %s, %d lira, %s%s"), O->Count, *FKDBizData::Get().ItemName(O->Product), O->Pay, O->DueDays == 0 ? TEXT("bugün ") : O->DueDays == 1 ? TEXT("yarın ") : TEXT("iki gün içinde "), *O->Due) : FString(TEXT("?"));
		}
		else { To = FString::FromInt(FMath::RoundToInt(Value(PS, Npc, K))); }
		Out = Out.Left(A) + To + Out.Mid(B + 1);
		From = A + To.Len();
	}
	return Out;
}

bool KDTalk::Do(const FString& Action, AKDCharacter* Who, AKDPlayerState& PS, FName Npc, FString& Why)
{
	FString A = Action, B;
	Action.Split(TEXT(":"), &A, &B);
	UWorld* W = PS.GetWorld();
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	AKDNpcDirector* Dir = AKDNpcDirector::Get(W);
	const UKDRules& R = UKDRules::Get();
	if (!GS || !Dir) { return false; }
	const FKDClock C = GS->GetClock();
	auto Begin = [&](bool bOver, int32 Crates)
	{
		PS.StartShift(C.Day, C.Minute, bOver);
		if (Crates > 0) { PS.Edit().ShiftTarget = Crates; }
		int32 Free = 0;
		for (TActorIterator<AKDCrate> It(W); It; ++It) { Free += It->Letter < 4 && !It->GetShelf() && !It->GetCarrier(); }
		if (Free < R.ShiftCrates * 2) { for (TActorIterator<AKDCrate> It(W); It; ++It) { if (It->Letter < 4 && It->GetShelf()) { It->ResetHome(); } } }
	};
	if ((A == TEXT("vardiya") || A == TEXT("mesai") || A == TEXT("ek_gorev")) && PS.Get().bOnShift) { Why = TEXT("Önce elindeki vardiyayı bitir."); return false; }
	if (A == TEXT("is"))
	{
		Why = PS.WhyNotWork(*B);
		if (!Why.IsEmpty()) { return false; }
		PS.StartShift(C.Day, C.Minute, false, *B);
	}
	else if (A == TEXT("vardiya"))
	{
		if (C.Minute >= R.ShiftCloses) { Why = TEXT("Paydos oldu. Yarın 08.00'de gel."); return false; }
		Begin(false, 0);
	}
	else if (A == TEXT("mesai") || A == TEXT("ek_gorev")) { Begin(true, 0); }
	else if (A == TEXT("birak")) { PS.EndShift(true); }
	else if (A == TEXT("musteri")) { return GS->Biz->TakeOrder(PS, *B, Why); }
	else if (A == TEXT("siparis")) { return Dir->TakeOrder(PS, *B, Why); }
	else if (A == TEXT("ekipman"))
	{
		const int32 Level = FCString::Atoi(*B);
		if (PS.Get().Gear >= Level || !PS.ChangeMoney(-(Level == 1 ? R.GlovesPrice : R.StrapPrice), TEXT("ekipman"), EKDMoney::Ekipman)) { Why = TEXT("Paran yetmiyor. Sonra gel, kimseye satmam."); return false; }
		PS.Edit().Gear = Level;
	}
	else if (A == TEXT("arac_al"))
	{
		if (!Who || AKDTrike::Get(PS.GetWorld())) { return false; }
		if (!AKDTrike::Pay(*Who, FMath::RoundToInt(Value(PS, Npc, TEXT("arac_fiyat"))), EKDMoney::Ekipman, TEXT("triportör"))) { Why = TEXT("Parayı tamamla, anahtar sende."); return false; }
		AKDTrike::Spawn(*PS.GetWorld(), FVector(3350, 20, 2), 0.f)->CareDay = C.Day;
	}
	else if (A == TEXT("arac_bakim"))
	{
		AKDTrike* T = AKDTrike::Get(PS.GetWorld());
		if (!T || !Who || !AKDTrike::Pay(*Who, FKDBizData::Get().Trike.Care, EKDMoney::Bakim, TEXT("triportör bakımı"))) { Why = TEXT("Yağ da para, filtre de. Tamamını getir."); return false; }
		T->CareDay = C.Day;
	}
	else if (A == TEXT("borc_al"))
	{
		if (PS.Get().Debt > 0) { return false; }
		PS.ChangeMoney(R.LoanAmount, TEXT("borç"), EKDMoney::Borc);
		PS.Edit().Debt = R.LoanBack;
		PS.Edit().DebtDay = C.Day + R.LoanDays;
	}
	else if (A == TEXT("borc_ode"))
	{
		if (PS.Get().Debt <= 0 || !PS.ChangeMoney(-PS.Get().Debt, TEXT("borç ödeme"), EKDMoney::Borc)) { Why = TEXT("Eksik para sayılmaz. Tamamını getir."); return false; }
		const bool bTime = C.Day <= PS.Get().DebtDay;
		PS.Edit().Debt = 0;
		Dir->Report(&PS, bTime ? TEXT("borc_odendi") : TEXT("borc_gec_odendi"), Npc);
	}
	else if (A == TEXT("ise_al"))
	{
		if (!GS->Biz->Hire(PS, Npc)) { Why = TEXT("Şu an buna ihtiyacın yok gibi."); return false; }
	}
	else if (A == TEXT("isten_cikar")) { if (!GS->Biz->Can(PS.GetPlayerName(), EKDBizCmd::Cikar)) { Why = TEXT("Buna ortakların karar verir."); return false; } GS->Biz->Fire(Npc); }
	else if (A == TEXT("alacak_ode"))
	{
		FKDEmployee* E = GS->Biz->Employee(Npc);
		if (!E || E->Owed <= 0 || !PS.ChangeMoney(-E->Owed, TEXT("çalışan alacağı"), EKDMoney::Isci)) { Why = TEXT("Hepsi değilse kalsın. Birikince verirsin."); return false; }
		E->Owed = 0;
	}
	else if (A == TEXT("olay")) { Dir->Report(&PS, *B, Npc); }
	else if (A == TEXT("uyari")) { ++PS.Edit().Warnings; }
	else if (A == TEXT("uyari_sil")) { PS.Edit().Warnings = FMath::Max(0, PS.Get().Warnings - 1); }
	else if (A == TEXT("kov")) { PS.Edit().FiredDay = C.Day; }
	else if (A == TEXT("geri_al")) { PS.Edit().FiredDay = 0; PS.Edit().Warnings = 1; PS.Edit().Rank = 0; PS.Edit().Raise = 0; }
	else if (A == TEXT("terfi")) { PS.Edit().Rank = FMath::Min(PS.Get().Rank + 1, FKDNpcData::Get().City.Ranks.Num() - 1); }
	else if (A == TEXT("zam")) { PS.Edit().Raise += FCString::Atoi(*B); PS.Edit().RaiseDay = C.Day; }
	else if (A == TEXT("iyi_vardiya")) { PS.Edit().bGoodShift = true; }
	else { return false; }
	GS->ForceNetUpdate();
	return true;
}
