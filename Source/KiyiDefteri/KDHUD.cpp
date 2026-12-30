#include "KDHUD.h"
#include "Work/KDTrade.h"
#include "KDSound.h"
#include "Work/KDTrike.h"
#include "NPC/KDPatrol.h"
#include "Atmosphere/KDSettings.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "KDCharacter.h"
#include "Business/KDBizWidget.h"
#include "Business/KDBusiness.h"
#include "Business/KDEconomy.h"
#include "Business/KDStation.h"
#include "KDDevTester.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "KDRules.h"
#include "KDWeather.h"
#include "KDWorld.h"
#include "NPC/KDNpc.h"
#include "NPC/KDTalk.h"
#include "Online/KDPlayerController.h"
#include "Online/KDSession.h"
#include "Online/KDSessionTester.h"
#include "Online/KDTeam.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor Cream() { return FLinearColor(FColor::FromHex(TEXT("F2E6CF"))); }
	const FLinearColor Ink(0.01f, 0.02f, 0.03f, 0.74f);

	TSharedRef<STextBlock> Line(int32 Size, bool bBold, TFunction<FString()> Get, float Wrap = 0.f)
	{
		return SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size)).ColorAndOpacity(Cream()).WrapTextAt(Wrap)
			.Text_Lambda([Get]() { return FText::FromString(Get()); });
	}
	/** Metin bosken gizlenen kutu. */
	TSharedRef<SWidget> Card(int32 Size, bool bBold, TFunction<FString()> Get, float MaxWidth = 560.f)
	{
		return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink).Padding(FMargin(16.f, 10.f))
			.Visibility_Lambda([Get]() { return Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[ Line(Size, bBold, Get, MaxWidth) ];
	}
}

AKDHUD::AKDHUD() { PrimaryActorTick.bCanEverTick = true; }

AKDCharacter* AKDHUD::Me() const { return Cast<AKDCharacter>(GetOwningPawn()); }

void AKDHUD::BeginPlay()
{
	Super::BeginPlay();
	Routes = FKDRoute::Load();
	if (FApp::CanEverRender())
	{
		int32 Q = -1;
		if (FParse::Value(FCommandLine::Get(), TEXT("Kalite="), Q)) { UKDSettings::Get().Quality = FMath::Clamp(Q, 0, 3); }
		UKDSettings::Get().Apply();
	}
	FApp::SetVolumeMultiplier(FParse::Param(FCommandLine::Get(), TEXT("Sessiz")) ? 0.f : UKDSettings::Get().Volume / 100.f);
	GetWorld()->SpawnActor<AKDWeatherFx>();
#if !UE_BUILD_SHIPPING
	if (AKDDevTester::IsWanted()) { GetWorld()->SpawnActor<AKDDevTester>(); }
	if (AKDSessionTester::IsWanted()) { GetWorld()->SpawnActor<AKDSessionTester>(); }
#endif
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport) { return; }

	TWeakObjectPtr<AKDHUD> W(this);
	auto Ask = [W](FString (AKDHUD::*Fn)() const) { return TFunction<FString()>([W, Fn]() { return W.IsValid() ? (W.Get()->*Fn)() : FString(); }); };
	Root = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot()
		[
			// Uyurken ekran kararir, arkadaslarin beklendigi yazilir.
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0, 0, 0, 0.8f))
			.Visibility_Lambda([W]() { const AKDCharacter* C = W.IsValid() ? W->Me() : nullptr; return C && C->IsSleeping() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24.f)[ Card(17, true, Ask(&AKDHUD::StatusText)) ]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(24.f)[ Card(15, false, Ask(&AKDHUD::TaskText), 400.f) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(24.f)[ Card(15, true, Ask(&AKDHUD::LinkText)) ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24.f)[ Card(12, false, Ask(&AKDHUD::WalkText)) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[ SNew(STextBlock).Text(FText::FromString(TEXT("·"))).Font(FCoreStyle::GetDefaultFontStyle("Bold", 20)).ColorAndOpacity(Cream()) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 150)[ Card(16, true, Ask(&AKDHUD::PromptText)) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 214)[ Card(15, false, Ask(&AKDHUD::SpeechText), 760.f) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 76)
		[ Card(15, false, [W]() { return W.IsValid() && W->GetWorld()->GetTimeSeconds() < W->MessageUntil ? W->Message : FString(); }, 760.f) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(16.f)
		[ Card(11, false, []() { return FString(TEXT("WASD yürü · Shift koş · Boşluk zıpla · C çömel · E kullan · F bırak · V kamera · Tab üstün · Esc menü")); }, 900.f) ];
	Viewport->AddViewportWidgetForPlayer(PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr, Root.ToSharedRef(), 0);
}

void AKDHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	ULocalPlayer* LP = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
	if (Viewport && Root) { Viewport->RemoveViewportWidgetForPlayer(LP, Root.ToSharedRef()); }
	if (Viewport && Panel) { Viewport->RemoveViewportWidgetForPlayer(LP, Panel.ToSharedRef()); }
	Root.Reset(); Panel.Reset(); NameBox.Reset(); Rows.Reset();
	Super::EndPlay(Reason);
}

// --- Yazilar

FString AKDHUD::StatusText() const
{
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const AKDCharacter* C = Me();
	const AKDPlayerState* PS = C ? C->GetPlayerState<AKDPlayerState>() : nullptr;
	if (!GS || !PS) { return FString(); }
	const FKDClock K = GS->GetClock();
	const float E = PS->GetEnergy();
	return FString::Printf(TEXT("%d. gün, %s  %s  ·  %s  ·  %s\n%d lira  ·  Enerji %d (%s)"), K.Day, *K.DayText(), *K.TimeText(), *K.PhaseText(), *GS->GetWeather().Name, PS->Get().Money, FMath::RoundToInt(E), UKDRules::BandName(E));
}

FString AKDHUD::TaskText() const
{
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const AKDCharacter* C = Me();
	const AKDPlayerState* PS = C ? C->GetPlayerState<AKDPlayerState>() : nullptr;
	if (!GS || !PS) { return FString(); }
	const FKDRecord& D = PS->Get();
	const FKDClock K = GS->GetClock();
	FString T;
	if (GS->bLobby) { return TEXT("Bekleme odası\nEsc: oyuncular, hazır, davet"); }
	if (C->IsSleeping())
	{
		int32 Asleep = 0, All = 0;
		for (const APlayerState* P : GS->PlayerArray) { if (const AKDPlayerState* O = Cast<AKDPlayerState>(P)) { ++All; Asleep += O->bSleeping; } }
		T = Asleep < All ? FString::Printf(TEXT("Uyuyorsun. Yatan: %d/%d\nE: kalk"), Asleep, All) : GS->bSkipNight ? FString(TEXT("Sabah oluyor...\nE: kalk")) : FString(TEXT("Uyuyorsunuz. Geceyi atlama kapalı, sabah 05.00'te olur\nE: kalk"));
	}
	else if (D.bOnShift && D.JobId() != TEXT("depo")) { T = KDTrade::TaskText(*GetWorld(), *PS); }
	else if (D.bOnShift) { T = FString::Printf(TEXT("%s: koliyi aynı harfli rafa koy\n%d / %d koli   ·   hata %d"), D.bOvertime ? TEXT("Mesai") : TEXT("Depo vardiyası"), D.ShiftDone, D.ShiftTarget, D.ShiftErrors); }
	else if ((K.Day - 1) % 7 == 6 && K.Minute < UKDRules::Get().ShiftCloses) { T = TEXT("Pazar: depo kapalı, gün senin.\nLokantada Selin garson arıyor olabilir"); }
	else if (D.ShiftDay != K.Day && D.FiredDay == 0 && K.Minute < UKDRules::Get().ShiftCloses) { T = TEXT("Depoya git ve Murat'la konuş\nVardiya 08.00'de başlar, 08.15'ten sonrası geç sayılır.\nTamirhanede Cem, lokantada Selin de işçi alır"); }
	else if (K.Minute < UKDRules::Get().BedOpens) { T = GS->bLeased ? NextStep() : TEXT("Akşam senin. Depo 7'nin depozitosuna para yatırabilirsin"); }
	else { T = TEXT("Odana dön ve uyu. 01.00'den sonra yatan yorgun uyanır"); }
	if (GS->Team->bActive) { T += TEXT("\n\n") + GS->Team->TaskText(); }
	for (const FKDOrder& O : GS->Orders)
	{
		const FKDOrderDef* Def = O.State == EKDOrder::Acik ? FKDNpcData::Get().Order(O.Id) : nullptr;
		if (!Def) { continue; }
		T += FString::Printf(TEXT("\n\nTeslimat (%s): %s\n%s → %s, son saat %s%s"), *O.Owner, *Def->Name, *Def->Where, *FKDNpcData::Get().Npc(Def->To)->Name, O.DueDay > K.Day ? TEXT("yarın ") : TEXT(""), *Def->Due);
	}
	for (const FKDCustomerOrder& O : GS->Biz->Orders)
	{
		const FKDBizOrderDef* Def = O.State == EKDOrder::Acik ? FKDBizData::Get().Order(O.Def) : nullptr;
		if (!Def) { continue; }
		T += FString::Printf(TEXT("\n\nMüşteri: %s, %s %d / %d\nSon saat %s%s, %d lira şirkete"), *FKDNpcData::Get().Npc(Def->Customer)->Name, *FKDBizData::Get().ItemName(Def->Product), O.Delivered, Def->Count, O.DueDay > K.Day ? *FString::Printf(TEXT("%d. gün "), O.DueDay) : TEXT(""), *Def->Due, Def->Pay);
	}
	if (bPockets)
	{
		T += FString::Printf(TEXT("\n\nElinde: %s\nPerformans %d / 100\nDepo 7'ye koyduğun %d lira"),
			C->GetHeld() ? *(C->GetHeld()->IsA<AKDTray>() ? Cast<AKDTray>(C->GetHeld())->NameText() : C->GetHeld()->Letter == 4 ? C->GetHeld()->ItemText() : FString::Printf(TEXT("koli, etiket %s"), C->GetHeld()->LetterText())) : TEXT("boş"), D.Perf, D.DepositShare);
		for (int32 i = D.Log.Num() - 1; i >= FMath::Max(0, D.Log.Num() - 4); --i) { T += FString::Printf(TEXT("\n%d. gün %+d: %s"), D.Log[i].Day, D.Log[i].Amount, *D.Log[i].Note); }
		if (D.Suspicion > 0) { T += FString::Printf(TEXT("\nHakkındaki şüphe %d / 100"), D.Suspicion); }
		T += PeopleText();
	}
	return T;
}

FString AKDHUD::PromptText() const
{
	const AKDCharacter* C = Me();
	if (!C || Panel) { return FString(); }
	if (C->IsPlacing()) { return C->IsFocusOk() ? TEXT("E   ") + C->GetFocusText() : C->GetFocusText(); }
	if (C->GetRide()) { return C->GetFocusText(); }
	if (!C->GetFocus()) { return FString(); }
	// Bitkin oyuncu koli etiketini gec secer (01, bolum 4).
	if (LabelDelay > 0.f && C->GetFocus()->IsA<AKDCrate>()) { return TEXT("Koli, etiket ..."); }
	return C->IsFocusOk() ? TEXT("E   ") + C->GetFocusText() : C->GetFocusText();
}

FString AKDHUD::WalkText() const
{
	if (!bStopwatch) { return FString(); }
	const AKDCharacter* Pawn = Me();
	FString Where;
	if (LastId.IsNone()) { Where = TEXT("Süreölçer"); }
	else if (bInside) { Where = LastLabel.ToString(); }
	else { Where = FString::Printf(TEXT("%s çıkışından beri %.0f sn"), *LastLabel.ToString(), GetWorld()->GetTimeSeconds() - LeftAt); }
	return FString::Printf(TEXT("%s\n%s%s%s"), *Where, Pawn && Pawn->IsLoaded() ? TEXT("Yüklü") : TEXT("Yüksüz"), Result.IsEmpty() ? TEXT("") : TEXT("\n"), *Result);
}

void AKDHUD::Tell(const FString& Text)
{
	Message = Text;
	MessageUntil = GetWorld()->GetTimeSeconds() + 3.0 + Text.Len() * 0.05;
}

// --- Pencere

void AKDHUD::OpenPanel(const FString& Title, TFunction<FString()> Body, TArray<FRow> NewRows, TFunction<void()> OnClose, bool bNameBox)
{
	TWeakObjectPtr<AKDHUD> W(this);
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ Line(19, true, [Title]() { return Title; }) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 12)[ Line(15, false, Body, 550.f) ];
	NameBox.Reset();
	if (bNameBox)
	{
		List->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[ SAssignNew(NameBox, SEditableTextBox).Font(FCoreStyle::GetDefaultFontStyle("Regular", 16)).Padding(8)
			.OnTextCommitted_Lambda([W](const FText&, ETextCommit::Type How) { if (How == ETextCommit::OnEnter && W.IsValid()) { W->Pick(0); } }) ];
	}
	for (int32 i = 0; i < NewRows.Num(); ++i)
	{
		List->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(SButton).ButtonColorAndOpacity(FLinearColor(0.09f, 0.11f, 0.12f, 1.f)).ContentPadding(FMargin(12, 8)).IsFocusable(false)
			.OnClicked_Lambda([W, i]() { if (W.IsValid()) { W->Pick(i); } return FReply::Handled(); })
			[ Line(15, false, [W, i]() { return W.IsValid() ? FString::Printf(TEXT("%d   %s"), i + 1, *W->RowText(i)) : FString(); }) ]
		];
	}
	ShowPanel(SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 56)
		[ SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.015f, 0.022f, 0.028f, 0.95f)).Padding(22)[ SNew(SBox).WidthOverride(560.f)[ List ] ] ], MoveTemp(NewRows), MoveTemp(OnClose));
}

void AKDHUD::ShowPanel(TSharedRef<SWidget> Content, TArray<FRow> NewRows, TFunction<void()> OnClose)
{
	// Acik pencerenin yerine gecen pencere, eskisinin kapanis isini calistirmaz.
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	ULocalPlayer* LP = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
	if (Viewport && Panel) { Viewport->RemoveViewportWidgetForPlayer(LP, Panel.ToSharedRef()); }
	Rows = MoveTemp(NewRows);
	Closing = MoveTemp(OnClose);
	TalkNpc = nullptr;
	BizTab = -1;
	OpenAt = nullptr;
	RepairAt.Reset();
	bPlayersOpen = false;
	Panel = Content;
	if (Viewport) { Viewport->AddViewportWidgetForPlayer(LP, Panel.ToSharedRef(), 10); }
	if (PlayerOwner)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		if (NameBox) { Mode.SetWidgetToFocus(NameBox); }
		PlayerOwner->SetInputMode(Mode);
		PlayerOwner->SetShowMouseCursor(true);
	}
}

void AKDHUD::ClosePanel()
{
	if (!Panel) { return; }
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (Viewport) { Viewport->RemoveViewportWidgetForPlayer(PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr, Panel.ToSharedRef()); }
	Panel.Reset(); NameBox.Reset(); Rows.Reset(); TalkNpc = nullptr; BizTab = -1; OpenAt = nullptr;
	RepairAt.Reset(); bPlayersOpen = false;
	if (PlayerOwner) { PlayerOwner->SetInputMode(FInputModeGameOnly()); PlayerOwner->SetShowMouseCursor(false); }
	TFunction<void()> Fn = MoveTemp(Closing);
	Closing = nullptr;
	if (Fn) { Fn(); }
}

void AKDHUD::Pick(int32 Index)
{
	if (!Panel || !Rows.IsValidIndex(Index)) { return; }
	TFunction<void()> Fn = Rows[Index].Do; // Satir listesi calisirken degisebilir.
	Fn();
}

void AKDHUD::OpenTalk(AKDNpc* F, const FString& Text, const TArray<int32>& Ids, const TArray<FString>& Texts)
{
	const FKDNpcDef* D = F ? F->GetDef() : nullptr;
	if (!D || !Me()) { return; }
	TWeakObjectPtr<AKDHUD> W(this);
	TWeakObjectPtr<AKDNpc> WF(F);
	TArray<FRow> R;
	for (int32 i = 0; i < Ids.Num() && i < Texts.Num(); ++i)
	{
		R.Add({ [T = Texts[i]]() { return T; }, [W, WF, Id = Ids[i]]() { if (W.IsValid() && W->Me() && WF.IsValid()) { W->Me()->SendChoice(WF.Get(), Id); } } });
	}
	OpenPanel(D->Name + TEXT(", ") + D->Title, [Text]() { return TEXT("\"") + Text + TEXT("\""); }, MoveTemp(R), [W, WF]() { if (W.IsValid() && W->Me() && WF.IsValid()) { W->Me()->SendEndTalk(WF.Get()); } });
	TalkNpc = F;
}

void AKDHUD::CloseTalk(const AKDNpc* F) { if (TalkNpc.Get() == F) { ClosePanel(); } }

FString AKDHUD::SpeechText() const
{
	const AKDCharacter* C = Me();
	if (!C || TalkNpc.IsValid()) { return FString(); }
	const AKDNpc* Best = nullptr;
	float D = 1100.f;
	for (TActorIterator<AKDNpc> It(GetWorld()); It; ++It)
	{
		const float X = FVector::Dist(It->GetActorLocation(), C->GetActorLocation());
		if (It->IsLineFresh() && !It->IsInside() && X < D) { D = X; Best = *It; }
	}
	return Best && Best->GetDef() ? Best->GetDef()->Name + TEXT(": ") + Best->GetLine() : FString();
}

FString AKDHUD::PeopleText() const
{
	const AKDPlayerState* PS = Me() ? Me()->GetPlayerState<AKDPlayerState>() : nullptr;
	if (!PS) { return FString(); }
	const FKDNpcData& Data = FKDNpcData::Get();
	const FKDRecord& D = PS->Get();
	FString T = FString::Printf(TEXT("\n\nDepoda: %s, vardiyası %d lira"), *Data.Rank(D.Rank).Name, D.ShiftPay());
	if (D.Warnings > 0) { T += FString::Printf(TEXT(", uyarı %d/3"), D.Warnings); }
	if (D.FiredDay > 0) { T += TEXT(", işten çıkarıldın"); }
	if (D.Rank + 1 < Data.City.Ranks.Num())
	{
		T += FString::Printf(TEXT("\nSonraki: %s"), *Data.Rank(D.Rank + 1).Name);
		for (const FKDLine& L : Data.Rank(D.Rank + 1).Needs) { T += FString::Printf(TEXT("\n  %s %s"), KDTalk::Check(L.If, *PS, Data.City.Manager) ? TEXT("tamam:") : TEXT("eksik:"), *KDTalk::Fill(L.Text, *PS, Data.City.Manager)); }
	}
	for (const FKDNpcDef& N : Data.Npcs)
	{
		const FKDRel* R = D.FindRel(N.Id);
		if (!R || (R->Known == 0 && R->Memory.IsEmpty())) { continue; }
		T += FString::Printf(TEXT("\n%s: güven %d"), *N.Name, R->Trust);
		const FKDEventDef* E = R->Memory.IsEmpty() ? nullptr : Data.Event(R->Memory.Last().Event);
		if (E) { T += TEXT(", hatırladığı: ") + E->Text; }
	}
	if (D.Debt > 0) { T += FString::Printf(TEXT("\nEren'e borcun %d lira, son gün %d"), D.Debt, D.DebtDay); }
	return T;
}

void AKDHUD::OpenWardrobe()
{
	TWeakObjectPtr<AKDHUD> W(this);
	TArray<FRow> R;
	auto Now = [W]() { const AKDCharacter* C = W.IsValid() ? W->Me() : nullptr; const AKDPlayerState* PS = C ? C->GetPlayerState<AKDPlayerState>() : nullptr; return PS ? PS->Get().Look : FKDLook(); };
	for (const FKDLook::FField& F : FKDLook::Fields())
	{
		const FKDLook::FField* P = &F;
		R.Add({ [P, Now]() { return FString::Printf(TEXT("%s: %s"), P->Name, P->Options[Now().*P->Value]); },
			[W, P, Now]() { FKDLook L = Now(); L.*P->Value = uint8((L.*P->Value + 1) % P->Options.Num()); if (W.IsValid() && W->Me()) { W->Me()->SendLook(L); } } });
	}
	R.Add({ []() { return FString(TEXT("Tamam")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
	OpenPanel(TEXT("Askı"), []() { return FString(TEXT("Değiştirmek için satıra tıkla. Şapka, çanta ve mont rengi oyuncu numarandan gelir. Kendini görmek için V.")); }, MoveTemp(R), nullptr);
}

void AKDHUD::OpenNaming()
{
	TWeakObjectPtr<AKDHUD> W(this);
	auto Give = [W](const FString& N) { if (W.IsValid() && W->Me()) { W->Me()->SendName(N); W->ClosePanel(); } };
	TArray<FRow> R;
	R.Add({ []() { return FString(TEXT("Yazdığım ismi kullan")); }, [W, Give]() { const FString N = W.IsValid() && W->NameBox ? W->NameBox->GetText().ToString() : FString(); if (!N.TrimStartAndEnd().IsEmpty()) { Give(N); } } });
	for (const TCHAR* N : { TEXT("Kıyı Nakliyat"), TEXT("Yedi Numara"), TEXT("Söz Emanet") }) { R.Add({ [N]() { return FString(N); }, [N, Give]() { Give(N); } }); }
	OpenPanel(TEXT("Depo 7"), []() { return FString(TEXT("İşletmenin adı ne olsun? En fazla 24 harf. Levhada herkes görür.")); }, MoveTemp(R), nullptr, true);
}

void AKDHUD::OpenBook(bool bBusiness)
{
	if (bBusiness) { OpenBusiness(0); return; }
	TWeakObjectPtr<AKDHUD> W(this);
	TArray<FRow> R;
	auto Team = [W]() -> const UKDTeamComponent* { const AKDGameState* GS = W.IsValid() ? W->GetWorld()->GetGameState<AKDGameState>() : nullptr; return GS ? GS->Team.Get() : nullptr; };
	R.Add({ [Team]() { const UKDTeamComponent* X = Team(); return X ? X->BenchText() : FString(); }, [W, Team]() { const UKDTeamComponent* X = Team(); if (X && W->Me()) { W->Me()->SendTeam(X->bActive ? EKDTeamCmd::Fis : EKDTeamCmd::Baslat); } } });
	R.Add({ []() { return FString(TEXT("Defteri kapat")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
	OpenPanel(TEXT("İrsaliye ve sevkiyat"), [W]()
	{
		if (!W.IsValid()) { return FString(); }
		FString T;
		int32 Count[4][2] = {};
		for (TActorIterator<AKDCrate> It(W->GetWorld()); It; ++It) { if (It->Letter < 4) { ++Count[FMath::Max(It->Letter, 0)][It->GetShelf() ? 1 : 0]; } }
		for (int32 i = 0; i < 4; ++i) { T += FString::Printf(TEXT("%c: rafta %d, yerde %d\n"), TEXT('A') + i, Count[i][1], Count[i][0]); }
		const AKDGameState* GS = W->GetWorld()->GetGameState<AKDGameState>();
		if (GS && GS->Team->bActive) { T += TEXT("\n") + GS->Team->TaskText(); }
		return T;
	}, MoveTemp(R), [W]() { if (W.IsValid() && W->Me()) { W->Me()->SendStopWork(); } });
}

void AKDHUD::OpenBusiness(int32 Tab)
{
	AKDCharacter* C = Me();
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (!C || !GS || !PlayerOwner) { return; }
	TWeakObjectPtr<AKDHUD> W(this);
	auto Close = [W]() { if (W.IsValid() && W->Me()) { W->Me()->SendStopWork(); } };
	if (!GS->bLeased)
	{
		TArray<FRow> R;
		R.Add({ []() { return FString(TEXT("Kapat")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
		OpenPanel(TEXT("Depo 7"), []() { return FString(TEXT("Önce kapıdaki levhadan depozitoyu tamamla.")); }, MoveTemp(R), Close);
		return;
	}
	TArray<FRow> R = UKDBizWidget::MakeRows(*this, *C, Tab);
	Rows = R; // Ekran satir sayisini buradan okur.
	UClass* Class = BizScreen.IsNull() ? nullptr : BizScreen.LoadSynchronous();
	BizWidget = CreateWidget<UKDBizWidget>(PlayerOwner, Class ? Class : UKDBizWidget::StaticClass());
	BizWidget->Hud = this;
	BizWidget->Tab = Tab;
	ShowPanel(BizWidget->TakeWidget(), MoveTemp(R), Close);
	BizTab = Tab;
	LiveKey = HashCombine(GetTypeHash(GS->Biz->Revision), GetTypeHash(GS->Till));
}

void AKDHUD::OpenStation(AKDStation* S)
{
	if (!S || !Me()) { return; }
	TWeakObjectPtr<AKDHUD> W(this);
	TWeakObjectPtr<AKDStation> At(S);
	const FKDBizData& Data = FKDBizData::Get();
	TArray<FRow> R;
	if (S->Product.IsNone())
	{
		for (const FKDProductDef& P : Data.Products)
		{
			R.Add({ [W, Id = P.Id, Name = P.Name]()
				{
					const AKDGameState* GS = W.IsValid() ? W->GetWorld()->GetGameState<AKDGameState>() : nullptr;
					const FString Why = GS ? GS->Biz->WhyNot(Id) : FString();
					return Name + (Why.IsEmpty() ? TEXT(": hazırla") : TEXT(". ") + Why);
				}, [W, At, Id = P.Id]() { if (W.IsValid() && W->Me() && At.IsValid()) { W->Me()->SendProduce(At.Get(), Id); } } });
		}
	}
	R.Add({ []() { return FString(TEXT("Masadan ayrıl")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
	OpenPanel(TEXT("Paketleme masası"), [W, At]()
	{
		const AKDPlayerState* PS = W.IsValid() && W->Me() ? W->Me()->GetPlayerState<AKDPlayerState>() : nullptr;
		if (!PS || !At.IsValid()) { return FString(); }
		const FKDBizData& D = FKDBizData::Get();
		const float E = PS->GetEnergy();
		const FString Tired = FString::Printf(TEXT("\n%s: süre x%.1f, kalite %+d"), UKDRules::BandName(E), D.TimeFor(UKDRules::Band(E)), D.QualityFor(UKDRules::Band(E)));
		if (At->Product.IsNone()) { return TEXT("Ne hazırlayacaksın? Malzeme raftan düşer.") + Tired; }
		const int32 Full = FMath::RoundToInt(At->Progress * 20.f);
		return FString::Printf(TEXT("%s hazırlanıyor  %%%d\n"), *D.ItemName(At->Product), FMath::FloorToInt(At->Progress * 100.f)) + FString::ChrN(Full, TEXT('|')) + FString::ChrN(20 - Full, TEXT('.')) + Tired;
	}, MoveTemp(R), [W]() { if (W.IsValid() && W->Me()) { W->Me()->SendStopWork(); } });
	OpenAt = S;
	LiveKey = S->Product.IsNone() ? 0 : 1;
}

void AKDHUD::OpenStock(AKDStock* S)
{
	if (!S || !Me()) { return; }
	TWeakObjectPtr<AKDHUD> W(this);
	TWeakObjectPtr<AKDStock> At(S);
	TArray<FRow> R;
	auto Row = [&R, W, At](const FString& Name, FName Id)
	{
		R.Add({ [Name]() { return Name; }, [W, At, Id]() { if (W.IsValid()) { AKDCharacter* C = W->Me(); W->ClosePanel(); if (C && At.IsValid()) { C->SendTake(At.Get(), Id); } } } });
	};
	const bool bFood = S->Job == KDTrade::Diner;
	if (bFood) { for (const FKDDishDef& D : FKDBizData::Get().Dishes) { Row(D.Name, D.Id); } } else { for (const FKDFaultDef& F : FKDBizData::Get().Faults) { Row(F.Part, F.Id); } }
	R.Add({ []() { return FString(TEXT("Vazgeç")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
	OpenPanel(bFood ? TEXT("Mutfak") : TEXT("Parça dolabı"), [W]()
	{
		const AKDPlayerState* PS = W.IsValid() && W->Me() ? W->Me()->GetPlayerState<AKDPlayerState>() : nullptr;
		return PS && PS->Get().bOnShift ? KDTrade::TaskText(*W->GetWorld(), *PS) : FString();
	}, MoveTemp(R), nullptr);
}

void AKDHUD::OpenPatrol(AKDPatrol* G)
{
	if (!G || !Me()) { return; }
	TWeakObjectPtr<AKDHUD> W(this);
	TWeakObjectPtr<AKDPatrol> At(G);
	auto Say = [W, At](int32 N) { return [W, At, N]() { if (W.IsValid() && W->Me() && At.IsValid()) { W->Me()->SendAnswer(At.Get(), N); W->ClosePanel(); } }; };
	TArray<FRow> R;
	R.Add({ []() { return FString(TEXT("\"Selin'in balığı bu.\"")); }, Say(0) });
	R.Add({ []() { return FString(TEXT("Sandığı teslim et")); }, Say(1) });
	R.Add({ []() { return FString(TEXT("Kaç")); }, Say(2) });
	OpenPanel(TEXT("Devriye"), []() { return FString(TEXT("Dur bakalım. O sandıkta ne var?")); }, MoveTemp(R), nullptr);
}

void AKDHUD::OpenRepair(AKDRepair* X)
{
	if (!X || !Me()) { return; }
	TWeakObjectPtr<AKDHUD> W(this);
	TWeakObjectPtr<AKDRepair> At(X);
	TArray<FRow> R;
	R.Add({ []() { return FString(TEXT("Ara ver")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
	OpenPanel(TEXT("Parça takılıyor"), [At]()
	{
		const FKDFaultDef* F = At.IsValid() ? FKDBizData::Get().Fault(At->Fault) : nullptr;
		if (!F) { return FString(); }
		const int32 Full = FMath::Clamp(FMath::RoundToInt(At->Progress * 20.f), 0, 20);
		return FString::Printf(TEXT("%s  %%%d\n"), *F->Part, FMath::FloorToInt(At->Progress * 100.f)) + FString::ChrN(Full, TEXT('|')) + FString::ChrN(20 - Full, TEXT('.'));
	}, MoveTemp(R), [W]() { if (W.IsValid() && W->Me()) { W->Me()->SendStopWork(); } });
	RepairAt = X;
	LiveKey = 0;
}

void AKDHUD::TickLive()
{
	if (const AKDPlayerState* PS = Me() ? Me()->GetPlayerState<AKDPlayerState>() : nullptr)
	{
		if (LastMoney >= 0 && PS->Get().Money > LastMoney) { if (USoundBase* S = KDSound(TEXT("S_Para"))) { UGameplayStatics::PlaySound2D(this, S, 0.5f); } }
		LastMoney = PS->Get().Money;
	}
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	// Bekleme odasinda oyuncu listesi bir kez kendiliginden acilir, oyun baslayinca kapanir.
	if (GS && Me() && GS->bLobby && !bLobbyShown && !Panel) { bLobbyShown = true; OpenPlayers(); }
	if (GS && !GS->bLobby && bLobbyShown) { bLobbyShown = false; if (bPlayersOpen) { ClosePanel(); } }
	if (!Panel) { return; }
	if (RepairAt.IsValid())
	{
		// Durum once acilisi, sonra bitisi gosterir: agdan gec gelen eski deger pencereyi kapatmaz.
		if (RepairAt->State == EKDRepair::Takiliyor) { LiveKey = 1; } else if (LiveKey == 1) { ClosePanel(); }
		return;
	}
	if (BizTab >= 0 && GS && LiveKey != int32(HashCombine(GetTypeHash(GS->Biz->Revision), GetTypeHash(GS->Till)))) { OpenBusiness(BizTab); return; }
	if (!OpenAt.IsValid()) { return; }
	const int32 Now = OpenAt->Product.IsNone() ? 0 : 1;
	if (Now == LiveKey) { return; }
	// Paket bitti: ekran kapanir, paket masada durur.
	if (Now == 0) { ClosePanel(); } else { OpenStation(OpenAt.Get()); }
}

/** Isletmede siradaki is: ilk kez oynayan nereye bakacagini bilsin. */
FString AKDHUD::NextStep() const
{
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const UKDBusinessComponent& B = *GS->Biz;
	if (B.CountOf(TEXT("masa")) == 0) { return TEXT("Depo 7'deki tezgâhtan şirkete para yatır\nve paketleme masası al"); }
	if (!B.HasEquipment(TEXT("masa"))) { return TEXT("Paketleme masasının kolisini taşı,\nboş bir yere bakıp E ile kur"); }
	for (const FKDCustomerOrder& O : B.Orders)
	{
		const FKDBizOrderDef* D = O.State == EKDOrder::Acik ? FKDBizData::Get().Order(O.Def) : nullptr;
		if (!D) { continue; }
		if (B.ReadyPackages(D->Product) > 0) { return FString::Printf(TEXT("Hazır paketi al, %s adlı müşteriye götür"), *FKDNpcData::Get().Npc(D->Customer)->Name); }
		const FString Why = B.WhyNot(D->Product);
		return Why.IsEmpty() ? FString(TEXT("Masada paketi hazırla")) : Why + TEXT("\nTezgâhtan al, kolisini rafa koy");
	}
	return B.KeptBy(TEXT("Selin")) == 0 ? TEXT("Lokantada Selin'le konuş,\nişletmen için ilk siparişi al") : TEXT("Akşam senin. Tezgâhtan sipariş al veya odana dön");
}

const AActor* AKDHUD::GetTalkPartner() const { return TalkNpc.Get(); }

void AKDHUD::ToggleCinema()
{
	UKDSettings& S = UKDSettings::Get();
	S.bCinema = !S.bCinema;
	SetPlain(S.bCinema);
}

void AKDHUD::OpenPicture()
{
	if (Panel) { ClosePanel(); }
	TWeakObjectPtr<AKDHUD> W(this);
	static const TCHAR* Step[] = { TEXT("Kapalı"), TEXT("Düşük"), TEXT("Orta"), TEXT("Yüksek") };
	auto S = []() -> UKDSettings& { return UKDSettings::Get(); };
	auto Level = [S](const TCHAR* Name, int32 UKDSettings::* F) { return FRow{ [=]() { return FString::Printf(TEXT("%s: %s"), Name, Step[FMath::Clamp(S().*F, 0, 3)]); }, [=]() { S().*F = (S().*F + 1) % 4; S().Commit(); } }; };
	auto Flag = [S](const TCHAR* Name, bool UKDSettings::* F) { return FRow{ [=]() { return FString::Printf(TEXT("%s: %s"), Name, S().*F ? TEXT("Açık") : TEXT("Kapalı")); }, [=]() { S().*F = !(S().*F); S().Commit(); } }; };
	TArray<FRow> R;
	R.Add({ [S]() { return FString::Printf(TEXT("Grafik kalitesi: %s"), UKDSettings::QualityName(S().Quality)); }, [S]() { S().Quality = (S().Quality + 1) % 4; S().Commit(); } });
	R.Add({ [S]() { return FString::Printf(TEXT("Parlaklık: %+.1f"), S().Exposure); }, [S]() { S().Exposure = S().Exposure >= 0.95f ? -1.f : S().Exposure + 0.25f; S().Commit(); } });
	R.Add(Level(TEXT("Hareket bulanıklığı"), &UKDSettings::MotionBlur));
	R.Add(Level(TEXT("Işık parlaması"), &UKDSettings::Bloom));
	R.Add(Level(TEXT("Mercek yansıması"), &UKDSettings::LensFlare));
	R.Add({ [S]() { return FString::Printf(TEXT("Renk tonlaması: %%%d"), S().Grading); }, [S]() { S().Grading = S().Grading >= 100 ? 0 : S().Grading + 25; S().Commit(); } });
	R.Add(Flag(TEXT("Konuşurken arka plan bulanıklığı"), &UKDSettings::bTalkDof));
	R.Add(Flag(TEXT("Mercekte yağmur damlası"), &UKDSettings::bLensDrops));
	R.Add({ []() { return FString(TEXT("Geri")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); W->ToggleMenu(); } } });
	OpenPanel(TEXT("Görüntü ayarları"), []() { return FString(TEXT("Yalnızca senin ekranını değiştirir.")); }, MoveTemp(R), nullptr);
}

void AKDHUD::OpenCamera()
{
	if (Panel) { ClosePanel(); }
	TWeakObjectPtr<AKDHUD> W(this);
	auto C = [W]() { return W.IsValid() ? W->Me() : nullptr; };
	auto S = []() -> UKDSettings& { return UKDSettings::Get(); };
	TArray<FRow> R;
	R.Add({ [C]() { return FString::Printf(TEXT("Fare hassasiyeti: %.1f"), C() ? C()->MouseSpeed : 1.f); }, [C]() { if (AKDCharacter* P = C()) { P->MouseSpeed = P->MouseSpeed >= 2.95f ? 0.2f : P->MouseSpeed + 0.2f; P->ApplySettings(); } } });
	R.Add({ [C]() { return FString::Printf(TEXT("Görüş açısı: %.0f"), C() ? C()->ViewAngle : 85.f); }, [C]() { if (AKDCharacter* P = C()) { P->ViewAngle = P->ViewAngle >= 109.f ? 70.f : P->ViewAngle + 5.f; P->ApplySettings(); } } });
	R.Add({ [S]() { return FString::Printf(TEXT("Ses: %%%d"), S().Volume); }, [S]() { S().Volume = S().Volume >= 100 ? 0 : S().Volume + 10; FApp::SetVolumeMultiplier(S().Volume / 100.f); S().Commit(); } });
	R.Add({ [S]() { return FString::Printf(TEXT("Şimşek parlaması: %s"), S().bLightning ? TEXT("Açık") : TEXT("Kapalı")); }, [S]() { S().bLightning = !S().bLightning; S().Commit(); } });
	R.Add({ []() { return FString(TEXT("Sinematik görünüm (F4)")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); W->ToggleCinema(); } } });
	R.Add({ []() { return FString(TEXT("Geri")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); W->ToggleMenu(); } } });
	OpenPanel(TEXT("Kamera ve ses"), []() { return FString(TEXT("Yalnızca senin oyununu değiştirir.")); }, MoveTemp(R), nullptr);
}

FString AKDHUD::LinkText() const
{
	const AKDPlayerController* PC = Cast<AKDPlayerController>(PlayerOwner);
	const float S = PC ? PC->SilentFor() : 0.f;
	return S > 2.f ? FString::Printf(TEXT("Bağlantı zayıf: ev sahibinden %.0f saniyedir yanıt yok"), S) : FString();
}

FString AKDHUD::PlayersText() const
{
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const AKDPlayerController* PC = Cast<AKDPlayerController>(PlayerOwner);
	if (!GS || !PC) { return FString(); }
	FString T = GS->bLobby ? TEXT("Herkes hazır olunca oyun başlar. Beklerken saat durur.\n") : TEXT("");
	for (int32 i = 0; i < GS->PlayerArray.Num(); ++i)
	{
		const AKDPlayerState* PS = Cast<AKDPlayerState>(GS->PlayerArray[i]);
		if (!PS) { continue; }
		// Ev sahibinin gecikmesi yoktur: konuk listesinde de 0 gorunur.
		const int32 Ping = FMath::RoundToInt(PS->GetPingInMilliseconds());
		T += FString::Printf(TEXT("\n%d. oda  %s%s  ·  %s%s"), PS->GetSlot() + 1, *PS->GetPlayerName(), PS->GetPawn() == GetOwningPawn() ? TEXT(" (sen)") : TEXT(""),
			GS->bLobby ? (PS->bReady ? TEXT("hazır") : TEXT("bekliyor")) : PS->bSleeping ? TEXT("uyuyor") : PS->Get().bOnShift ? TEXT("vardiyada") : TEXT("şehirde"),
			Ping > 0 ? *FString::Printf(TEXT("  ·  %d ms"), Ping) : TEXT(""));
	}
	const ENetMode M = GetNetMode();
	const float S = PC->SilentFor();
	T += TEXT("\n\nBağlantı: ");
	T += M == NM_Standalone ? TEXT("tek kişilik, arkadaşlara kapalı") : M == NM_ListenServer ? TEXT("oyunu sen kurdun, arkadaşların katılabilir") : S > 2.f ? TEXT("zayıf") : TEXT("iyi");
	return T;
}

void AKDHUD::OpenPlayers()
{
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const AKDPlayerController* PC = Cast<AKDPlayerController>(PlayerOwner);
	if (!GS || !PC) { return; }
	TWeakObjectPtr<AKDHUD> W(this);
	auto Ctl = [W]() { return W.IsValid() ? Cast<AKDPlayerController>(W->PlayerOwner) : nullptr; };
	auto Mine = [W]() { const AKDCharacter* C = W.IsValid() ? W->Me() : nullptr; return C ? C->GetPlayerState<AKDPlayerState>() : nullptr; };
	const bool bHost = PC->IsHost();
	TArray<FRow> R;
	if (GS->bLobby)
	{
		R.Add({ [Mine]() { const AKDPlayerState* P = Mine(); return FString(P && P->bReady ? TEXT("Hazırım (vazgeç)") : TEXT("Hazır ol")); }, [Ctl, Mine]() { const AKDPlayerState* P = Mine(); if (P && Ctl()) { Ctl()->ServerReady(!P->bReady); } } });
		if (bHost) { R.Add({ []() { return FString(TEXT("Oyunu şimdi başlat")); }, [Ctl]() { if (Ctl()) { Ctl()->ServerStartGame(); } } }); }
		R.Add({ []() { return FString(TEXT("Görünüşümü değiştir")); }, [W]() { if (W.IsValid()) { W->OpenWardrobe(); } } });
	}
	if (bHost)
	{
		R.Add({ [W]() { return FString(W.IsValid() && W->GetNetMode() == NM_Standalone ? TEXT("Oyunu arkadaşlara aç") : TEXT("Arkadaşları davet et")); }, [W]()
		{
			UKDSession* S = UKDSession::Get(W.Get());
			if (!S) { return; }
			if (W->GetNetMode() == NM_Standalone && !S->OpenToFriends()) { W->Tell(TEXT("Oyun açılamadı. Bu bilgisayarda başka bir ortak oyun açık olabilir.")); return; }
			W->OpenInvite();
		} });
		R.Add({ [W]() { const AKDGameState* G = W.IsValid() ? W->GetWorld()->GetGameState<AKDGameState>() : nullptr; return FString::Printf(TEXT("Herkes uyuyunca sabaha atla: %s"), G && G->bSkipNight ? TEXT("Açık") : TEXT("Kapalı")); },
			[W, Ctl]() { const AKDGameState* G = W.IsValid() ? W->GetWorld()->GetGameState<AKDGameState>() : nullptr; if (G && Ctl()) { Ctl()->ServerSkipNight(!G->bSkipNight); } } });
	}
	R.Add({ []() { return FString(TEXT("Oturumdan ayrıl")); }, [W]() { if (UKDSession* S = UKDSession::Get(W.Get())) { S->Leave(); } } });
	R.Add({ []() { return FString(TEXT("Kapat")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
	OpenPanel(GS->bLobby ? TEXT("Bekleme odası") : TEXT("Oyuncular"), [W]() { return W.IsValid() ? W->PlayersText() : FString(); }, MoveTemp(R), nullptr);
	bPlayersOpen = true;
}

void AKDHUD::OpenInvite()
{
	UKDSession* S = UKDSession::Get(this);
	if (!S) { return; }
	TWeakObjectPtr<AKDHUD> W(this);
	auto Show = [W](const FString& Text)
	{
		UKDSession* X = UKDSession::Get(W.Get());
		if (!X) { return; }
		TArray<FRow> R;
		for (int32 i = 0; i < FMath::Min(8, X->GetFriends().Num()); ++i)
		{
			R.Add({ [N = X->GetFriends()[i].Name]() { return N + TEXT(": davet et"); }, [W, i]() { UKDSession* Y = UKDSession::Get(W.Get()); if (Y) { W->Tell(Y->Invite(i) ? TEXT("Davet gönderildi.") : TEXT("Davet gönderilemedi.")); } } });
		}
		R.Add({ []() { return FString(TEXT("Geri")); }, [W]() { if (W.IsValid()) { W->OpenPlayers(); } } });
		W->OpenPanel(TEXT("Arkadaşları davet et"), [Text]() { return Text; }, MoveTemp(R), nullptr);
	};
	if (!S->IsSteam())
	{
		Show(FString::Printf(TEXT("Aynı ağdaki arkadaşın ana menüde \"Oyuna katıl\" desin, oyunun listede görünür.\nGörünmezse şu adresi yazsın: %s\n\nSteam daveti için oyunu Oyna-Steam.bat ile aç."), *S->LocalAddress()));
		return;
	}
	Show(TEXT("Arkadaşların okunuyor..."));
	S->ReadFriends([W, Show]() { const UKDSession* X = UKDSession::Get(W.Get()); if (X) { Show(X->GetFriends().IsEmpty() ? TEXT("Çevrimiçi arkadaş bulunamadı.") : TEXT("Çevrimiçi arkadaşların:")); } });
}

void AKDHUD::ToggleMenu()
{
	if (Panel) { ClosePanel(); return; }
	TWeakObjectPtr<AKDHUD> W(this);
	auto C = [W]() { return W.IsValid() ? W->Me() : nullptr; };
	TArray<FRow> R;
	R.Add({ []() { return FString(TEXT("Oyuna dön")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
	R.Add({ []() { return FString(TEXT("Şimdi kaydet")); }, [C]() { if (C()) { C()->SendSave(); } } });
	R.Add({ []() { return FString(TEXT("Görüntü ayarları")); }, [W]() { if (W.IsValid()) { W->OpenPicture(); } } });
	R.Add({ []() { return FString(TEXT("Kamera ve ses ayarları")); }, [W]() { if (W.IsValid()) { W->OpenCamera(); } } });
	R.Add({ []() { return FString(TEXT("Oyuncular ve bağlantı")); }, [W]() { if (W.IsValid()) { W->OpenPlayers(); } } });
	R.Add({ []() { return FString(TEXT("Ana menüye dön")); }, [W]() { if (UKDSession* S = UKDSession::Get(W.Get())) { S->Leave(); } } });
	R.Add({ []() { return FString(TEXT("Oyundan çık")); }, [W]() { if (UKDSession* S = UKDSession::Get(W.Get())) { S->Leave(true); } } });
	OpenPanel(TEXT("Menü"), []() { return FString(TEXT("Oyun menüde durmaz, çünkü saat herkes için ortaktır. Ayrılırken ilerleme kaydedilir.")); }, MoveTemp(R), nullptr);
}

void AKDHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (const AKDCharacter* C = Me())
	{
		if (C->GetFocus() != LastFocus.Get())
		{
			LastFocus = C->GetFocus();
			const AKDPlayerState* PS = C->GetPlayerState<AKDPlayerState>();
			LabelDelay = PS && UKDRules::Band(PS->GetEnergy()) == 3 ? 1.2f : 0.f;
		}
		LabelDelay -= DeltaSeconds;
	}
	AKDPlace::bShowSigns = bStopwatch;
	TickStopwatch();
	TickLive();
}

void AKDHUD::TickStopwatch()
{
	const AKDCharacter* Pawn = Cast<AKDCharacter>(GetOwningPawn());
	if (!Pawn) { return; }

	const AKDPlace* Here = nullptr;
	for (TActorIterator<AKDPlace> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), Pawn->GetActorLocation()) < 250.f) { Here = *It; break; }
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Here)
	{
		NearId = NAME_None;
		if (bInside) { bInside = false; LeftAt = Now; bWasLoaded = Pawn->IsLoaded(); }
		return;
	}
	// Onunden gecmek varis sayilmaz, oyuncunun durmasi gerekir. Sure yine de yere girilen andan olculur.
	if (NearId != Here->PlaceId) { NearId = Here->PlaceId; EnteredAt = Now; }
	if (Pawn->GetVelocity().Size2D() > 30.f && Here->PlaceId != LastId) { return; }
	if (!bInside && !LastId.IsNone() && Here->PlaceId != LastId)
	{
		Result = FString::Printf(TEXT("%s → %s: %.0f sn"), *LastLabel.ToString(), *Here->Label.ToString(), EnteredAt - LeftAt);
		// Gece isinin uc yolu var: yurunen sureye en yakin olan plan gosterilir.
		const double Took = EnteredAt - LeftAt;
		const FKDRoute* Best = nullptr;
		for (const FKDRoute& R : Routes)
		{
			const bool bPair = (FName(*R.From) == LastId && FName(*R.To) == Here->PlaceId) || (FName(*R.To) == LastId && FName(*R.From) == Here->PlaceId);
			if (bPair && R.bLoaded == bWasLoaded && (!Best || FMath::Abs(R.PlanSeconds - Took) < FMath::Abs(Best->PlanSeconds - Took))) { Best = &R; }
		}
		if (Best) { Result += FString::Printf(TEXT("  (plan %.0f)"), Best->PlanSeconds); }
		UE_LOG(LogTemp, Display, TEXT("SUREOLCER %s"), *Result);
	}
	bInside = true;
	LastId = Here->PlaceId;
	LastLabel = Here->Label;
}
