#pragma once
#include "GameFramework/PlayerState.h"
#include "KDLook.h"
#include "Business/KDMoney.h"
#include "NPC/KDRelation.h"
#include "KDPlayerState.generated.h"

/** Bitmis bir vardiyanin sonucu. Yonetici yalnizca bunu gorur, uykuyu degil. */
USTRUCT()
struct FKDShiftLog
{
	GENERATED_BODY()
	UPROPERTY() int32 Day = 0;
	UPROPERTY() int32 Done = 0;
	UPROPERTY() int32 Target = 0;
	UPROPERTY() int32 Errors = 0;
	UPROPERTY() bool bLate = false;
	/** 0-100: tamamlama orani, hata basina -10, gec gelis -15. */
	UPROPERTY() int32 Quality = 0;
};

/** Depo disindaki bir meslekteki gecmis: temiz gorev sayisi terfi getirir. */
USTRUCT()
struct FKDTrade
{
	GENERATED_BODY()
	UPROPERTY() FName Job;
	UPROPERTY() int32 Shifts = 0;
	UPROPERTY() int32 Clean = 0;
	UPROPERTY() int32 Rank = 0;
};

/** Kisisel durumun kaydedilen kismi. Hem kayit dosyasinda hem kopan oyuncuyu geri almada kullanilir. */
USTRUCT()
struct FKDRecord
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	/** Kalici oyuncu kimligi. Kayitta durur, agdan hic gitmez: bilen o oyuncunun yerine girebilir. */
	UPROPERTY(NotReplicated) FString Id;
	/** Oyundan ayrildigi gun ve dakika. Aradan gun gectiyse donuste sabah hesabi yapilir. */
	UPROPERTY(NotReplicated) int32 LeftDay = 0;
	UPROPERTY(NotReplicated) float LeftMinute = 0.f;
	UPROPERTY() FKDLook Look;
	UPROPERTY() int32 Money = 0;
	UPROPERTY() float Morning = 100.f;
	UPROPERTY() int32 Perf = 50;
	/** Yalnizca 1. surum kayitlari icin: eski 0-5 guven. */
	UPROPERTY() int32 Trust = 2;
	UPROPERTY() int32 ShiftDay = 0;
	UPROPERTY() int32 ShiftDone = 0;
	UPROPERTY() int32 ShiftTarget = 0;
	UPROPERTY() int32 ShiftErrors = 0;
	UPROPERTY() bool bOnShift = false;
	UPROPERTY() bool bLate = false;
	UPROPERTY() bool bOvertime = false;
	/** Suren veya son vardiyanin meslegi. Bos: depo. */
	UPROPERTY() FName Job;
	UPROPERTY() TArray<FKDTrade> Trades;
	UPROPERTY() int32 Tips = 0;
	UPROPERTY() int32 DepositShare = 0;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;

	UPROPERTY() TArray<FKDRel> Rels;
	/** Son 5 vardiya. */
	UPROPERTY() TArray<FKDShiftLog> Shifts;
	UPROPERTY() int32 ShiftCount = 0;
	UPROPERTY() int32 Rank = 0;
	UPROPERTY() int32 Raise = 0;
	UPROPERTY() int32 RaiseDay = 0;
	UPROPERTY() int32 Warnings = 0;
	UPROPERTY() int32 FiredDay = 0;
	UPROPERTY() bool bGoodShift = false;
	/** 1 eldiven, 2 tasima kayisi. */
	UPROPERTY() int32 Gear = 0;
	UPROPERTY() int32 Debt = 0;
	UPROPERTY() int32 DebtDay = 0;
	/** 0-100. Yasa disi yukle gorulunce artar, her gun azalir. Yuksekken yasal musteriler is vermez. */
	UPROPERTY() int32 Suspicion = 0;
	/** Her baslayan vardiyanin numarasi: ayni vardiya iki kez odenmez. */
	UPROPERTY() int32 ShiftSerial = 0;
	/** Son 20 kisisel para hareketi. */
	UPROPERTY() TArray<FKDTx> Log;

	const FKDRel* FindRel(FName Npc) const { return Rels.FindByPredicate([Npc](const FKDRel& R) { return R.Npc == Npc; }); }
	/** Yoksa NPC'nin baslangic guveniyle olusturur. */
	FKDRel& Rel(FName Npc);
	int32 AverageQuality() const;
	/** Depo ucreti. */
	int32 ShiftPay() const;
	int32 PayFor(FName InJob) const;
	FName JobId() const { return Job.IsNone() ? FName(TEXT("depo")) : Job; }
	const FKDTrade* FindTrade(FName InJob) const { return Trades.FindByPredicate([InJob](const FKDTrade& T) { return T.Job == InJob; }); }
	float LiftSeconds(float Energy) const;
};

/** Diger oyuncularin gordugu kisim: gorunus, yelek, yorgunluk durusu. Para, iliski ve gecmis yalnizca sahibine gider. */
USTRUCT()
struct FKDPublic
{
	GENERATED_BODY()
	UPROPERTY() FKDLook Look;
	UPROPERTY() bool bOnShift = false;
	UPROPERTY() FName Job;
	UPROPERTY() uint8 Gear = 0;
	UPROPERTY() uint8 Morning = 100;
	UPROPERTY() int32 DepositShare = 0;
};

/** Oyuncuya ait her sey. Yalnizca sunucu yazar. */
UCLASS()
class AKDPlayerState : public APlayerState
{
	GENERATED_BODY()
public:
	AKDPlayerState();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreReplication(IRepChangedPropertyTracker& Tracker) override;

	/** Kisisel para: UKDEconomyComponent uzerinden degisir. Para yetmezse veya anahtar kullanilmissa hicbir sey olmaz ve false doner. */
	bool ChangeMoney(int32 Amount, const TCHAR* Why, EKDMoney Kind = EKDMoney::Diger, const FString& Key = FString());
	void ChangePerf(int32 Amount) { Data.Perf = FMath::Clamp(Data.Perf + Amount, 0, 100); }

	void AddDeposit(int32 Amount) { Data.DepositShare += Amount; }
	void StartShift(int32 Day, float Minute, bool bOvertime, FName Job = FName(TEXT("depo")));
	/** Bos: bu is simdi alinabilir. Doluysa nedeni. */
	FString WhyNotWork(FName Job) const;
	void AddShiftError();
	/** Bir koli dogru rafa kondu. Hedef dolunca odemeyi yapar. */
	void AddShiftCrate() { AddShiftTask(TEXT("depo")); }
	void AddShiftTask(FName Job);
	void EndShift(bool bAbandoned);
	/** Yeni sabah. Uyanma saatinden enerjiyi hesaplar, gunluk yemegi duser. */
	void WakeUp();

	FKDRecord MakeRecord() const;
	void LoadRecord(const FKDRecord& R);
	/** Oyunda yokken gun degisti: uyku, supheli gunler ve yarim vardiya ceza yazilmadan kapanir. */
	void CatchUp(int32 Day);
	/** Beden silinmeden once. */
	void KeepPlace(const APawn& P);

	const FKDRecord& Get() const { return Data; }
	/** Sunucu: degistirip agdan yollamak icin. */
	FKDRecord& Edit() { ForceNetUpdate(); return Data; }
	int32 TrustOf(FName Npc) const;
	void SetLook(FKDLook L);
	EKDOutfit GetOutfit() const { return !Data.bOnShift ? EKDOutfit::Kendi : Data.Job == TEXT("tamirhane") ? EKDOutfit::Tulum : Data.Job == TEXT("restoran") ? EKDOutfit::Onluk : EKDOutfit::DepoYelegi; }
	float GetEnergy() const;
	int32 GetSlot() const { return Data.Look.Slot; }

	UPROPERTY(Replicated) bool bSleeping = false;
	float BedMinute = -1.f;
	/** Bekleme odasinda. */
	UPROPERTY(Replicated) bool bReady = false;

	void Tell(const FString& Text) const;
protected:
	UFUNCTION() void OnRep_Shared();
	/** Yalnizca sahibine gider. Diger makinelerde Shared'den gelen alanlar doludur, kalani varsayilandir. */
	UPROPERTY(Replicated) FKDRecord Data;
	UPROPERTY(ReplicatedUsing = OnRep_Shared) FKDPublic Shared;
};
