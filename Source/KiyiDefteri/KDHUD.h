#pragma once
#include "GameFramework/HUD.h"
#include "Widgets/SWidget.h"
#include "KDProps.h"
#include "KDRoutes.h"
#include "KDHUD.generated.h"


/** Ekran: durum, gorev, etkilesim yazisi, mesaj ve secenekli pencere (konusma, aski, defter, menu). */
UCLASS()
class AKDHUD : public AHUD
{
	GENERATED_BODY()
public:
	AKDHUD();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	struct FRow { TFunction<FString()> Text; TFunction<void()> Do; };
	bool IsPanelOpen() const { return Panel.IsValid(); }
	void ClosePanel();
	void Pick(int32 Index);
	int32 NumRows() const { return Rows.Num(); }
	FString RowText(int32 i) const { return Rows.IsValidIndex(i) ? Rows[i].Text() : FString(); }

	void Tell(const FString& Text);
	void OpenTalk(class AKDNpc* F, const FString& Line, const TArray<int32>& Ids, const TArray<FString>& Texts);
	void CloseTalk(const AKDNpc* F);
	const AActor* GetTalkPartner() const;
	void OpenWardrobe();
	void OpenNaming();
	void OpenBook(bool bBusiness);
	/** Isletme yonetim ekraninin bir bolumu. */
	void OpenBusiness(int32 Tab);
	void OpenStation(class AKDStation* S);
	void OpenStock(class AKDStock* S);
	void OpenPatrol(class AKDPatrol* G);
	void OpenRepair(class AKDRepair* R);
	/** Kendi Widget Blueprint ekranini baglamak icin, bos ise C++ ekrani. */
	UPROPERTY(Config) TSoftClassPtr<class UKDBizWidget> BizScreen;
	virtual void ToggleMenu();
	/** Oyuncu listesi, hazir durumu, baglanti ve oturum islemleri. Bekleme odasi da bu penceredir. */
	void OpenPlayers();
	void OpenInvite();
	void OpenPicture();
	void OpenCamera();
	/** Sinematik gorunum: yazilar gizlenir, alan derinligi ve kenar kararmasi acilir. */
	void ToggleCinema();
	void TogglePockets() { bPockets = !bPockets; }
	void SetPlain(bool b) { if (Root) { Root->SetVisibility(b ? EVisibility::Collapsed : EVisibility::HitTestInvisible); } }
	void ToggleStopwatch() { bStopwatch = !bStopwatch; }

protected:
	void OpenPanel(const FString& Title, TFunction<FString()> Body, TArray<FRow> NewRows, TFunction<void()> OnClose, bool bNameBox = false);
	void ShowPanel(TSharedRef<SWidget> Content, TArray<FRow> NewRows, TFunction<void()> OnClose);
	void TickLive();
	FString NextStep() const;
	class AKDCharacter* Me() const;
	FString StatusText() const;
	FString TaskText() const;
	FString PromptText() const;
	/** Yakinda konusan NPC'nin son sozu. */
	FString SpeechText() const;
	FString PeopleText() const;
	FString WalkText() const;
	FString PlayersText() const;
	/** Baglanti zayiflayinca gorunur. */
public:
	FString LinkText() const;
protected:
	void TickStopwatch();

	TSharedPtr<SWidget> Root, Panel;
	TSharedPtr<class SEditableTextBox> NameBox;
	friend class AKDSessionTester;
	TArray<FRow> Rows;
	TFunction<void()> Closing;
	FString Message;
	double MessageUntil = 0.0;
	float LabelDelay = 0.f;
	TWeakObjectPtr<AActor> LastFocus;
	TWeakObjectPtr<AKDNpc> TalkNpc;
	/** Acik isletme bolumu (-1 yok) ve acik masa. Durum degisince ekran yenilenir. */
	UPROPERTY() TObjectPtr<class UKDBizWidget> BizWidget;
	int32 BizTab = -1, LiveKey = 0;
	TWeakObjectPtr<class AKDStation> OpenAt;
	TWeakObjectPtr<class AKDRepair> RepairAt;
	int32 LastMoney = -1;
	bool bPockets = false, bStopwatch = false;
	bool bPlayersOpen = false, bLobbyShown = false;

	TArray<FKDRoute> Routes;
	FName LastId, NearId;
	FText LastLabel;
	bool bInside = false, bWasLoaded = false;
	double LeftAt = 0.0, EnteredAt = 0.0;
	FString Result;
};
