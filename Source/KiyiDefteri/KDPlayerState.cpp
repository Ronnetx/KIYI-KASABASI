#include "KDPlayerState.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDRules.h"
#include "Business/KDBizData.h"
#include "Business/KDEconomy.h"
#include "NPC/KDNpcData.h"
#include "NPC/KDNpcDirector.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Net/UnrealNetwork.h"

AKDPlayerState::AKDPlayerState()
{
	SetNetUpdateFrequency(10.f);
	Data.Money = UKDRules::Get().StartMoney;
}

void AKDPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDPlayerState, bSleeping);
	DOREPLIFETIME(AKDPlayerState, bReady);
	DOREPLIFETIME(AKDPlayerState, Shared);
	DOREPLIFETIME_CONDITION(AKDPlayerState, Data, COND_OwnerOnly);
}

void AKDPlayerState::PreReplication(IRepChangedPropertyTracker& Tracker)
{
	Super::PreReplication(Tracker);
	Shared.Look = Data.Look; Shared.bOnShift = Data.bOnShift; Shared.DepositShare = Data.DepositShare;
	Shared.Gear = uint8(FMath::Clamp(Data.Gear, 0, 255)); Shared.Morning = uint8(FMath::Clamp(FMath::RoundToInt(Data.Morning), 0, 255));
}

void AKDPlayerState::OnRep_Shared()
{
	Data.Look = Shared.Look; Data.bOnShift = Shared.bOnShift; Data.DepositShare = Shared.DepositShare; Data.Gear = Shared.Gear; Data.Morning = Shared.Morning;
}

void AKDPlayerState::Tell(const FString& Text) const
{
	if (AKDCharacter* C = Cast<AKDCharacter>(GetPawn())) { C->ClientTell(Text); }
}

float AKDPlayerState::GetEnergy() const
{
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	return UKDRules::Get().EnergyAt(Data.Morning, GS ? GS->GetClock().Minute : FKDClock::DayStart);
}

bool AKDPlayerState::ChangeMoney(int32 Amount, const TCHAR* Why, EKDMoney Kind, const FString& Key)
{
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	return GS && GS->Eco->Personal(*this, Kind, Amount, Why, Key);
}

FKDRel& FKDRecord::Rel(FName Npc)
{
	if (FKDRel* R = Rels.FindByPredicate([Npc](const FKDRel& X) { return X.Npc == Npc; })) { return *R; }
	FKDRel& R = Rels.AddDefaulted_GetRef();
	R.Npc = Npc;
	if (const FKDNpcDef* D = FKDNpcData::Get().Npc(Npc)) { R.Trust = D->StartTrust; }
	return R;
}

int32 FKDRecord::AverageQuality() const
{
	const int32 N = FMath::Min(3, Shifts.Num());
	int32 Sum = 0;
	for (int32 i = 1; i <= N; ++i) { Sum += Shifts[Shifts.Num() - i].Quality; }
	return N ? Sum / N : 0;
}

int32 FKDRecord::ShiftPay() const { return FKDNpcData::Get().Rank(Rank).Pay + Raise + (bGoodShift ? UKDRules::Get().GoodShiftBonus : 0); }
float FKDRecord::LiftSeconds(float Energy) const { return UKDRules::LiftSeconds(Energy) * (Gear >= 1 ? 0.8f : 1.f); }

int32 AKDPlayerState::TrustOf(FName Npc) const
{
	if (const FKDRel* R = Data.FindRel(Npc)) { return R->Trust; }
	const FKDNpcDef* D = FKDNpcData::Get().Npc(Npc);
	return D ? D->StartTrust : 0;
}

void AKDPlayerState::SetLook(FKDLook L)
{
	L.Slot = Data.Look.Slot;
	L.Clamp();
	Data.Look = L;
	ForceNetUpdate();
}

void AKDPlayerState::StartShift(int32 Day, float Minute, bool bOver)
{
	const UKDRules& R = UKDRules::Get();
	Data.bOnShift = true;
	++Data.ShiftSerial;
	Data.bOvertime = bOver;
	Data.ShiftDay = Day;
	Data.ShiftDone = Data.ShiftErrors = 0;
	Data.ShiftTarget = bOver ? R.OvertimeCrates : R.ShiftCrates;
	Data.bLate = !bOver && Minute > R.LateAfter;
	if (Data.bLate) { ChangePerf(-R.PerfLate); }
	if (AKDNpcDirector* Dir = bOver ? nullptr : AKDNpcDirector::Get(GetWorld())) { Dir->Report(this, Data.bLate ? TEXT("gec_geldi") : TEXT("zamaninda_geldi"), FKDNpcData::Get().City.Manager); }
	ForceNetUpdate();
}

void AKDPlayerState::AddShiftError()
{
	if (!Data.bOnShift) { return; }
	++Data.ShiftErrors;
	ChangePerf(-UKDRules::Get().PerfError);
}

void AKDPlayerState::AddShiftCrate()
{
	if (!Data.bOnShift) { return; }
	if (++Data.ShiftDone >= Data.ShiftTarget) { EndShift(false); }
	ForceNetUpdate();
}

void AKDPlayerState::EndShift(bool bAbandoned)
{
	if (!Data.bOnShift) { return; }
	const UKDRules& R = UKDRules::Get();
	const bool bOver = Data.bOvertime;
	const int32 Full = bOver ? R.OvertimePay : Data.ShiftPay();
	const bool bDone = Data.ShiftDone >= Data.ShiftTarget;
	const FKDJobDef& Job = FKDBizData::Get().Job(TEXT("depo"));
	const FString Key = FString::Printf(TEXT("vardiya:%s:%d"), *GetPlayerName(), Data.ShiftSerial);
	const int32 Pay = Job.Wage(Full, Data.ShiftDone, Data.ShiftTarget);
	int32 Bonus = 0;
	Data.bOnShift = false;
	if (Pay > 0) { ChangeMoney(Pay, bOver ? TEXT("mesai") : TEXT("vardiya"), EKDMoney::Maas, Key); }
	FString Verdict;
	AKDNpcDirector* Dir = AKDNpcDirector::Get(GetWorld());
	const FName Boss = FKDNpcData::Get().City.Manager;
	if (!bOver)
	{
		FKDShiftLog L;
		L.Day = Data.ShiftDay; L.Done = Data.ShiftDone; L.Target = Data.ShiftTarget; L.Errors = Data.ShiftErrors; L.bLate = Data.bLate;
		L.Quality = FMath::Clamp(100 * L.Done / FMath::Max(1, L.Target) - 10 * L.Errors - (L.bLate ? 15 : 0), 0, 100);
		// Prim: temiz is ve dinlenmis beden. Uykusuz gelen temel ucretini alir, primi alamaz.
		Bonus = Job.BonusFor(L.Done, L.Target, L.Quality, UKDRules::Band(GetEnergy()));
		if (Bonus > 0) { ChangeMoney(Bonus, TEXT("performans primi"), EKDMoney::Prim, Key + TEXT(":prim")); }
		if (Data.Shifts.Num() >= 5) { Data.Shifts.RemoveAt(0); }
		Data.Shifts.Add(L);
		Data.bGoodShift = false;
		if (bDone) { ++Data.ShiftCount; ++Data.Rel(Boss).Jobs; ChangePerf(R.PerfFor(GetEnergy())); }
		if (Dir && !bAbandoned)
		{
			if (!bDone) { Dir->Report(this, TEXT("gorev_eksik"), Boss); }
			else if (L.Quality >= 70) { Dir->Report(this, TEXT("gorev_tamam"), Boss); }
		}
	}
	if (Dir && bAbandoned) { Dir->Report(this, TEXT("yarim_birakti"), Boss); }
	if (Dir && !bOver) { Verdict = Dir->Judge(*this); }
	const FString What = bDone ? FString::Printf(TEXT("%s bitti. %d lira aldın."), bOver ? TEXT("Mesai") : TEXT("Vardiya"), Pay) : FString::Printf(TEXT("%s yarım kaldı: %d/%d koli, %d lira."), bOver ? TEXT("Mesai") : TEXT("Vardiya"), Data.ShiftDone, Data.ShiftTarget, Pay);
	const FString Extra = Bonus > 0 ? FString::Printf(TEXT(" Performans primi %d lira."), Bonus) : FString();
	Tell(What + Extra + (Verdict.IsEmpty() ? FString() : TEXT("\n") + Verdict));
	ForceNetUpdate();
}

void AKDPlayerState::WakeUp()
{
	EndShift(true);
	const UKDRules& R = UKDRules::Get();
	Data.Morning = R.MorningEnergy(bSleeping ? BedMinute : -1.f);
	bSleeping = false;
	BedMinute = -1.f;
	ChangeMoney(-FMath::Min(R.FoodPerDay, Data.Money), TEXT("yemek"), EKDMoney::Yasam);
	Data.Suspicion = FMath::Max(0, Data.Suspicion - FKDBizData::Get().SuspicionDaily);
	Tell(FString::Printf(TEXT("Yeni gün. Uyanışın: %s. Yemek %d lira."), UKDRules::BandName(Data.Morning), R.FoodPerDay));
	ForceNetUpdate();
}

FKDRecord AKDPlayerState::MakeRecord() const
{
	FKDRecord R = Data;
	R.Name = GetPlayerName();
	if (const APawn* P = GetPawn()) { R.Location = P->GetActorLocation(); R.Yaw = P->GetControlRotation().Yaw; }
	// Yatakta ayrilan, yatagin ustunde degil odasinda uyanir.
	if (bSleeping) { R.Location = FVector::ZeroVector; }
	if (const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>()) { const FKDClock C = GS->GetClock(); R.LeftDay = C.Day; R.LeftMinute = bSleeping ? BedMinute : C.Minute; }
	return R;
}

void AKDPlayerState::LoadRecord(const FKDRecord& R)
{
	Data = R;
	Data.Look.Clamp();
	ForceNetUpdate();
}

void AKDPlayerState::KeepPlace(const APawn& P) { Data.Location = P.GetActorLocation(); Data.Yaw = P.GetControlRotation().Yaw; }

void AKDPlayerState::CatchUp(int32 Day)
{
	if (Data.LeftDay <= 0 || Data.LeftDay >= Day) { return; }
	const UKDRules& R = UKDRules::Get();
	if (Data.bOnShift)
	{
		// Baglanti koptu diye guven kaybedilmez: yaptigi kadari odenir.
		const int32 Pay = FKDBizData::Get().Job(TEXT("depo")).Wage(Data.bOvertime ? R.OvertimePay : Data.ShiftPay(), Data.ShiftDone, Data.ShiftTarget);
		Data.bOnShift = false;
		if (Pay > 0) { ChangeMoney(Pay, TEXT("yarım vardiya"), EKDMoney::Maas, FString::Printf(TEXT("vardiya:%s:%d"), *GetPlayerName(), Data.ShiftSerial)); }
	}
	// Gunduz ayrilan zamaninda yatmis sayilir, gece ayrilan ayrildigi saatte.
	Data.Morning = R.MorningEnergy(FMath::Max(Data.LeftMinute, R.BedOpens));
	Data.Suspicion = FMath::Max(0, Data.Suspicion - FKDBizData::Get().SuspicionDaily * (Day - Data.LeftDay));
	Data.Location = FVector::ZeroVector;
	UE_LOG(LogTemp, Display, TEXT("DONUS %s: %d. gunden %d. gune, enerji %.0f"), *GetPlayerName(), Data.LeftDay, Day, Data.Morning);
	ForceNetUpdate();
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKDEnergyTest, "KiyiDefteri.Enerji", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FKDEnergyTest::RunTest(const FString&)
{
	const UKDRules& R = UKDRules::Get();
	auto Band = [&R](float Bed, float At) { return UKDRules::Band(R.EnergyAt(R.MorningEnergy(Bed), At)); };
	TestEqual(TEXT("23.00'te yatan Dinc"), Band(1380.f, 420.f), 0);
	TestEqual(TEXT("01.00 sinirinda Dinc"), Band(1500.f, 420.f), 0);
	TestEqual(TEXT("02.59 Yorgun"), Band(1619.f, 420.f), 2);
	TestEqual(TEXT("03.00 Bitkin"), Band(1620.f, 420.f), 3);
	TestEqual(TEXT("02.00'de yatan Yorgun"), Band(1560.f, 420.f), 2);
	TestEqual(TEXT("Yorgun, aksama kadar Yorgun kalir"), Band(1560.f, 1380.f), 2);
	TestEqual(TEXT("04.00'te yatan Bitkin"), Band(1680.f, 420.f), 3);
	TestEqual(TEXT("Hic yatmayan Bitkin"), Band(-1.f, 420.f), 3);
	TestEqual(TEXT("Dinc, gece hafif yorgun"), Band(1380.f, 1380.f), 1);
	TestTrue(TEXT("Yorgun daha az performans alir"), R.PerfFor(45.f) < R.PerfFor(100.f) && R.PerfFor(10.f) < R.PerfFor(45.f));
	TestTrue(TEXT("Bitkin daha yavas kaldirir"), UKDRules::LiftSeconds(10.f) > UKDRules::LiftSeconds(100.f));
	return true;
}
#endif
