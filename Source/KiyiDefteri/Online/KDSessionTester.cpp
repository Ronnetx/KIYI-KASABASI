#include "Online/KDSessionTester.h"
#include "KDCharacter.h"
#include "KDGameMode.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "KDProps.h"
#include "KDRules.h"
#include "KDSave.h"
#include "Online/KDMenu.h"
#include "Online/KDSession.h"
#include "Online/KDTeam.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Widgets/Input/SEditableTextBox.h"

static UObject* LastGuest = nullptr; // Yalnizca karsilastirma icin, hic okunmaz.

AKDSessionTester::AKDSessionTester() { PrimaryActorTick.bCanEverTick = true; FParse::Value(FCommandLine::Get(), TEXT("OturumTest="), Role); }
bool AKDSessionTester::IsWanted() { FString R; return FParse::Value(FCommandLine::Get(), TEXT("OturumTest="), R); }

AKDHUD* AKDSessionTester::Hud() const { const APlayerController* PC = GetWorld()->GetFirstPlayerController(); return PC ? Cast<AKDHUD>(PC->GetHUD()) : nullptr; }
AKDGameState* AKDSessionTester::State() const { return GetWorld()->GetGameState<AKDGameState>(); }
AKDPlayerState* AKDSessionTester::Mine() const { const APlayerController* PC = GetWorld()->GetFirstPlayerController(); return PC ? PC->GetPlayerState<AKDPlayerState>() : nullptr; }
AKDPlayerState* AKDSessionTester::Named(const TCHAR* Name) const { if (State()) { for (APlayerState* P : State()->PlayerArray) { if (P && P->GetPlayerName() == Name) { return Cast<AKDPlayerState>(P); } } } return nullptr; }
bool AKDSessionTester::InMenu() const { return Cast<AKDMenuHUD>(Hud()) != nullptr; }
bool AKDSessionTester::InGame() const { const APlayerController* PC = GetWorld()->GetFirstPlayerController(); return Hud() && !InMenu() && State() && Mine() && PC->GetPawn(); }
double AKDSessionTester::Age() const { return FPlatformTime::Seconds() - UKDSession::Get(this)->TestSince; }
bool AKDSessionTester::Has(const TCHAR* Part) const { const AKDHUD* H = Hud(); if (H && H->IsPanelOpen()) { for (int32 i = 0; i < H->NumRows(); ++i) { if (H->RowText(i).Contains(Part)) { return true; } } } return false; }
bool AKDSessionTester::Pick(const TCHAR* Part) { AKDHUD* H = Hud(); if (H && H->IsPanelOpen()) { for (int32 i = 0; i < H->NumRows(); ++i) { if (H->RowText(i).Contains(Part)) { H->Pick(i); return true; } } } return false; }

void AKDSessionTester::Shot(const TCHAR* Name, float Wait)
{
	const FString File = FPaths::ProjectSavedDir() / TEXT("Shots") / FString(Name) + TEXT(".png");
	Add(FString(TEXT("goruntu ")) + Name, []() {}, [this, File, Wait]() { if (Age() > Wait && !bShot) { bShot = true; FScreenshotRequest::RequestScreenshot(File, true, false); } return Age() > Wait + 0.6; }, Wait + 5.f);
}

void AKDSessionTester::Build()
{
	auto None = []() {};
	Add(TEXT("menu acik, saat duruyor"), None, [this]() { return InMenu() && Has(TEXT("Tek oyunculu")) && Has(TEXT("Oyuna katıl")) && Has(TEXT("Kayıt yükle")); }, 60.f);
	auto HostNew = [=, this]()
	{
		Add(TEXT("ortak oyun kur"), [this]() { Pick(TEXT("Ortak oyun kur")); }, [this]() { return Has(TEXT("Kayıt 1")); });
		Add(TEXT("kayit yeri secilir, oyun acilir"), [this]() { Pick(TEXT("Kayıt 1")); }, [this]() { if (InMenu()) { Pick(TEXT("Baştan başla")); } return InGame() && State()->bLobby && GetNetMode() == NM_ListenServer; }, 60.f);
		Add(TEXT("bekleme odasi acilir, saat durur"), None, [this]() { return Age() > 1.0 && Has(TEXT("Hazır ol")) && Has(TEXT("şimdi başlat")) && State()->GetClock().Minute < FKDClock::DayStart + 0.1f; });
	};
	if (Role == TEXT("Resim"))
	{
		Shot(TEXT("oturum_menu"), 8.f);
		Add(TEXT("katil sayfasi"), [this]() { Pick(TEXT("Oyuna katıl")); }, [this]() { return Has(TEXT("adrese bağlan")) && Age() > 6.0; });
		Shot(TEXT("oturum_katil"), 1.f);
		Add(TEXT("geri"), [this]() { Pick(TEXT("Geri")); }, [this]() { return Has(TEXT("Ortak oyun kur")); });
		HostNew();
		Shot(TEXT("oturum_bekleme"), 6.f);
		Add(TEXT("davet"), [this]() { Pick(TEXT("davet et")); }, [this]() { return Has(TEXT("Geri")); });
		Shot(TEXT("oturum_davet"), 1.f);
		Add(TEXT("baslat"), [this]() { Pick(TEXT("Geri")); Pick(TEXT("şimdi başlat")); }, [this]() { return !State()->bLobby && !Hud()->IsPanelOpen(); });
		Add(TEXT("yukleme alani"), [this]() { FKDClock C; C.Minute = 600.f; State()->SetClock(C); AKDCharacter* P = Cast<AKDCharacter>(Mine()->GetPawn()); State()->Team->bActive = true; State()->Team->Target = 2; int32 N = 0; for (TActorIterator<AKDCrate> It(GetWorld()); It && N < 3; ++It) { if (It->Letter < 4) { It->SetSealed(true); It->PutOn(*State()->Team->Dock(), N++); } } P->ServerDevPlace(State()->Team->Dock()->GetActorLocation() + FVector(-380, 60, 95), -9.f); }, [this]() { return Age() > 2.0; });
		Shot(TEXT("oturum_yukleme"), 4.f);
	}
	else if (Role == TEXT("Kuran"))
	{
		HostNew();
		Add(TEXT("tek kisi hazir olunca oyun baslamaz"), [this]() { Pick(TEXT("Hazır ol")); }, [this]() { return Mine()->bReady && State()->bLobby && Age() > 1.5; });
		Add(TEXT("konuk katilir"), None, [this]() { return State()->PlayerArray.Num() == 2 && Named(TEXT("Konuk")); }, 90.f);
		Add(TEXT("ikisi de hazir: oyun baslar, liste kapanir"), None, [this]() { return !State()->bLobby && !Hud()->IsPanelOpen(); }, 30.f);
		Add(TEXT("iki kisilik sevkiyat baslar"), [this]()
		{
			FKDClock C; C.Minute = 540.f; State()->SetClock(C);
			AKDPlayerState* K = Named(TEXT("Konuk")); if (!K) { return; } K->Edit().Money = 123;
			AKDCharacter* P = Cast<AKDCharacter>(Mine()->GetPawn());
			for (TActorIterator<AKDBench> It(GetWorld()); It; ++It) { if (!It->bBusiness) { P->ServerDevPlace(It->GetActorTransform().TransformPosition(FVector(95, 0, 93)), 0.f); It->Use(*P); } }
			P->SendTeam(EKDTeamCmd::Baslat);
		}, [this]() { return State()->Team->bActive && State()->Team->Target == 4; });
		Add(TEXT("konuk ayrilinca gorev kucultulur, kilitlenmez"), None, [this]() { return State()->PlayerArray.Num() == 1 && State()->Team->bActive && State()->Team->Target == 2; }, 60.f);
		Add(TEXT("o yokken gun degisir"), [this]() { FKDClock C; C.Day = 2; State()->SetClock(C); }, [this]() { return State()->Team->DoneDay == 1 && !State()->Team->bActive; });
		Add(TEXT("suren oyuna geri doner: parasi durur, uyumus sayilir"), None, [this]() { const AKDPlayerState* K = Named(TEXT("Konuk")); if (!K || !K->GetPawn()) { return false; } LastGuest = const_cast<AKDPlayerState*>(K); return K->Get().Money == 123 && FMath::IsNearlyEqual(K->Get().Morning, UKDRules::Get().MorningEnergy(UKDRules::Get().BedOpens), 1.f); }, 60.f);
		Add(TEXT("baglantisi kopan, zaman asimi dolmadan yerini geri alir"), None, [this]() { const AKDPlayerState* K = Named(TEXT("Konuk")); return K && K != LastGuest && K->GetPawn() && K->Get().Money == 123 && State()->PlayerArray.Num() == 2; }, 90.f);
		Add(TEXT("donen birkac saniye oynar"), None, [this]() { return Age() > 5.0; });
		Add(TEXT("ev sahibi ayrilir"), [this]() { if (Hud()->IsPanelOpen()) { Hud()->ClosePanel(); } Hud()->ToggleMenu(); Pick(TEXT("Ana menüye dön")); }, [this]() { return InMenu() && Has(TEXT("Kayıt yükle")); }, 30.f);
		Add(TEXT("kayit listede"), [this]() { Pick(TEXT("Kayıt yükle")); }, [this]() { return Has(TEXT("Kayıt 1: 2. gün")) && Has(TEXT("Konuk")); });
		Add(TEXT("kayittan tek basina acilir"), [this]() { Pick(TEXT("Kayıt 1")); Pick(TEXT("Tek başına aç")); }, [this]() { return InGame() && GetNetMode() == NM_Standalone && !State()->bLobby && State()->GetClock().Day == 2 && State()->Team->DoneDay == 1; }, 60.f);
		Add(TEXT("konugun kaydi dunyada duruyor"), None, [this]() { const UKDSave* S = Cast<UKDSave>(UGameplayStatics::LoadGameFromSlot(AKDMenuHUD::SlotName(0), 0)); const FKDRecord* R = S ? S->Players.FindByPredicate([](const FKDRecord& X) { return X.Name == TEXT("Konuk"); }) : nullptr; return R && R->Money == 123 && R->Id == TEXT("KONUKTEST"); });
		Add(TEXT("suren oyun arkadaslara acilir"), [this]() { Hud()->OpenPlayers(); Pick(TEXT("arkadaşlara aç")); }, [this]() { return GetNetMode() == NM_ListenServer && Has(TEXT("Geri")); });
	}
	else if (Role == TEXT("Konuk"))
	{
		Add(TEXT("katil sayfasi"), [this]() { Pick(TEXT("Oyuna katıl")); }, [this]() { return Has(TEXT("Yazdığım adrese")); });
		Add(TEXT("yerel agda oyun listede gorunur"), None, [this]() { if (!UKDSession::Get(this)->IsFinding() && !Has(TEXT("Kuran:"))) { Pick(TEXT("Listeyi yenile")); } return Has(TEXT("Kuran:")); }, 75.f);
		Add(TEXT("listeden ya da adresle katilir"), [this]() { if (!Pick(TEXT("Kuran:"))) { Hud()->NameBox->SetText(FText::FromString(TEXT("127.0.0.1"))); Pick(TEXT("Yazdığım adrese")); } }, [this]() { return InGame() && State()->PlayerArray.Num() == 2 && State()->bLobby; }, 60.f);
		Add(TEXT("oyuncu listesi iki kisiyi gosterir"), None, [this]() { return Has(TEXT("Hazır ol")) && !Has(TEXT("şimdi başlat")) && Named(TEXT("Kuran")) && Named(TEXT("Kuran"))->bReady; });
		Add(TEXT("hazir olur, oyun baslar"), [this]() { Pick(TEXT("Hazır ol")); }, [this]() { return !State()->bLobby; });
		Add(TEXT("ortak gorev ve kendi parasi gorunur"), None, [this]() { return State()->Team->bActive && State()->Team->Target == 4 && Mine()->Get().Money == 123; }, 20.f);
		Add(TEXT("oturumdan ayrilir"), [this]() { Hud()->OpenPlayers(); Pick(TEXT("Oturumdan ayrıl")); }, [this]() { return InMenu() && Has(TEXT("yeniden bağlan")); }, 30.f);
		Add(TEXT("bir sure disarida kalir"), None, [this]() { return Age() > 5.0; });
		Add(TEXT("yeniden baglanir, bekleme odasina ugramaz"), [this]() { Pick(TEXT("yeniden bağlan")); }, [this]() { return InGame() && !State()->bLobby && State()->GetClock().Day == 2 && Mine()->Get().Money == 123; }, 60.f);
		Add(TEXT("oynar, sonra elektrik kesilir gibi kapanir"), None, [this]() { return Age() > 3.0; });
	}
	else if (Role == TEXT("Donen"))
	{
		Steps.Reset();
		Add(TEXT("guncel dunyayi alir"), None, [this]() { return InGame() && State()->PlayerArray.Num() == 2 && State()->GetClock().Day == 2 && Mine()->Get().Money == 123 && Mine()->GetPlayerName() == TEXT("Konuk"); }, 60.f);
		Add(TEXT("ev sahibi gidince menuye doner ve nedenini gorur"), None, [this]() { return InMenu() && UKDSession::Get(this)->Notice.Contains(TEXT("Ev sahibi oyunu kapattı")); }, 60.f);
	}
	else if (Role == TEXT("Fazla"))
	{
		Steps.Reset();
		Add(TEXT("besinci oyuncu geri cevrilir ve nedenini gorur"), None, [this]() { return InMenu() && UKDSession::Get(this)->Notice.Contains(TEXT("Oda dolu")); }, 90.f);
	}
}

void AKDSessionTester::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UKDSession* S = UKDSession::Get(this);
	if (!S) { return; }
	if (Steps.IsEmpty()) { Build(); }
	if (S->TestStage >= Steps.Num())
	{
		UE_LOG(LogTemp, Display, TEXT("OYUN SONUC oturum %s: %d adim, %d hata"), *Role, Steps.Num(), S->TestFails);
		SetActorTickEnabled(false);
		GLog->Flush();
		FPlatformMisc::RequestExitWithStatus(true, S->TestFails ? 1 : 0);
		return;
	}
	const FStep& X = Steps[S->TestStage];
	if (!S->bTestBegun) { S->bTestBegun = true; S->TestSince = FPlatformTime::Seconds(); X.Begin(); return; }
	const bool bDone = X.Done();
	if (!bDone && Age() < X.Limit) { return; }
	S->TestFails += bDone ? 0 : 1;
	UE_LOG(LogTemp, Display, TEXT("OYUN %s | %s | %.1f sn | haber: %s"), bDone ? TEXT("TAMAM") : TEXT("HATA"), *X.Name, Age(), *S->Notice);
	++S->TestStage;
	S->bTestBegun = false;
	bShot = false;
	if (S->TestFails >= 4) { S->TestStage = Steps.Num(); }
}
