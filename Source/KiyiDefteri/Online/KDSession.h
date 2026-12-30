#pragma once
#include "OnlineSessionSettings.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetworkDelegates.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KDSession.generated.h"

/** Her baglantiya oyuncunun adini ve kalici kimligini ekler. */
UCLASS()
class UKDLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()
public:
	virtual FString GetGameLoginOptions() const override;
};

/** Oturumlar: kurma, bulma, katilma, davet, ayrilma, yeniden baglanma. Harita degisse de yasar.
 *  Altta motorun cevrimici arayuzu vardir: varsayilan yerel ag (Null), Oyna-Steam.bat ile Steam. */
UCLASS()
class UKDSession : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	static UKDSession* Get(const UObject* Context);

	static constexpr int32 MaxPlayers = 4;

	// --- Oyuncu
	const FString& GetPlayerName() const { return PlayerName; }
	void SetPlayerName(const FString& Name);
	/** Bu bilgisayarin kalici oyuncu numarasi. Yalnizca sunucuya gider, diger oyunculara gosterilmez. */
	const FString& GetPlayerId() const { return PlayerId; }
	static FString CleanName(const FString& Name);

	// --- Oyun baslatma. Slot: kayit dosyasinin adi.
	void PlaySolo(const FString& Slot, bool bNew);
	void Host(const FString& Slot, bool bNew);
	/** Suren tek kisilik oyunu arkadaslara acar. */
	bool OpenToFriends();
	/** Harita acilip dinlemeye baslayinca cagrilir: oturumu duyurur. */
	void Advertise();
	void RefreshAdvert();

	// --- Katilma
	struct FFound { FString Owner; FString World; int32 Players = 0; int32 Ping = 0; };
	void Find();
	bool IsFinding() const { return bFinding; }
	const TArray<FFound>& GetFound() const { return Found; }
	/** Her biten aramada artar: menu listeyi buna bakip yeniler. */
	int32 FoundSerial = 0;
	void Join(int32 Index);
	void JoinAddress(const FString& Address);
	bool CanReconnect() const { return !LastAddress.IsEmpty(); }
	const FString& GetLastAddress() const { return LastAddress; }
	void Reconnect() { JoinAddress(LastAddress); }

	// --- Davet
	bool IsSteam() const;
	struct FFriend { FString Name; FUniqueNetIdPtr Id; };
	void ReadFriends(TFunction<void()> Then);
	const TArray<FFriend>& GetFriends() const { return Friends; }
	bool Invite(int32 Index);
	/** Arkadasin yazacagi adres. */
	FString LocalAddress() const;

	/** Kaydeder, konuklara haber verir ve ana menuye doner. */
	void Leave(bool bQuit = false);
	void GoToMenu(const FString& Why = FString());
	bool IsLeaving() const { return bLeaving; }

	/** Ana menude gosterilen son haber: neden buradayiz. */
	FString Notice;
	/** Test: harita degisse de hangi adimda oldugunu bilir. */
	int32 TestStage = 0, TestFails = 0;
	bool bTestBegun = false;
	double TestSince = 0.0;

private:
	IOnlineSessionPtr Sessions() const;
	void Open(const FString& Slot, bool bNew, bool bListen);
	void Travel(const FString& Address);
	void SaveSettings() const;
	void CloseSession();
	FOnlineSessionSettings MakeSettings() const;
	void OnFound(bool bOk);
	void OnJoined(FName Name, EOnJoinSessionCompleteResult::Type Result);
	void OnInvite(bool bOk, int32 User, FUniqueNetIdPtr Id, const FOnlineSessionSearchResult& Result);
	void OnNetFailure(UWorld* W, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Text);
	void OnTravelFailure(UWorld* W, ETravelFailure::Type Type, const FString& Text);
	void JoinResult(const FOnlineSessionSearchResult& Result);

	FString PlayerName, PlayerId, LastAddress;
	TArray<FFound> Found;
	TArray<FFriend> Friends;
	TSharedPtr<FOnlineSessionSearch> Search;
	/** Ekrandaki listenin karsiligi: yeni arama surerken de eskisine katilinabilir. */
	TArray<FOnlineSessionSearchResult> Results;
	bool bFinding = false, bLeaving = false, bQuitAfter = false;
	FDelegateHandle FindHandle, JoinHandle, InviteHandle;
	FTimerHandle LeaveTimer;
};
