#pragma once
#include "GameFramework/GameStateBase.h"
#include "KDClock.h"
#include "KDGameState.generated.h"

/** Ortak durum: saat, hava, Depo 7. Saati sunucu ilerletir, konuk iki guncelleme arasini tahmin eder. */
UCLASS()
class AKDGameState : public AGameStateBase
{
	GENERATED_BODY()
public:
	AKDGameState();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

	FKDClock GetClock() const { FKDClock C; C.Day = Day; C.Minute = Minute; return C; }
	void SetClock(const FKDClock& C) { Day = C.Day; Minute = C.Minute; }
	bool bClockPaused = false;
	/** Zamanin hizi. 1 normal, 2 iki kat hizli. Konsol: KDZaman 2 */
	UPROPERTY(Replicated) float ClockSpeed = 1.f;

	/** Yagmur siddeti 0-1. Ikinci gun ogleden sonra hafif baslar, gece normale cikar. */
	float GetRain() const { return Rain; }
	/** Zeminin islakligi 0-1. Yagmurdan sonra yavasca kurur. */
	float GetGroundWet() const { return GroundWet; }
	float ForcedRain = -1.f;
	static float PlannedRain(int32 Day, float Minute);

	int32 DepositNeeded() const;
	UPROPERTY(Replicated) int32 DepositPaid = 0;
	UPROPERTY(Replicated) bool bLeased = false;
	UPROPERTY(Replicated) FString BusinessName;

protected:
	UPROPERTY(Replicated) int32 Day = 1;
	UPROPERTY(Replicated) float Minute = FKDClock::DayStart;
	UPROPERTY(Replicated) float Rain = 0.f;
	UPROPERTY(Replicated) float GroundWet = 0.f;
};
