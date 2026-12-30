#include "KDGameState.h"
#include "KDRules.h"
#include "Business/KDBusiness.h"
#include "Business/KDEconomy.h"
#include "NPC/KDNpcData.h"
#include "Online/KDTeam.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

AKDGameState::AKDGameState()
{
	PrimaryActorTick.bCanEverTick = true;
	Eco = CreateDefaultSubobject<UKDEconomyComponent>(TEXT("Eco"));
	Biz = CreateDefaultSubobject<UKDBusinessComponent>(TEXT("Biz"));
	Team = CreateDefaultSubobject<UKDTeamComponent>(TEXT("Team"));
}

FKDWeather AKDGameState::GoalWeather() const
{
	const FKDWeatherData& D = FKDWeatherData::Get();
	const FKDWeather* Forced = ForcedState.IsNone() ? nullptr : D.State(ForcedState);
	FKDWeather W = Forced ? *Forced : D.Planned(Day, Minute);
	if (ForcedRain >= 0.f)
	{
		W.Rain = W.RainSound = ForcedRain;
		W.Wet = ForcedRain > 0.05f ? 1.f : 0.f;
		if (ForcedRain > 0.05f) { W.Cloud = FMath::Max(W.Cloud, 0.9f); W.Sun = FMath::Min(W.Sun, 0.25f); }
		else { W.Storm = 0.f; }
	}
	if (ForcedFog >= 0.f) { W.Fog = ForcedFog; }
	return W;
}

void AKDGameState::SnapWeather(float NewWet) { Weather = GoalWeather(); GroundWet = NewWet; }

// Simsekler 7 saniyelik dilimlere dagilir: her dilimde en fazla bir tane, yeri dilim numarasindan gelir.
int32 AKDGameState::FlashSerial() const
{
	const double T = GetServerWorldTimeSeconds();
	const int32 Slot = FMath::FloorToInt32(T / 7.0);
	const FRandomStream R(Slot * 7919 + 13);
	return Weather.Storm > 0.6f && R.GetFraction() < 0.7f && FMath::Fmod(T, 7.0) >= R.GetFraction() * 5.0 ? Slot : -1;
}

float AKDGameState::Flash() const
{
	const int32 Slot = FlashSerial();
	if (Slot < 0) { return 0.f; }
	const FRandomStream R(Slot * 7919 + 13);
	R.GetFraction();
	const float Age = float(FMath::Fmod(GetServerWorldTimeSeconds(), 7.0)) - R.GetFraction() * 5.f;
	// Iki vurus, toplam 0.35 sn.
	return Age > 0.35f ? 0.f : FMath::Max(1.f - Age / 0.12f, Age > 0.17f ? 0.7f * (1.f - (Age - 0.17f) / 0.18f) : 0.f);
}

int32 AKDGameState::OrderState(FName Id, const FString& Player) const
{
	const FKDOrder* O = Orders.FindByPredicate([Id](const FKDOrder& X) { return X.Id == Id; });
	if (!O) { return 0; }
	if (O->State == EKDOrder::Acik) { return O->Owner == Player ? 1 : 2; }
	return O->DoneDay != Day ? 0 : O->State == EKDOrder::Teslim ? 3 : 4;
}

int32 AKDGameState::BizStage() const { return bLeased ? Biz->Level : 0; }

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
		const FKDWeatherData& D = FKDWeatherData::Get();
		const FKDWeather Goal = GoalWeather();
		const FName Old = Weather.Id;
		Weather.Approach(Goal, DeltaSeconds / FMath::Max(1.f, D.MinBlendSeconds));
		if (Old != Weather.Id && !Old.IsNone()) { UE_LOG(LogTemp, Display, TEXT("HAVA %s -> %s"), *Old.ToString(), *Weather.Id.ToString()); OnWeather.Broadcast(Old, Weather.Id); }
		// Yagarken islanir, dindikten sonra yavasca kurur.
		if (GroundWet < Goal.Wet && (Weather.Rain > 0.05f || Weather.Fog > 0.5f)) { GroundWet = FMath::Min(Goal.Wet, GroundWet + DeltaSeconds * FMath::Max(0.1f, Weather.Rain) / FMath::Max(1.f, D.SoakSeconds)); }
		else if (GroundWet > Goal.Wet) { GroundWet = FMath::Max(Goal.Wet, GroundWet - DeltaSeconds / FMath::Max(1.f, D.DrySeconds)); }
	}
	const bool bStopped = HasAuthority() ? bClockPaused || bLobby : Sync.bStopped;
	if (!bStopped)
	{
		FKDClock C = GetClock();
		C.Advance(DeltaSeconds * ClockSpeed);
		Day = C.Day; Minute = C.Minute;
	}
	if (HasAuthority() && ((SyncIn -= DeltaSeconds) <= 0.f || bStopped != Sync.bStopped || Day != Sync.Day))
	{
		SyncIn = 2.f;
		Sync.Day = Day; Sync.Minute = Minute; Sync.At = float(GetServerWorldTimeSeconds()); Sync.bStopped = bStopped;
	}
}

void AKDGameState::OnRep_Sync()
{
	FKDClock C;
	C.Day = Sync.Day; C.Minute = Sync.Minute;
	if (!Sync.bStopped) { C.Advance(FMath::Clamp(float(GetServerWorldTimeSeconds()) - Sync.At, 0.f, 3.f) * ClockSpeed); }
	Day = C.Day; Minute = C.Minute;
}

void AKDGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AKDGameState, Sync);
	DOREPLIFETIME(AKDGameState, bLobby);
	DOREPLIFETIME(AKDGameState, bSkipNight);
	DOREPLIFETIME(AKDGameState, ClockSpeed);
	DOREPLIFETIME(AKDGameState, Weather);
	DOREPLIFETIME(AKDGameState, GroundWet);
	DOREPLIFETIME(AKDGameState, DepositPaid);
	DOREPLIFETIME(AKDGameState, bLeased);
	DOREPLIFETIME(AKDGameState, BusinessName);
	DOREPLIFETIME(AKDGameState, Orders);
	DOREPLIFETIME(AKDGameState, Till);
	DOREPLIFETIME(AKDGameState, BizDone);
	DOREPLIFETIME(AKDGameState, BizRep);
}
