#include "KDGameMode.h"
#include "NPC/KDPatrol.h"
#include "Work/KDTrade.h"
#include "Business/KDBizData.h"
#include "KDCharacter.h"
#include "KDRules.h"
#include "KDGameState.h"
#include "KDHUD.h"
#include "NPC/KDNpcData.h"
#include "NPC/KDNpcDirector.h"
#include "KDProps.h"
#include "KDSave.h"
#include "Business/KDBusiness.h"
#include "Business/KDStation.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Online/KDPlayerController.h"
#include "Online/KDSession.h"
#include "Online/KDTeam.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AKDGameMode::AKDGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AKDCharacter::StaticClass();
	GameStateClass = AKDGameState::StaticClass();
	PlayerStateClass = AKDPlayerState::StaticClass();
	HUDClass = AKDHUD::StaticClass();
	PlayerControllerClass = AKDPlayerController::StaticClass();
}

void AKDGameMode::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* Cmd = FCommandLine::Get();
	bSaving = !FParse::Param(Cmd, TEXT("KayitYok"));
	FParse::Value(Cmd, TEXT("Kayit="), SaveSlot);
	float Forced = -1.f;
	if (FParse::Value(Cmd, TEXT("Yagmur="), Forced)) { GetGameState<AKDGameState>()->ForcedRain = Forced; }
	FString Text;
	if (FParse::Value(Cmd, TEXT("Hava="), Text)) { GetGameState<AKDGameState>()->ForcedState = *Text; }
	if (FParse::Value(Cmd, TEXT("Sahne="), Text)) { SetScene(*Text); }
	else if (GetGameState<AKDGameState>()->GetWeather().Id.IsNone()) { GetGameState<AKDGameState>()->SnapWeather(0.f); }
	GetWorld()->SpawnActor<AKDNpcDirector>();
	// Depoda, kapidan girince sag taraf. Yazisi iceri bakar.
	GetWorld()->SpawnActor<AKDDock>(FVector(13090, -1600, 2), FRotator(0, 180, 0));
	KDTrade::Spawn(*GetWorld());
	GetWorld()->SpawnActor<AKDPatrol>();
	if (GetNetMode() == NM_ListenServer) { if (UKDSession* S = UKDSession::Get(this)) { S->Advertise(); } }
}

bool AKDGameMode::SetScene(FName Name)
{
	struct FScene { const TCHAR* Name; int32 Day; float Minute; const TCHAR* State; float Wet; };
	// Yagmurlu gece 18.59'da kurulur: hava karanlik, isiklar yanik; bir dakika sonra NPC'ler eve yurur.
	static const FScene All[] = {
		{ TEXT("yagmurlu_gece"), 2, 1139.f, TEXT("hafif"), 1.f }, { TEXT("acik_gun"), 1, 750.f, TEXT("acik"), 0.f },
		{ TEXT("firtina"), 6, 960.f, TEXT("firtina"), 1.f }, { TEXT("sisli_sabah"), 4, 470.f, TEXT("sis"), 0.3f } };
	for (const FScene& S : All)
	{
		if (Name != S.Name) { continue; }
		AKDGameState* GS = GetGameState<AKDGameState>();
		FKDClock C; C.Day = S.Day; C.Minute = S.Minute;
		GS->SetClock(C);
		LastDay = S.Day;
		GS->ForcedState = S.State; GS->ForcedRain = GS->ForcedFog = -1.f;
		GS->SnapWeather(S.Wet);
		UE_LOG(LogTemp, Display, TEXT("SAHNE %s"), S.Name);
		return true;
	}
	UE_LOG(LogTemp, Warning, TEXT("SAHNE yok: %s"), *Name.ToString());
	return false;
}

void AKDGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
	Super::PreLogin(Options, Address, Id, Error);
	if (Error.IsEmpty() && GetNumPlayers() >= UKDSession::MaxPlayers && !FindStale(Kim(Options), UGameplayStatics::ParseOption(Options, TEXT("Ad")).Replace(TEXT("%20"), TEXT(" ")))) { Error = TEXT("Oda dolu: en fazla 4 oyuncu."); }
}

FString AKDGameMode::Kim(const FString& Options) const { return UGameplayStatics::ParseOption(Options, TEXT("Kim")).Left(64); }

AKDPlayerState* AKDGameMode::FindStale(const FString& Id, const FString& Name) const
{
	if (Id.IsEmpty()) { return nullptr; }
	AKDPlayerState* Same = nullptr;
	for (APlayerState* P : GameState->PlayerArray)
	{
		AKDPlayerState* PS = Cast<AKDPlayerState>(P);
		const APlayerController* PC = PS ? Cast<APlayerController>(PS->GetOwner()) : nullptr;
		const UNetConnection* C = PC ? PC->GetNetConnection() : nullptr;
		if (!C || FPlatformTime::Seconds() - C->LastReceiveRealtime <= 3.0) { continue; }
		// Ayni bilgisayarda iki oyun aciksa ad ayirt eder.
		const FString& Theirs = PS->Get().Id;
		if (Theirs == Id + TEXT("/") + Name || (Theirs == Id && PS->GetPlayerName() == Name)) { return PS; }
		if (Theirs == Id) { Same = PS; }
	}
	return Same;
}

void AKDGameMode::ParkPawn(APlayerController& PC)
{
	AKDPlayerState* PS = PC.GetPlayerState<AKDPlayerState>();
	AKDCharacter* P = Cast<AKDCharacter>(PC.GetPawn());
	if (!PS || !P) { return; }
	// Tasidigi koli yerde, masadaki isi yarim kalir; baskasi surdurebilir.
	P->SetWorking(false);
	P->DropHeld();
	PS->KeepPlace(*P);
}

void AKDGameMode::PlayersChanged()
{
	GetWorldTimerManager().SetTimerForNextTick([W = TWeakObjectPtr<AKDGameMode>(this)]()
	{
		const AKDGameState* GS = W.IsValid() ? W->GetGameState<AKDGameState>() : nullptr;
		if (!GS) { return; }
		GS->Team->OnPlayers();
		W->CheckReady();
		if (UKDSession* S = UKDSession::Get(W.Get())) { S->RefreshAdvert(); }
	});
}

void AKDGameMode::CheckReady()
{
	const AKDGameState* GS = GetGameState<AKDGameState>();
	if (!GS || !GS->bLobby || GS->PlayerArray.Num() < 2) { return; }
	for (const APlayerState* P : GS->PlayerArray) { const AKDPlayerState* PS = Cast<AKDPlayerState>(P); if (PS && !PS->bReady) { return; } }
	StartFromLobby();
}

void AKDGameMode::StartFromLobby()
{
	AKDGameState* GS = GetGameState<AKDGameState>();
	if (!GS || !GS->bLobby) { return; }
	GS->bLobby = false;
	GS->ForceNetUpdate();
	for (const APlayerState* P : GS->PlayerArray) { if (const AKDPlayerState* PS = Cast<AKDPlayerState>(P)) { PS->Tell(TEXT("Oyun başladı.")); } }
	UE_LOG(LogTemp, Display, TEXT("OTURUM oyun basladi, %d oyuncu"), GS->PlayerArray.Num());
	if (UKDSession* S = UKDSession::Get(this)) { S->RefreshAdvert(); }
}

FString AKDGameMode::NightWork() const
{
	const AKDGameState* GS = GetGameState<AKDGameState>();
	const int32 Day = GS->GetClock().Day;
	int32 N = 0;
	for (const FKDOrder& O : GS->Orders) { N += O.State == EKDOrder::Acik && O.DueDay <= Day; }
	for (const FKDCustomerOrder& O : GS->Biz->Orders) { N += O.State == EKDOrder::Acik && O.DueDay <= Day; }
	FString T = N ? FString::Printf(TEXT("Bu gece bitmesi gereken %d teslimat var."), N) : FString();
	for (const APlayerState* P : GS->PlayerArray) { const AKDPlayerState* PS = Cast<AKDPlayerState>(P); if (PS && PS->Get().bOnShift) { T += FString::Printf(TEXT(" %s mesaisini bitirmedi."), *PS->GetPlayerName()); } }
	return T.TrimStart();
}

FString AKDGameMode::InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	// Ayni kisi yeniden geliyor ama eski baglantisi henuz zaman asimina ugramadi: once o kapanir, kaydi Known'a gecer.
	const FString Id = Kim(Options);
	if (AKDPlayerState* Stale = FindStale(Id, UGameplayStatics::ParseOption(Options, TEXT("Ad")).Replace(TEXT("%20"), TEXT(" "))))
	{
		APlayerController* Old = CastChecked<APlayerController>(Stale->GetOwner());
		UNetConnection* C = Old->GetNetConnection();
		UE_LOG(LogTemp, Display, TEXT("OTURUM eski baglanti devralindi: %s"), *Stale->GetPlayerName());
		C->OwningActor = nullptr;
		C->PlayerController = nullptr;
		Old->OnNetCleanup(C);
		C->Close();
	}
	if (UsedSlots.Num() >= UKDSession::MaxPlayers) { return TEXT("Oda dolu: en fazla 4 oyuncu."); }
	// Kayit ilk oyuncu girerken okunur, cunku onun durumu da kayittan gelir.
	const bool bHost = !bOpened;
	if (UsedSlots.IsEmpty() && !bOpened)
	{
		bOpened = true;
		const TCHAR* Cmd = FCommandLine::Get();
		FParse::Value(Cmd, TEXT("Kayit="), SaveSlot);
		const FString Picked = UGameplayStatics::ParseOption(OptionsString, TEXT("Yer"));
		if (!Picked.IsEmpty()) { SaveSlot = Picked; }
		const bool bNew = UGameplayStatics::HasOption(OptionsString, TEXT("Yeni"));
		TArray<uint8> Bytes;
		if (bNew && UGameplayStatics::LoadDataFromSlot(Bytes, SaveSlot, 0)) { UGameplayStatics::SaveDataToSlot(Bytes, SaveSlot + TEXT("_onceki"), 0); }
		if (!bNew && !FParse::Param(Cmd, TEXT("KayitYok")) && !FParse::Param(Cmd, TEXT("YeniOyun"))) { LoadGame(); }
		GetGameState<AKDGameState>()->bLobby = UGameplayStatics::HasOption(OptionsString, TEXT("Lobi"));
	}
	const FString Error = Super::InitNewPlayer(PC, UniqueId, Options, Portal);
	AKDPlayerState* PS = PC->GetPlayerState<AKDPlayerState>();
	if (!PS) { return Error; }

	int32 Slot = 0;
	while (UsedSlots.Contains(Slot)) { ++Slot; }
	FString Name = UGameplayStatics::ParseOption(Options, TEXT("Ad")).Replace(TEXT("%20"), TEXT(" "));
	if (Name.IsEmpty() && Slot == 0) { FParse::Value(FCommandLine::Get(), TEXT("Ad="), Name); }
	Name = UKDSession::CleanName(Name);
	if (Name.IsEmpty()) { Name = FString::Printf(TEXT("Oyuncu %d"), Slot + 1); }

	auto Online = [this, PS](TFunction<bool(const AKDPlayerState&)> Ok) { for (const APlayerState* P : GameState->PlayerArray) { const AKDPlayerState* O = Cast<AKDPlayerState>(P); if (O && O != PS && Ok(*O)) { return true; } } return false; };
	// Kimlik bilgisayara aittir. Ayni bilgisayarda acilan ikinci oyun, adiyla ayrilir.
	const FString Own = Id + TEXT("/") + Name;
	FString Key = Id;
	const bool bTwin = !Id.IsEmpty() && Online([&](const AKDPlayerState& O) { return O.Get().Id == Id; });
	if (bTwin || Known.ContainsByPredicate([&](const FKDRecord& R) { return R.Id == Own; })) { Key = Own; }
	const FKDRecord* Old = Key.IsEmpty() ? nullptr : Known.FindByPredicate([&](const FKDRecord& R) { return R.Id == Key; });
	// Kimliksiz eski kayitlar adla sahiplenilir.
	if (!Old) { Old = Known.FindByPredicate([&](const FKDRecord& R) { return R.Id.IsEmpty() && R.Name == Name; }); }
	// Kuran kisi dosyanin sahibidir: ayarlari silinip kimligi yenilense de kendi adli ya da tek kaydini surdurur.
	if (!Old && bHost) { Old = FindKnown(Name); if (!Old && Known.Num() == 1) { Old = &Known[0]; } }
	// Donen oyuncu bu dunyadaki adini korur: ortaklik ve siparisler ada baglidir. Yeni gelen, kullanilan bir adi alamaz.
	if (Old) { Name = Old->Name; }
	auto Taken = [&](const FString& N) { return Online([&](const AKDPlayerState& O) { return O.GetPlayerName() == N; }) || (!Old && FindKnown(N)); };
	if (Taken(Name)) { const FString Base = Name; for (int32 i = 2; Taken(Name); ++i) { Name = FString::Printf(TEXT("%s %d"), *Base, i); } if (Old && Old->Name != Name) { Old = nullptr; } }
	// Eski odasi bossa ayni renge doner.
	if (Old && !UsedSlots.Contains(Old->Look.Slot)) { Slot = Old->Look.Slot; }
	UsedSlots.Add(Slot);
	PS->SetPlayerName(Name);

	FKDRecord R;
	R.Name = Name;
	R.Money = UKDRules::Get().StartMoney;
	if (Old) { R = *Old; } else { R.Look = FKDLook::Starter(Slot); }
	R.Look.Slot = uint8(FMath::Min(Slot, 3));
	R.Id = Key;
	PS->LoadRecord(R);
	PS->CatchUp(GetGameState<AKDGameState>()->GetClock().Day);
	PlayersChanged();
	if (AKDGameState* GS = GetGameState<AKDGameState>()) { if (GS->bLeased) { GS->Biz->AddPartner(Name); } }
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
		if (APlayerController* PC = Cast<APlayerController>(C)) { ParkPawn(*PC); }
		const FKDRecord R = PS->MakeRecord();
		Known.RemoveAll([&](const FKDRecord& K) { return K.Name == R.Name; });
		Known.Add(R);
		UsedSlots.Remove(PS->GetSlot());
	}
	Super::Logout(C);
	// Oyun kapanirken EndPlay zaten yazar.
	if (GetWorld() && !GetWorld()->bIsTearingDown) { PlayersChanged(); GetWorldTimerManager().SetTimerForNextTick(this, &AKDGameMode::SaveGame); }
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
#if !UE_BUILD_SHIPPING
	TickMeter(DeltaSeconds);
#endif
	if (bSaving && !GS->bLobby && (AutoSaveIn -= DeltaSeconds) <= 0.f) { AutoSaveIn = 300.f; SaveGame(); }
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
		if (PS->Get().bOnShift && !PS->Get().bOvertime && C.Minute >= (PS->Get().JobId() == TEXT("depo") ? UKDRules::Get().ShiftCloses : FKDBizData::Get().Job(PS->Get().JobId()).CloseMinute)) { PS->EndShift(false); }
	}
	// Herkes yataktaysa sabaha gecilir. Tek kisinin uyumasi digerlerinin saatini degistirmez.
	SleepWait = Asleep > 0 && Awake == 0 && GS->bSkipNight ? SleepWait + DeltaSeconds : 0.f;
	if (SleepWait <= 0.f) { bNightWarned = false; }
	// Atlanan gecede kapanacak is varsa once soylenir ve kalkmak icin sure verilir.
	const FString Left = SleepWait > 1.f ? NightWork() : FString();
	if (!Left.IsEmpty() && !bNightWarned)
	{
		bNightWarned = true;
		for (const APlayerState* P : GS->PlayerArray) { if (const AKDPlayerState* PS = Cast<AKDPlayerState>(P)) { PS->Tell(Left + TEXT(" Sabaha geçilirse kapanır. Kalkmak için E.")); } }
	}
	if (SleepWait > (Left.IsEmpty() ? 2.5f : 10.f))
	{
		SleepWait = 0.f;
		FKDClock N;
		N.Day = C.Day + 1;
		GS->SetClock(N);
	}
}

/** -AgOlc: her 10 saniyede oyuncu basina giden ve gelen veriyi yazar. */
void AKDGameMode::TickMeter(float DeltaSeconds)
{
	static const bool bWanted = FParse::Param(FCommandLine::Get(), TEXT("AgOlc"));
	const UNetDriver* D = bWanted ? GetWorld()->GetNetDriver() : nullptr;
	if (!D || D->ClientConnections.IsEmpty() || (MeterIn -= DeltaSeconds) > 0.f) { return; }
	int64 Out = 0, In = 0;
	for (const UNetConnection* C : D->ClientConnections) { Out += C->OutTotalBytes; In += C->InTotalBytes; }
	const int32 N = D->ClientConnections.Num();
	if (N == MeterNum) { UE_LOG(LogTemp, Display, TEXT("AG t=%.0f oyuncu=%d giden=%.2f KB/sn gelen=%.2f KB/sn (oyuncu basina)"), GetWorld()->GetTimeSeconds(), N, (Out - MeterOut) / 10240.0 / N, (In - MeterIns) / 10240.0 / N); }
	MeterNum = N; MeterOut = Out; MeterIns = In; MeterIn = 10.f;
}

void AKDGameMode::NewDay()
{
	if (AKDNpcDirector* Dir = AKDNpcDirector::Get(GetWorld())) { Dir->CloseDay(LastDay); }
	for (APlayerState* P : GameState->PlayerArray)
	{
		AKDPlayerState* PS = Cast<AKDPlayerState>(P);
		if (!PS) { continue; }
		// Once enerji hesaplanir: yataktan kalkmak yatis saatini siler.
		PS->WakeUp();
		if (AKDCharacter* C = Cast<AKDCharacter>(PS->GetPawn())) { C->SetWorking(false); C->DropHeld(); C->SetSleeping(nullptr); }
		SendHome(*PS);
	}
	GetGameState<AKDGameState>()->Team->CloseDay(LastDay);
	for (TActorIterator<AKDCrate> It(GetWorld()); It; ++It) { It->ResetHome(); }
	WriteBackup();
	SaveGame();
}

/** Dunku dosya, yenisi yazilmadan once kopyalanir. Bozuk kayit bundan acilir. */
void AKDGameMode::WriteBackup() const
{
	TArray<uint8> Bytes;
	// Bozuk dosya saglam yedegin ustune yazilmaz.
	if (bSaving && UGameplayStatics::LoadDataFromSlot(Bytes, SaveSlot, 0) && UKDSave::IsWhole(Bytes)) { UGameplayStatics::SaveDataToSlot(Bytes, SaveSlot + TEXT("_yedek"), 0); }
}

void AKDGameMode::SaveGame()
{
	const AKDGameState* GS = GetGameState<AKDGameState>();
	if (!bSaving || !GS) { return; }
	UKDSave* S = NewObject<UKDSave>();
	const FKDClock C = GS->GetClock();
	S->Version = UKDSave::Current;
	S->Day = C.Day; S->Minute = C.Minute; S->GroundWet = GetGameState<AKDGameState>()->GetGroundWet();
	S->DepositPaid = GS->DepositPaid; S->bLeased = GS->bLeased; S->BusinessName = GS->BusinessName;
	S->Orders = GS->Orders; S->Till = GS->Till; S->BizDone = GS->BizDone; S->BizRep = GS->BizRep;
	S->bSkipNight = GS->bSkipNight; S->TeamDay = GS->Team->DoneDay;
	GS->Biz->Store(S->Biz);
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
	const bool bOk = S->Write(SaveSlot);
	UE_LOG(LogTemp, Display, TEXT("KAYIT %s: gun %d, %d oyuncu"), bOk ? TEXT("yazildi") : TEXT("YAZILAMADI"), S->Day, S->Players.Num());
}

bool AKDGameMode::LoadGame()
{
	// Yarim ya da bozuk dosyada son saglam yedege donulur.
	UKDSave* S = UKDSave::Read(SaveSlot);
	if (!S && UGameplayStatics::DoesSaveGameExist(SaveSlot, 0))
	{
		UE_LOG(LogTemp, Warning, TEXT("KAYIT okunamadi, yedek deneniyor: %s"), *SaveSlot);
		S = UKDSave::Read(SaveSlot + TEXT("_yedek"));
		// Bozuk dosya silinmez, incelenebilsin diye kenara konur.
		TArray<uint8> Bad;
		if (UGameplayStatics::LoadDataFromSlot(Bad, SaveSlot, 0)) { UGameplayStatics::SaveDataToSlot(Bad, SaveSlot + TEXT("_bozuk"), 0); }
	}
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
	GS->SnapWeather(S->GroundWet);
	LastDay = S->Day;
	GS->DepositPaid = S->DepositPaid; GS->bLeased = S->bLeased; GS->BusinessName = S->BusinessName;
	GS->Orders = S->Orders; GS->Till = S->Till; GS->BizDone = S->BizDone; GS->BizRep = S->BizRep;
	GS->bSkipNight = S->bSkipNight; GS->Team->DoneDay = S->TeamDay;
	FKDBizSave B = S->Biz;
	if (S->Version == 0)
	{
		// Numarasiz eski kayit: 2. surum iliskileri kisi basina tutardi, 1. surumde hic yoktu.
		S->Version = 1;
		for (const FKDRecord& R : S->Players) { if (!R.Rels.IsEmpty()) { S->Version = 2; } }
		UE_LOG(LogTemp, Display, TEXT("KAYIT %d. surumden yukseltiliyor"), S->Version);
	}
	if (S->Version < 3)
	{
		// 2. surum: seviye satilan paketten, ortaklar kayitli oyunculardan, calisan tek alandan gelirdi.
		B.Level = !S->bLeased ? 0 : S->BizDone >= 30 ? 3 : S->BizDone >= 10 ? 2 : 1;
		B.LeaseDay = S->Day;
		B.Id = FGuid::NewGuid();
		int32 Most = -1;
		for (const FKDRecord& R : S->Players) { if (S->bLeased) { FKDPartner P; P.Name = R.Name; B.Partners.Add(P); if (R.DepositShare > Most) { Most = R.DepositShare; B.Founder = R.Name; } } }
		if (!S->Worker.IsNone()) { FKDEmployee E; E.Npc = S->Worker; E.Owner = S->WorkerOwner; E.Owed = S->WorkerOwed; B.Staff.Add(E); }
	}
	GS->Biz->Load(B);
	Known = S->Players;
	// 1. surum: tek ustabasinin 0-5 guveni, yoneticinin 0-100 guvenine cevrilir.
	if (S->Version < 2) { for (FKDRecord& R : Known) { FKDRel& L = R.Rel(FKDNpcData::Get().City.Manager); L.Trust = FMath::Clamp(R.Trust * 20, 0, 100); L.Known = 1; } }
	UE_LOG(LogTemp, Display, TEXT("KAYIT okundu: gun %d, %d oyuncu"), S->Day, Known.Num());
	return true;
}

void AKDGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	SaveGame();
	Super::EndPlay(Reason);
}
