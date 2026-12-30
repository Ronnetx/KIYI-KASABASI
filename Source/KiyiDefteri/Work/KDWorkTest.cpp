#include "KDDevTester.h"
#include "KDCharacter.h"
#include "KDGameMode.h"
#include "KDGameState.h"
#include "KDHUD.h"
#include "KDPlayerState.h"
#include "Business/KDBizData.h"
#include "NPC/KDNpc.h"
#include "NPC/KDNpcDirector.h"
#include "Work/KDTrade.h"
#include "Engine/World.h"
#include "EngineUtils.h"

/** -WorkTest: tamirhane ve lokanta vardiyalari, gercek tuslarla. */
void AKDDevTester::BuildWork(AKDCharacter& Pawn)
{
	UWorld* W = GetWorld();
	AKDCharacter* P = &Pawn;
	AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	AKDHUD* H = Cast<AKDHUD>(P->GetController<APlayerController>()->GetHUD());
	auto Npc = [W](const TCHAR* Id) -> AActor* { for (TActorIterator<AKDNpc> It(W); It; ++It) { if (It->Id == Id) { return *It; } } return nullptr; };
	auto Clock = [GS](int32 Day, float M) { FKDClock C; C.Day = Day; C.Minute = M; GS->SetClock(C); };
	auto Put = [P](FVector At, const FVector& To) { At.Z = 97; P->ServerDevPlace(At, float((To - At).Rotation().Yaw)); };
	auto Row = [H](const FString& Part) { for (int32 i = 0; i < H->NumRows(); ++i) { if (H->RowText(i).Contains(Part)) { H->Pick(i); return true; } } return false; };
	auto Has = [H](const FString& Part) { for (int32 i = 0; i < H->NumRows(); ++i) { if (H->RowText(i).Contains(Part)) { return true; } } return false; };
	auto Stock = [W](FName Job) -> AKDStock* { for (TActorIterator<AKDStock> It(W); It; ++It) { if (It->Job == Job) { return *It; } } return nullptr; };
	auto Tray = [P]() { return Cast<AKDTray>(P->GetHeld()); };
	auto Settle = [this]() { return StepTime > 0.4f; };
	GS->ClockSpeed = 1.f;

	// Konusma: NPC neredeyse yanina konur, satir secilir.
	auto Talk = [=, this](const FString& Name, const TCHAR* Id, const TCHAR* Line, TFunction<bool()> Done, bool bShot = false)
	{
		Add(Name + TEXT(": yanina"), [=]() { AActor* N = Npc(Id); Put(N->GetActorLocation() + N->GetActorForwardVector() * 125.f, N->GetActorLocation()); }, Settle);
		UseIt(Name + TEXT(": konus"), [=]() { return Npc(Id); }, [H]() { return H->IsPanelOpen(); });
		if (bShot) { Shot(TEXT("M1_is_teklifi")); }
		Add(Name + TEXT(": ") + Line, [=]() { Row(Line); }, Done);
		Add(Name + TEXT(": biter"), [=, this]() { if (H->IsPanelOpen()) { Press(EKeys::Escape); } }, [H]() { return !H->IsPanelOpen(); });
	};
	auto Take = [=, this](const FString& Name, FName Job, TFunction<FName()> Item)
	{
		Add(Name + TEXT(": dolabin onu"), [=]() { const FVector F = Stock(Job)->GetActorLocation(); Put(F + FVector(0, 125, 0), F); }, Settle);
		UseIt(Name + TEXT(": liste acilir"), [=]() -> AActor* { return Stock(Job); }, [H]() { return H->IsPanelOpen(); });
		Add(Name + TEXT(": ele al"), [=]() { const FKDBizData& B = FKDBizData::Get(); const FName Id = Item(); Row(B.Dish(Id) ? B.Dish(Id)->Name : B.Fault(Id)->Part); }, [=]() { return Tray() && Tray()->Item == Item() && !P->IsBusy() && !H->IsPanelOpen(); });
	};
	const TSharedRef<int32> Money = MakeShared<int32>(0);
	const TSharedRef<TWeakObjectPtr<AKDRepair>> Bay = MakeShared<TWeakObjectPtr<AKDRepair>>();
	const TSharedRef<TWeakObjectPtr<AKDTable>> Tab = MakeShared<TWeakObjectPtr<AKDTable>>();

	// --- Tamirhane
	Add(TEXT("sabah 08.00"), [=]() { Clock(1, 480.f); *Money = PS->Get().Money; }, [this]() { return StepTime > 2.5f; });
	Talk(TEXT("Cem is verir"), TEXT("Cem"), TEXT("Tamirhanede"), [=]() { return PS->Get().bOnShift && PS->Get().JobId() == KDTrade::Garage && P->GetLook()->GetOutfit() == EKDOutfit::Tulum && PS->Get().ShiftTarget == 3; }, true);
	Add(TEXT("ikinci is alinamaz"), []() {}, [=]() { return !PS->WhyNotWork(KDTrade::Diner).IsEmpty(); });
	auto NearBay = [=]() { const FVector B = (*Bay)->GetActorLocation(); Put(B + ((*Bay)->bOwnVehicle ? FVector(-165, 0, 0) : FVector(0, 165, 0)), B); };
	for (int32 i = 0; i < 3; ++i)
	{
		const FString N = FString::Printf(TEXT("arac %d"), i + 1);
		Add(N + TEXT(": arizali arac gelir"), []() {}, [=]() { for (TActorIterator<AKDRepair> It(W); It; ++It) { if (It->State == EKDRepair::Arizali) { *Bay = *It; return true; } } return false; }, 10.f);
		Add(N + TEXT(": yanina"), NearBay, Settle);
		UseIt(N + TEXT(": dinle"), [=]() -> AActor* { return Bay->Get(); }, [=]() { return (*Bay)->State == EKDRepair::Dinlendi && !(*Bay)->SymptomText().IsEmpty(); });
		if (i == 0)
		{
			Shot(TEXT("M2_tamirhane"));
			auto Wrong = [=]() { return (*Bay)->Fault == TEXT("buji") ? FName(TEXT("zincir")) : FName(TEXT("buji")); };
			Take(N + TEXT(" yanlis parca"), KDTrade::Garage, Wrong);
			Add(N + TEXT(": yanlis parcayla don"), NearBay, Settle);
			UseIt(N + TEXT(": yanlis parca hata yazar"), [=]() -> AActor* { return Bay->Get(); }, [=]() { return PS->Get().ShiftErrors == 1 && Tray(); });
			UseIt(N + TEXT(": ayni yanlis ikinci kez yazilmaz"), [=]() -> AActor* { return Bay->Get(); }, [=, this]() { return StepTime > 0.5f && PS->Get().ShiftErrors == 1 && Tray(); });
			Add(N + TEXT(": dolaba don"), [=]() { const FVector F = Stock(KDTrade::Garage)->GetActorLocation(); Put(F + FVector(0, 125, 0), F); }, Settle);
			UseIt(N + TEXT(": parcayi geri birak"), [=]() -> AActor* { return Stock(KDTrade::Garage); }, [=]() { return !P->GetHeld(); });
		}
		Take(N, KDTrade::Garage, [=]() { return (*Bay)->Fault; });
		if (i == 0) { Shot(TEXT("M3_parca")); }
		Add(N + TEXT(": parcayla don"), NearBay, Settle);
		UseIt(N + TEXT(": takmaya basla"), [=]() -> AActor* { return Bay->Get(); }, [=]() { return (*Bay)->State == EKDRepair::Takiliyor && P->IsWorking() && !P->GetHeld() && H->IsPanelOpen(); });
		if (i == 0)
		{
			Add(N + TEXT(": yarida birak"), [this]() { Press(EKeys::Escape); }, [=, this]() { return StepTime > 0.5f && !P->IsWorking() && !(*Bay)->Worker; });
			UseIt(N + TEXT(": kaldigi yerden surer"), [=]() -> AActor* { return Bay->Get(); }, [=]() { return P->IsWorking() && (*Bay)->Progress > 0.f; });
			Shot(TEXT("M4_tamir"));
		}
		Add(N + TEXT(": arac calisir, pencere kapanir"), []() {}, [=]() { return PS->Get().ShiftDone == i + 1 && !P->IsWorking() && !H->IsPanelOpen(); }, 20.f);
	}
	Add(TEXT("tamirhane ucreti 80 ve prim 15, Murat'in defterine yazilmaz"), []() {}, [=]() { const FKDTrade* T = PS->Get().FindTrade(KDTrade::Garage); return !PS->Get().bOnShift && PS->Get().Money == *Money + 95 && T && T->Shifts == 1 && T->Clean == 2 && PS->Get().Shifts.IsEmpty() && PS->Get().ShiftCount == 0; });
	Add(TEXT("ayni gun ikinci vardiya yok"), []() {}, [=]() { return !PS->WhyNotWork(KDTrade::Garage).IsEmpty() && !PS->WhyNotWork(KDTrade::Diner).IsEmpty(); });
	Add(TEXT("5 temiz isle kalfa olunur, ucret 115"), [=]() { Clock(2, 480.f); PS->Edit().Trades[0].Clean = 3; PS->StartShift(2, 480.f, false, KDTrade::Garage); for (int32 i = 0; i < 3; ++i) { PS->AddShiftTask(KDTrade::Garage); } }, [=]() { return PS->Get().Trades[0].Rank == 1 && PS->Get().PayFor(KDTrade::Garage) == 115 && PS->Get().ShiftPay() < 115; });
	Add(TEXT("pazar tamirhane kapali, lokanta acik"), [=]() { Clock(7, 600.f); }, [=]() { return !PS->WhyNotWork(KDTrade::Garage).IsEmpty() && PS->WhyNotWork(KDTrade::Diner).IsEmpty(); });

	// --- Lokanta
	Add(TEXT("lokanta 10.30"), [=]() { Clock(8, 630.f); P->ServerDevPlace(FVector(6400, -4100, 97), 0.f); }, [this]() { return StepTime > 2.5f; });
	Add(TEXT("para sayilir"), [=]() { *Money = PS->Get().Money; }, []() { return true; });
	Talk(TEXT("Selin is verir"), TEXT("Selin"), TEXT("Serviste"), [=]() { return PS->Get().bOnShift && PS->Get().JobId() == KDTrade::Diner && P->GetLook()->GetOutfit() == EKDOutfit::Onluk && PS->Get().ShiftTarget == 6; });
	auto NearTable = [=]() { const FVector B = (*Tab)->GetActorLocation(); Put(B + FVector(0, (*Tab)->Number == 3 ? -95.f : (*Tab)->Number == 4 ? 105.f : -92.f, 0), B); };
	const TSharedRef<int32> Seen = MakeShared<int32>(0);
	for (int32 i = 0; i < 6; ++i)
	{
		const FString N = FString::Printf(TEXT("servis %d"), i + 1);
		Add(N + TEXT(": musteri oturur"), []() {}, [=]() { AKDTable* Best = nullptr; for (TActorIterator<AKDTable> It(W); It; ++It) { if (It->State == EKDTable::Siparis && (!Best || !(*Seen & (1 << It->Number)))) { Best = *It; } } if (Best) { *Tab = Best; *Seen |= 1 << Best->Number; } return Best != nullptr; }, 30.f);
		Add(N + TEXT(": masaya"), NearTable, Settle);
		UseIt(N + TEXT(": siparis al"), [=]() -> AActor* { return Tab->Get(); }, [=]() { return (*Tab)->State == EKDTable::Bekliyor; });
		if (i == 0)
		{
			Shot(TEXT("M5_siparis"));
			auto Wrong = [=]() { return (*Tab)->Dish == TEXT("balik") ? FName(TEXT("kofte")) : FName(TEXT("balik")); };
			Take(N + TEXT(" yanlis tabak"), KDTrade::Diner, Wrong);
			Add(N + TEXT(": yanlis tabakla don"), NearTable, Settle);
			UseIt(N + TEXT(": yanlis tabak hata yazar"), [=]() -> AActor* { return Tab->Get(); }, [=]() { return PS->Get().ShiftErrors == 1 && Tray(); });
			Add(N + TEXT(": mutfaga don"), [=]() { const FVector F = Stock(KDTrade::Diner)->GetActorLocation(); Put(F + FVector(0, 125, 0), F); }, Settle);
			UseIt(N + TEXT(": tabagi geri birak"), [=]() -> AActor* { return Stock(KDTrade::Diner); }, [=]() { return !P->GetHeld(); });
		}
		Take(N, KDTrade::Diner, [=]() { return (*Tab)->Dish; });
		if (i == 0) { Shot(TEXT("M6_tabak")); }
		Add(N + TEXT(": tabagi gotur"), NearTable, Settle);
		UseIt(N + TEXT(": servis et"), [=]() -> AActor* { return Tab->Get(); }, [=]() { return (*Tab)->State == EKDTable::Yiyor && PS->Get().ShiftDone == i + 1 && !P->GetHeld(); });
		if (i < 2) { Shot(FString::Printf(TEXT("M7_yiyor_%d"), i)); }
		if (i == 1 || i == 3)
		{
			Add(N + TEXT(": yemek biter, masa kirlenir"), []() {}, [=]() { return (*Tab)->State == EKDTable::Kirli; }, 25.f);
			UseIt(N + TEXT(": boslari topla"), [=]() -> AActor* { return Tab->Get(); }, [=]() { return (*Tab)->State == EKDTable::Bos; });
		}
	}
	Add(TEXT("lokanta ucreti 80 ve 30 bahsis"), []() {}, [=]() { const FKDTrade* T = PS->Get().FindTrade(KDTrade::Diner); return !PS->Get().bOnShift && PS->Get().Money == *Money + 110 && T && T->Shifts == 1 && T->Clean == 5; });
	Add(TEXT("dort masa da kullanildi"), []() {}, [=]() { return *Seen == (2 | 4 | 8 | 16); });

	// --- Sinirlar
	Add(TEXT("9. gun"), [=]() { Clock(9, 630.f); }, Settle);
	Add(TEXT("bekletilen musteri kalkar, hata yazilir"), [=]() { PS->StartShift(9, 630.f, false, KDTrade::Diner); }, [=]() { for (TActorIterator<AKDTable> It(W); It; ++It) { if (It->State == EKDTable::Siparis) { *Tab = *It; return true; } } return false; }, 30.f);
	Add(TEXT("siparis alinip unutulur"), [=]() { (*Tab)->Use(*P); (*Tab)->Since = 151.f; }, [=]() { return PS->Get().ShiftErrors == 1; });
	Talk(TEXT("Selin'e birak"), TEXT("Selin"), TEXT("bırakmam gerek"), [=]() { return !PS->Get().bOnShift && P->GetLook()->GetOutfit() == EKDOutfit::Kendi; });
	Add(TEXT("musteriler kalkar"), []() {}, [=]() { for (TActorIterator<AKDTable> It(W); It; ++It) { if (It->State != EKDTable::Bos) { return false; } } return true; }, 12.f);
	Add(TEXT("10. gun"), [=]() { Clock(10, 1078.f); }, Settle);
	Add(TEXT("18.00'de tamirhane vardiyasi kapanir"), [=]() { PS->StartShift(10, 1070.f, false, KDTrade::Garage); }, [=]() { return !PS->Get().bOnShift; }, 10.f);
	Add(TEXT("11. gun"), [=]() { Clock(11, 600.f); }, Settle);
	Add(TEXT("suphe yuksekse is verilmez"), [=]() { PS->Edit().Suspicion = 60; }, [=]() { return !PS->WhyNotWork(KDTrade::Diner).IsEmpty() && !Has(TEXT("Serviste")); });
	Add(TEXT("yerde kalan tabak kaybolur"), [=]() { AKDTray* T = W->SpawnActorDeferred<AKDTray>(AKDTray::StaticClass(), FTransform(FVector(6400, -4100, 30)), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn); T->Item = TEXT("kofte"); T->FinishSpawning(FTransform(FVector(6400, -4100, 30))); }, [=]() { for (TActorIterator<AKDTray> It(W); It; ++It) { return false; } return true; }, 45.f);
}
