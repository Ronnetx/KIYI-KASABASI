#include "KDDevTester.h"
#include "KDCharacter.h"
#include "KDGameMode.h"
#include "KDGameState.h"
#include "KDHUD.h"
#include "KDPlayerState.h"
#include "Business/KDBusiness.h"
#include "NPC/KDNpc.h"
#include "NPC/KDNpcDirector.h"
#include "NPC/KDPatrol.h"
#include "Work/KDTrade.h"
#include "Work/KDTrike.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

/** -RideTest: triportoru al, sur, carp, yukle, kaydet. -RideHost / -RideGuest: ayni sey agdan, konuk surer ve tamirhanede calisir. */
void AKDDevTester::BuildRide(AKDCharacter& Pawn)
{
	UWorld* W = GetWorld();
	AKDCharacter* P = &Pawn;
	AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	APlayerController* PC = P->GetController<APlayerController>();
	AKDHUD* H = Cast<AKDHUD>(PC->GetHUD());
	auto T = [W]() { return AKDTrike::Get(W); };
	auto TA = [W]() -> AActor* { return AKDTrike::Get(W); };
	auto Box = [W]() -> AActor* { AKDTrike* X = AKDTrike::Get(W); return X ? X->Cargo.Get() : nullptr; };
	auto Clock = [GS](int32 Day, float M) { FKDClock C; C.Day = Day; C.Minute = M; GS->SetClock(C); };
	auto Put = [P](FVector At, const FVector& To) { At.Z = 97; P->ServerDevPlace(At, float((To - At).Rotation().Yaw)); };
	auto Settle = [this]() { return StepTime > 0.5f; };
	auto Row = [H](const FString& Part) { for (int32 i = 0; i < H->NumRows(); ++i) { if (H->RowText(i).Contains(Part)) { H->Pick(i); return; } } };
	auto Cem = [W]() -> AActor* { for (TActorIterator<AKDNpc> It(W); It; ++It) { if (It->Id == TEXT("Cem")) { return *It; } } return nullptr; };
	auto Beside = [=]() { const AActor* X = T(); Put(X->GetActorTransform().TransformPosition(FVector(30, -125, 0)), X->GetActorLocation()); };
	auto Behind = [=]() { const AActor* X = T(); Put(X->GetActorTransform().TransformPosition(FVector(-215, 0, 0)), X->GetActorLocation()); };
	auto Move = [=](double X, double Y, float Yaw) { AKDTrike* K = T(); K->SetActorLocationAndRotation(FVector(X * 100, -Y * 100, 2), FRotator(0, Yaw, 0)); K->DevSync(); };
	const TSharedRef<FVector> From = MakeShared<FVector>(FVector::ZeroVector);
	const TSharedRef<float> Top = MakeShared<float>(0.f);
	const TSharedRef<int32> Money = MakeShared<int32>(0);

	if (Mode == TEXT("RideHost"))
	{
		Add(TEXT("sunucu hazir, triportor kurulu"), [=]() { Clock(1, 480.f); GS->ClockSpeed = 1.f; AKDTrike::Spawn(*W, FVector(3350, 20, 2), 0.f); }, [=]() { return T() != nullptr; });
		Add(TEXT("konuk biner"), []() {}, [=]() { return T()->Driver && T()->Driver != P; }, 90.f);
		Add(TEXT("sunucuda arac ilerler, konuk koltukta"), [=]() { *From = T()->GetActorLocation(); }, [=]() { return T()->Driver && FVector::Dist(*From, T()->GetActorLocation()) > 1500.f && FVector::Dist(T()->Driver->GetActorLocation(), T()->Seat().GetLocation()) < 5.f; }, 30.f);
		Add(TEXT("konuk iner, sunucuda yuruyebilir"), []() {}, [=]() { return !T()->Driver && !T()->GetSpeed(); }, 30.f);
		Add(TEXT("konugun tamirhane vardiyasi ve isi"), []() {}, [=]() { for (APlayerState* X : GS->PlayerArray) { AKDPlayerState* K = Cast<AKDPlayerState>(X); if (K && K != PS && K->Get().ShiftDone == 1 && K->Get().JobId() == KDTrade::Garage) { return true; } } return false; }, 120.f);
		Add(TEXT("konuk bitirdigini gorur"), []() {}, [this]() { return StepTime > 2.5f; });
		Add(TEXT("sunucu 4 saniye donar"), []() { FPlatformProcess::Sleep(4.f); }, []() { return true; });
		auto Guest = [=]() -> AKDCharacter* { for (APlayerState* X : GS->PlayerArray) { if (X != PS) { return Cast<AKDCharacter>(X->GetPawn()); } } return nullptr; };
		auto Seal = [W]() -> AKDCrate* { for (TActorIterator<AKDCrate> It(W); It; ++It) { if (IsValid(*It) && It->Order == TEXT("eren_gece")) { return *It; } } return nullptr; };
		Add(TEXT("konuk uyariyi gorur"), []() {}, [this]() { return StepTime > 9.f; }, 12.f);
		Add(TEXT("gece, sandik konugun elinde"), [=]() { AKDPatrol::Get(W)->bHold = true; GS->ForcedFog = 0.f; GS->ForcedRain = 0.f; Clock(1, 1400.f); Guest()->ServerDevPlace(FVector(3200, -3450, 97), 180.f); FString Why; AKDNpcDirector::Get(W)->TakeOrder(*Guest()->GetPlayerState<AKDPlayerState>(), TEXT("eren_gece"), Why); if (Seal()) { Seal()->Use(*Guest()); } }, [=]() { return Seal() && Guest()->GetHeld() == Seal() && AKDPatrol::Get(W)->State == EKDPatrol::Tur; });
		Add(TEXT("devriye konuga sorar"), [=]() { AKDPatrol::Get(W)->DevPlace(FVector(2000, -3450, 0), 0.f); }, [=]() { return AKDPatrol::Get(W)->State == EKDPatrol::Sor && AKDPatrol::Get(W)->Target == Guest(); }, 12.f);
		Add(TEXT("konuk teslim eder, sunucuda el konur"), []() {}, [=]() { return !Seal() && AKDPatrol::Get(W)->State == EKDPatrol::Tur; }, 8.f);
		Add(TEXT("konuk ayrilir"), []() {}, [=]() { return GS->PlayerArray.Num() == 1; }, 60.f);
		return;
	}
	const bool bGuest = Mode == TEXT("RideGuest");
	auto Mount = [=, this](const FString& Name)
	{
		Add(Name + TEXT(": aracin yanina"), Beside, Settle);
		UseIt(Name + TEXT(": bin"), TA, [=]() { return T()->Driver == P && P->GetRide() == T() && P->IsBusy(); });
	};
	auto Dismount = [=, this](const FString& Name)
	{
		Add(Name + TEXT(": dur"), [this]() { Press(EKeys::S, true); }, [=, this]() { return StepTime > 0.2f && T()->GetSpeed() < 30.f; }, 8.f);
		Add(Name + TEXT(": in"), [this]() { Press(EKeys::E); }, [=, this]() { return StepTime > 0.6f && !P->GetRide() && !T()->Driver && FVector::Dist2D(P->GetActorLocation(), T()->GetActorLocation()) > 70.f && P->GetActorLocation().Z < 160.f; });
	};
	auto Cruise = [=, this](const FString& Name)
	{
		Add(Name, [=, this]() { *From = T()->GetActorLocation(); *Top = 0.f; Press(EKeys::W, true); }, [=]() { *Top = FMath::Max(*Top, T()->GetSpeed()); return FVector::Dist2D(*From, T()->GetActorLocation()) > 2600.f; }, 10.f);
		Add(TEXT("hiz siniri 25 km/sa, surucu koltukta"), []() {}, [=]() { return *Top > 600.f && *Top <= AKDTrike::MaxSpeed + 1.f && FVector::Dist(P->GetActorLocation(), T()->Seat().GetLocation()) < 5.f; });
	};
	if (bGuest)
	{
		Add(TEXT("arac konuga gelir"), []() {}, [=, this]() { return StepTime > 2.f && T() && T()->Cargo; }, 20.f);
		Mount(TEXT("konuk"));
		Cruise(TEXT("konuk rihtimda surer"));
		Dismount(TEXT("konuk"));
		Add(TEXT("konuk yurur"), [=, this]() { *From = P->GetActorLocation(); Press(EKeys::W, true); }, [=]() { return FVector::Dist2D(*From, P->GetActorLocation()) > 150.f; });
		Add(TEXT("konuk Cem'in yaninda"), [=]() { Put(Cem()->GetActorLocation() + Cem()->GetActorForwardVector() * 125.f, Cem()->GetActorLocation()); }, [this]() { return StepTime > 1.f; });
		UseIt(TEXT("konuk Cem ile konusur"), Cem, [H]() { return H->IsPanelOpen(); });
		Add(TEXT("konuk is alir"), [=]() { Row(TEXT("Tamirhanede")); }, [=]() { return PS->Get().bOnShift && PS->Get().JobId() == KDTrade::Garage && P->GetLook()->GetOutfit() == EKDOutfit::Tulum; });
		const TSharedRef<TWeakObjectPtr<AKDRepair>> Bay = MakeShared<TWeakObjectPtr<AKDRepair>>();
		auto Near = [=]() { const FVector B = (*Bay)->GetActorLocation(); Put(B + ((*Bay)->bOwnVehicle ? FVector(-165, 0, 0) : FVector(0, 165, 0)), B); };
		auto BayA = [=]() -> AActor* { return Bay->Get(); };
		auto Shelf = [W]() -> AActor* { for (TActorIterator<AKDStock> It(W); It; ++It) { if (It->Job == KDTrade::Garage) { return *It; } } return nullptr; };
		Add(TEXT("konuk arizali araci gorur"), [=]() { if (H->IsPanelOpen()) { H->Pick(H->NumRows() - 1); } }, [=]() { for (TActorIterator<AKDRepair> It(W); It; ++It) { if (It->State == EKDRepair::Arizali) { *Bay = *It; return true; } } return false; }, 12.f);
		Add(TEXT("konuk aracin yaninda"), Near, Settle);
		UseIt(TEXT("konuk dinler"), BayA, [=]() { return (*Bay)->State == EKDRepair::Dinlendi; });
		Add(TEXT("konuk dolapta"), [=]() { const FVector F = Shelf()->GetActorLocation(); Put(F + FVector(0, 125, 0), F); }, Settle);
		UseIt(TEXT("konuk listeyi acar"), Shelf, [H]() { return H->IsPanelOpen(); });
		Add(TEXT("konuk parcayi alir"), [=]() { Row(FKDBizData::Get().Fault((*Bay)->Fault)->Part); }, [=]() { return P->GetHeld() && P->GetHeld()->Item == (*Bay)->Fault && !P->IsBusy(); });
		Add(TEXT("konuk parcayla doner"), Near, Settle);
		UseIt(TEXT("konuk takar"), BayA, [=]() { return P->IsWorking() && H->IsPanelOpen() && !P->GetHeld(); });
		Add(TEXT("konugun isi biter"), []() {}, [=]() { return PS->Get().ShiftDone == 1 && !P->IsWorking() && !H->IsPanelOpen(); }, 25.f);
		Add(TEXT("zayif baglanti uyarisi cikar"), []() {}, [H]() { return H->LinkText().Contains(TEXT("Bağlantı zayıf")); }, 15.f);
		Add(TEXT("baglanti duzelince uyari kalkar"), []() {}, [H]() { return H->LinkText().IsEmpty(); }, 15.f);
		Add(TEXT("devriye konugun ekraninda sorar"), []() {}, [=, this]() { const AKDPatrol* G = AKDPatrol::Get(W); return G && !G->IsHidden() && G->State == EKDPatrol::Sor && G->Target == P && H->IsPanelOpen() && FVector::Dist2D(G->GetActorLocation(), P->GetActorLocation()) < 260.0; }, 40.f);
		Add(TEXT("teslim: sandik gider, borc konuga yazilir"), [=, this]() { *Money = PS->Get().Money; Row(TEXT("teslim et")); }, [=]() { return !P->GetHeld() && !H->IsPanelOpen() && PS->Get().Debt == 220 && PS->Get().Suspicion == 40 && PS->Get().Money == *Money - FMath::Min(150, *Money); }, 4.f);
		return;
	}

	Add(TEXT("10.30, para 700"), [=]() { Clock(1, 480.f); GS->ClockSpeed = 1.f; PS->ChangeMoney(700 - PS->Get().Money, TEXT("test")); }, [this]() { return StepTime > 2.f; });
	Add(TEXT("Cem'in yanina"), [=]() { Put(Cem()->GetActorLocation() + Cem()->GetActorForwardVector() * 125.f, Cem()->GetActorLocation()); }, Settle);
	UseIt(TEXT("Cem ile konus"), Cem, [H]() { return H->IsPanelOpen(); });
	Add(TEXT("triportor alinir, 400 lira"), [=]() { Row(TEXT("triportör satılık")); }, [=]() { return T() && T()->Cargo && PS->Get().Money == 300; });
	Add(TEXT("panel kapanir"), [=, this]() { if (H->IsPanelOpen()) { Press(EKeys::Escape); } }, [H]() { return !H->IsPanelOpen(); });
	Mount(TEXT("ilk"));
	Add(TEXT("yakit 5 lira"), []() {}, [=]() { return PS->Get().Money == 295 && T()->FuelDay == 1; });
	Shot(TEXT("T1_surucu"));
	Add(TEXT("omuz kamerasi"), [this]() { Press(EKeys::V); }, [this]() { return StepTime > 1.f; });
	Shot(TEXT("T1b_omuz"));
	Add(TEXT("goz kamerasi"), [this]() { Press(EKeys::V); }, [this]() { return StepTime > 0.6f; });
	Cruise(TEXT("rihtimda tam gaz"));
	Add(TEXT("saga donus"), [=, this]() { From->X = T()->GetActorRotation().Yaw; Press(EKeys::W, true); Press(EKeys::D, true); }, [=]() { return FMath::Abs(FRotator::NormalizeAxis(T()->GetActorRotation().Yaw - From->X)) > 12.f; }, 4.f);
	Dismount(TEXT("ilk"));
	Add(TEXT("uzaktan bak"), [=]() { const AActor* X = T(); Put(X->GetActorTransform().TransformPosition(FVector(330, 260, 0)), X->GetActorLocation()); }, [=, this]() { AimAt(T()->GetActorLocation() + FVector(0, 0, 80)); return StepTime > 1.f; });
	Shot(TEXT("T2_park"));
	Mount(TEXT("ayni gun"));
	Add(TEXT("ayni gun ikinci yakit yok"), []() {}, [=]() { return PS->Get().Money == 295; });
	Dismount(TEXT("ayni gun"));

	Add(TEXT("dort koli kasada, besincisi sigmaz"), [=]() { for (int32 i = 0; i < 5; ++i) { AKDCrate* C = GS->Biz->SpawnCrate(TEXT("ambalaj"), 5, 80, i == 0, FVector(2000 + i * 100, -100, 40)); if (AKDCargo* K = T()->Cargo) { if (K->FreeSlot() != INDEX_NONE) { C->PutOn(*K, K->FreeSlot()); } else { C->Use(*P); } } } }, [=, this]() { bool bOk = false; const FString Say = T()->Cargo->Prompt(*P, bOk); return StepTime > 1.f && !bOk && Say.Contains(TEXT("dolu")) && P->GetHeld(); });
	Add(TEXT("kasadaki malzeme rafta sayilmaz"), []() {}, [=]() { return GS->Biz->Stock(TEXT("ambalaj")) == 0; });
	Add(TEXT("elindeki yere"), [this]() { Press(EKeys::F); }, [=]() { return !P->GetHeld() && !P->IsBusy(); });
	Add(TEXT("kasanin arkasina"), Behind, Settle);
	Shot(TEXT("T3_kasa"));
	const TSharedRef<TWeakObjectPtr<AKDCrate>> One = MakeShared<TWeakObjectPtr<AKDCrate>>();
	UseIt(TEXT("kasadan al"), [=]() -> AActor* { if (!One->IsValid() || (*One)->GetShelf() != T()->Cargo) { for (TActorIterator<AKDCrate> It(W); It; ++It) { if (It->GetShelf() == T()->Cargo && It->GetSlot() == 0) { *One = *It; } } } return One->Get(); }, [=]() { return P->GetHeld() == One->Get() && !P->IsBusy(); });
	UseIt(TEXT("kasaya geri koy"), Box, [=]() { return !P->GetHeld() && (*One)->GetShelf() == T()->Cargo && !P->IsBusy(); });
	Add(TEXT("depo kolisi kasaya alinmaz"), [=]() { for (TActorIterator<AKDCrate> It(W); It; ++It) { if (It->Letter < 4 && !It->GetCarrier()) { It->Use(*P); return; } } }, [=]() { bool bOk = false; T()->Cargo->Prompt(*P, bOk); return P->GetHeld() && !bOk; });
	Add(TEXT("depo kolisi yere"), []() {}, [=]() { return !P->IsBusy(); });
	Add(TEXT("birak"), [this]() { Press(EKeys::F); }, [=]() { return !P->GetHeld() && !P->IsBusy(); });
	Add(TEXT("yuklu yola cik"), [=]() { Move(60, 0.3, 0); }, Settle);
	Mount(TEXT("yuklu"));
	Cruise(TEXT("yuklu surus"));
	Add(TEXT("koliler kasada kalir"), []() {}, [=]() { int32 N = 0; for (TActorIterator<AKDCrate> It(W); It; ++It) { N += It->GetShelf() == T()->Cargo && FVector::Dist(It->GetActorLocation(), T()->GetActorLocation()) < 200.f; } return N == 4; });
	Dismount(TEXT("yuklu"));
	Add(TEXT("duvara bak"), [=]() { Move(48, -2.6, -90); }, Settle);
	Mount(TEXT("duvar"));
	Add(TEXT("duvara carp: durur, koliler dokulur, paket zedelenir"), [this]() { Press(EKeys::W, true); }, [=]() { int32 N = 0, Hurt = 0; for (TActorIterator<AKDCrate> It(W); It; ++It) { N += It->GetShelf() == T()->Cargo; Hurt += It->IsPacked() && It->Quality == 70; } return N == 0 && Hurt == 1 && T()->GetSpeed() == 0.f; }, 8.f);
	Shot(TEXT("T4_carpisma"));
	Dismount(TEXT("duvar"));
	Add(TEXT("denize bak"), [=]() { Move(60, 0.0, 90); }, Settle);
	Mount(TEXT("deniz"));
	Add(TEXT("rihtim kenarinda durur, denize dusmez"), [this]() { Press(EKeys::W, true); }, [=, this]() { return StepTime > 4.f && T()->GetActorLocation().Z > -20.f && T()->GetActorLocation().Y < 520.f; }, 6.f);
	Dismount(TEXT("deniz"));
	Add(TEXT("gece fari"), [=]() { Move(50, 0.3, 0); Clock(1, 1290.f); }, Settle);
	Mount(TEXT("gece"));
	Shot(TEXT("T5_gece"));
	Dismount(TEXT("gece"));
	Add(TEXT("bakim gecikir"), [=]() { T()->CareDay = -20; }, [=]() { return T()->CareDue(); });
	Add(TEXT("bakimsiz: yanina"), Beside, Settle);
	UseIt(TEXT("bakimsiz: birinci deneme"), TA, [=, this]() { return StepTime > 0.4f && !P->GetRide(); });
	UseIt(TEXT("bakimsiz: ikinci deneme"), TA, [=, this]() { return StepTime > 0.4f && !P->GetRide(); });
	UseIt(TEXT("bakimsiz: ucuncude calisir"), TA, [=]() { return P->GetRide() != nullptr; });
	Dismount(TEXT("bakimsiz"));
	Add(TEXT("kayit ve yukleme"), [=]()
	{
		for (TActorIterator<AKDCrate> It(W); It; ++It) { if (It->Letter == 4 && T()->Cargo->FreeSlot() == 0) { It->PutOn(*T()->Cargo, 0); } }
		*From = T()->GetActorLocation(); *Money = T()->FuelDay;
		FKDBizSave S; GS->Biz->Store(S);
		for (TActorIterator<AKDCrate> It(W); It; ++It) { if (It->Letter == 4) { It->Destroy(); } }
		T()->Cargo->Destroy(); T()->Destroy();
		GS->Biz->Load(S); GS->Biz->Restore();
	}, [=, this]() { int32 N = 0; for (TActorIterator<AKDCrate> It(W); It; ++It) { N += IsValid(*It) && It->GetShelf() == T()->Cargo; } return StepTime > 0.5f && T() && T()->CareDay == -20 && T()->FuelDay == *Money && FVector::Dist(T()->GetActorLocation(), *From) < 5.f && N == 1; });
}
