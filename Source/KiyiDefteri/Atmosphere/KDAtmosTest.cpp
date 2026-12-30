#include "KDDevTester.h"
#include "KDCharacter.h"
#include "KDGameMode.h"
#include "KDGameState.h"
#include "KDHUD.h"
#include "KDWeather.h"
#include "KDWorld.h"
#include "Atmosphere/KDLight.h"
#include "Atmosphere/KDSettings.h"
#include "NPC/KDNpc.h"
#include "NPC/KDNpcDirector.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "RHI.h"
#include "Scalability.h"

/** -AtmosTest: isik, hava, islaklik, ses, NPC ve ayar senaryolari. -AtmosShot: goruntuler. -AtmosPerf: kaliteye gore sure. */
void AKDDevTester::BuildAtmos(AKDCharacter& Pawn)
{
	UWorld* W = GetWorld();
	AKDCharacter* P = &Pawn;
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	AKDGameMode* GM = W->GetAuthGameMode<AKDGameMode>();
	AKDHUD* H = Cast<AKDHUD>(P->GetController<APlayerController>()->GetHUD());
	AKDSky* Sky = nullptr;
	for (TActorIterator<AKDSky> It(W); It; ++It) { Sky = *It; }
	auto Clock = [GS](int32 Day, float M) { FKDClock C; C.Day = Day; C.Minute = M; GS->SetClock(C); };
	auto Stand = [P](double X, double Y, float Yaw, float Pitch = 0.f) { P->GetCharacterMovement()->StopMovementImmediately(); P->SetActorLocation(FVector(X * 100, -Y * 100, Y > 60 ? 560 : 100), false, nullptr, ETeleportType::TeleportPhysics); P->GetController()->SetControlRotation(FRotator(Pitch, Yaw, 0.f)); };
	auto Lamps = [W]() { int32 N = 0; for (TActorIterator<AKDLamp> It(W); It; ++It) { N += It->GetLight()->IsVisible(); } return N; };
	auto Lights = [W]() { int32 N = 0; for (TActorIterator<AKDLight> It(W); It; ++It) { N += It->IsOn(); } return N; };
	auto Fx = [W]() { return AKDWeatherFx::Get(W); };
	GS->bClockPaused = true;

	if (Mode == TEXT("AtmosShot") || Mode == TEXT("AtmosPerf"))
	{
		H->SetPlain(true);
		struct FView { const TCHAR* Name; const TCHAR* Scene; double X, Y; float Yaw, Pitch; float Minute; const TCHAR* State; };
		static const FView Views[] = {
			{ TEXT("A01_gece_carsi"), TEXT("yagmurlu_gece"), 52, 34.4, 8, 3 },
			{ TEXT("A02_gece_rihtim"), TEXT("yagmurlu_gece"), 22, 0.4, 12, 3 },
			{ TEXT("A03_gece_deniz"), TEXT("yagmurlu_gece"), 74, -1.5, 90, 4 },
			{ TEXT("A04_gece_depo"), TEXT("yagmurlu_gece"), 106, -1, -35, 6 },
			{ TEXT("A05_gece_lokanta"), TEXT("yagmurlu_gece"), 66, 33, -90, 4 },
			{ TEXT("A06_gun_carsi"), TEXT("acik_gun"), 52, 34.4, 8, 3 },
			{ TEXT("A07_gun_rihtim"), TEXT("acik_gun"), 22, 0.4, 12, 3 },
			{ TEXT("A08_gun_deniz"), TEXT("acik_gun"), 74, -1.5, 90, 0 },
			{ TEXT("A09_firtina"), TEXT("firtina"), 74, -1.5, 60, 0 },
			{ TEXT("A10_sis"), TEXT("sisli_sabah"), 22, 0.4, 12, 3 },
			{ TEXT("A11_tamirhane"), TEXT("yagmurlu_gece"), 35, 5.5, -110, 0 },
			{ TEXT("A12_depo_ici"), TEXT("yagmurlu_gece"), 110, 7, -60, 2 },
			{ TEXT("A13_gecit"), TEXT("acik_gun"), 26, 70, 0, 3 },
			{ TEXT("A14_gunbatimi"), nullptr, 100, -2, 165, 4, 1070, TEXT("parcali") },
			{ TEXT("A15_safak"), nullptr, 30, 0, 0, 4, 425, TEXT("acik") },
			{ TEXT("A16_yer"), TEXT("yagmurlu_gece"), 30, 1.0, 20, -35 },
			{ TEXT("A17_duvar"), TEXT("acik_gun"), 18, 1.5, -80, 5 },
			{ TEXT("A18_kapali"), nullptr, 52, 34.4, 188, 3, 720, TEXT("kapali") },
			{ TEXT("G1_acik"), nullptr, 74, -1.5, 90, 15, 720, TEXT("acik") },
			{ TEXT("G2_parcali"), nullptr, 74, -1.5, 90, 15, 720, TEXT("parcali") },
			{ TEXT("G3_kapali"), nullptr, 74, -1.5, 90, 15, 720, TEXT("kapali") },
			{ TEXT("G4_siddetli"), nullptr, 74, -1.5, 90, 15, 720, TEXT("siddetli") },
		};
		const bool bPerf = Mode == TEXT("AtmosPerf");
		if (bPerf)
		{
			for (const TCHAR* C : { TEXT("t.MaxFPS 0"), TEXT("r.VSync 0") }) { GEngine->Exec(W, C); }
			if (FParse::Param(FCommandLine::Get(), TEXT("Profil")))
			{
				for (int32 Q : { 2, 3 })
				{
					Add(FString::Printf(TEXT("profil %d"), Q), [=]() { UKDSettings::Get().Quality = Q; UKDSettings::Get().Apply(); GM->SetScene(Views[3].Scene); Stand(Views[3].X, Views[3].Y, Views[3].Yaw, Views[3].Pitch); }, [this]() { return StepTime > 5.f; });
					Add(TEXT("dokum"), [=]() { GEngine->Exec(W, TEXT("ProfileGPU")); }, [this]() { return StepTime > 2.f; });
				}
				return;
			}
			for (int32 Q = 0; Q < 4; ++Q)
			{
				Add(FString::Printf(TEXT("kalite %d"), Q), [=, this]() { UKDSettings::Get().Quality = Q; UKDSettings::Get().Apply(); }, [this]() { return StepTime > 1.5f; });
				for (int32 v : { 0, 3, 6 })
				{
					const FView* V = &Views[v];
					TSharedRef<TArray<float>> Cpu = MakeShared<TArray<float>>(), Gpu = MakeShared<TArray<float>>();
					Add(FString::Printf(TEXT("olcum %s"), V->Name), [=, this]() { GM->SetScene(V->Scene); Stand(V->X, V->Y, V->Yaw, V->Pitch); }, [=, this]()
					{
						if (StepTime < 2.f) { return false; }
						Cpu->Add(float(FApp::GetDeltaTime()) * 1000.f);
						Gpu->Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
						if (StepTime < 4.5f) { return false; }
						Cpu->Sort(); Gpu->Sort();
						FVector2D S; GEngine->GameViewport->GetViewportSize(S);
						UE_LOG(LogTemp, Display, TEXT("OYUN SONUC PERF %.0fp %s %s | kare %.1f ms, %%95 %.1f ms | GPU %.1f ms | %d kare"), S.Y, UKDSettings::QualityName(Q), V->Name,
							(*Cpu)[Cpu->Num() / 2], (*Cpu)[Cpu->Num() * 95 / 100], (*Gpu)[Gpu->Num() / 2], Cpu->Num());
						return true;
					});
				}
			}
			return;
		}
		FString Only;
		FParse::Value(FCommandLine::Get(), TEXT("Kare="), Only);
		for (const FView& V : Views)
		{
			const FView* C = &V;
			if (!Only.IsEmpty() && !FString(V.Name).Contains(Only)) { continue; }
			Add(FString(TEXT("hazirla ")) + V.Name, [=, this]()
			{
				if (C->Scene) { GM->SetScene(C->Scene); } else { Clock(1, C->Minute); GS->ForcedState = C->State; GS->SnapWeather(0.f); }
				Stand(C->X, C->Y, C->Yaw, C->Pitch);
			}, [this]() { return StepTime > (Index == 0 ? 8.f : 3.5f); }, 12.f);
			Shot(V.Name);
		}
		return;
	}

	Add(TEXT("varliklar yuklu: Niagara, sesler, malzeme parametreleri"), []() {}, [=, this]() { return Fx() && Fx()->IsReady() && Sky && KDMaterialOk(); });
	TSharedRef<TArray<float>> A = MakeShared<TArray<float>>();
	Add(TEXT("1 sabah"), [=, this]() { GS->ForcedState = TEXT("acik"); GS->SnapWeather(0.f); Clock(1, 560.f); Stand(30, 0, 0); }, [=, this]() { if (StepTime < 1.5f) { return false; } *A = { Sky->GetSunPitch(), Sky->GetSunLux(), Sky->GetNight() }; return true; });
	Add(TEXT("1 saat akarken gunes doner"), [=, this]() { GS->bClockPaused = false; GS->ClockSpeed = 20.f; }, [=, this]() { return FMath::Abs(Sky->GetSunPitch() - (*A)[0]) > 2.f; }, 40.f);
	Add(TEXT("1 aksama dogru alcalir, solar, gece artar"), [=, this]() { GS->ClockSpeed = 1.f; GS->bClockPaused = true; Clock(1, 1075.f); }, [=, this]() { return Sky->GetSunPitch() > (*A)[0] + 15.f && Sky->GetSunLux() < (*A)[1] * 0.6f && Sky->GetNight() > 0.5f; });
	Add(TEXT("4 oglen lambalar sonuk"), [=, this]() { Clock(1, 750.f); }, [=, this]() { return Lamps() == 0; });
	Add(TEXT("4 gece butun sokak lambalari ve dukkan isiklari yanar"), [=, this]() { *A = { float(Lights()) }; Clock(1, 1100.f); }, [=, this]() { return Lamps() >= 13 && Lights() > (*A)[0] + 15; });
	Add(TEXT("golge ureten lamba sayisi sinirli"), []() {}, [=, this]() { int32 N = 0; for (TActorIterator<AKDLamp> It(W); It; ++It) { N += It->GetLight()->IsVisible() && It->GetLight()->CastShadows; } return StepTime > 1.f && N <= UKDSettings::Get().ShadowLamps() && (N > 0 || !FApp::CanEverRender()); });

	Add(TEXT("2 yagmur baslar, gecis aniden olmaz"), [=, this]() { Clock(1, 760.f); GS->ForcedState = TEXT("firtina"); }, [=, this]() { return StepTime > 1.f && GS->GetRain() > 0.03f && GS->GetRain() < 0.3f; }, 3.f);
	Add(TEXT("2 zemin islanir"), []() {}, [=, this]() { return GS->GetGroundWet() > 0.6f && GS->GetRain() > 0.95f; }, 60.f);
	Add(TEXT("disarida yagmur katmani acik, ses acik"), []() {}, [=, this]() { return StepTime > 2.f && Fx()->GetRainLayers() >= 1 && Fx()->GetOpenness() > 0.7f && Fx()->GetLevel(AKDWeatherFx::Yagmur) > 0.7f; }, 8.f);
	if (!FParse::Param(FCommandLine::Get(), TEXT("nosound"))) { Add(TEXT("ses aygitiyla ortam sesleri calar"), []() {}, [=, this]() { return StepTime > 1.f && Fx()->CountPlaying() >= 3; }, 6.f); }
	Add(TEXT("firtinada simsek cakar"), []() {}, [=, this]() { return GS->Flash() > 0.1f; }, 40.f);
	Add(TEXT("5 depoya girince yagmur sesi bogulur, cati sesi gelir"), [=, this]() { Stand(115, 18, -90); }, [=, this]() { return Fx()->GetOpenness() < 0.1f && Fx()->GetLevel(AKDWeatherFx::Yagmur) < 0.35f && Fx()->GetLevel(AKDWeatherFx::Cati) > 0.6f; }, 8.f);
	Add(TEXT("5 disari cikinca geri gelir"), [=, this]() { Stand(115, 0, 0); }, [=, this]() { return Fx()->GetLevel(AKDWeatherFx::Yagmur) > 0.7f && Fx()->GetLevel(AKDWeatherFx::Cati) < 0.2f; }, 8.f);
	Add(TEXT("3 yagmur diner"), [=, this]() { *A = { 1.f }; GS->ForcedState = TEXT("acik"); }, [=, this]() { return GS->GetRain() < 0.01f; }, 20.f);
	Add(TEXT("3 zemin hemen kurumaz, zamanla kurur"), [=, this]() { *A = { GS->GetGroundWet() }; }, [=, this]() { const float D = (*A)[0] - GS->GetGroundWet(); return StepTime > 20.f && D > 0.08f && D < 0.3f; }, 25.f);
	Add(TEXT("3 sonunda tamamen kurur"), []() {}, [=, this]() { return GS->GetGroundWet() < 0.01f; }, 170.f);

	// Selin 19.00'dan sonra, Deniz ve Cem is cikisi disarida olur.
	Add(TEXT("6 NPC yagmuru fark eder ve soyler"), [=, this]() { Clock(1, 1085.f); }, [this]() { return StepTime > 3.f; });
	Add(TEXT("6 hava degisince bir soz"), [=, this]() { GS->ForcedState = TEXT("hafif"); }, [=, this]()
	{
		for (const AKDNpc* N : AKDNpcDirector::Get(W)->All()) { for (const FKDWeatherSay& S : FKDWeatherData::Get().Say) { if (S.State == TEXT("hafif") && S.Npc == N->Id && N->GetLine() == S.Text) { return true; } } }
		return false;
	}, 15.f);

	Add(TEXT("takvim: ForcedState kalkinca haftalik havaya doner"), [=, this]() { GS->ForcedState = NAME_None; Clock(2, 1260.f); }, [=, this]() { return GS->GetWeather().Id == TEXT("siddetli") && FMath::IsNearlyEqual(GS->GetRain(), 0.7f, 0.01f); }, 20.f);

	auto Tap = [this](const FString& Name, FKey K, TFunction<bool()> Ok) { Add(Name, [this, K]() { Press(K); }, [this, Ok]() { return StepTime > 0.2f && Ok(); }, 3.f); };
	Tap(TEXT("8 menu acilir"), EKeys::Escape, [=, this]() { return H->IsPanelOpen(); });
	Tap(TEXT("8 goruntu ayarlari"), EKeys::Three, [=, this]() { return H->RowText(0).StartsWith(TEXT("Grafik kalitesi")); });
	for (int32 i = 1; i <= 4; ++i)
	{
		const int32 Q = (2 + i) % 4;
		Tap(FString::Printf(TEXT("8 kalite %s"), UKDSettings::QualityName(Q)), EKeys::One, [=, this]()
		{
			static const float Res[] = { 60.f, 67.f, 77.f, 100.f };
			const Scalability::FQualityLevels L = Scalability::GetQualityLevels();
			return UKDSettings::Get().Quality == Q && L.ShadowQuality == Q && L.ReflectionQuality == Q && L.EffectsQuality == Q && FMath::IsNearlyEqual(L.ResolutionQuality, Res[Q], 1.f);
		});
	}
	for (int32 i = 0; i < 4; ++i) { Tap(FString::Printf(TEXT("9 hareket bulanikligi %d"), (2 + i) % 4), EKeys::Three, [=, this]() { const float B = Sky->GetPost().MotionBlurAmount; return UKDSettings::Get().MotionBlur == (2 + i) % 4 && ((2 + i) % 4 == 0 ? B == 0.f : B > 0.f); }); }
	Tap(TEXT("8 mercek damlasi acilir"), EKeys::Eight, [=, this]() { return UKDSettings::Get().bLensDrops; });
	Tap(TEXT("8 geri"), EKeys::Nine, [=, this]() { return H->RowText(0) == TEXT("Oyuna dön"); });
	Tap(TEXT("8 kamera ayarlari"), EKeys::Four, [=, this]() { return H->RowText(0).StartsWith(TEXT("Fare")); });
	Add(TEXT("8 gorus acisi degisir"), [=, this]() { *A = { P->ViewAngle }; this->Press(EKeys::Two); }, [=, this]() { return P->ViewAngle != (*A)[0]; });
	Tap(TEXT("8 menu kapanir"), EKeys::Escape, [=, this]() { return !H->IsPanelOpen(); });
	Tap(TEXT("sinematik gorunum acilir"), EKeys::F4, [=, this]() { return UKDSettings::Get().bCinema && Sky->GetPost().DepthOfFieldFstop < 3.f; });
	Tap(TEXT("sinematik gorunum kapanir, oyun net"), EKeys::F4, [=, this]() { return !UKDSettings::Get().bCinema && Sky->GetPost().DepthOfFieldFocalDistance == 0.f; });
	Add(TEXT("12 hazir sahne kurulur"), [=, this]() { GM->SetScene(TEXT("yagmurlu_gece")); Stand(52, 34.4, 8); }, [=, this]() { return StepTime > 2.f && GS->GetWeather().Id == TEXT("hafif") && GS->GetGroundWet() > 0.95f && Lamps() >= 13; });
	Add(TEXT("12 sahnede NPC sokakta yurur"), [=, this]() { GS->bClockPaused = false; }, [=, this]() { for (const AKDNpc* N : AKDNpcDirector::Get(W)->All()) { if (!N->IsInside() && N->GetVelocity().Size2D() > 50.f) { return true; } } return false; }, 40.f);
	Add(TEXT("kayit islakligi korur"), [=, this]() { GS->bClockPaused = true; GM->SaveGame(); GS->SnapWeather(0.f); *A = { GM->LoadGame() ? 1.f : 0.f }; }, [=, this]() { return (*A)[0] > 0.f && GS->GetGroundWet() > 0.9f; }, 1.f);
}

bool AKDDevTester::KDMaterialOk() const
{
	for (const TCHAR* N : { TEXT("M_AnaBeton"), TEXT("M_AnaBoya"), TEXT("M_AnaMetal"), TEXT("M_AnaPas"), TEXT("M_AnaAsfalt"), TEXT("M_AnaZemin"), TEXT("M_AnaCam"), TEXT("M_AnaAhsap"), TEXT("M_AnaKarton"), TEXT("M_AnaSu"), TEXT("M_MercekDamla") })
	{
		if (!LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), N, N))) { return false; }
	}
	return true;
}
