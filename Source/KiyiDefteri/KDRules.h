#pragma once
#include "UObject/Object.h"
#include "KDRules.generated.h"

/** Butun denge sayilari. Config/DefaultGame.ini icinden, kod derlemeden degisir. */
UCLASS(Config = Game, DefaultConfig)
class UKDRules : public UObject
{
	GENERATED_BODY()
public:
	static const UKDRules& Get() { return *GetDefault<UKDRules>(); }

	UPROPERTY(Config) int32 StartMoney = 300;
	UPROPERTY(Config) int32 FoodPerDay = 10;
	UPROPERTY(Config) int32 ShiftCrates = 3;
	UPROPERTY(Config) int32 OvertimePay = 30;
	UPROPERTY(Config) int32 OvertimeCrates = 2;
	UPROPERTY(Config) int32 OvertimeTrust = 55;
	UPROPERTY(Config) float ShiftOpens = 420.f;
	UPROPERTY(Config) float LateAfter = 495.f;
	UPROPERTY(Config) float ShiftCloses = 960.f;
	UPROPERTY(Config) float BedOpens = 1320.f;

	/** Uyku: 01.00'e kadar Dinc, 03.00'ten once Yorgun, 03.00 ve sonrasi Bitkin (01, bolum 4). */
	UPROPERTY(Config) float EnergyRested = 100.f;
	UPROPERTY(Config) float EnergyTired = 45.f;
	UPROPERTY(Config) float EnergySpent = 19.f;
	UPROPERTY(Config) float EnergyNoSleep = 10.f;
	UPROPERTY(Config) float DayDrain = 24.f;

	UPROPERTY(Config) int32 PerfDone = 4;
	UPROPERTY(Config) int32 PerfError = 2;
	UPROPERTY(Config) int32 PerfLate = 5;

	/** Ortak sevkiyat: oyuncu basina yuk, yuk basina lira (yapanlara esit bolunur), son baslama saati, fis yazma suresi. */
	UPROPERTY(Config) int32 TeamLoadsPerPlayer = 2;
	UPROPERTY(Config) int32 TeamPay = 25;
	UPROPERTY(Config) float TeamCloses = 1080.f;
	UPROPERTY(Config) float TeamSealSeconds = 3.f;

	/** 1, 2, 3 ve 4 oyuncu icin Depo 7 depozitosu. */
	UPROPERTY(Config) TArray<int32> Deposit = { 600, 1000, 1350, 1700 };
	UPROPERTY(Config) int32 DepositStep = 100;

	/** Bir NPC'nin guveni bir gunde en fazla bu kadar artar. Olaylarin tek tek etkisi Content/Data/NPC/Kurallar.json icinde. */
	UPROPERTY(Config) int32 DailyTrustCap = 15;
	UPROPERTY(Config) int32 GoodShiftBonus = 10;
	UPROPERTY(Config) int32 LoanAmount = 100;
	UPROPERTY(Config) int32 LoanBack = 120;
	UPROPERTY(Config) int32 LoanDays = 3;
	UPROPERTY(Config) int32 GlovesPrice = 120;
	UPROPERTY(Config) int32 StrapPrice = 250;
	/** Isletme, urun, ekipman ve meslek sayilari Content/Data/Ekonomi.json icindedir. */

	/** 0-100 enerji. 0 normal, 1 hafif, 2 belirgin (Yorgun), 3 ciddi (Bitkin). */
	static int32 Band(float Energy) { return Energy >= 80.f ? 0 : Energy >= 50.f ? 1 : Energy >= 20.f ? 2 : 3; }
	static const TCHAR* BandName(float Energy)
	{
		static const TCHAR* Names[] = { TEXT("Dinç"), TEXT("Hafif yorgun"), TEXT("Yorgun"), TEXT("Bitkin") };
		return Names[Band(Energy)];
	}
	/** Sabah enerjisi. BedMinute < 0: hic yatmadi. */
	float MorningEnergy(float BedMinute) const
	{
		if (BedMinute < 0.f) { return EnergyNoSleep; }
		return BedMinute <= 1500.f ? EnergyRested : BedMinute < 1620.f ? EnergyTired : EnergySpent;
	}
	/** Gun boyu yavas dusus. Sabahki durumun altina yalnizca 01.00'den sonra uyanik kalinca iner. */
	float EnergyAt(float Morning, float Minute) const
	{
		const float Day = DayDrain * FMath::Clamp((Minute - 420.f) / 960.f, 0.f, 1.f);
		const float Late = FMath::Max(0.f, (Minute - 1500.f) / 60.f) * 10.f;
		return FMath::Max(0.f, Morning - Day - Late);
	}
	/** Basarili vardiyanin performans puani yorgunlukla duser. */
	int32 PerfFor(float Energy) const { const int32 B = Band(Energy); return B < 2 ? PerfDone : B == 2 ? PerfDone - 1 : PerfDone - 3; }
	static float LiftSeconds(float Energy) { static const float S[] = { 0.7f, 0.75f, 1.0f, 1.5f }; return S[Band(Energy)]; }
};
