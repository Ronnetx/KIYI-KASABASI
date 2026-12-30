#include "NPC/KDNpcDirector.h"
#include "NPC/KDNpc.h"
#include "NPC/KDTalk.h"
#include "KDCharacter.h"
#include "KDGameMode.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "KDProps.h"
#include "KDRules.h"
#include "Business/KDBusiness.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	AKDGameState* GameOf(const UWorld* W) { return W ? W->GetGameState<AKDGameState>() : nullptr; }
	FString GroupOf(FName Place) { FString A = Place.ToString(), B; Place.ToString().Split(TEXT("."), &A, &B); return A; }
}

AKDNpcDirector::AKDNpcDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
}

AKDNpcDirector* AKDNpcDirector::Get(const UWorld* W)
{
	for (TActorIterator<AKDNpcDirector> It(W); It; ++It) { return *It; }
	return nullptr;
}

void AKDNpcDirector::BeginPlay()
{
	Super::BeginPlay();
	for (const FKDNpcDef& D : FKDNpcData::Get().Npcs)
	{
		const FKDPlaceDef* Home = FKDNpcData::Get().Place(D.Home);
		if (!Home || Home->Spots.IsEmpty()) { continue; }
		const FTransform T(FRotator(0, Home->Spots[0].Yaw, 0), Home->Spots[0].World());
		AKDNpc* N = GetWorld()->SpawnActorDeferred<AKDNpc>(AKDNpc::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		N->Id = D.Id;
		N->FinishSpawning(T);
		Npcs.Add(N);
	}
	GameOf(GetWorld())->Biz->Restore();
	GameOf(GetWorld())->OnWeather.AddUObject(this, &AKDNpcDirector::HandleWeather);
	// Kayittan gelen acik siparislerin kolileri yeniden konur.
	for (const FKDOrder& O : GameOf(GetWorld())->Orders)
	{
		const FKDOrderDef* D = FKDNpcData::Get().Order(O.Id);
		if (D && O.State == EKDOrder::Acik) { SpawnOrderCrate(*D); }
	}
}

AKDNpc* AKDNpcDirector::Find(FName Id) const
{
	const TObjectPtr<AKDNpc>* N = Npcs.FindByPredicate([Id](const AKDNpc* X) { return X && X->Id == Id; });
	return N ? *N : nullptr;
}

void AKDNpcDirector::HandleWeather(FName Old, FName New)
{
	int32 Said = 0;
	for (AKDNpc* N : Npcs)
	{
		FString Text;
		for (const FKDWeatherSay& S : FKDWeatherData::Get().Say) { if (S.State == New && S.Npc == N->Id) { Text = S.Text; } }
		Said += N->NoticeWeather(Text, 0.5f + 1.7f * Said);
	}
	UE_LOG(LogTemp, Display, TEXT("NPC HAVA %s: %d kisi konustu"), *New.ToString(), Said);
}

void AKDNpcDirector::SnapAll() { Taken.Reset(); Talks.Reset(); for (AKDNpc* N : Npcs) { N->Snap(); } }

void AKDNpcDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AKDGameState* GS = GameOf(GetWorld());
	if (!GS) { return; }
	const FKDClock C = GS->GetClock();
	// Saat atladiysa (uyku, bolum gecme, kayit) herkes programindaki yerdedir. Normal akista kimse isinlanmaz.
	if (!bStarted || C.Day != LastDay || FMath::Abs(C.Minute - LastMinute) > 12.f * FMath::Max(1.f, GS->ClockSpeed)) { SnapAll(); }
	bStarted = true;
	LastDay = C.Day; LastMinute = C.Minute;
	TickWorld();
	TickSocial(DeltaSeconds);
	if ((Slow -= DeltaSeconds) <= 0.f) { Slow = 1.f; TickOrders(); }
}

// --- Yer ayirma

bool AKDNpcDirector::Reserve(AKDNpc& N, FName Place, FKDSpot& Out)
{
	Taken.Remove(N.Id);
	for (int32 Hop = 0; Hop < 4 && !Place.IsNone(); ++Hop)
	{
		const FKDPlaceDef* P = FKDNpcData::Get().Place(Place);
		if (!P) { return false; }
		for (int32 i = 0; i < P->Spots.Num(); ++i)
		{
			bool bUsed = false;
			for (const auto& T : Taken) { bUsed |= T.Value.Key == Place && T.Value.Value == i; }
			// Oyuncunun durdugu nokta da dolu sayilir.
			for (TActorIterator<AKDCharacter> It(GetWorld()); !bUsed && It; ++It) { bUsed = P->Spots.Num() > 1 && FVector::Dist(It->GetActorLocation(), P->Spots[i].World()) < 60.f; }
			if (bUsed) { continue; }
			Taken.Add(N.Id, { Place, i });
			Out = P->Spots[i];
			return true;
		}
		Place = P->Alt;
	}
	return false;
}

// --- Olaylar ve hafiza

void AKDNpcDirector::Learn(AKDPlayerState& PS, AKDNpc& N, const FKDEventDef& E, EKDHow How)
{
	const FKDNpcDef* D = N.GetDef();
	if (E.Illegal && D->Traits.Risk >= 6) { return; }
	FKDRel& R = PS.Edit().Rel(N.Id);
	const int32 Diff = R.Learn(E, How, GameOf(GetWorld())->GetClock().Day, UKDRules::Get().DailyTrustCap);
	static const TCHAR* HowName[] = { TEXT("yasadi"), TEXT("gordu"), TEXT("duydu") };
	UE_LOG(LogTemp, Display, TEXT("NPC HAFIZA %s: %s, %s (%s), guven %+d = %d"), *N.Id.ToString(), *PS.GetPlayerName(), *E.Id.ToString(), HowName[int32(How)], Diff, R.Trust);
}

void AKDNpcDirector::Report(AKDPlayerState* PS, FName Event, FName Direct)
{
	const FKDEventDef* E = FKDNpcData::Get().Event(Event);
	if (!PS || !E) { return; }
	const APawn* P = PS->GetPawn();
	int32 Reacting = 0;
	for (AKDNpc* N : Npcs)
	{
		if (N->Id == Direct) { Learn(*PS, *N, *E, EKDHow::Yasadi); continue; }
		if (!P) { continue; }
		const bool bSaw = E->Seen && N->CanSee(*P);
		const bool bHeard = E->Hear > 0.f && !N->IsInside() && FVector::Dist(N->GetActorLocation(), P->GetActorLocation()) < E->Hear * 100.f;
		if (bSaw) { Learn(*PS, *N, *E, EKDHow::Gordu); }
		if ((bSaw || bHeard) && ++Reacting <= 3) { N->React(P->GetActorLocation(), Event, bSaw ? FString() : FString(TEXT("O ses neydi?"))); }
	}
}

FString AKDNpcDirector::Judge(AKDPlayerState& PS)
{
	const FKDNpcData& Data = FKDNpcData::Get();
	const FName Boss = Data.City.Manager;
	for (const FKDDecision& D : Data.City.Decisions)
	{
		if (!KDTalk::Check(D.If, PS, Boss)) { continue; }
		FString Why;
		for (const FString& A : D.Do) { KDTalk::Do(A, nullptr, PS, Boss, Why); }
		const FString Text = KDTalk::Fill(D.Text, PS, Boss);
		UE_LOG(LogTemp, Display, TEXT("NPC KARAR %s: %s, %s"), *Boss.ToString(), *PS.GetPlayerName(), *D.Id.ToString());
		return Data.Npc(Boss)->Name + TEXT(": \"") + Text + TEXT("\"");
	}
	return FString();
}

void AKDNpcDirector::TickWorld()
{
	const FKDClock C = GameOf(GetWorld())->GetClock();
	for (const FKDWorldEvent& E : FKDNpcData::Get().City.WorldEvents)
	{
		const bool bOn = E.IsOn(C.Day, C.Minute);
		if (bOn == ActiveEvents.Contains(E.Id)) { continue; }
		if (!bOn) { ActiveEvents.Remove(E.Id); continue; }
		ActiveEvents.Add(E.Id);
		UE_LOG(LogTemp, Display, TEXT("SEHIR OLAYI %s"), *E.Id.ToString());
		// Olayin yerinde bulunanlar fark eder.
		const FKDPlaceDef* P = FKDNpcData::Get().Place(E.Place);
		for (AKDNpc* N : Npcs) { if (N->Id != E.Npc && P && P->Spots.Num() && FVector::Dist(N->GetActorLocation(), P->Spots[0].World()) < 2500.f) { N->React(P->Spots[0].World(), E.Id); } }
	}
}

// --- NPC'ler arasi sohbet

void AKDNpcDirector::Gossip(AKDNpc& A, AKDNpc& B)
{
	const FKDNpcDef* DA = A.GetDef();
	if (DA->Traits.Social < 4) { return; }
	const int32 Today = GameOf(GetWorld())->GetClock().Day;
	for (APlayerState* P : GameOf(GetWorld())->PlayerArray)
	{
		AKDPlayerState* PS = Cast<AKDPlayerState>(P);
		const FKDRel* RA = PS ? PS->Get().FindRel(A.Id) : nullptr;
		if (!RA) { continue; }
		for (const FKDMemory M : RA->Memory)
		{
			const FKDEventDef* E = FKDNpcData::Get().Event(M.Event);
			// Duydugunu yeniden aktarmaz. Sevdigi oyuncunun ayibini saklar, durust olan saklamaz.
			if (!E || M.Weight < 3 || M.How == EKDHow::Duydu || M.Day < Today - 1) { continue; }
			if (E->Trust < 0 && DA->Traits.Honesty < 7 && RA->Trust >= 55) { continue; }
			const FKDRel* RB = PS->Get().FindRel(B.Id);
			const FKDMemory* Has = RB ? RB->Recall(M.Event) : nullptr;
			if (Has && Has->Day >= M.Day) { continue; }
			Learn(*PS, B, *E, EKDHow::Duydu);
			break;
		}
	}
}

void AKDNpcDirector::TickSocial(float Dt)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const TArray<FKDChat>& Chats = FKDNpcData::Get().City.Chats;
	for (int32 i = Talks.Num() - 1; i >= 0; --i)
	{
		FTalk& T = Talks[i];
		AKDNpc* A = T.A.Get();
		AKDNpc* B = T.B.Get();
		// Oyuncu araya girdiyse veya biri kalktiysa sohbet biter.
		if (!A || !B || !A->IsChatting() || !B->IsChatting()) { Talks.RemoveAt(i); continue; }
		if ((T.Next -= Dt) > 0.f) { continue; }
		const TArray<FString>& L = Chats[T.Chat].Lines;
		if (T.Line >= L.Num()) { Gossip(*A, *B); Gossip(*B, *A); A->Chat(nullptr, 0.01f); B->Chat(nullptr, 0.01f); Talks.RemoveAt(i); continue; }
		(T.Line % 2 ? B : A)->Bark(L[T.Line++]);
		T.Next = 3.5f;
	}
	// Yalnizca ayni yerde, isi olmayan ve yakin cift. Bes NPC'de en fazla on karsilastirma.
	for (int32 i = 0; i < Npcs.Num(); ++i)
	{
		for (int32 j = i + 1; j < Npcs.Num(); ++j)
		{
			AKDNpc* A = Npcs[i];
			AKDNpc* B = Npcs[j];
			if (!A->IsFreeToChat() || !B->IsFreeToChat()) { continue; }
			if (A->GetState() == EKDNpcState::Calisiyor && B->GetState() == EKDNpcState::Calisiyor) { continue; }
			if (FVector::Dist(A->GetActorLocation(), B->GetActorLocation()) > 750.f || GroupOf(A->GetGoalPlace()) != GroupOf(B->GetGoalPlace())) { continue; }
			if (ChatAfter.FindRef(A->Id) > Now || ChatAfter.FindRef(B->Id) > Now) { continue; }
			for (int32 K = 0; K < Chats.Num(); ++K)
			{
				const int32 Pick = (K + ChatTurn) % Chats.Num();
				const FKDChat& C = Chats[Pick];
				const bool bAB = C.A == A->Id && (C.B.IsNone() || C.B == B->Id), bBA = C.A == B->Id && (C.B.IsNone() || C.B == A->Id);
				if ((!bAB && !bBA) || (!C.Place.IsEmpty() && GroupOf(A->GetGoalPlace()) != C.Place)) { continue; }
				ChatTurn = Pick + 1;
				AKDNpc* First = bAB ? A : B;
				AKDNpc* Second = bAB ? B : A;
				const float Long = 3.5f * C.Lines.Num() + 3.f;
				First->Chat(Second, Long); Second->Chat(First, Long);
				Talks.Add({ First, Second, Pick, 0, 0.3f });
				ChatAfter.Add(A->Id, Now + Long + 45.0); ChatAfter.Add(B->Id, Now + Long + 45.0);
				UE_LOG(LogTemp, Display, TEXT("NPC SOHBET %s - %s"), *First->Id.ToString(), *Second->Id.ToString());
				break;
			}
		}
	}
}

// --- Siparisler

const FKDOrderDef* AKDNpcDirector::OrderFor(const AKDCrate& C, const AKDNpc& To)
{
	const AKDGameState* GS = GameOf(To.GetWorld());
	if (!GS) { return nullptr; }
	for (const FKDOrder& O : GS->Orders)
	{
		const FKDOrderDef* D = O.State == EKDOrder::Acik ? FKDNpcData::Get().Order(O.Id) : nullptr;
		if (D && D->To == To.Id && C.Order == O.Id) { return D; }
	}
	return nullptr;
}

void AKDNpcDirector::SpawnOrderCrate(const FKDOrderDef& O)
{
	const FKDPlaceDef* P = FKDNpcData::Get().Place(O.From);
	if (!P) { return; }
	const FTransform T(FRotator(0, P->Spots[0].Yaw, 0), P->Spots[0].World() - FVector(0, 0, 73));
	AKDCrate* C = GetWorld()->SpawnActorDeferred<AKDCrate>(AKDCrate::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	C->Letter = 5;
	C->Order = O.Id;
	C->FinishSpawning(T);
}

void AKDNpcDirector::DropOrderCrate(FName Id)
{
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It)
	{
		if (It->Order != Id) { continue; }
		if (AKDCharacter* C = Cast<AKDCharacter>(It->GetCarrier())) { C->DropHeld(); }
		It->Destroy();
	}
}

bool AKDNpcDirector::TakeOrder(AKDPlayerState& PS, FName Id, FString& Why)
{
	AKDGameState* GS = GameOf(GetWorld());
	const FKDOrderDef* D = FKDNpcData::Get().Order(Id);
	if (!D) { return false; }
	const int32 S = GS->OrderState(Id, PS.GetPlayerName());
	if (S == 1 || S == 2) { Why = S == 1 ? TEXT("Zaten sende.") : TEXT("Arkadaşın aldı onu."); return false; }
	const FKDClock C = GS->GetClock();
	if (D->DueDays == 0 && C.Minute >= D->DueMinute - 10.f) { Why = TEXT("Bugün için geç oldu. Yarın erken gel."); return false; }
	GS->Orders.RemoveAll([Id](const FKDOrder& O) { return O.Id == Id; });
	FKDOrder& O = GS->Orders.AddDefaulted_GetRef();
	O.Id = Id; O.Owner = PS.GetPlayerName(); O.DueDay = C.Day + D->DueDays; O.State = EKDOrder::Acik;
	if (D->Illegal)
	{
		// Yasa disi isin parasi pazarliga baglidir: her seferinde degisir.
		const FKDJobDef& J = FKDBizData::Get().Job(TEXT("kacak"));
		O.Pay = FMath::RoundToInt(D->Pay * FMath::FRandRange(J.PayMin, J.PayMax));
	}
	SpawnOrderCrate(*D);
	GS->ForceNetUpdate();
	UE_LOG(LogTemp, Display, TEXT("SIPARIS %s alindi: %s"), *Id.ToString(), *O.Owner);
	return true;
}

void AKDNpcDirector::Deliver(AKDCharacter& Who, AKDNpc& To)
{
	AKDCrate* Box = Who.GetHeld();
	AKDPlayerState* PS = Who.GetPlayerState<AKDPlayerState>();
	const FKDOrderDef* D = Box ? OrderFor(*Box, To) : nullptr;
	AKDGameState* GS = GameOf(GetWorld());
	FString Line;
	if (Box && PS && GS->Biz->Deliver(Who, *Box, To.Id, Line)) { To.Bark(Line); return; }
	if (!D || !PS) { return; }
	FKDOrder& O = *GS->Orders.FindByPredicate([&](const FKDOrder& X) { return X.Id == D->Id; });
	const bool bLate = O.bLate;
	O.State = EKDOrder::Teslim;
	O.DoneDay = GS->GetClock().Day;
	Who.DropHeld();
	Box->Destroy();
	// Parayi getiren alir. Sozu tutmus olmanin guveni sozu verenindir.
	const int32 Pay = (O.Pay > 0 ? O.Pay : D->Pay) * (bLate ? 3 : 4) / 4;
	PS->ChangeMoney(Pay, *D->Name, EKDMoney::Gorev);
	AKDPlayerState* Giver = nullptr;
	for (APlayerState* P : GS->PlayerArray) { if (P->GetPlayerName() == O.Owner) { Giver = Cast<AKDPlayerState>(P); } }
	if (Giver)
	{
		FKDRel& R = Giver->Edit().Rel(D->Giver);
		++R.Jobs;
		if (!bLate) { ++R.Kept; }
		Report(Giver, bLate ? TEXT("siparis_gecikti") : TEXT("soz_tutuldu"), D->Giver);
	}
	To.Bark(bLate ? TEXT("Geldi ama saat geçti. Bir kısmını kestim.") : TEXT("Tam vaktinde. Eline sağlık."));
	Who.ClientTell(FString::Printf(TEXT("%s teslim edildi. %d lira aldın."), *D->Name, Pay));
	GS->ForceNetUpdate();
	UE_LOG(LogTemp, Display, TEXT("SIPARIS %s teslim, gec %d"), *D->Id.ToString(), bLate);
}

void AKDNpcDirector::TickOrders()
{
	AKDGameState* GS = GameOf(GetWorld());
	const FKDClock C = GS->GetClock();
	for (FKDOrder& O : GS->Orders)
	{
		const FKDOrderDef* D = O.State == EKDOrder::Acik ? FKDNpcData::Get().Order(O.Id) : nullptr;
		if (!D) { continue; }
		const float Over = (C.Day - O.DueDay) * 1320.f + C.Minute - D->DueMinute;
		// Sabirli musteri gecikene daha uzun sure tanir.
		const float Grace = 8.f * FKDNpcData::Get().Npc(D->Giver)->Traits.Patience;
		if (Over > 0.f && !O.bLate) { O.bLate = true; if (AKDNpc* N = Find(D->Giver)) { N->Bark(TEXT("Saat geçti, paket hâlâ yok.")); } }
		if (Over <= Grace) { continue; }
		O.State = EKDOrder::Bozuldu;
		O.DoneDay = C.Day;
		DropOrderCrate(O.Id);
		AKDPlayerState* Giver = nullptr;
		for (APlayerState* P : GS->PlayerArray) { if (P->GetPlayerName() == O.Owner) { Giver = Cast<AKDPlayerState>(P); } }
		if (Giver)
		{
			++Giver->Edit().Rel(D->Giver).Broken;
			Report(Giver, TEXT("soz_bozuldu"), D->Giver);
			Giver->Tell(FString::Printf(TEXT("%s yetişmedi. %s bunu unutmaz."), *D->Name, *FKDNpcData::Get().Npc(D->Giver)->Name));
		}
		else if (FKDRecord* R = GetWorld()->GetAuthGameMode<AKDGameMode>()->FindKnown(O.Owner))
		{
			// Sozu veren oyunda yok: kaydi guncellenir, dondugunde NPC hatirlar.
			if (const FKDEventDef* E = FKDNpcData::Get().Event(TEXT("soz_bozuldu"))) { FKDRel& Rel = R->Rel(D->Giver); ++Rel.Broken; Rel.Learn(*E, EKDHow::Yasadi, C.Day, UKDRules::Get().DailyTrustCap); }
		}
		UE_LOG(LogTemp, Display, TEXT("SIPARIS %s bozuldu"), *O.Id.ToString());
	}

	GS->Biz->TickOrders();

	for (APlayerState* P : GS->PlayerArray)
	{
		AKDPlayerState* PS = Cast<AKDPlayerState>(P);
		if (!PS) { continue; }
		// Vadesi gecen borc gunde bir hatirlanir.
		if (PS->Get().Debt > 0 && C.Day > PS->Get().DebtDay)
		{
			const FKDRel* R = PS->Get().FindRel(TEXT("Eren"));
			const FKDMemory* M = R ? R->Recall(TEXT("borc_gecikti")) : nullptr;
			if (!M || M->Day != C.Day) { Report(PS, TEXT("borc_gecikti"), TEXT("Eren")); }
		}
		// Kacak yukle gorulmek.
		const AKDCharacter* Who = Cast<AKDCharacter>(PS->GetPawn());
		const AKDCrate* Box = Who ? Who->GetHeld() : nullptr;
		const FKDOrderDef* D = Box ? FKDNpcData::Get().Order(Box->Order) : nullptr;
		if (!D || !D->Illegal) { continue; }
		const FKDEventDef* E = FKDNpcData::Get().Event(TEXT("kacak_goruldu"));
		for (AKDNpc* N : Npcs)
		{
			if (!E || N->GetDef()->Traits.Risk >= 6 || !N->CanSee(*Who)) { continue; }
			const FKDRel* R = PS->Get().FindRel(N->Id);
			const FKDMemory* M = R ? R->Recall(E->Id) : nullptr;
			if (M && M->Day == C.Day) { continue; }
			Learn(*PS, *N, *E, EKDHow::Yasadi);
			// Goren herkes supheyi artirir, isletmenin adi da zarar gorur. Sinir asilinca yasal isler kapanir.
			const FKDBizData& Biz = FKDBizData::Get();
			const FKDJobDef& J = Biz.Job(TEXT("kacak"));
			const bool bWasOpen = PS->Get().Suspicion < Biz.SuspicionLimit;
			PS->Edit().Suspicion = FMath::Min(100, PS->Get().Suspicion + J.Suspicion);
			if (GS->bLeased) { GS->Biz->AddRep(-J.RepLoss); }
			if (bWasOpen && PS->Get().Suspicion >= Biz.SuspicionLimit) { PS->Tell(TEXT("Hakkında konuşuluyor. Ortalık durulana kadar kimse sana yasal iş vermez.")); }
			N->React(Who->GetActorLocation(), E->Id);
		}
	}
}

// --- Gun sonu

void AKDNpcDirector::CloseDay(int32 Day)
{
	AKDGameState* GS = GameOf(GetWorld());
	const FString Text = GS->Biz->CloseDay(Day);
	if (!Text.IsEmpty()) { for (APlayerState* P : GS->PlayerArray) { if (const AKDPlayerState* PS = Cast<AKDPlayerState>(P)) { PS->Tell(Text); } } }
	// Ise baslamis olan hafta ici gelmediyse yonetici bunu bilir.
	if ((Day - 1) % 7 < 5)
	{
		for (APlayerState* P : GS->PlayerArray)
		{
			AKDPlayerState* PS = Cast<AKDPlayerState>(P);
			if (PS && PS->Get().ShiftCount > 0 && PS->Get().ShiftDay < Day && PS->Get().FiredDay == 0) { Report(PS, TEXT("ise_gelmedi"), FKDNpcData::Get().City.Manager); }
		}
	}
}
