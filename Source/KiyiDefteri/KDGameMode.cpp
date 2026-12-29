#include "KDGameMode.h"
#include "KDCharacter.h"
#include "KDRules.h"
#include "KDGameState.h"
#include "KDHUD.h"
#include "KDProps.h"
#include "KDSave.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AKDGameMode::AKDGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AKDCharacter::StaticClass();
	GameStateClass = AKDGameState::StaticClass();
	PlayerStateClass = AKDPlayerState::StaticClass();
	HUDClass = AKDHUD::StaticClass();
}

void AKDGameMode::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* Cmd = FCommandLine::Get();
	bSaving = !FParse::Param(Cmd, TEXT("KayitYok"));
	FParse::Value(Cmd, TEXT("Kayit="), SaveSlot);
	float Forced = -1.f;
	if (FParse::Value(Cmd, TEXT("Yagmur="), Forced)) { GetGameState<AKDGameState>()->ForcedRain = Forced; }
}

void AKDGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
	Super::PreLogin(Options, Address, Id, Error);
	if (Error.IsEmpty() && GetNumPlayers() >= 4) { Error = TEXT("Oda dolu: en fazla 4 oyuncu."); }
}

FString AKDGameMode::InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal)
{
	// Kayit ilk oyuncu girerken okunur, cunku onun durumu da kayittan gelir.
	if (UsedSlots.IsEmpty())
	{
		const TCHAR* Cmd = FCommandLine::Get();
		FParse::Value(Cmd, TEXT("Kayit="), SaveSlot);
		if (!FParse::Param(Cmd, TEXT("KayitYok")) && !FParse::Param(Cmd, TEXT("YeniOyun"))) { LoadGame(); }
	}
	const FString Error = Super::InitNewPlayer(PC, Id, Options, Portal);
	AKDPlayerState* PS = PC->GetPlayerState<AKDPlayerState>();
	if (!PS) { return Error; }

	int32 Slot = 0;
	while (UsedSlots.Contains(Slot)) { ++Slot; }
	FString Name = UGameplayStatics::ParseOption(Options, TEXT("Ad"));
	if (Name.IsEmpty() && Slot == 0) { FParse::Value(FCommandLine::Get(), TEXT("Ad="), Name); }
	if (Name.IsEmpty()) { Name = FString::Printf(TEXT("Oyuncu %d"), Slot + 1); }
	Name = Name.Left(20);

	const FKDRecord* Old = Known.FindByPredicate([&](const FKDRecord& R) { return R.Name == Name; });
	bool bTaken = false;
	for (const APlayerState* Other : GameState->PlayerArray) { bTaken |= Other != PS && Other->GetPlayerName() == Name; }
	if (bTaken) { Name += FString::Printf(TEXT(" %d"), Slot + 1); Old = nullptr; }
	// Eski odasi bossa ayni renge doner.
	if (Old && !UsedSlots.Contains(Old->Look.Slot)) { Slot = Old->Look.Slot; }
	UsedSlots.Add(Slot);
	PS->SetPlayerName(Name);

	FKDRecord R;
	R.Name = Name;
	R.Money = UKDRules::Get().StartMoney;
	if (Old) { R = *Old; } else { R.Look = FKDLook::Starter(Slot); }
	R.Look.Slot = uint8(FMath::Min(Slot, 3));
	PS->LoadRecord(R);
	return Error;
}

void AKDGameMode::FinishRestartPlayer(AController* C, const FRotator& StartRotation)
{
	Super::FinishRestartPlayer(C, StartRotation);
	// Beden ancak burada kesin var: ilk oyuncuda HandleStartingNewPlayer mac baslamadan, bedensiz calisir.
	APlayerController* PC = Cast<APlayerController>(C);
	AKDPlayerState* PS = PC ? PC->GetPlayerState<AKDPlayerState>() : nullptr;
	if (!PS) { return; }
	const FVector Old = PS->Get().Location;
	if (Old.IsNearlyZero()) { SendHome(*PS); }
	else if (APawn* P = PC->GetPawn())
	{
		P->SetActorLocation(Old, false, nullptr, ETeleportType::TeleportPhysics);
		PC->ClientSetRotation(FRotator(0.f, PS->Get().Yaw, 0.f));
	}
}

void AKDGameMode::Logout(AController* C)
{
	if (AKDPlayerState* PS = C ? C->GetPlayerState<AKDPlayerState>() : nullptr)
	{
		if (AKDCharacter* P = Cast<AKDCharacter>(C->GetPawn())) { P->DropHeld(); }
		const FKDRecord R = PS->MakeRecord();
		Known.RemoveAll([&](const FKDRecord& K) { return K.Name == R.Name; });
		Known.Add(R);
		UsedSlots.Remove(PS->GetSlot());
	}
	Super::Logout(C);
}

void AKDGameMode::SendHome(AKDPlayerState& PS) const
{
	APawn* P = PS.GetPawn();
	if (!P) { return; }
	for (TActorIterator<AKDBed> It(GetWorld()); It; ++It)
	{
		if (It->Room != PS.GetSlot()) { continue; }
		P->SetActorLocation(It->WakeSpot(), false, nullptr, ETeleportType::TeleportPhysics);
		if (APlayerController* PC = Cast<APlayerController>(P->GetController())) { PC->ClientSetRotation(FRotator(0.f, It->GetActorRotation().Yaw, 0.f)); }
		return;
	}
}

void AKDGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AKDGameState* GS = GetGameState<AKDGameState>();
	if (!GS) { return; }
	const FKDClock C = GS->GetClock();
	if (C.Day > LastDay) { NewDay(); }
	LastDay = C.Day;

	int32 Awake = 0, Asleep = 0;
	for (APlayerState* P : GS->PlayerArray)
	{
		AKDPlayerState* PS = Cast<AKDPlayerState>(P);
		if (!PS || !PS->GetPawn()) { continue; }
		(PS->bSleeping ? Asleep : Awake)++;
		// 16.00: gunduz vardiyasi kapanir, yapilan kadar odenir.
		if (PS->Get().bOnShift && !PS->Get().bOvertime && C.Minute >= UKDRules::Get().ShiftCloses) { PS->EndShift(false); }
	}
	// Herkes yataktaysa sabaha gecilir. Tek kisinin uyumasi digerlerinin saatini degistirmez.
	SleepWait = Asleep > 0 && Awake == 0 ? SleepWait + DeltaSeconds : 0.f;
	if (SleepWait > 2.5f)
	{
		SleepWait = 0.f;
		FKDClock N;
		N.Day = C.Day + 1;
		GS->SetClock(N);
	}
}

void AKDGameMode::NewDay()
{
	for (APlayerState* P : GameState->PlayerArray)
	{
		AKDPlayerState* PS = Cast<AKDPlayerState>(P);
		if (!PS) { continue; }
		// Once enerji hesaplanir: yataktan kalkmak yatis saatini siler.
		PS->WakeUp();
		if (AKDCharacter* C = Cast<AKDCharacter>(PS->GetPawn())) { C->DropHeld(); C->SetSleeping(nullptr); }
		SendHome(*PS);
	}
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { It->ResetHome(); }
	SaveGame();
}

void AKDGameMode::SaveGame()
{
	const AKDGameState* GS = GetGameState<AKDGameState>();
	if (!bSaving || !GS) { return; }
	UKDSave* S = NewObject<UKDSave>();
	const FKDClock C = GS->GetClock();
	S->Day = C.Day; S->Minute = C.Minute;
	S->DepositPaid = GS->DepositPaid; S->bLeased = GS->bLeased; S->BusinessName = GS->BusinessName;
	S->Players = Known;
	for (const APlayerState* P : GS->PlayerArray)
	{
		if (const AKDPlayerState* PS = Cast<AKDPlayerState>(P))
		{
			const FKDRecord R = PS->MakeRecord();
			S->Players.RemoveAll([&](const FKDRecord& K) { return K.Name == R.Name; });
			S->Players.Add(R);
		}
	}
	const bool bOk = UGameplayStatics::SaveGameToSlot(S, SaveSlot, 0);
	UE_LOG(LogTemp, Display, TEXT("KAYIT %s: gun %d, %d oyuncu"), bOk ? TEXT("yazildi") : TEXT("YAZILAMADI"), S->Day, S->Players.Num());
}

bool AKDGameMode::LoadGame()
{
	const UKDSave* S = Cast<UKDSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	if (!S) { return false; }
	if (S->Version > UKDSave::Current)
	{
		// Daha yeni surumun kaydini bozmamak icin ustune de yazilmaz.
		UE_LOG(LogTemp, Warning, TEXT("KAYIT daha yeni bir surumden (%d), acilmadi."), S->Version);
		SaveSlot += TEXT("_eski_surum");
		return false;
	}
	AKDGameState* GS = GetGameState<AKDGameState>();
	FKDClock C;
	C.Day = S->Day; C.Minute = S->Minute;
	GS->SetClock(C);
	LastDay = S->Day;
	GS->DepositPaid = S->DepositPaid; GS->bLeased = S->bLeased; GS->BusinessName = S->BusinessName;
	Known = S->Players;
	UE_LOG(LogTemp, Display, TEXT("KAYIT okundu: gun %d, %d oyuncu"), S->Day, Known.Num());
	return true;
}

void AKDGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	SaveGame();
	Super::EndPlay(Reason);
}
