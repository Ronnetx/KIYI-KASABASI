#include "KDGameState.h"
#include "KDRules.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

AKDGameState::AKDGameState()
{
	PrimaryActorTick.bCanEverTick = true;
}

float AKDGameState::PlannedRain(int32 Day, float Minute)
{
	// Haftada bir kez: sali 14.00'te bulutlanir, 15.00'te cisler, 20.00'den sonra yagar, gece diner.
	if ((Day - 1) % 7 != 1) { return 0.f; }
	return FMath::GetMappedRangeValueClamped(FVector2f(840.f, 930.f), FVector2f(0.f, 0.35f), Minute)
		+ FMath::GetMappedRangeValueClamped(FVector2f(1140.f, 1260.f), FVector2f(0.f, 0.35f), Minute)
		- FMath::GetMappedRangeValueClamped(FVector2f(1500.f, 1620.f), FVector2f(0.f, 0.7f), Minute);
}

int32 AKDGameState::DepositNeeded() const
{
	const TArray<int32>& D = UKDRules::Get().Deposit;
	return D.IsEmpty() ? 600 : D[FMath::Clamp(PlayerArray.Num() - 1, 0, D.Num() - 1)];
}

void AKDGameState::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		const float Goal = ForcedRain >= 0.f ? ForcedRain : PlannedRain(Day, Minute);
		Rain = FMath::FInterpConstantTo(Rain, Goal, DeltaSeconds, 0.08f);
		GroundWet = FMath::Clamp(GroundWet + DeltaSeconds * (Rain > 0.05f ? Rain / 30.f : -1.f / 150.f), 0.f, 1.f);
	}
	if (bClockPaused) { return; }
	FKDClock C = GetClock();
	C.Advance(DeltaSeconds * ClockSpeed);
	SetClock(C);
}

void AKDGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDGameState, Day);
	DOREPLIFETIME(AKDGameState, Minute);
	DOREPLIFETIME(AKDGameState, ClockSpeed);
	DOREPLIFETIME(AKDGameState, Rain);
	DOREPLIFETIME(AKDGameState, GroundWet);
	DOREPLIFETIME(AKDGameState, DepositPaid);
	DOREPLIFETIME(AKDGameState, bLeased);
	DOREPLIFETIME(AKDGameState, BusinessName);
}
