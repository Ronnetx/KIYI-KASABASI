#pragma once
#include "UObject/ObjectMacros.h"
#include "KDRelation.generated.h"

struct FKDEventDef;

/** NPC olayi nereden biliyor. */
UENUM()
enum class EKDHow : uint8 { Yasadi, Gordu, Duydu };

USTRUCT()
struct FKDMemory
{
	GENERATED_BODY()
	UPROPERTY() FName Event;
	UPROPERTY() int32 Day = 0;
	UPROPERTY() int32 Weight = 1;
	UPROPERTY() EKDHow How = EKDHow::Yasadi;
};

/** Bir NPC'nin bir oyuncu hakkinda bildikleri. Oyuncunun kaydinda durur, boylece kopan oyuncu geri gelince kaybolmaz. */
USTRUCT()
struct FKDRel
{
	GENERATED_BODY()
	UPROPERTY() FName Npc;
	/** 0-100 */
	UPROPERTY() int32 Trust = 40;
	/** Tanisiklik: konusulan ayri gun sayisi. */
	UPROPERTY() int32 Known = 0;
	/** Sayginlik 0-100. */
	UPROPERTY() int32 Respect = 40;
	/** Is iliskisi: birlikte bitirilen is sayisi. */
	UPROPERTY() int32 Jobs = 0;
	UPROPERTY() int32 LastDay = 0;
	UPROPERTY() float LastMinute = 0.f;
	UPROPERTY() int32 Kept = 0;
	UPROPERTY() int32 Broken = 0;
	UPROPERTY() int32 GainDay = 0;
	UPROPERTY() int32 Gain = 0;
	UPROPERTY() TArray<FKDMemory> Memory;

	static constexpr int32 MaxMemory = 8;
	const FKDMemory* Recall(FName Event) const;
	/** Guveni ve hafizayi degistirir. Donen deger uygulanan guven farkidir. */
	int32 Learn(const FKDEventDef& E, EKDHow How, int32 Day, int32 DailyCap);
};
