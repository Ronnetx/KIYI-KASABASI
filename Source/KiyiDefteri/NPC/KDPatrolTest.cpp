#include "KDDevTester.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "KDHUD.h"
#include "KDPlayerState.h"
#include "KDProps.h"
#include "NPC/KDNpcDirector.h"
#include "NPC/KDPatrol.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

/** -PatrolTest: tur, isik ve karanlik, soru, yalan, teslim, kacma, birakma. */
void AKDDevTester::BuildPatrol(AKDCharacter& Pawn)
{
	UWorld* W = GetWorld();
	AKDCharacter* P = &Pawn;
	AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	AKDHUD* H = Cast<AKDHUD>(P->GetController<APlayerController>()->GetHUD());
	AKDNpcDirector* Dir = AKDNpcDirector::Get(W);
	AKDPatrol* G = AKDPatrol::Get(W);
	auto Clock = [GS](int32 Day, float M) { FKDClock C; C.Day = Day; C.Minute = M; GS->SetClock(C); };
	auto Put = [P](double X, double Y, float Yaw) { P->ServerDevPlace(FVector(X * 100, -Y * 100, 97), Yaw); };
	auto Guard = [G](double X, double Y, float Yaw) { G->DevPlace(FVector(X * 100, -Y * 100, 0), Yaw); };
	auto Box = [W]() -> AKDCrate* { for (TActorIterator<AKDCrate> It(W); It; ++It) { if (IsValid(*It) && It->Order == TEXT("eren_gece")) { return *It; } } return nullptr; };
	auto Row = [H](const TCHAR* Part) { for (int32 i = 0; i < H->NumRows(); ++i) { if (H->RowText(i).Contains(Part)) { H->Pick(i); return; } } };
	// Yeni gece: sandik elde, devriye uzakta bekler.
	auto Night = [=, this](int32 Day, const FString& Name, int32 Money)
	{
		Add(Name + TEXT(": gunduz"), [=]() { Clock(Day, 600.f); }, [this]() { return StepTime > 1.f; });
		Add(Name + TEXT(": sandik elde"), [=]() { GS->ForcedRain = 0.f; GS->ForcedFog = 0.f; PS->Edit().Suspicion = 0; PS->Edit().Debt = 0; PS->ChangeMoney(Money - PS->Get().Money, TEXT("test")); G->bHold = true; Clock(Day, 1400.f); Put(20, 60, 0); GS->Orders.RemoveAll([](const FKDOrder& O) { return O.Id == TEXT("eren_gece"); }); FString Why; Dir->TakeOrder(*PS, TEXT("eren_gece"), Why); if (Box()) { Box()->Use(*P); } }, [=]() { return P->GetHeld() == Box() && Box() && !P->IsBusy() && G->State == EKDPatrol::Tur; });
	};
	const TSharedRef<FVector> From = MakeShared<FVector>(FVector::ZeroVector);
	const TSharedRef<float> Len = MakeShared<float>(0.f);

	Add(TEXT("gunduz devriye yok"), [=]() { Clock(1, 600.f); }, [=, this]() { return StepTime > 1.f && G->State == EKDPatrol::Yok && G->IsHidden(); });
	Add(TEXT("gece tura cikar"), [=]() { Put(20, 60, 0); Clock(1, 1330.f); }, [=]() { return G->State == EKDPatrol::Tur && !G->IsHidden(); });
	Add(TEXT("turu 80-110 saniyede tamamlar"), [=]() { *From = G->GetActorLocation(); *Len = 0.f; }, [=, this]() { *Len = FMath::Max(*Len, float(FVector::Dist2D(*From, G->GetActorLocation()))); return StepTime > 80.f && *Len > 6000.f && FVector::Dist2D(*From, G->GetActorLocation()) < 300.0; }, 110.f);

	Night(1, TEXT("karanlik"), 500);
	Add(TEXT("huzme disinda, comelmis ve karanlikta gorulmez"), [=, this]() { Guard(20, 34.5, 0); Put(28, 30, 180); Press(EKeys::C); }, [=, this]() { return StepTime > 4.f && P->bIsCrouched && G->State == EKDPatrol::Tur && G->GetAlert(*P) == 0.f; }, 5.f);
	Add(TEXT("yuksuz gezen durdurulmaz"), [=, this]() { Press(EKeys::C); P->DropHeld(); Box()->SetActorLocation(FVector(500, -7000, 20)); Guard(20, 34.5, 0); Put(26, 34.5, 180); }, [=, this]() { return StepTime > 3.f && G->State == EKDPatrol::Tur && PS->Get().Suspicion == 0; }, 4.f);

	Night(2, TEXT("yalan tutmaz"), 500);
	Add(TEXT("huzmede gorulur, kovalar ve sorar"), [=]() { Guard(20, 34.5, 0); Put(32, 34.5, 180); }, [=]() { return G->State == EKDPatrol::Sor && H->IsPanelOpen() && PS->Get().Suspicion == 10; }, 10.f);
	Add(TEXT("devriyeye bak"), [=, this]() { AimAt(G->GetActorLocation() + FVector(0, 0, 130)); }, [this]() { return StepTime > 0.5f; });
	Shot(TEXT("D1_devriye"));
	Add(TEXT("yalan curur: el koyma, 150 ceza, suphe 55, 220 borc"), [=]() { Row(TEXT("Selin")); }, [=, this]() { return StepTime > 0.5f && !P->GetHeld() && !Box() && PS->Get().Money == 350 && PS->Get().Suspicion == 55 && PS->Get().Debt == 220 && G->State == EKDPatrol::Tur; });

	Night(3, TEXT("yalan tutar"), 500);
	Add(TEXT("bugun Selin'e balik goturulmus"), [=]() { GS->Orders.RemoveAll([](const FKDOrder& O) { return O.Id == TEXT("selin_balik"); }); FKDOrder O; O.Id = TEXT("selin_balik"); O.Owner = PS->GetPlayerName(); O.State = EKDOrder::Teslim; O.DoneDay = 3; GS->Orders.Add(O); Guard(20, 34.5, 0); Put(32, 34.5, 180); }, [=]() { return G->State == EKDPatrol::Sor && H->IsPanelOpen(); }, 10.f);
	Add(TEXT("inanir, sandik sende kalir"), [=]() { Row(TEXT("Selin")); }, [=, this]() { return StepTime > 1.f && P->GetHeld() && PS->Get().Money == 500 && PS->Get().Debt == 0 && PS->Get().Suspicion == 10 && G->State == EKDPatrol::Tur; });

	Night(4, TEXT("kacis"), 500);
	Add(TEXT("sorulur"), [=]() { Guard(20, 34.5, 0); Put(32, 34.5, 180); }, [=]() { return G->State == EKDPatrol::Sor && H->IsPanelOpen(); }, 10.f);
	Add(TEXT("kac: kovalar"), [=]() { Row(TEXT("Kaç")); }, [=]() { return G->State == EKDPatrol::Kos && P->GetHeld(); }, 1.f);
	Add(TEXT("Arka Gecit'te izini kaybettirir"), [=]() { Put(40, 62, 90); }, [=, this]() { return StepTime > 0.5f && G->State == EKDPatrol::Tur && P->GetHeld() && PS->Get().Debt == 0 && PS->Get().Suspicion == 10; }, 5.f);

	Night(5, TEXT("ikinci yakalanma"), 100);
	Add(TEXT("yine sorulur"), [=]() { Guard(20, 34.5, 0); Put(32, 34.5, 180); }, [=]() { return G->State == EKDPatrol::Sor && H->IsPanelOpen(); }, 10.f);
	Add(TEXT("kacip yakalanan soru gormez, ceza parasi kadar"), [=]() { Row(TEXT("Kaç")); }, [=]() { return !Box() && PS->Get().Money == 0 && PS->Get().Debt == 220 && PS->Get().Suspicion == 40; }, 8.f);

	Night(6, TEXT("birakma"), 500);
	Add(TEXT("sorulur"), [=]() { Guard(20, 34.5, 0); Put(32, 34.5, 180); }, [=]() { return G->State == EKDPatrol::Sor && H->IsPanelOpen(); }, 10.f);
	Add(TEXT("kacilir"), [=]() { Row(TEXT("Kaç")); }, [=]() { return G->State == EKDPatrol::Kos && P->GetHeld() && !H->IsPanelOpen(); }, 1.f);
	Add(TEXT("sandigi birakan ceza almaz, borclanir"), [this]() { Press(EKeys::F); }, [=]() { return !Box() && PS->Get().Money == 500 && PS->Get().Debt == 220 && PS->Get().Suspicion == 10 && G->State == EKDPatrol::Tur; });
	Add(TEXT("sabah evine doner"), [=]() { G->bHold = false; Clock(6, 1690.f); }, [=]() { return G->State == EKDPatrol::Yok; });
}
