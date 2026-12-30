#include "Online/KDSession.h"
#include "KDGameMode.h"
#include "KDGameState.h"
#include "Online/KDPlayerController.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/PlayerState.h"
#include "GameMapsSettings.h"
#include "Interfaces/OnlineFriendsInterface.h"
#include "Interfaces/OnlinePresenceInterface.h"
#include "IPAddress.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "SocketSubsystem.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* Section = TEXT("KiyiDefteri");
	const FName KeyOwner(TEXT("KIYIKURAN")), KeyWorld(TEXT("KIYIDUNYA")), KeyPlayers(TEXT("KIYIOYUNCU"));
	const TCHAR* GameMap = TEXT("/Game/Maps/EskiRihtim");
	const TCHAR* FriendList = TEXT("default");
}

FString UKDLocalPlayer::GetGameLoginOptions() const
{
	const UKDSession* S = UKDSession::Get(this);
	if (!S) { return FString(); }
	// Kimlik once gelir: komut satirinda yazilan Ad degismeden kalir.
	FString T = TEXT("Kim=") + S->GetPlayerId();
	if (!S->GetPlayerName().IsEmpty()) { T += TEXT("?Ad=") + S->GetPlayerName().Replace(TEXT(" "), TEXT("%20")); }
	return T;
}

UKDSession* UKDSession::Get(const UObject* Context)
{
	const UWorld* W = Context ? Context->GetWorld() : nullptr;
	const UGameInstance* G = W ? W->GetGameInstance() : nullptr;
	return G ? G->GetSubsystem<UKDSession>() : nullptr;
}

FString UKDSession::CleanName(const FString& Name)
{
	FString Out;
	for (const TCHAR C : Name.TrimStartAndEnd()) { if (FChar::IsAlnum(C) || C == TEXT(' ') || C == TEXT('-') || C == TEXT('_')) { Out.AppendChar(C); } }
	return Out.Left(20).TrimStartAndEnd();
}

void UKDSession::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GConfig->GetString(Section, TEXT("PlayerName"), PlayerName, GGameUserSettingsIni);
	GConfig->GetString(Section, TEXT("PlayerId"), PlayerId, GGameUserSettingsIni);
	GConfig->GetString(Section, TEXT("LastAddress"), LastAddress, GGameUserSettingsIni);
	if (PlayerId.IsEmpty())
	{
		PlayerId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
		GConfig->SetString(Section, TEXT("PlayerId"), *PlayerId, GGameUserSettingsIni);
		SaveSettings();
	}
	FString Text;
	if (FParse::Value(FCommandLine::Get(), TEXT("-Ad="), Text)) { PlayerName = Text; }
	// Ayni bilgisayarda birden cok oyuncu denemek icin.
	if (FParse::Value(FCommandLine::Get(), TEXT("-Kim="), Text)) { PlayerId = Text; }
	PlayerName = CleanName(PlayerName);

	GEngine->OnNetworkFailure().AddUObject(this, &UKDSession::OnNetFailure);
	GEngine->OnTravelFailure().AddUObject(this, &UKDSession::OnTravelFailure);
	if (const IOnlineSessionPtr S = Sessions()) { InviteHandle = S->AddOnSessionUserInviteAcceptedDelegate_Handle(FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &UKDSession::OnInvite)); }

	if (IsSteam())
	{
		// Steam baglantisi ozel adresle calisir. Steam surucusu acilmazsa motor yerel aga duser.
		for (FNetDriverDefinition& D : GEngine->NetDriverDefinitions) { if (D.DefName == NAME_GameNetDriver) { D.DriverClassName = TEXT("/Script/SocketSubsystemSteamIP.SteamNetDriver"); D.DriverClassNameFallback = TEXT("/Script/OnlineSubsystemUtils.IpNetDriver"); } }
	}
	UE_LOG(LogTemp, Display, TEXT("OTURUM hazir: %s"), IsSteam() ? TEXT("Steam") : TEXT("yerel ag"));
}

void UKDSession::Deinitialize()
{
	if (GEngine) { GEngine->OnNetworkFailure().RemoveAll(this); GEngine->OnTravelFailure().RemoveAll(this); }
	if (const IOnlineSessionPtr S = Sessions()) { S->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteHandle); if (S->GetNamedSession(NAME_GameSession)) { S->DestroySession(NAME_GameSession); } }
	Super::Deinitialize();
}

IOnlineSessionPtr UKDSession::Sessions() const
{
	// Steam kapaliysa motor bos doner: yerel ag her zaman calisir.
	const IOnlineSubsystem* O = Online::GetSubsystem(GetWorld());
	if (!O) { O = Online::GetSubsystem(GetWorld(), NULL_SUBSYSTEM); }
	return O ? O->GetSessionInterface() : nullptr;
}

bool UKDSession::IsSteam() const { const IOnlineSubsystem* O = Online::GetSubsystem(GetWorld()); return O && O->GetSubsystemName() == STEAM_SUBSYSTEM; }

/** Sinamalar oyuncunun ayar dosyasina dokunmaz. */
void UKDSession::SaveSettings() const { if (!FApp::IsUnattended()) { GConfig->Flush(false, GGameUserSettingsIni); } }

void UKDSession::SetPlayerName(const FString& Name)
{
	PlayerName = CleanName(Name);
	GConfig->SetString(Section, TEXT("PlayerName"), *PlayerName, GGameUserSettingsIni);
	SaveSettings();
}

// --- Baslatma

void UKDSession::Open(const FString& Slot, bool bNew, bool bListen)
{
	Notice.Reset();
	bLeaving = false;
	CloseSession();
	const FString Url = FString(GameMap) + (bListen ? TEXT("?listen?Lobi") : TEXT("")) + TEXT("?Yer=") + Slot + (bNew ? TEXT("?Yeni") : TEXT(""));
	GEngine->SetClientTravel(GetWorld(), *Url, TRAVEL_Absolute);
}

void UKDSession::PlaySolo(const FString& Slot, bool bNew) { Open(Slot, bNew, false); }
void UKDSession::Host(const FString& Slot, bool bNew) { Open(Slot, bNew, true); }

bool UKDSession::OpenToFriends()
{
	UWorld* W = GetWorld();
	if (!W || W->GetNetMode() != NM_Standalone) { return false; }
	FURL U = W->URL;
	U.AddOption(TEXT("listen"));
	if (!W->Listen(U)) { return false; }
	Advertise();
	return true;
}

FOnlineSessionSettings UKDSession::MakeSettings() const
{
	const UWorld* W = GetWorld();
	const AKDGameState* GS = W ? W->GetGameState<AKDGameState>() : nullptr;
	const bool bSteam = IsSteam();
	FOnlineSessionSettings S;
	S.NumPublicConnections = MaxPlayers;
	S.bIsLANMatch = !bSteam;
	S.bShouldAdvertise = true;
	S.bAllowJoinInProgress = true;
	S.bAllowInvites = true;
	S.bUsesPresence = S.bUseLobbiesIfAvailable = S.bAllowJoinViaPresence = bSteam;
	const APlayerState* Host = GS && GS->PlayerArray.Num() ? GS->PlayerArray[0].Get() : nullptr;
	const FString World = !GS ? FString() : FString::Printf(TEXT("%d. gün%s"), GS->GetClock().Day, GS->bLobby ? TEXT(", bekleme odasında") : TEXT(""));
	S.Set(KeyOwner, Host ? Host->GetPlayerName() : PlayerName, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	S.Set(KeyWorld, World, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	S.Set(KeyPlayers, GS ? GS->PlayerArray.Num() : 1, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	return S;
}

void UKDSession::Advertise()
{
	const IOnlineSessionPtr S = Sessions();
	if (!S) { UE_LOG(LogTemp, Warning, TEXT("OTURUM duyurulamadi: cevrimici arayuz yok. Adresle katilma calisir.")); return; }
	if (S->GetNamedSession(NAME_GameSession)) { RefreshAdvert(); return; }
	const bool bOk = S->CreateSession(0, NAME_GameSession, MakeSettings());
	UE_LOG(LogTemp, Display, TEXT("OTURUM %s"), bOk ? TEXT("duyuruldu") : TEXT("DUYURULAMADI"));
}

void UKDSession::RefreshAdvert()
{
	const IOnlineSessionPtr S = Sessions();
	if (!S || !S->GetNamedSession(NAME_GameSession)) { return; }
	FOnlineSessionSettings New = MakeSettings();
	S->UpdateSession(NAME_GameSession, New, true);
}

void UKDSession::CloseSession()
{
	const IOnlineSessionPtr S = Sessions();
	if (S && S->GetNamedSession(NAME_GameSession)) { S->DestroySession(NAME_GameSession); }
}

// --- Bulma ve katilma

void UKDSession::Find()
{
	const IOnlineSessionPtr S = Sessions();
	if (!S || bFinding) { return; }
	bFinding = true;
	Search = MakeShared<FOnlineSessionSearch>();
	Search->bIsLanQuery = !IsSteam();
	Search->MaxSearchResults = 50;
	Search->PingBucketSize = 400;
	Search->TimeoutInSeconds = 5.f;
	if (IsSteam()) { Search->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals); }
	FindHandle = S->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &UKDSession::OnFound));
	if (!S->FindSessions(0, Search.ToSharedRef())) { OnFound(false); }
}

void UKDSession::OnFound(bool bOk)
{
	if (const IOnlineSessionPtr S = Sessions()) { S->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle); }
	bFinding = false;
	++FoundSerial;
	Found.Reset();
	Results.Reset();
	if (!Search) { return; }
	// Ayni deneme numarasini kullanan baska oyunlar elenir.
	Search->SearchResults.RemoveAll([](const FOnlineSessionSearchResult& R) { FString T; return !R.IsValid() || !R.Session.SessionSettings.Get(KeyOwner, T); });
	Results = Search->SearchResults;
	for (const FOnlineSessionSearchResult& R : Results)
	{
		FFound& F = Found.AddDefaulted_GetRef();
		R.Session.SessionSettings.Get(KeyOwner, F.Owner);
		R.Session.SessionSettings.Get(KeyWorld, F.World);
		R.Session.SessionSettings.Get(KeyPlayers, F.Players);
		F.Ping = R.PingInMs;
	}
	UE_LOG(LogTemp, Display, TEXT("OTURUM arama bitti: %d oyun"), Found.Num());
}

void UKDSession::Join(int32 Index) { if (Results.IsValidIndex(Index)) { JoinResult(FOnlineSessionSearchResult(Results[Index])); } }

void UKDSession::JoinResult(const FOnlineSessionSearchResult& Result)
{
	const IOnlineSessionPtr S = Sessions();
	if (!S) { return; }
	CloseSession();
	S->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
	JoinHandle = S->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &UKDSession::OnJoined));
	Notice = TEXT("Bağlanılıyor...");
	if (!S->JoinSession(0, NAME_GameSession, Result)) { Notice = TEXT("Oyuna katılınamadı. Listeyi yenileyip yeniden dene."); }
}

void UKDSession::OnJoined(FName Name, EOnJoinSessionCompleteResult::Type Result)
{
	const IOnlineSessionPtr S = Sessions();
	FString Address;
	if (S) { S->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle); }
	if (!S || Result != EOnJoinSessionCompleteResult::Success || !S->GetResolvedConnectString(NAME_GameSession, Address))
	{
		Notice = Result == EOnJoinSessionCompleteResult::SessionIsFull ? TEXT("Oda dolu: en fazla 4 oyuncu.") : TEXT("Oyuna katılınamadı. Listeyi yenileyip yeniden dene.");
		return;
	}
	Travel(Address);
}

void UKDSession::JoinAddress(const FString& Address)
{
	FString A;
	for (const TCHAR C : Address) { if (FChar::IsAlnum(C) || C == TEXT('.') || C == TEXT(':') || C == TEXT('-')) { A.AppendChar(C); } }
	if (A.IsEmpty()) { Notice = TEXT("Kuran kişinin adresini yaz. Örnek: 192.168.1.20"); return; }
	CloseSession();
	Travel(A);
}

void UKDSession::Travel(const FString& Address)
{
	bLeaving = false;
	LastAddress = Address;
	GConfig->SetString(Section, TEXT("LastAddress"), *LastAddress, GGameUserSettingsIni);
	SaveSettings();
	Notice = TEXT("Bağlanılıyor...");
	GEngine->SetClientTravel(GetWorld(), *Address, TRAVEL_Absolute);
}

// --- Davet

void UKDSession::OnInvite(bool bOk, int32 User, FUniqueNetIdPtr Id, const FOnlineSessionSearchResult& Result)
{
	if (!bOk || !Result.IsValid()) { Notice = TEXT("Davet geçersiz ya da oyun kapanmış."); return; }
	if (AKDGameMode* GM = GetWorld()->GetAuthGameMode<AKDGameMode>()) { GM->SaveGame(); }
	JoinResult(Result);
}

void UKDSession::ReadFriends(TFunction<void()> Then)
{
	Friends.Reset();
	const IOnlineSubsystem* O = Online::GetSubsystem(GetWorld());
	const IOnlineFriendsPtr F = O ? O->GetFriendsInterface() : nullptr;
	if (!F) { Then(); return; }
	TWeakObjectPtr<UKDSession> W(this);
	F->ReadFriendsList(0, FriendList, FOnReadFriendsListComplete::CreateLambda([W, F, Then](int32, bool bOk, const FString&, const FString&)
	{
		TArray<TSharedRef<FOnlineFriend>> All;
		if (!W.IsValid()) { return; }
		if (bOk) { F->GetFriendsList(0, FriendList, All); }
		for (const TSharedRef<FOnlineFriend>& X : All) { if (X->GetPresence().bIsOnline) { W->Friends.Add({ X->GetDisplayName(), X->GetUserId() }); } }
		Then();
	}));
}

bool UKDSession::Invite(int32 Index)
{
	const IOnlineSessionPtr S = Sessions();
	return S && Friends.IsValidIndex(Index) && Friends[Index].Id.IsValid() && S->SendSessionInviteToFriend(0, NAME_GameSession, *Friends[Index].Id);
}

FString UKDSession::LocalAddress() const
{
	ISocketSubsystem* K = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	bool bAll = false;
	TSharedPtr<FInternetAddr> A;
	if (K) { A = K->GetLocalHostAddr(*GLog, bAll); }
	return A ? A->ToString(false) : FString(TEXT("bulunamadı"));
}

// --- Ayrilma ve kopma

void UKDSession::Leave(bool bQuit)
{
	UWorld* W = GetWorld();
	if (!W || bLeaving) { return; }
	Notice.Reset();
	bLeaving = true;
	bQuitAfter = bQuit;
	bool bGuests = false;
	if (AKDGameMode* GM = W->GetAuthGameMode<AKDGameMode>())
	{
		// Son durum burada yazilir. Harita kapanirken oyuncular dagilmis olur, o yuzden ikinci kez yazilmaz.
		GM->SaveGame();
		GM->bSaving = false;
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It) { AKDPlayerController* PC = Cast<AKDPlayerController>(It->Get()); if (PC && !PC->IsLocalController()) { PC->ClientHostLeft(); bGuests = true; } }
	}
	if (!bGuests) { GoToMenu(); return; }
	// Haberin konuklara ulasmasi icin kisa bir sure.
	W->GetTimerManager().SetTimer(LeaveTimer, [this]() { GoToMenu(); }, 0.7f, false);
}

void UKDSession::GoToMenu(const FString& Why)
{
	if (!Why.IsEmpty()) { Notice = Why; }
	// Bundan sonra gelen kopma haberi bilerek ayrilmanin sonucudur.
	bLeaving = true;
	CloseSession();
	if (bQuitAfter) { UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); return; }
	const UGameMapsSettings* M = GetDefault<UGameMapsSettings>();
	GEngine->SetClientTravel(GetWorld(), *(UGameMapsSettings::GetGameDefaultMap() + M->LocalMapOptions), TRAVEL_Absolute);
}

void UKDSession::OnNetFailure(UWorld* W, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Text)
{
	// Kurandaki kopma bir konugun gidisidir, kuran oynamaya devam eder.
	if (Driver && Driver->GetNetMode() != NM_Client && Type != ENetworkFailure::NetDriverListenFailure) { return; }
	if (W && W->GetGameInstance() != GetGameInstance()) { return; }
	UE_LOG(LogTemp, Display, TEXT("OTURUM koptu: %s %s"), ENetworkFailure::ToString(Type), *Text);
	CloseSession();
	if (bLeaving) { return; }
	switch (Type)
	{
	case ENetworkFailure::ConnectionLost:
	case ENetworkFailure::ConnectionTimeout: Notice = TEXT("Bağlantı koptu. Yerin ve paran kuranın oyununda duruyor, yeniden bağlanabilirsin."); break;
	case ENetworkFailure::PendingConnectionFailure:
	case ENetworkFailure::FailureReceived: Notice = Text.Contains(TEXT("Oda dolu")) ? TEXT("Oda dolu: en fazla 4 oyuncu.") : TEXT("Oyuna ulaşılamadı. Kuran kişinin oyunu açık mı, adres doğru mu?"); break;
	case ENetworkFailure::OutdatedClient:
	case ENetworkFailure::OutdatedServer: Notice = TEXT("Oyun sürümleriniz farklı."); break;
	case ENetworkFailure::NetDriverListenFailure: Notice = TEXT("Ortak oyun açılamadı. Bu bilgisayarda başka bir ortak oyun açık olabilir."); break;
	default: Notice = TEXT("Bağlantı hatası. Yeniden dene."); break;
	}
}

void UKDSession::OnTravelFailure(UWorld* W, ETravelFailure::Type Type, const FString& Text)
{
	if (W && W->GetGameInstance() != GetGameInstance()) { return; }
	UE_LOG(LogTemp, Warning, TEXT("OTURUM gecis hatasi: %s %s"), ETravelFailure::ToString(Type), *Text);
	if (Notice.IsEmpty() || Notice.StartsWith(TEXT("Bağlanılıyor"))) { Notice = TEXT("Oyuna geçilemedi. Yeniden dene."); }
}
