#pragma once
#include "GameFramework/SaveGame.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "Business/KDBusiness.h"
#include "KDSave.generated.h"

/** Kayit dosyasi. Dunya bir kez, oyuncular adlariyla ayri ayri tutulur. */
UCLASS()
class UKDSave : public USaveGame
{
	GENERATED_BODY()
public:
	/** Dosya: "KDS1", boy, saglama, ardindan Unreal kaydi. Yarim ya da bozuk dosya cozulmeden once anlasilir. Eski, basliksiz kayitlar da acilir. */
	static UKDSave* Read(const FString& Slot);
	static bool IsWhole(const TArray<uint8>& File);
	bool Write(const FString& Slot);

	/** 1: ilk surum. 2: guven kisi basina 0-100 oldu, siparisler ve isletme kasasi eklendi. 3: isletme seviyesi, ekipman, malzeme, musteri siparisi ve calisanlar Biz alaninda. Alan eklemek numarayi artirmaz (Unreal eksik alana varsayilani verir).
	 *  Bir alanin anlami degisirse numara artar ve KDGameMode::LoadGame icinde donusum yazilir. */
	static constexpr int32 Current = 3;
	/** Kaydederken yazilir. Varsayilani 0 kalmali: Unreal varsayilana esit alani dosyaya koymaz, bu yuzden 1. ve 2. surum kayitlarinda numara hic yoktur (0 okunur). */
	UPROPERTY() int32 Version = 0;
	UPROPERTY() int32 Day = 1;
	UPROPERTY() float Minute = 420.f;
	/** Hava takvimden gelir, yalnizca zeminin islakligi saklanir. */
	UPROPERTY() float GroundWet = 0.f;
	UPROPERTY() bool bSkipNight = true;
	/** Bugunku ortak sevkiyat yapildiysa yeniden baslatilamaz. */
	UPROPERTY() int32 TeamDay = 0;
	UPROPERTY() int32 DepositPaid = 0;
	UPROPERTY() bool bLeased = false;
	UPROPERTY() FString BusinessName;
	UPROPERTY() TArray<FKDRecord> Players;
	/** NPC'nin yeri ve isi saatten yeniden hesaplanir, animasyon durumu kaydedilmez. Iliskiler oyuncu kaydindadir. */
	UPROPERTY() TArray<FKDOrder> Orders;
	UPROPERTY() int32 Till = 0;
	UPROPERTY() int32 BizDone = 0;
	UPROPERTY() int32 BizRep = 50;
	UPROPERTY() FKDBizSave Biz;
	/** Yalnizca 2. surum kayitlari icin: tek calisan. */
	UPROPERTY() FName Worker;
	UPROPERTY() FString WorkerOwner;
	UPROPERTY() int32 WorkerOwed = 0;
};
