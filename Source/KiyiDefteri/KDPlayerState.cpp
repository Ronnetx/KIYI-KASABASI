#include "KDPlayerState.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDRules.h"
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
	DOREPLIFETIME(AKDPlayerState, Data);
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

bool AKDPlayerState::ChangeMoney(int32 Amount, const TCHAR* Why)
{
	if (!HasAuthority() || Data.Money + Amount < 0) { return false; }
	Data.Money += Amount;
	UE_LOG(LogTemp, Display, TEXT("PARA %s: %+d (%s), bakiye %d"), *GetPlayerName(), Amount, Why, Data.Money);
	ForceNetUpdate();
	return true;
}

void AKDPlayerState::ChangeTrust(int32 Amount)
{
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const int32 Day = GS ? GS->GetClock().Day : 1;
	// Guven gunde en fazla bir artar (01, bolum 6).
	if (Amount > 0) { if (TrustDay == Day) { return; } TrustDay = Day; Amount = 1; }
	Data.Trust = FMath::Clamp(Data.Trust + Amount, 0, 5);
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
	Data.bOvertime = bOver;
	Data.ShiftDay = Day;
	Data.ShiftDone = Data.ShiftErrors = 0;
	Data.ShiftTarget = bOver ? R.OvertimeCrates : R.ShiftCrates;
	Data.bLate = !bOver && Minute > R.LateAfter;
	if (Data.bLate) { ChangePerf(-R.PerfLate); }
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
	const int32 Full = Data.bOvertime ? R.OvertimePay : R.ShiftPay;
	const bool bDone = Data.ShiftDone >= Data.ShiftTarget;
	const int32 Pay = bDone ? Full : Full * Data.ShiftDone / FMath::Max(1, Data.ShiftTarget);
	Data.bOnShift = false;
	if (Pay > 0) { ChangeMoney(Pay, Data.bOvertime ? TEXT("mesai") : TEXT("vardiya")); }
	if (bDone && !Data.bOvertime)
	{
		ChangePerf(R.PerfFor(GetEnergy()));
		if (Data.ShiftErrors == 0 && !Data.bLate) { ChangeTrust(1); }
	}
	if (bAbandoned) { ChangeTrust(-1); }
	Tell(bDone ? FString::Printf(TEXT("%s bitti. %d lira aldın. Performans %d, Rıza'nın güveni %d/5."), Data.bOvertime ? TEXT("Mesai") : TEXT("Vardiya"), Pay, Data.Perf, Data.Trust)
		: FString::Printf(TEXT("Vardiya yarım kaldı: %d/%d koli, %d lira. Rıza'nın güveni %d/5."), Data.ShiftDone, Data.ShiftTarget, Pay, Data.Trust));
	ForceNetUpdate();
}

void AKDPlayerState::WakeUp()
{
	EndShift(true);
	const UKDRules& R = UKDRules::Get();
	Data.Morning = R.MorningEnergy(bSleeping ? BedMinute : -1.f);
	bSleeping = false;
	BedMinute = -1.f;
	ChangeMoney(-FMath::Min(R.FoodPerDay, Data.Money), TEXT("yemek"));
	Tell(FString::Printf(TEXT("Yeni gün. Uyanışın: %s. Yemek %d lira."), UKDRules::BandName(Data.Morning), R.FoodPerDay));
	ForceNetUpdate();
}

FKDRecord AKDPlayerState::MakeRecord() const
{
	FKDRecord R = Data;
	R.Name = GetPlayerName();
	if (const APawn* P = GetPawn()) { R.Location = P->GetActorLocation(); R.Yaw = P->GetControlRotation().Yaw; }
	return R;
}

void AKDPlayerState::LoadRecord(const FKDRecord& R)
{
	Data = R;
	Data.Look.Clamp();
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
