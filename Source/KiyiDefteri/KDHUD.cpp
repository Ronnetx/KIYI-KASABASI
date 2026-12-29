#include "KDHUD.h"
#include "KDCharacter.h"
#include "KDDevTester.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "KDRules.h"
#include "KDWeather.h"
#include "KDWorld.h"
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
	GetWorld()->SpawnActor<AKDWeather>();
#if !UE_BUILD_SHIPPING
	if (AKDDevTester::IsWanted()) { GetWorld()->SpawnActor<AKDDevTester>(); }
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
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24.f)[ Card(12, false, Ask(&AKDHUD::WalkText)) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[ SNew(STextBlock).Text(FText::FromString(TEXT("·"))).Font(FCoreStyle::GetDefaultFontStyle("Bold", 20)).ColorAndOpacity(Cream()) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 150)[ Card(16, true, Ask(&AKDHUD::PromptText)) ]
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
	return FString::Printf(TEXT("%d. gün, %s  %s  ·  %s\n%d lira  ·  Enerji %d (%s)"), K.Day, *K.DayText(), *K.TimeText(), *K.PhaseText(), PS->Get().Money, FMath::RoundToInt(E), UKDRules::BandName(E));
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
	if (C->IsSleeping())
	{
		int32 Asleep = 0, All = 0;
		for (const APlayerState* P : GS->PlayerArray) { if (const AKDPlayerState* O = Cast<AKDPlayerState>(P)) { ++All; Asleep += O->bSleeping; } }
		T = Asleep < All ? FString::Printf(TEXT("Uyuyorsun. Yatan: %d/%d\nE: kalk"), Asleep, All) : FString(TEXT("Sabah oluyor..."));
	}
	else if (D.bOnShift) { T = FString::Printf(TEXT("%s: koliyi aynı harfli rafa koy\n%d / %d koli   ·   hata %d"), D.bOvertime ? TEXT("Mesai") : TEXT("Depo vardiyası"), D.ShiftDone, D.ShiftTarget, D.ShiftErrors); }
	else if (D.ShiftDay != K.Day && K.Minute < UKDRules::Get().ShiftCloses) { T = TEXT("Depoya git ve Rıza'yla konuş\nVardiya 08.00'de başlar, 08.15'ten sonrası geç sayılır"); }
	else if (K.Minute < UKDRules::Get().BedOpens) { T = GS->bLeased ? TEXT("Akşam senin. Depo 7'ye uğra veya odana dön") : TEXT("Akşam senin. Depo 7'nin depozitosuna para yatırabilirsin"); }
	else { T = TEXT("Odana dön ve uyu. 01.00'den sonra yatan yorgun uyanır"); }
	if (bPockets)
	{
		T += FString::Printf(TEXT("\n\nElinde: %s\nPerformans %d / 100\nRıza'nın güveni %d / 5\nDepo 7'ye koyduğun %d lira"),
			C->GetHeld() ? *FString::Printf(TEXT("koli, etiket %s"), C->GetHeld()->LetterText()) : TEXT("boş"), D.Perf, D.Trust, D.DepositShare);
	}
	return T;
}

FString AKDHUD::PromptText() const
{
	const AKDCharacter* C = Me();
	if (!C || Panel || !C->GetFocus()) { return FString(); }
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
	TFunction<void()> Old = MoveTemp(Closing);
	Closing = nullptr;
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	ULocalPlayer* LP = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
	if (Viewport && Panel) { Viewport->RemoveViewportWidgetForPlayer(LP, Panel.ToSharedRef()); }
	Rows = MoveTemp(NewRows);
	Closing = MoveTemp(OnClose);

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
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		List->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(SButton).ButtonColorAndOpacity(FLinearColor(0.09f, 0.11f, 0.12f, 1.f)).ContentPadding(FMargin(12, 8)).IsFocusable(false)
			.OnClicked_Lambda([W, i]() { if (W.IsValid()) { W->Pick(i); } return FReply::Handled(); })
			[ Line(15, false, [W, i]() { return W.IsValid() ? FString::Printf(TEXT("%d   %s"), i + 1, *W->RowText(i)) : FString(); }) ]
		];
	}
	Panel = SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 56)
		[ SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.015f, 0.022f, 0.028f, 0.95f)).Padding(22)[ SNew(SBox).WidthOverride(560.f)[ List ] ] ];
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
	Panel.Reset(); NameBox.Reset(); Rows.Reset();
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

void AKDHUD::OpenTalk(AKDForeman* F, const FString& Text)
{
	const AKDCharacter* C = Me();
	const AKDPlayerState* PS = C ? C->GetPlayerState<AKDPlayerState>() : nullptr;
	if (!F || !PS) { return; }
	TWeakObjectPtr<AKDHUD> W(this);
	TWeakObjectPtr<AKDForeman> WF(F);
	TArray<FRow> R;
	for (const TPair<EKDTalk, FString>& O : F->Options(*PS))
	{
		const EKDTalk Key = O.Key;
		R.Add({ [T = O.Value]() { return T; }, [W, WF, Key]() { if (W.IsValid() && W->Me()) { W->Me()->SendChoice(WF.Get(), Key); } } });
	}
	OpenPanel(TEXT("Rıza, depo ustabaşı"), [Text]() { return TEXT("\"") + Text + TEXT("\""); }, MoveTemp(R), [W, WF]() { if (W.IsValid() && W->Me()) { W->Me()->SendEndTalk(WF.Get()); } });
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
	TWeakObjectPtr<AKDHUD> W(this);
	TArray<FRow> R;
	R.Add({ []() { return FString(TEXT("Defteri kapat")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
	OpenPanel(bBusiness ? TEXT("İşletme defteri") : TEXT("İrsaliye"), [W, bBusiness]()
	{
		const AKDGameState* GS = W.IsValid() ? W->GetWorld()->GetGameState<AKDGameState>() : nullptr;
		if (!GS) { return FString(); }
		FString T;
		if (bBusiness)
		{
			T = FString::Printf(TEXT("%s\nDurum: %s\nToplanan depozito: %d lira\n"), GS->BusinessName.IsEmpty() ? TEXT("İsimsiz") : *GS->BusinessName, GS->bLeased ? TEXT("kiralandı, 1. aşama") : TEXT("kiralanmadı"), GS->DepositPaid);
			for (const APlayerState* P : GS->PlayerArray) { if (const AKDPlayerState* O = Cast<AKDPlayerState>(P)) { T += FString::Printf(TEXT("\n%s: %d lira koydu"), *O->GetPlayerName(), O->Get().DepositShare); } }
			return T + TEXT("\n\nSipariş ve teslimat sonraki aşamada gelecek.");
		}
		int32 Count[4][2] = {};
		for (TActorIterator<AKDCrate> It(W->GetWorld()); It; ++It) { ++Count[FMath::Clamp(It->Letter, 0, 3)][It->GetShelf() ? 1 : 0]; }
		for (int32 i = 0; i < 4; ++i) { T += FString::Printf(TEXT("%c: rafta %d, yerde %d\n"), TEXT('A') + i, Count[i][1], Count[i][0]); }
		return T;
	}, MoveTemp(R), [W]() { if (W.IsValid() && W->Me()) { W->Me()->SendStopWork(); } });
}

void AKDHUD::ToggleMenu()
{
	if (Panel) { ClosePanel(); return; }
	TWeakObjectPtr<AKDHUD> W(this);
	auto C = [W]() { return W.IsValid() ? W->Me() : nullptr; };
	TArray<FRow> R;
	R.Add({ []() { return FString(TEXT("Oyuna dön")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
	R.Add({ []() { return FString(TEXT("Şimdi kaydet")); }, [C]() { if (C()) { C()->SendSave(); } } });
	R.Add({ [C]() { return FString::Printf(TEXT("Fare hassasiyeti: %.1f"), C() ? C()->MouseSpeed : 1.f); }, [C]() { if (AKDCharacter* P = C()) { P->MouseSpeed = P->MouseSpeed >= 2.95f ? 0.2f : P->MouseSpeed + 0.2f; P->ApplySettings(); } } });
	R.Add({ [C]() { return FString::Printf(TEXT("Görüş açısı: %.0f"), C() ? C()->ViewAngle : 85.f); }, [C]() { if (AKDCharacter* P = C()) { P->ViewAngle = P->ViewAngle >= 109.f ? 70.f : P->ViewAngle + 5.f; P->ApplySettings(); } } });
	R.Add({ []() { return FString(TEXT("Oyundan çık (kaydeder)")); }, [W]() { if (W.IsValid()) { UKismetSystemLibrary::QuitGame(W.Get(), W->PlayerOwner, EQuitPreference::Quit, false); } } });
	OpenPanel(TEXT("Menü"), []() { return FString(TEXT("Oyun menüde durmaz, çünkü saat herkes için ortaktır.")); }, MoveTemp(R), nullptr);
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
