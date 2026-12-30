#include "Business/KDBizWidget.h"
#include "Business/KDBusiness.h"
#include "Business/KDEconomy.h"
#include "Business/KDStation.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDPlayerState.h"
#include "NPC/KDNpcData.h"
#include "Blueprint/WidgetTree.h"
#include "EngineUtils.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FString NpcName(FName Id) { const FKDNpcDef* D = FKDNpcData::Get().Npc(Id); return D ? D->Name : Id.ToString(); }
	FString DueText(const FKDCustomerOrder& O, const FKDBizOrderDef& D, int32 Today) { return O.DueDay <= Today ? TEXT("bugün ") + D.Due : O.DueDay == Today + 1 ? TEXT("yarın ") + D.Due : FString::Printf(TEXT("%d. gün %s"), O.DueDay, *D.Due); }
}

const TCHAR* UKDBizWidget::TabName(int32 T)
{
	static const TCHAR* N[NumTabs] = { TEXT("Genel durum"), TEXT("Şirket bakiyesi"), TEXT("Gelir ve giderler"), TEXT("Depo"), TEXT("Siparişler"), TEXT("Ekipman"), TEXT("Çalışanlar"), TEXT("İtibar"), TEXT("Geliştirmeler") };
	return N[FMath::Clamp(T, 0, NumTabs - 1)];
}

FString UKDBizWidget::Body(const AKDCharacter& Me, int32 Tab)
{
	const AKDGameState* GS = Me.GetWorld()->GetGameState<AKDGameState>();
	const AKDPlayerState* PS = Me.GetPlayerState<AKDPlayerState>();
	if (!GS || !PS) { return FString(); }
	const FKDBizData& Data = FKDBizData::Get();
	const UKDBusinessComponent& B = *GS->Biz;
	const UKDEconomyComponent& E = *GS->Eco;
	const FKDLevelDef& L = Data.Level(B.Level);
	const int32 Day = GS->GetClock().Day;
	const int32 RentIn = Data.RentEvery - (Day - B.LeaseDay) % FMath::Max(1, Data.RentEvery);
	FString T;
	switch (Tab)
	{
	case 0:
	{
		int32 Open = 0;
		for (const FKDCustomerOrder& O : B.Orders) { Open += O.State == EKDOrder::Acik; }
		T = FString::Printf(TEXT("%s, seviye %d: %s\nŞirket hesabı %d lira  ·  İtibar %d / 100  ·  Teslim edilen paket %d\nAçık sipariş %d  ·  Hazır paket %d  ·  Çalışan %d / %d\nHaftalık kira %d lira, %d gün sonra  ·  Bakım günde %d lira"),
			GS->BusinessName.IsEmpty() ? TEXT("İsimsiz işletme") : *GS->BusinessName, B.Level, *L.Name, GS->Till, GS->BizRep, GS->BizDone, Open,
			B.ReadyPackages(TEXT("kuru")) + B.ReadyPackages(TEXT("kirilacak")) + B.ReadyPackages(TEXT("teknik")), B.Staff.Num(), L.Workers, L.Rent, RentIn, B.UpkeepPerDay());
		if (B.Debt > 0) { T += FString::Printf(TEXT("\nŞirketin borcu %d lira. Kapanana kadar ekipman ve geliştirme alınamaz."), B.Debt); }
		T += TEXT("\n\nOrtaklar:");
		for (const FKDPartner& P : B.Partners) { T += FString::Printf(TEXT("\n  %s, %s"), *P.Name, P.Name == B.Founder ? TEXT("kurucu") : UKDBusinessComponent::RoleName(P.Role)); }
		break;
	}
	case 1:
		T = FString::Printf(TEXT("Şirket hesabı %d lira  ·  Senin paran %d lira\nKasa bölüşülünce oyundaki herkese eşit düşer.\n\nSon hareketler:"), GS->Till, PS->Get().Money);
		for (int32 i = E.Log.Num() - 1; i >= FMath::Max(0, E.Log.Num() - 10); --i)
		{
			const FKDTx& X = E.Log[i];
			FKDClock C; C.Minute = X.Minute;
			T += FString::Printf(TEXT("\n  %d. gün %s   %+d   %s: %s   (bakiye %d)"), X.Day, *C.TimeText(), X.Amount, UKDEconomyComponent::KindName(X.Kind), *X.Note, X.Balance);
		}
		if (E.Log.IsEmpty()) { T += TEXT("\n  Henüz yok"); }
		break;
	case 2:
	{
		T = TEXT("Son yedi gün (ortakların koyduğu ve çektiği para net sonuca girmez)\n");
		FKDDaySum Sum;
		Sum.By.SetNumZeroed(int32(EKDMoney::Sayi));
		for (const FKDDaySum& S : E.Days)
		{
			T += FString::Printf(TEXT("\n%d. gün:  gelir %d   gider %d   net %+d   bakiye %d"), S.Day, S.Income(), -S.Expense(), S.Net(), S.Balance);
			for (int32 i = 0; i < S.By.Num(); ++i) { Sum.By[i] += S.By[i]; }
		}
		if (E.Days.IsEmpty()) { T += TEXT("\nHenüz hareket yok"); }
		T += TEXT("\n\nToplam:");
		for (EKDMoney K : { EKDMoney::Satis, EKDMoney::Malzeme, EKDMoney::Kira, EKDMoney::Ekipman, EKDMoney::Isci, EKDMoney::Bakim, EKDMoney::Gelistirme }) { T += FString::Printf(TEXT("\n  %s %+d"), UKDEconomyComponent::KindName(K), Sum.Of(K)); }
		T += FString::Printf(TEXT("\n  Net sonuç %+d  ·  Şu anki bakiye %d"), Sum.Net(), GS->Till);
		break;
	}
	case 3:
		T = TEXT("Rafta olan malzeme kullanılır, yerdeki koli sayılmaz.\n");
		for (const FKDMaterialDef& M : Data.Materials) { T += FString::Printf(TEXT("\n%s: rafta %d paketlik"), *M.Name, B.Stock(M.Id)); }
		T += TEXT("\n");
		for (const FKDProductDef& P : Data.Products)
		{
			const FString Why = B.WhyNot(P.Id);
			T += FString::Printf(TEXT("\n%s: hazır %d, maliyeti %d, liste fiyatı %d. %s"), *P.Name, B.ReadyPackages(P.Id), Data.CostOf(P), P.Price, Why.IsEmpty() ? TEXT("Hazırlanabilir.") : *Why);
		}
		break;
	case 4:
		for (const FKDCustomerOrder& O : B.Orders)
		{
			const FKDBizOrderDef* D = Data.Order(O.Def);
			if (!D) { continue; }
			T += FString::Printf(TEXT("%s: %d x %s, %d teslim edildi, %s, %d lira, kalite en az %d. %s\n"), *NpcName(D->Customer), D->Count, *Data.ItemName(D->Product), O.Delivered, *DueText(O, *D, Day), D->Pay, D->MinQuality,
				O.State == EKDOrder::Teslim ? TEXT("Tamamlandı") : O.State == EKDOrder::Bozuldu ? TEXT("Yetişmedi") : O.bLate ? TEXT("Gecikti") : TEXT("Açık"));
		}
		if (T.IsEmpty()) { T = TEXT("Açık sipariş yok.\n"); }
		T += TEXT("\nBir müşterinin ilk siparişi yanına gidip konuşarak alınır. Zamanında teslim ettiklerin sonra buradan da sipariş verir.");
		for (const FKDBizOrderDef& D : Data.Orders)
		{
			if (B.OfferState(D, *PS) != 0) { continue; }
			T += FString::Printf(TEXT("\nKapalı: %s, %d x %s (seviye %d, itibar %d, sana güveni %d, zamanında iş %d)"), *NpcName(D.Customer), D.Count, *Data.ItemName(D.Product), D.Level, D.Rep, D.Trust, D.Kept);
		}
		break;
	case 5:
		T = TEXT("Ekipman kolide gelir. Taşı, boş yere bak ve E ile kur.\n");
		for (const FKDEquipDef& Q : Data.Equipment) { T += FString::Printf(TEXT("\n%s: %d / %d adet, %d lira, bakımı günde %d. %s"), *Q.Name, B.CountOf(Q.Id), Q.MaxAt(B.Level), Q.Price, Q.Upkeep, *Q.Use); }
		break;
	case 6:
		T = FString::Printf(TEXT("Çalışan %d / %d  ·  %s-%s arası gelir  ·  Gündelik %d lira\n"), B.Staff.Num(), L.Workers, *Data.WorkerFrom, *Data.WorkerUntil, Data.WorkerPay);
		for (const FKDEmployee& X : B.Staff)
		{
			const FKDNpcDef* N = FKDNpcData::Get().Npc(X.Npc);
			T += FString::Printf(TEXT("\n%s: görevi %s, hazırladığı paket %d, yorgunluk %d, süre çarpanı %.2f%s"), *NpcName(X.Npc), *UKDBusinessComponent::DutyName(X.Duty), X.Exp, FMath::RoundToInt(X.Fatigue), X.TimeMul(N ? N->Traits.Diligence : 5), X.Owed > 0 ? *FString::Printf(TEXT(", alacağı %d lira"), X.Owed) : TEXT(""));
		}
		if (B.Staff.IsEmpty()) { T += L.Workers > 0 ? TEXT("\nSana güvenen birine (güven 60) akşam işi teklif edebilirsin.") : TEXT("\nÇalışan almak için işletme 2. seviyeye çıkmalı."); }
		break;
	case 7:
		T = FString::Printf(TEXT("İşletmenin itibarı %d / 100. Zamanında ve kaliteli teslimatla artar.\n\nMüşteriler (kişisel güven sana aittir, itibar işletmeye):"), GS->BizRep);
		for (FName C : { FName(TEXT("Selin")), FName(TEXT("Cem")), FName(TEXT("Murat")) }) { T += FString::Printf(TEXT("\n%s: zamanında biten sipariş %d, sana güveni %d"), *NpcName(C), B.KeptBy(C), PS->TrustOf(C)); }
		T += FString::Printf(TEXT("\n\nHakkındaki şüphe %d / 100. %d olunca yasal iş verilmez, her gün %d azalır."), PS->Get().Suspicion, Data.SuspicionLimit, Data.SuspicionDaily);
		break;
	case 8:
	{
		bool bReady = false;
		T = B.UpgradeNeeds(bReady);
		if (B.Level < Data.Levels.Num())
		{
			const FKDLevelDef& N = Data.Level(B.Level + 1);
			T += FString::Printf(TEXT("\n\nGetirdiği: %d çalışan, haftalık kira %d lira, daha geniş çalışma alanı"), N.Workers, N.Rent);
			for (const FKDEquipDef& Q : Data.Equipment) { T += FString::Printf(TEXT(", %d %s"), Q.MaxAt(B.Level + 1), *Q.Name.ToLower()); }
			if (N.Speed < 1.f) { T += FString::Printf(TEXT(", üretim süresi %%%d kısa"), FMath::RoundToInt((1.f - N.Speed) * 100.f)); }
		}
		break;
	}
	default: break;
	}
	return T;
}

TArray<AKDHUD::FRow> UKDBizWidget::MakeRows(AKDHUD& InHud, const AKDCharacter& Me, int32 Tab)
{
	TArray<AKDHUD::FRow> R;
	TWeakObjectPtr<AKDHUD> W(&InHud);
	const AKDGameState* GS = Me.GetWorld()->GetGameState<AKDGameState>();
	const AKDPlayerState* PS = Me.GetPlayerState<AKDPlayerState>();
	if (!GS || !PS) { return R; }
	const FKDBizData& Data = FKDBizData::Get();
	const UKDBusinessComponent& B = *GS->Biz;
	auto Say = [&R, W](const FString& Text, EKDBizCmd Cmd, const FString& Arg = FString(), int32 Num = 0)
	{
		R.Add({ [Text]() { return Text; }, [W, Cmd, Arg, Num]() { if (AKDCharacter* C = W.IsValid() ? Cast<AKDCharacter>(W->GetOwningPawn()) : nullptr) { C->SendBiz(Cmd, Arg, Num); } } });
	};
	const int32 Next = (Tab + 1) % NumTabs;
	R.Add({ [Next]() { return FString(TEXT("Sonraki bölüm: ")) + TabName(Next); }, [W, Next]() { if (W.IsValid()) { W->OpenBusiness(Next); } } });
	switch (Tab)
	{
	case 0:
		if (PS->GetPlayerName() == B.Founder) { for (const FKDPartner& P : B.Partners) { if (P.Name != B.Founder) { Say(FString::Printf(TEXT("%s: %s (değiştir)"), *P.Name, UKDBusinessComponent::RoleName(P.Role)), EKDBizCmd::Yetki, P.Name); } } }
		break;
	case 1:
		for (int32 N : { 50, 100, 250 }) { Say(FString::Printf(TEXT("Şirkete %d lira yatır"), N), EKDBizCmd::Yatir, FString(), N); }
		Say(TEXT("Kasayı eşit bölüş"), EKDBizCmd::Bolus);
		break;
	case 3:
		for (const FKDMaterialDef& M : Data.Materials) { Say(FString::Printf(TEXT("%s al: %d paketlik koli, %d lira"), *M.Name, M.Units, M.Price), EKDBizCmd::Malzeme, M.Id.ToString()); }
		break;
	case 4:
		for (const FKDBizOrderDef& D : Data.Orders) { if (B.KeptBy(D.Customer) > 0 && B.OfferState(D, *PS) == 1) { Say(FString::Printf(TEXT("%s için al: %d x %s, %d lira"), *NpcName(D.Customer), D.Count, *Data.ItemName(D.Product), D.Pay), EKDBizCmd::Siparis, D.Id.ToString()); } }
		break;
	case 5:
		for (const FKDEquipDef& Q : Data.Equipment) { Say(FString::Printf(TEXT("%s al, %d lira"), *Q.Name, Q.Price), EKDBizCmd::Ekipman, Q.Id.ToString()); }
		for (TActorIterator<AKDStation> It(Me.GetWorld()); It; ++It) { Say(FString::Printf(TEXT("%s %d: kolile"), *Data.ItemName(It->Equip), It->Serial), EKDBizCmd::Sok, FString(), It->Serial); }
		for (TActorIterator<AKDShelf> It(Me.GetWorld()); It; ++It) { if (It->Serial > 0) { Say(FString::Printf(TEXT("Metal raf %d: kolile"), It->Serial), EKDBizCmd::Sok, FString(), It->Serial); } }
		break;
	case 6:
		for (const FKDEmployee& E : B.Staff)
		{
			const int32 Duty = (E.Duty + 1) % (Data.Products.Num() + 2);
			Say(NpcName(E.Npc) + TEXT(": yeni görev, ") + UKDBusinessComponent::DutyName(Duty), EKDBizCmd::Gorev, E.Npc.ToString(), Duty);
			Say(NpcName(E.Npc) + TEXT(": işten çıkar"), EKDBizCmd::Cikar, E.Npc.ToString());
		}
		break;
	case 8:
		if (B.Level < Data.Levels.Num()) { Say(FString::Printf(TEXT("%d. seviyeye geç, %d lira"), B.Level + 1, Data.Level(B.Level + 1).Cost), EKDBizCmd::Gelistir); }
		break;
	default: break;
	}
	R.Add({ []() { return FString(TEXT("Ekranı kapat")); }, [W]() { if (W.IsValid()) { W->ClosePanel(); } } });
	return R;
}

FText UKDBizWidget::GetTitle() const { return FText::FromString(TabName(Tab)); }
FText UKDBizWidget::GetBody() const { const AKDCharacter* C = Hud.IsValid() ? Cast<AKDCharacter>(Hud->GetOwningPawn()) : nullptr; return C ? FText::FromString(Body(*C, Tab)) : FText(); }
int32 UKDBizWidget::GetNumRows() const { return Hud.IsValid() ? Hud->NumRows() : 0; }
FText UKDBizWidget::GetRow(int32 i) const { return Hud.IsValid() ? FText::FromString(Hud->RowText(i)) : FText(); }
void UKDBizWidget::PickRow(int32 i) { if (Hud.IsValid()) { Hud->Pick(i); } }
void UKDBizWidget::OpenTab(int32 NewTab) { if (Hud.IsValid()) { Hud->OpenBusiness(NewTab); } }

TSharedRef<SWidget> UKDBizWidget::RebuildWidget()
{
	if (WidgetTree && WidgetTree->RootWidget) { return Super::RebuildWidget(); }
	const FLinearColor Cream(FColor::FromHex(TEXT("F2E6CF")));
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	TWeakObjectPtr<UKDBizWidget> W(this);
	TSharedRef<SWrapBox> Tabs = SNew(SWrapBox).UseAllottedSize(true);
	for (int32 i = 0; i < NumTabs; ++i)
	{
		Tabs->AddSlot().Padding(0, 0, 6, 6)
		[
			SNew(SButton).IsFocusable(false).ContentPadding(FMargin(10, 6)).ButtonColorAndOpacity(i == Tab ? FLinearColor(0.42f, 0.2f, 0.06f, 1.f) : FLinearColor(0.09f, 0.11f, 0.12f, 1.f))
			.OnClicked_Lambda([W, i]() { if (W.IsValid()) { W->OpenTab(i); } return FReply::Handled(); })
			[ SNew(STextBlock).Text(FText::FromString(TabName(i))).Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)).ColorAndOpacity(Cream) ]
		];
	}
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (int32 i = 0; i < GetNumRows(); ++i)
	{
		List->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(SButton).IsFocusable(false).ContentPadding(FMargin(12, 7)).ButtonColorAndOpacity(FLinearColor(0.09f, 0.11f, 0.12f, 1.f))
			.OnClicked_Lambda([W, i]() { if (W.IsValid()) { W->PickRow(i); } return FReply::Handled(); })
			[ SNew(STextBlock).Text(FText::FromString((i < 9 ? FString::Printf(TEXT("%d   "), i + 1) : FString(TEXT("     "))) + GetRow(i).ToString())).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(Cream) ]
		];
	}
	return SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.015f, 0.022f, 0.028f, 0.96f)).Padding(24)
		[
			SNew(SBox).WidthOverride(860.f).MaxDesiredHeight(860.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[ Tabs ]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(GetTitle()).Font(FCoreStyle::GetDefaultFontStyle("Bold", 20)).ColorAndOpacity(Cream) ]
				+ SVerticalBox::Slot().FillHeight(1.f).Padding(0, 8, 0, 12)
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot()[ SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(Cream).WrapTextAt(840.f).Text_Lambda([W]() { return W.IsValid() ? W->GetBody() : FText(); }) ]
					+ SScrollBox::Slot().Padding(0, 12, 0, 0)[ List ]
				]
			]
		]
	];
}
