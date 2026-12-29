#pragma once
#include "GameFramework/SaveGame.h"
#include "KDPlayerState.h"
#include "KDSave.generated.h"

/** Kayit dosyasi. Dunya bir kez, oyuncular adlariyla ayri ayri tutulur. */
UCLASS()
class UKDSave : public USaveGame
{
	GENERATED_BODY()
public:
	/** 1: ilk surum. Alan eklemek numarayi artirmaz (Unreal eksik alana varsayilani verir).
	 *  Bir alanin anlami degisirse numara artar ve KDGameMode::LoadGame icinde donusum yazilir. */
	static constexpr int32 Current = 1;
	UPROPERTY() int32 Version = Current;
	UPROPERTY() int32 Day = 1;
	UPROPERTY() float Minute = 420.f;
	UPROPERTY() int32 DepositPaid = 0;
	UPROPERTY() bool bLeased = false;
	UPROPERTY() FString BusinessName;
	UPROPERTY() TArray<FKDRecord> Players;
};
