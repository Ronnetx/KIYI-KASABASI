#pragma once
#include "GameFramework/GameStateBase.h"
#include "KDClock.h"
#include "Atmosphere/KDWeatherData.h"
#include "KDGameState.generated.h"

struct FKDOrderDef;
class UKDBusinessComponent;
class UKDEconomyComponent;
class UKDTeamComponent;

UENUM()
enum class EKDOrder : uint8 { Yok, Acik, Teslim, Bozuldu };

/** Verilmis bir teslimat sozu. Ayni is ayni anda yalnizca bir kisinindir. */
USTRUCT()
struct FKDOrder
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FString Owner;
	UPROPERTY() int32 DueDay = 0;
	UPROPERTY() EKDOrder State = EKDOrder::Yok;
	UPROPERTY() int32 DoneDay = 0;
	UPROPERTY() bool bLate = false;
	/** Degisken ucretli iste anlasilan para. 0: tablodaki ucret. */
	UPROPERTY() int32 Pay = 0;
};

/** Saat esitlemesi. Her karede degil, iki saniyede bir ve saat elle degisince gider. */
USTRUCT()
struct FKDClockSync
{
	GENERATED_BODY()
	UPROPERTY() int32 Day = 1;
	UPROPERTY() float Minute = FKDClock::DayStart;
	/** Olculdugu sunucu saniyesi: gec gelen paket gecikmesi kadar ilerletilir. */
	UPROPERTY() float At = 0.f;
	UPROPERTY() bool bStopped = false;
};

/** Ortak durum: saat, hava, Depo 7, ortak is. Saati sunucu ilerletir, konuk iki guncelleme arasini kendi sayar. */
UCLASS()
class AKDGameState : public AGameStateBase
{
	GENERATED_BODY()
public:
	AKDGameState();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

	FKDClock GetClock() const { FKDClock C; C.Day = Day; C.Minute = Minute; return C; }
	void SetClock(const FKDClock& C) { Day = C.Day; Minute = C.Minute; SyncIn = 0.f; }
	bool bClockPaused = false;
	/** Bekleme odasi: saat durur, yalnizca kapi ve aski kullanilir. */
	UPROPERTY(Replicated) bool bLobby = false;
	/** Herkes yatinca sabaha atlansin mi. Ev sahibi secer. */
	UPROPERTY(Replicated) bool bSkipNight = true;
	/** Zamanin hizi. 1 normal, 2 iki kat hizli. Konsol: KDZaman 2 */
	UPROPERTY(Replicated) float ClockSpeed = 1.f;

	/** Butun hava. Sunucu Hava.json takviminden hesaplar, konuk hazir degeri alir. */
	const FKDWeather& GetWeather() const { return Weather; }
	float GetRain() const { return Weather.Rain; }
	/** Zeminin islakligi 0-1. Yagmurdan sonra yavasca kurur. */
	float GetGroundWet() const { return GroundWet; }
	/** Gelistirici ve test: takvimin yerine gecer. Bos ad ve eksi sayi takvime doner. */
	FName ForcedState;
	float ForcedRain = -1.f;
	/** Kayittan acarken ve testte: gecis beklemeden varir. */
	void SnapWeather(float NewWet);
	/** Yalnizca sunucu: hava durumu degisti (eski, yeni). NPC'ler buradan haber alir. */
	TMulticastDelegate<void(FName, FName)> OnWeather;
	/** Firtinada simsek parlakligi 0-1. Sunucu saatinden hesaplanir, herkeste ayni andadir. */
	float Flash() const;
	/** Son simsegin sira numarasi, gok gurultusu icin. */
	int32 FlashSerial() const;

	float GetFog() const { return Weather.Fog; }
	float ForcedFog = -1.f;

	/** 0 yok, 1 benim, 2 baskasinin, 3 bugun teslim edildi, 4 bugun bozuldu. */
	int32 OrderState(FName Id, const FString& Player) const;
	int32 BizStage() const;
	UPROPERTY(Replicated) TArray<FKDOrder> Orders;
	/** Sirket hesabi (yalnizca Eco degistirir), bugune kadar teslim edilen paket, isletme itibari 0-100. */
	UPROPERTY(Replicated) int32 Till = 0;
	UPROPERTY(Replicated) int32 BizDone = 0;
	UPROPERTY(Replicated) int32 BizRep = 50;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UKDEconomyComponent> Eco;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UKDBusinessComponent> Biz;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UKDTeamComponent> Team;

	int32 DepositNeeded() const;
	UPROPERTY(Replicated) int32 DepositPaid = 0;
	UPROPERTY(Replicated) bool bLeased = false;
	UPROPERTY(Replicated) FString BusinessName;

protected:
	UFUNCTION() void OnRep_Sync();
	UPROPERTY(ReplicatedUsing = OnRep_Sync) FKDClockSync Sync;
	float SyncIn = 0.f;
	int32 Day = 1;
	float Minute = FKDClock::DayStart;
	FKDWeather GoalWeather() const;
	UPROPERTY(Replicated) FKDWeather Weather;
	UPROPERTY(Replicated) float GroundWet = 0.f;
};
