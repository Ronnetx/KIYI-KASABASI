#pragma once
#include "CoreMinimal.h"

enum class EKDPhase : uint8 { Sabah, Vardiya, Aksam, Gece };

/** Saf saat kurali (01, "Bir gun"). Dakika 420 (07.00) ile 1740 (ertesi 05.00) arasindadir. */
struct FKDClock
{
	static constexpr float DayStart = 420.f;
	static constexpr float DayEnd = 1740.f;

	int32 Day = 1;
	float Minute = DayStart;

	EKDPhase Phase() const;
	float PhaseEnd() const;
	/** Gercek saniye kadar ilerletir. Bolum ve gun sinirlarini dogru hizla gecer. */
	void Advance(float RealSeconds);
	void SkipPhase();
	FString TimeText() const;
	FString DayText() const;
	FString PhaseText() const;
};
