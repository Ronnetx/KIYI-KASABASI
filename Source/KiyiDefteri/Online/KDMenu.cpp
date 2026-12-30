#include "Online/KDMenu.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "KDSave.h"
#include "Online/KDPlayerController.h"
#include "Online/KDSession.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

AKDMenuMode::AKDMenuMode()
{
	DefaultPawnClass = nullptr;
	SpectatorClass = nullptr;
	GameStateClass = AKDGameState::StaticClass();
	PlayerStateClass = AKDPlayerState::StaticClass();
	PlayerControllerClass = AKDPlayerController::StaticClass();
	HUDClass = AKDMenuHUD::StaticClass();
}

void AKDMenuMode::BeginPlay()
{
	Super::BeginPlay();
	// Arka plan: yagmurlu aksam carsisi.
	AKDGameState* GS = GetGameState<AKDGameState>();
	FKDClock C; C.Day = 2; C.Minute = 1139.f;
	GS->SetClock(C);
	GS->bClockPaused = true;
	GS->ForcedState = TEXT("hafif");
	GS->SnapWeather(1.f);
}

// --- Ekran

FString AKDMenuHUD::SlotName(int32 i)
{
	FString Base = TEXT("Kiyi");
	FParse::Value(FCommandLine::Get(), TEXT("Kayit="), Base);
	return i == 0 ? Base : FString::Printf(TEXT("%s%d"), *Base, i + 1);
}

bool AKDMenuHUD::HasSave(int32 i) { return UGameplayStatics::DoesSaveGameExist(SlotName(i), 0); }

FString AKDMenuHUD::SlotText(int32 i)
{
	if (!HasSave(i)) { return FString::Printf(TEXT("Kayıt %d: boş"), i + 1); }
	const UKDSave* S = Cast<UKDSave>(UGameplayStatics::LoadGameFromSlot(SlotName(i), 0));
	if (!S) { return FString::Printf(TEXT("Kayıt %d: okunamıyor, yedeği açılacak"), i + 1); }
	FString Names;
	for (const FKDRecord& R : S->Players) { Names += (Names.IsEmpty() ? TEXT("") : TEXT(", ")) + R.Name; }
	return FString::Printf(TEXT("Kayıt %d: %d. gün, %s%s"), i + 1, S->Day, *Names, S->bLeased ? *(TEXT(" · ") + (S->BusinessName.IsEmpty() ? FString(TEXT("Depo 7")) : S->BusinessName)) : TEXT(""));
}

AKDHUD::FRow AKDMenuHUD::Row(const FString& Text, TFunction<void(AKDMenuHUD&)> Do)
{
	TWeakObjectPtr<AKDMenuHUD> W(this);
	return { [Text]() { return Text; }, [W, Do]() { if (W.IsValid()) { Do(*W); } } };
}

FString AKDMenuHUD::Note() const { const UKDSession* S = UKDSession::Get(this); return S ? S->Notice : FString(); }

void AKDMenuHUD::BeginPlay()
{
	Super::BeginPlay();
	SetPlain(true);
	if (!PlayerOwner) { return; }
	ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(FVector(5200, -3440, 172), FRotator(3, 8, 0));
	Cam->GetCameraComponent()->bConstrainAspectRatio = false;
	PlayerOwner->bAutoManageActiveCameraTarget = false;
	PlayerOwner->SetViewTarget(Cam);
	EnableInput(PlayerOwner);
	const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 i = 0; i < 9; ++i) { FInputKeyBinding B(FInputChord(Digits[i]), IE_Pressed); B.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this, i]() { Pick(i); }); InputComponent->KeyBindings.Add(B); }
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AKDMenuHUD::OpenHome);
	if (UGameViewportClient* V = GetWorld()->GetGameViewport())
	{
		const FLinearColor Cream(FColor::FromHex(TEXT("F2E6CF")));
		Title = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 70, 0, 0)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Text(FText::FromString(TEXT("KIYI DEFTERİ"))).Font(FCoreStyle::GetDefaultFontStyle("Bold", 46)).ColorAndOpacity(Cream).ShadowOffset(FVector2D(2, 2)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f)) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Text(FText::FromString(TEXT("Kıyı Şehri, Eski Rıhtım · 1-4 oyuncu"))).Font(FCoreStyle::GetDefaultFontStyle("Regular", 16)).ColorAndOpacity(Cream).ShadowOffset(FVector2D(1, 1)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f)) ]
		];
		V->AddViewportWidgetForPlayer(PlayerOwner->GetLocalPlayer(), Title.ToSharedRef(), 5);
	}
	OpenHome();
}

void AKDMenuHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	UGameViewportClient* V = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (V && Title) { V->RemoveViewportWidgetForPlayer(PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr, Title.ToSharedRef()); }
	Title.Reset();
	Super::EndPlay(Reason);
}

void AKDMenuHUD::OpenHome()
{
	bJoinPage = false;
	const UKDSession* S = UKDSession::Get(this);
	TArray<FRow> R;
	R.Add(Row(TEXT("Tek oyunculu oyna"), [](AKDMenuHUD& H) { H.OpenSlots(false); }));
	R.Add(Row(TEXT("Ortak oyun kur (en fazla 4 kişi)"), [](AKDMenuHUD& H) { H.OpenSlots(true); }));
	R.Add(Row(TEXT("Oyuna katıl"), [](AKDMenuHUD& H) { H.OpenJoin(); }));
	R.Add(Row(TEXT("Kayıt yükle"), [](AKDMenuHUD& H) { H.OpenLoad(); }));
	if (S && S->CanReconnect()) { R.Add(Row(FString::Printf(TEXT("Son oyuna yeniden bağlan (%s)"), *S->GetLastAddress()), [](AKDMenuHUD& H) { UKDSession::Get(&H)->Reconnect(); })); }
	R.Add(Row(FString::Printf(TEXT("Adın: %s"), S && !S->GetPlayerName().IsEmpty() ? *S->GetPlayerName() : TEXT("henüz yok, yazmak için tıkla")), [](AKDMenuHUD& H) { H.OpenName(); }));
	R.Add(Row(TEXT("Görüntü ayarları"), [](AKDMenuHUD& H) { H.OpenPicture(); }));
	R.Add(Row(TEXT("Oyundan çık"), [](AKDMenuHUD& H) { UKismetSystemLibrary::QuitGame(&H, H.PlayerOwner, EQuitPreference::Quit, false); }));
	TWeakObjectPtr<AKDMenuHUD> W(this);
	OpenPanel(TEXT("Ana menü"), [W]()
	{
		const FString N = W.IsValid() ? W->Note() : FString();
		const UKDSession* X = W.IsValid() ? UKDSession::Get(W.Get()) : nullptr;
		return N.IsEmpty() ? FString(X && X->IsSteam() ? TEXT("Bağlantı: Steam arkadaşları") : TEXT("Bağlantı: yerel ağ ve adres")) : N;
	}, MoveTemp(R), nullptr);
}

void AKDMenuHUD::Launch(int32 Index, bool bNew, bool bHost)
{
	UKDSession* S = UKDSession::Get(this);
	if (!S) { return; }
	if (bHost) { S->Host(SlotName(Index), bNew); } else { S->PlaySolo(SlotName(Index), bNew); }
}

void AKDMenuHUD::OpenSlots(bool bHost)
{
	TArray<FRow> R;
	for (int32 i = 0; i < 3; ++i) { R.Add(Row(SlotText(i), [i, bHost](AKDMenuHUD& H) { if (HasSave(i)) { H.OpenSlot(i, bHost); } else { H.Launch(i, true, bHost); } })); }
	R.Add(Row(TEXT("Geri"), [](AKDMenuHUD& H) { H.OpenHome(); }));
	OpenPanel(bHost ? TEXT("Ortak oyun kur") : TEXT("Tek oyunculu"), []() { return FString(TEXT("Kayıt yeri seç. Tek başına başlanan oyun sonradan arkadaşlara açılabilir.")); }, MoveTemp(R), nullptr);
}

void AKDMenuHUD::OpenSlot(int32 Index, bool bHost)
{
	TArray<FRow> R;
	R.Add(Row(TEXT("Devam et"), [Index, bHost](AKDMenuHUD& H) { H.Launch(Index, false, bHost); }));
	R.Add(Row(TEXT("Baştan başla (eski kayıt bir kez yedeklenir)"), [Index, bHost](AKDMenuHUD& H) { H.Launch(Index, true, bHost); }));
	R.Add(Row(TEXT("Geri"), [bHost](AKDMenuHUD& H) { H.OpenSlots(bHost); }));
	OpenPanel(SlotText(Index), []() { return FString(); }, MoveTemp(R), nullptr);
}

void AKDMenuHUD::OpenLoad()
{
	TArray<FRow> R;
	for (int32 i = 0; i < 3; ++i) { if (HasSave(i)) { R.Add(Row(SlotText(i), [i](AKDMenuHUD& H) { H.OpenLoadSlot(i); })); } }
	const bool bNone = R.IsEmpty();
	R.Add(Row(TEXT("Geri"), [](AKDMenuHUD& H) { H.OpenHome(); }));
	OpenPanel(TEXT("Kayıt yükle"), [bNone]() { return FString(bNone ? TEXT("Henüz kayıt yok.") : TEXT("Dünya ve oyuncuların kayıtları birliktedir. Ortak kayıt, kuran kişinin bilgisayarındadır.")); }, MoveTemp(R), nullptr);
}

void AKDMenuHUD::OpenLoadSlot(int32 Index)
{
	TArray<FRow> R;
	R.Add(Row(TEXT("Tek başına aç"), [Index](AKDMenuHUD& H) { H.Launch(Index, false, false); }));
	R.Add(Row(TEXT("Arkadaşlara açık aç"), [Index](AKDMenuHUD& H) { H.Launch(Index, false, true); }));
	R.Add(Row(TEXT("Geri"), [](AKDMenuHUD& H) { H.OpenLoad(); }));
	OpenPanel(SlotText(Index), []() { return FString(TEXT("Eski arkadaşların geri gelince kendi parası, işi ve görünüşüyle devam eder.")); }, MoveTemp(R), nullptr);
}

void AKDMenuHUD::OpenJoin()
{
	UKDSession* S = UKDSession::Get(this);
	if (!S) { return; }
	if (!bJoinPage) { S->Notice.Reset(); S->Find(); }
	const FString Typed = bJoinPage && NameBox ? NameBox->GetText().ToString() : FString();
	bJoinPage = true;
	ShownFound = S->FoundSerial;
	TArray<FRow> R;
	R.Add(Row(TEXT("Yazdığım adrese bağlan"), [](AKDMenuHUD& H) { if (H.NameBox) { UKDSession::Get(&H)->JoinAddress(H.NameBox->GetText().ToString()); } }));
	const TArray<UKDSession::FFound>& F = S->GetFound();
	for (int32 i = 0; i < FMath::Min(F.Num(), 5); ++i)
	{
		R.Add(Row(FString::Printf(TEXT("%s: %s  ·  %d/%d oyuncu"), *F[i].Owner, *F[i].World, F[i].Players, UKDSession::MaxPlayers), [i](AKDMenuHUD& H) { UKDSession::Get(&H)->Join(i); }));
	}
	R.Add(Row(TEXT("Listeyi yenile"), [](AKDMenuHUD& H) { UKDSession::Get(&H)->Find(); }));
	R.Add(Row(TEXT("Geri"), [](AKDMenuHUD& H) { H.OpenHome(); }));
	TWeakObjectPtr<AKDMenuHUD> W(this);
	OpenPanel(TEXT("Oyuna katıl"), [W]()
	{
		const UKDSession* X = W.IsValid() ? UKDSession::Get(W.Get()) : nullptr;
		if (!X) { return FString(); }
		if (!X->Notice.IsEmpty()) { return X->Notice; }
		return X->IsFinding() ? FString(TEXT("Oyunlar aranıyor...")) : X->GetFound().IsEmpty() ? FString(TEXT("Listede oyun yok. Kuran kişinin adresini yazabilirsin, örnek: 192.168.1.20")) : FString(TEXT("Bir oyun seç ya da adres yaz."));
	}, MoveTemp(R), nullptr, true);
	if (NameBox && !Typed.IsEmpty()) { NameBox->SetText(FText::FromString(Typed)); }
}

void AKDMenuHUD::OpenName()
{
	TArray<FRow> R;
	R.Add(Row(TEXT("Kaydet"), [](AKDMenuHUD& H) { if (H.NameBox) { UKDSession::Get(&H)->SetPlayerName(H.NameBox->GetText().ToString()); } H.OpenHome(); }));
	R.Add(Row(TEXT("Geri"), [](AKDMenuHUD& H) { H.OpenHome(); }));
	OpenPanel(TEXT("Adın"), []() { return FString(TEXT("En fazla 20 harf. Daha önce girdiğin bir dünyada oradaki adın korunur.")); }, MoveTemp(R), nullptr, true);
}

void AKDMenuHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UKDSession* S = UKDSession::Get(this);
	// Arama bitince liste yeniden kurulur, yazilan adres korunur.
	if (S && bJoinPage && IsPanelOpen() && S->FoundSerial != ShownFound) { OpenJoin(); }
	if (!IsPanelOpen()) { OpenHome(); }
}
