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
	virtual FString InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal) override;
	virtual void FinishRestartPlayer(AController* C, const FRotator& StartRotation) override;
	virtual void Logout(AController* C) override;

	void SaveGame();
	bool LoadGame();
	/** Oyuncuyu kendi odasindaki yatagin yanina koyar. */
	void SendHome(AKDPlayerState& PS) const;
	bool bSaving = true;

protected:
	void NewDay();
	int32 LastDay = 1;
	float SleepWait = 0.f;
	FString SaveSlot = TEXT("Kiyi");
	UPROPERTY() TArray<FKDRecord> Known;
	TSet<int32> UsedSlots;
};
