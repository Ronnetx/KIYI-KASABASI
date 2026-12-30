#pragma once
#include "GameFramework/GameModeBase.h"
#include "KDPlayerState.h"
#include "KDGameMode.generated.h"

/** Yalnizca sunucuda yasar: oda dagitimi, gun degisimi, uyku, kayit, kopan oyuncunun geri donusu. */
UCLASS()
class AKDGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AKDGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error) override;
	virtual FString InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal) override;
	virtual void FinishRestartPlayer(AController* C, const FRotator& StartRotation) override;
	virtual void Logout(AController* C) override;

	/** Kopan oyuncunun bedeni silinmeden once: koliyi birakir, yerini kayda yazar. */
	void ParkPawn(APlayerController& PC);
	/** Bekleme odasi: herkes hazirsa baslar. */
	void CheckReady();
	void StartFromLobby();
	/** Gece bitmeden kapanacak is. Bos degilse sabaha atlamadan once herkese soylenir. */
	FString NightWork() const;

	void SaveGame();
	bool LoadGame();
	/** Saat, hava ve islakligi hazir bir ana getirir. Goruntu almak ve gelistirmek icin. */
	bool SetScene(FName Name);
	/** Oyuncuyu kendi odasindaki yatagin yanina koyar. */
	void SendHome(AKDPlayerState& PS) const;
	bool bSaving = true;
	/** Su an oyunda olmayan oyuncunun kaydi. */
	FKDRecord* FindKnown(const FString& Name) { return Known.FindByPredicate([&](const FKDRecord& R) { return R.Name == Name; }); }

protected:
	void NewDay();
	/** Oyuncu sayisi degisti: ortak is hedefi ve oturum ilani yenilenir. */
	void PlayersChanged();
	/** Ayni kisi yeniden baglandi, eski baglantisi sessiz: yerini birakir. */
	AKDPlayerState* FindStale(const FString& Id, const FString& Name) const;
	FString Kim(const FString& Options) const;
	void WriteBackup() const;
	float AutoSaveIn = 300.f;
	bool bNightWarned = false, bOpened = false;
	void TickMeter(float DeltaSeconds);
	float MeterIn = 10.f;
	int64 MeterOut = 0, MeterIns = 0;
	int32 MeterNum = 0;
	int32 LastDay = 1;
	float SleepWait = 0.f;
	FString SaveSlot = TEXT("Kiyi");
	UPROPERTY() TArray<FKDRecord> Known;
	TSet<int32> UsedSlots;
};
