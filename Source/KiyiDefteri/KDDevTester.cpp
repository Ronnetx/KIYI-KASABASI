#include "KDDevTester.h"
#include "KDCharacter.h"
#include "KDGameState.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "KDAnim.h"
#include "KDGameMode.h"
#include "KDHUD.h"
#include "KDPlayerState.h"
#include "KDRules.h"
#include "Components/SkeletalMeshComponent.h"

/** Zorla cikar, cunku normal cikis hata kodunu kaybediyor. */
static void Finish(uint8 Code)
{
	GLog->Flush();
	FPlatformMisc::RequestExitWithStatus(true, Code);
}

AKDDevTester::AKDDevTester()
{
	PrimaryActorTick.bCanEverTick = true;
	bShots = FParse::Param(FCommandLine::Get(), TEXT("Shots"));
	bInput = FParse::Param(FCommandLine::Get(), TEXT("InputTest"));
	for (const TCHAR* M : { TEXT("PlayTest"), TEXT("LoadTest"), TEXT("CoopTest"), TEXT("LookTest") }) { if (FParse::Param(FCommandLine::Get(), M)) { Mode = M; } }
	FParse::Value(FCommandLine::Get(), TEXT("Bot="), Who);
}

bool AKDDevTester::IsWanted()
{
	for (const TCHAR* M : { TEXT("RouteTest"), TEXT("InputTest"), TEXT("Shots"), TEXT("PlayTest"), TEXT("LoadTest"), TEXT("CoopTest"), TEXT("LookTest") }) { if (FParse::Param(FCommandLine::Get(), M)) { return true; } }
	return false;
}

bool AKDDevTester::PlaceAt(AKDCharacter& Pawn, const FVector2D& Metres) const
{
	const FVector2D W = FKDRoute::ToWorld(Metres);
	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(&Pawn);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, FVector(W, 5000.0), FVector(W, -500.0), ECC_Pawn, Params)) { return false; }
	Pawn.GetCharacterMovement()->StopMovementImmediately();
	Pawn.SetActorLocation(Hit.Location + FVector(0, 0, Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.f), false, nullptr, ETeleportType::TeleportPhysics);
	return true;
}

void AKDDevTester::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AKDCharacter* Pawn = PC ? Cast<AKDCharacter>(PC->GetPawn()) : nullptr;
	if (!Pawn) { return; }
	if (!Mode.IsEmpty()) { TickSteps(*Pawn, DeltaSeconds); return; }
	if (bInput) { TickInput(*Pawn, DeltaSeconds); return; }
	if (bShots) { TickShots(*Pawn, DeltaSeconds); } else { TickRoutes(*Pawn, DeltaSeconds); }
}

void AKDDevTester::TickRoutes(AKDCharacter& Pawn, float DeltaSeconds)
{
	if (Routes.IsEmpty())
	{
		Routes = FKDRoute::Load();
		if (Routes.IsEmpty()) { Finish(2); return; }
	}
	if (Pause > 0.0) { Pause -= DeltaSeconds; return; } // Varista dur: sureolcer durmayi bekler.
	if (Index >= Routes.Num())
	{
		UE_LOG(LogTemp, Display, TEXT("ROTA SONUC: %d guzergah, %d hata"), Routes.Num(), Failures);
		Finish(Failures ? 1 : 0);
		SetActorTickEnabled(false);
		return;
	}
	const FKDRoute& R = Routes[Index];
	if (Next == 0)
	{
		PlaceAt(Pawn, R.Path[0]);
		Pawn.SetLoaded(R.bLoaded);
		Next = 1; Elapsed = 0.0; Wait = 0.5;
		return;
	}
	if (Wait > 0.0) { Wait -= DeltaSeconds; return; }

	Elapsed += DeltaSeconds;
	const FVector2D Delta = FKDRoute::ToWorld(R.Path[Next]) - FVector2D(Pawn.GetActorLocation());
	const bool bLast = Next == R.Path.Num() - 1;
	if (Delta.Size() < 50.0)
	{
		if (!bLast) { ++Next; return; }
		const double Diff = 100.0 * (Elapsed - R.PlanSeconds) / R.PlanSeconds;
		const bool bOk = FMath::Abs(Diff) <= 15.0;
		Failures += bOk ? 0 : 1;
		UE_LOG(LogTemp, Display, TEXT("ROTA %s | %s | olculen %.1f sn | plan %.0f sn | fark %%%+.1f"), bOk ? TEXT("TAMAM") : TEXT("HATA"), *R.Name, Elapsed, R.PlanSeconds, Diff);
		++Index; Next = 0; Pause = 1.0;
		return;
	}
	if (Elapsed > R.PlanSeconds * 2.0)
	{
		const FVector L = Pawn.GetActorLocation();
		UE_LOG(LogTemp, Display, TEXT("ROTA HATA | %s | takildi, x=%.1f y=%.1f z=%.1f, hedef nokta %d"), *R.Name, L.X / 100, -L.Y / 100, L.Z / 100, Next);
		++Failures; ++Index; Next = 0;
		return;
	}
	Pawn.AddMovementInput(FVector(Delta.GetSafeNormal(), 0.0), 1.f);
}

void AKDDevTester::TickInput(AKDCharacter& Pawn, float DeltaSeconds)
{
	// Her adimda bir tus basili tutulur, yarim saniye sonra sonucu olculur. Yon: 0 derece dogu, kuzey -Y.
	struct FKeyStep { const TCHAR* Name; FKey Key; float Amount; TFunction<bool(const FVector&, const FRotator&)> Ok; };
	APlayerController* PC = Pawn.GetController<APlayerController>();
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const FKeyStep Keys[] = {
		{ TEXT("W ileri"), EKeys::W, 1.f, [](const FVector& D, const FRotator&) { return D.X > 50 && FMath::Abs(D.Y) < 5; } },
		{ TEXT("S geri"), EKeys::S, 1.f, [](const FVector& D, const FRotator&) { return D.X < -50 && FMath::Abs(D.Y) < 5; } },
		{ TEXT("D sag"), EKeys::D, 1.f, [](const FVector& D, const FRotator&) { return D.Y > 50 && FMath::Abs(D.X) < 5; } },
		{ TEXT("A sol"), EKeys::A, 1.f, [](const FVector& D, const FRotator&) { return D.Y < -50 && FMath::Abs(D.X) < 5; } },
		{ TEXT("Fare saga"), EKeys::MouseX, 4.f, [](const FVector&, const FRotator& R) { return R.Yaw > 0.5; } },
		{ TEXT("Fare yukari"), EKeys::MouseY, 4.f, [](const FVector&, const FRotator& R) { return R.Pitch > 0.5; } },
		{ TEXT("Bosluk zipla"), EKeys::SpaceBar, 1.f, [&Pawn](const FVector& D, const FRotator&) { return D.Z > 15 || Pawn.GetCharacterMovement()->IsFalling(); } },
		{ TEXT("C comel"), EKeys::C, 1.f, [&Pawn](const FVector&, const FRotator&) { return bool(Pawn.bIsCrouched); } },
		{ TEXT("C kalk"), EKeys::C, 1.f, [&Pawn](const FVector&, const FRotator&) { return !Pawn.bIsCrouched; } },
		{ TEXT("V omuz kamerasi"), EKeys::V, 1.f, [&Pawn](const FVector&, const FRotator&) { return Pawn.IsShoulderView(); } },
		{ TEXT("V birinci sahis"), EKeys::V, 1.f, [&Pawn](const FVector&, const FRotator&) { return !Pawn.IsShoulderView(); } },
		{ TEXT("T bolum"), EKeys::T, 1.f, [GS](const FVector&, const FRotator&) { return GS->GetClock().Phase() == EKDPhase::Vardiya; } },
	};
	if (Index >= int32(UE_ARRAY_COUNT(Keys)))
	{
		UE_LOG(LogTemp, Display, TEXT("GIRDI SONUC: %d kontrol, %d hata"), Index, Failures);
		Finish(Failures ? 1 : 0);
		SetActorTickEnabled(false);
		return;
	}
	const FKeyStep& S = Keys[Index];
	const bool bAxis = S.Key.IsAxis1D();
	if (Next == 0)
	{
		if (Wait == 0.0) { PlaceAt(Pawn, FVector2D(30, 0)); PC->SetControlRotation(FRotator::ZeroRotator); Wait = 0.6; return; }
		Wait -= DeltaSeconds;
		if (Wait > 0.0) { return; }
		Before = Pawn.GetActorLocation();
		LookBefore = PC->GetControlRotation();
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(S.Key, bAxis ? IE_Axis : IE_Pressed, S.Amount));
		Next = 1; Wait = 0.5;
		return;
	}
	Wait -= DeltaSeconds;
	if (Wait > 0.0) { return; }
	if (!bAxis) { PC->InputKey(FInputKeyEventArgs::CreateSimulated(S.Key, IE_Released, 0.f)); }
	const FVector Moved = Pawn.GetActorLocation() - Before;
	const FRotator Turned = (PC->GetControlRotation() - LookBefore).GetNormalized();
	const bool bOk = S.Ok(Moved, Turned);
	Failures += bOk ? 0 : 1;
	UE_LOG(LogTemp, Display, TEXT("GIRDI %s | %s | hareket %s | donus %s"), bOk ? TEXT("TAMAM") : TEXT("HATA"), S.Name, *Moved.ToCompactString(), *Turned.ToCompactString());
	++Index; Next = 0; Wait = 0.0;
}

void AKDDevTester::TickShots(AKDCharacter& Pawn, float DeltaSeconds)
{
	struct FShot { const TCHAR* Name; float Minute; double X, Y; float Yaw, Pitch; };
	static const FShot Shots[] = {
		{ TEXT("1_sabah_rihtim"),   440.f,  30.0, 0.0,    0.f,  4.f },
		{ TEXT("2_vardiya_carsi"),  720.f,  45.0, 35.0,   0.f,  4.f },
		{ TEXT("3_aksam_rihtim"),  1060.f,  60.0, 0.0,    0.f,  4.f },
		{ TEXT("4_gece_rihtim"),   1440.f,  30.0, 0.0,    0.f,  4.f },
		{ TEXT("5_gece_carsi"),    1440.f,  45.0, 35.0,   0.f,  4.f },
		{ TEXT("6_gece_gecit"),    1440.f,  60.0, 70.0,   0.f,  4.f },
		{ TEXT("7_vardiya_merdiven"), 720.f, 145.0, 38.0, -90.f, 10.f },
	};
	if (Index >= int32(UE_ARRAY_COUNT(Shots))) { Finish(0); SetActorTickEnabled(false); return; }
	const FShot& S = Shots[Index];
	if (Next == 0)
	{
		AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
		FKDClock C; C.Minute = S.Minute;
		GS->SetClock(C);
		GS->bClockPaused = true;
		PlaceAt(Pawn, FVector2D(S.X, S.Y));
		Pawn.GetController()->SetControlRotation(FRotator(S.Pitch, S.Yaw, 0.f));
		Next = 1; Wait = Index == 0 ? 10.0 : 5.0; bTaken = false;
		return;
	}
	Wait -= DeltaSeconds;
	if (Wait > 0.0) { return; }
	if (!bTaken)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / FString(S.Name) + TEXT(".png"), true, false);
		bTaken = true; Wait = 0.5;
		return;
	}
	++Index; Next = 0;
}

// --- Oynanan senaryolar

void AKDDevTester::Press(const FKey& Key, bool bHold)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
	Held.Add(Key);
}

void AKDDevTester::AimAt(const FVector& Point)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	FVector Eye; FRotator R;
	PC->GetPlayerViewPoint(Eye, R);
	PC->SetControlRotation((Point - Eye).Rotation());
}

void AKDDevTester::Add(const FString& Name, TFunction<void()> Begin, TFunction<bool()> Done, float Limit) { Steps.Add({ Name, MoveTemp(Begin), MoveTemp(Done), Limit }); }

bool AKDDevTester::Walk()
{
	APawn* P = GetWorld()->GetFirstPlayerController()->GetPawn();
	if (Way.IsEmpty()) { return true; }
	const FVector2D D = FKDRoute::ToWorld(Way[0]) - FVector2D(P->GetActorLocation());
	if (D.Size() < 35.0) { Way.RemoveAt(0); return Way.IsEmpty(); }
	APlayerController* PC = P->GetController<APlayerController>();
	PC->SetControlRotation(FRotator(0.0, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), 0.0));
	return false;
}

void AKDDevTester::GoTo(const FString& Name, TArray<FVector2D> Path, bool bRun)
{
	double Length = 0.0;
	for (int32 i = 1; i < Path.Num(); ++i) { Length += FVector2D::Distance(Path[i - 1], Path[i]); }
	Add(Name, [this, Path, bRun]() { Way = Path; Press(EKeys::W); if (bRun) { Press(EKeys::LeftShift); } }, [this]() { return Walk(); }, 12.f + Length / 1.5f);
}

void AKDDevTester::UseIt(const FString& Name, TFunction<AActor*()> Find, TFunction<bool()> Done, float Limit)
{
	// Once bakar, hedefin yazisi cikinca E'ye basar.
	Add(Name + TEXT(" (bak)"), []() {}, [this, Find]()
	{
		AKDInteractable* T = Cast<AKDInteractable>(Find());
		AKDCharacter* P = Cast<AKDCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
		if (!T) { return false; }
		AimAt(T->FocusPoint());
		return P->GetFocus() == T && P->IsFocusOk();
	}, 5.f);
	Add(Name, [this]() { Press(EKeys::E); }, Done, Limit);
}

void AKDDevTester::Shot(const FString& Name)
{
	if (!FApp::CanEverRender()) { return; }
	const FString File = FPaths::ProjectSavedDir() / TEXT("Shots") / Name + TEXT(".png");
	Add(TEXT("goruntu ") + Name, [File]() { FScreenshotRequest::RequestScreenshot(File, true, false); }, [this]() { return StepTime > 0.4f; });
}

void AKDDevTester::TickSteps(AKDCharacter& Pawn, float DeltaSeconds)
{
	const AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	if (!PS || !GetWorld()->GetGameState<AKDGameState>()) { return; }
	if (Steps.IsEmpty())
	{
		Wait += DeltaSeconds;
		if (Wait < 1.5) { return; }
		if (Mode == TEXT("PlayTest")) { BuildPlay(Pawn); } else if (Mode == TEXT("LoadTest")) { BuildLoad(Pawn); } else if (Mode == TEXT("LookTest")) { BuildLook(); } else { BuildCoop(Pawn); }
	}
	if (Index >= Steps.Num())
	{
		UE_LOG(LogTemp, Display, TEXT("OYUN SONUC %s bot %d: %d adim, %d hata"), *Mode, Who, Steps.Num(), Failures);
		if (Frames.Num() > 200)
		{
			Frames.Sort();
			UE_LOG(LogTemp, Display, TEXT("OYUN SONUC kare suresi: ortanca %.1f ms, %%95 %.1f ms, %%99 %.1f ms, %d kare"), Frames[Frames.Num() / 2], Frames[Frames.Num() * 95 / 100], Frames[Frames.Num() * 99 / 100], Frames.Num());
		}
		SetActorTickEnabled(false);
		if (Mode == TEXT("PlayTest")) { GetWorld()->GetAuthGameMode<AKDGameMode>()->SaveGame(); }
		Finish(Failures ? 1 : 0);
		return;
	}
	const FStep& S = Steps[Index];
	if (!bStepBegun) { bStepBegun = true; StepTime = 0.f; S.Begin(); return; }
	StepTime += DeltaSeconds;
	if (FApp::CanEverRender() && StepTime > 0.3f && !S.Name.StartsWith(TEXT("goruntu"))) { Frames.Add(float(FApp::GetDeltaTime()) * 1000.f); }
	const bool bDone = S.Done();
	if (!bDone && StepTime < S.Limit) { return; }
	APlayerController* PC = Pawn.GetController<APlayerController>();
	for (const FKey& K : Held) { PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, IE_Released, 0.f)); }
	Held.Reset();
	Failures += bDone ? 0 : 1;
	const FVector L = Pawn.GetActorLocation();
	UE_LOG(LogTemp, Display, TEXT("OYUN %s | %s | %.1f sn | x=%.1f y=%.1f z=%.1f"), bDone ? TEXT("TAMAM") : TEXT("HATA"), *S.Name, StepTime, L.X / 100, -L.Y / 100, L.Z / 100);
	++Index;
	bStepBegun = false;
	// Zincirin kalani anlamsizsa dur.
	if (Failures >= 6) { Index = Steps.Num(); }
}

namespace
{
	template <class T> T* FindOne(UWorld* W, TFunction<bool(T&)> Ok) { for (TActorIterator<T> It(W); It; ++It) { if (Ok(**It)) { return *It; } } return nullptr; }
	FVector2D Map(const FVector& P) { return FVector2D(P.X / 100.0, -P.Y / 100.0); }
}

void AKDDevTester::BuildPlay(AKDCharacter& Pawn)
{
	UWorld* W = GetWorld();
	AKDCharacter* P = &Pawn;
	AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	AKDHUD* H = Cast<AKDHUD>(P->GetController<APlayerController>()->GetHUD());
	auto Room = [W](int32 R) { return FindOne<AKDBed>(W, [R](AKDBed& B) { return B.Room == R; }); };
	auto Riza = [W]() -> AActor* { return FindOne<AKDForeman>(W, [](AKDForeman&) { return true; }); };
	auto Shelf = [W](int32 L) { return FindOne<AKDShelf>(W, [L](AKDShelf& S) { return S.Letter == L; }); };
	auto Nearest = [W](FVector At, float Max, bool bDoorOnly) -> AActor*
	{
		AActor* Best = nullptr; float D = Max;
		for (TActorIterator<AKDDoor> It(W); It; ++It) { const float X = FVector::Dist(It->FocusPoint(), At); if (X < D) { D = X; Best = *It; } }
		return Best;
	};
	auto Clock = [GS](int32 Day, float M) { FKDClock C; C.Day = Day; C.Minute = M; GS->SetClock(C); };
	GS->ClockSpeed = 1.f;

	Add(TEXT("1 evde, kendi yatagimin yaninda baslarim"), []() {}, [=, this]() { return PS->GetSlot() == 0 && Room(0) && FVector::Dist2D(P->GetActorLocation(), Room(0)->GetActorLocation()) < 200.f && PS->Get().Money == UKDRules::Get().StartMoney; });
	Add(TEXT("aski acilir"), [=, this]() { P->ServerDevPlace(FindOne<AKDWardrobe>(W, [P](AKDWardrobe& A) { return FVector::Dist2D(A.GetActorLocation(), P->GetActorLocation()) < 500.f; })->GetActorTransform().TransformPosition(FVector(110, 0, 92)), 0.f); }, [this]() { return StepTime > 0.5f; });
	UseIt(TEXT("askiyi kullan"), [W, P]() -> AActor* { return FindOne<AKDWardrobe>(W, [P](AKDWardrobe& A) { return FVector::Dist2D(A.GetActorLocation(), P->GetActorLocation()) < 300.f; }); }, [H]() { return H->IsPanelOpen(); });
	Add(TEXT("6 kiyafet degisir: uzun palto"), [=, this]() { Press(EKeys::Seven); }, [=, this]() { return PS->Get().Look.Top == 1 && P->GetLook()->GetLook().Top == 1; });
	Add(TEXT("menu kapanir"), [=, this]() { Press(EKeys::Escape); }, [H]() { return !H->IsPanelOpen(); });

	const FVector2D RoomMid = Map(Room(0)->WakeSpot());
	GoTo(TEXT("1 oda kapisina yuru"), { RoomMid, FVector2D(FindOne<AKDDoor>(W, [&](AKDDoor& D) { return FVector::Dist2D(D.FocusPoint(), Room(0)->GetActorLocation()) < 460.f; })->FocusPoint().X / 100.0, 74.6) });
	UseIt(TEXT("oda kapisini ac"), [=, this]() { return Nearest(P->GetActorLocation(), 260.f, true); }, [=, this]() { AKDDoor* D = Cast<AKDDoor>(Nearest(P->GetActorLocation(), 260.f, true)); return D && D->IsOpen() && StepTime > 0.6f; });
	const double DoorX = FindOne<AKDDoor>(W, [&](AKDDoor& D) { return FVector::Dist2D(D.FocusPoint(), Room(0)->GetActorLocation()) < 460.f; })->FocusPoint().X / 100.0;
	GoTo(TEXT("koridora cik"), { FVector2D(DoorX, 74.6), FVector2D(DoorX, 72.7), FVector2D(20, 72.7) });
	UseIt(TEXT("pansiyon kapisini ac"), [=, this]() { return Nearest(P->GetActorLocation(), 260.f, true); }, [=, this]() { AKDDoor* D = Cast<AKDDoor>(Nearest(P->GetActorLocation(), 260.f, true)); return D && D->IsOpen() && StepTime > 0.6f; });
	GoTo(TEXT("2-3 sokaktan depoya kos"), { FVector2D(20, 72.7), FVector2D(20, 70), FVector2D(40, 70), FVector2D(40, 35), FVector2D(68, 35), FVector2D(68, 1), FVector2D(115, 2), FVector2D(115, 6) }, true);
	Add(TEXT("saat 07.50"), [=, this]() { Clock(1, 470.f); }, [=, this]() { return true; });
	const FVector2D RizaAt = Map(Riza()->GetActorTransform().TransformPosition(FVector(185, 0, 0)));
	GoTo(TEXT("Riza'nin yanina"), { FVector2D(115, 6), RizaAt });
	UseIt(TEXT("4 Riza ile konus"), Riza, [H]() { return H->IsPanelOpen(); });
	Shot(TEXT("K1_konusma"));
	Add(TEXT("is sartlarini sor"), [=, this]() { Press(EKeys::One); }, [=, this]() { return H->IsPanelOpen() && StepTime > 0.5f; });
	Add(TEXT("vardiyaya basla, yelek giyilir"), [=, this]() { Press(EKeys::Two); }, [=, this]() { return PS->Get().bOnShift && !PS->Get().bLate && P->GetLook()->GetOutfit() == EKDOutfit::DepoYelegi && !H->IsPanelOpen(); });

	for (int32 i = 0; i < 3; ++i)
	{
		TSharedRef<TWeakObjectPtr<AKDCrate>> Mine = MakeShared<TWeakObjectPtr<AKDCrate>>();
		const FString N = FString::Printf(TEXT("5 koli %d: "), i + 1);
		Add(N + TEXT("sec ve yaklas"), [=, this]()
		{
			AKDCrate* C = FindOne<AKDCrate>(W, [i](AKDCrate& X) { return X.Letter == i && !X.GetShelf() && !X.GetCarrier(); });
			*Mine = C;
			const FVector2D At = Map(C->GetActorTransform().TransformPosition(FVector(-125, 0, 0)));
			Way = { FVector2D(115, At.Y), At };
			Press(EKeys::W);
		}, [this]() { return Walk(); }, 25.f);
		UseIt(N + TEXT("kaldir"), [Mine]() -> AActor* { return Mine->Get(); }, [=, this]() { return P->GetHeld() == Mine->Get() && !P->IsBusy(); });
		Add(N + TEXT("eller koliyi tutuyor"), []() {}, [=, this]() { const UKDAnimInstance* A = Cast<UKDAnimInstance>(P->GetMesh()->GetAnimInstance()); return !FApp::CanEverRender() || (StepTime > 0.5f && A && A->HandError() < 6.f); });
		if (i == 0) { Shot(TEXT("K2_koli")); }
		if (i == 1)
		{
			const FVector2D Wrong = Map(Shelf(2)->GetActorTransform().TransformPosition(FVector(120, 0, 0)));
			GoTo(N + TEXT("yanlis rafa git"), { FVector2D(115, 12), Wrong });
			UseIt(N + TEXT("yanlis raf reddedilir ve hata yazilir"), [=, this]() -> AActor* { return Shelf(2); }, [=, this]() { return P->GetHeld() && PS->Get().ShiftErrors == 1; });
		}
		const FVector2D At = Map(Shelf(i)->GetActorTransform().TransformPosition(FVector(120, 0, 0)));
		GoTo(N + TEXT("rafa tasi"), { FVector2D(115, 12), At });
		UseIt(N + TEXT("rafa koy"), [=, this]() -> AActor* { return Shelf(i); }, [=, this]() { return !P->GetHeld() && PS->Get().ShiftDone == i + 1; });
	}
	Add(TEXT("6-7 ucret ve performans"), []() {}, [=, this]() { return !PS->Get().bOnShift && PS->Get().Money == 390 && PS->Get().Perf == 52 && PS->Get().Trust == 2; });
	Shot(TEXT("K3_vardiya_sonu"));

	Add(TEXT("yeterli para yoksa kiralanamaz, taksit yatirilir"), [=, this]() { AKDLease* L = FindOne<AKDLease>(W, [](AKDLease&) { return true; }); P->ServerDevPlace(L->GetActorTransform().TransformPosition(FVector(150, 0, 92)), 0.f); }, [this]() { return StepTime > 0.5f; });
	auto Lease = [W]() -> AActor* { return FindOne<AKDLease>(W, [](AKDLease&) { return true; }); };
	for (int32 i = 1; i <= 3; ++i) { UseIt(FString::Printf(TEXT("10 depozito %d"), i), Lease, [=, this]() { return GS->DepositPaid == i * 100; }); }
	Add(TEXT("90 lirayla dorduncu taksit reddedilir"), [=, this]() { AimAt(Cast<AKDInteractable>(Lease())->FocusPoint()); }, [=, this]() { AimAt(Cast<AKDInteractable>(Lease())->FocusPoint()); return StepTime > 0.4f && P->GetFocus() == Lease() && !P->IsFocusOk() && PS->Get().Money == 90; });

	auto Sleep = [=, this](const FString& Name, int32 Day, float Minute, int32 Band)
	{
		Add(Name + TEXT(": eve don"), [=, this]() { Clock(Day, Minute); P->ServerDevPlace(Room(0)->WakeSpot(), 0.f); }, [this]() { return StepTime > 0.5f; });
		UseIt(Name + TEXT(": yat"), [=, this]() -> AActor* { return Room(0); }, [=, this]() { return P->IsSleeping(); });
		if (Band == 0) { Shot(TEXT("K4_uyku")); }
		Add(Name + TEXT(": yeni gun"), []() {}, [=, this]() { return GS->GetClock().Day == Day + 1 && !P->IsSleeping() && UKDRules::Band(PS->GetEnergy()) == Band; }, 12.f);
	};
	Sleep(TEXT("7-9 gece 02.00'de yat, yorgun uyan"), 1, 1560.f, 2);
	Add(TEXT("yorgunken kosu 4,05 m/sn"), [=, this]() { P->ServerDevPlace(FVector(3000, 0, 95), 0.f); Press(EKeys::W); Press(EKeys::LeftShift); }, [=, this]() { return StepTime > 1.5f && FMath::IsNearlyEqual(P->GetVelocity().Size2D(), 405.f, 10.f); });
	Add(TEXT("koliler yerine dondu"), []() {}, [=, this]() { return FindOne<AKDCrate>(W, [](AKDCrate& C) { return C.GetShelf() != nullptr; }) == nullptr; });
	Sleep(TEXT("hic yatmama degil, 04.00'te yat, bitkin uyan"), 2, 1680.f, 3);
	Sleep(TEXT("23.00'te yat, dinc uyan"), 3, 1380.f, 0);
	Add(TEXT("yagmurda islanir"), [=, this]() { GS->ForcedRain = 1.f; P->ServerDevPlace(FVector(3000, 0, 95), 0.f); }, [=, this]() { return P->GetLook()->GetWet() > 0.35f && GS->GetGroundWet() > 0.2f; }, 45.f);
	Shot(TEXT("K5_yagmur"));
	Add(TEXT("catida kurumaya baslar"), [=, this]() { Before.X = P->GetLook()->GetWet(); P->ServerDevPlace(Room(0)->WakeSpot(), 0.f); }, [=, this]() { return P->GetLook()->GetWet() < Before.X - 0.03f; }, 15.f);
	Add(TEXT("yagmur diner"), [=, this]() { GS->ForcedRain = -1.f; PS->ChangeMoney(300, TEXT("test")); AKDLease* L = Cast<AKDLease>(Lease()); P->ServerDevPlace(L->GetActorTransform().TransformPosition(FVector(150, 0, 92)), 0.f); }, [this]() { return StepTime > 0.5f; });
	for (int32 i = 4; i <= 6; ++i) { UseIt(FString::Printf(TEXT("10 depozito %d"), i), Lease, [=, this]() { return GS->DepositPaid == i * 100; }); }
	Add(TEXT("10 Depo 7 kiralandi, isim verilir"), [=, this]() { Press(EKeys::Two); }, [=, this]() { return GS->bLeased && GS->BusinessName == TEXT("Kıyı Nakliyat") && !H->IsPanelOpen(); });
	auto Shutter = [W]() -> AActor* { return FindOne<AKDDoor>(W, [](AKDDoor& D) { return D.bShutter; }); };
	Add(TEXT("kepengin onu"), [=, this]() { P->ServerDevPlace(Cast<AKDDoor>(Shutter())->FocusPoint() + FVector(0, 150, -38), 0.f); }, [this]() { return StepTime > 0.5f; });
	UseIt(TEXT("kepenk acilir"), Shutter, [=, this]() { return Cast<AKDDoor>(Shutter())->IsOpen() && StepTime > 1.6f; });
	const FVector2D In = Map(Cast<AKDDoor>(Shutter())->FocusPoint());
	GoTo(TEXT("Depo 7'ye gir"), { In, In + FVector2D(0, 4) });
}

void AKDDevTester::BuildLoad(AKDCharacter& Pawn)
{
	AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	AKDCharacter* P = &Pawn;
	Add(TEXT("6 kayit: gun, para, guven"), []() {}, [=, this]() { return GS->GetClock().Day == 4 && PS->Get().Money == 60 && PS->Get().Trust == 2 && PS->Get().Perf == 52; });
	Add(TEXT("6 kayit: kiyafet"), []() {}, [=, this]() { return P->GetLook()->GetLook().Top == 1; });
	Add(TEXT("6 kayit: isletme"), []() {}, [=, this]() { return GS->bLeased && GS->BusinessName == TEXT("Kıyı Nakliyat"); });
	Add(TEXT("6 kayit: konum Depo 7 icinde"), []() {}, [=, this]() { const FVector2D M = Map(P->GetActorLocation()); return M.X > 70 && M.X < 84 && M.Y > 4 && M.Y < 27; });
}

void AKDDevTester::BuildCoop(AKDCharacter& Pawn)
{
	UWorld* W = GetWorld();
	AKDCharacter* P = &Pawn;
	AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	const int32 Slot = PS->GetSlot();
	auto CrateOf = [W](int32 L, int32 N) -> AKDCrate*
	{
		TArray<AKDCrate*> A;
		for (TActorIterator<AKDCrate> It(W); It; ++It) { if (It->Letter == L) { A.Add(*It); } }
		A.Sort([](const AKDCrate& X, const AKDCrate& Y) { return X.GetName() < Y.GetName(); });
		return A.IsValidIndex(N) ? A[N] : nullptr;
	};
	auto Count = [W](TFunction<bool(AKDCrate&)> Ok) { int32 N = 0; for (TActorIterator<AKDCrate> It(W); It; ++It) { N += Ok(**It); } return N; };
	auto Beside = [=](AKDCrate* C, float Yaw) { const FVector D = FRotator(0, Yaw, 0).Vector(); P->ServerDevPlace(C->GetActorLocation() - D * 115.f + FVector(0, 0, 80), Yaw); };
	// Bulusma: herkes ayni sunucu saatini bekler.
	auto At = [=, this](const FString& Name, float T) { Add(Name, []() {}, [GS, T]() { return GS->GetServerWorldTimeSeconds() >= T; }, 120.f); };

	Add(TEXT("dort oyuncu baglandi"), []() {}, [=, this]() { return GS->PlayerArray.Num() == 4; }, 90.f);
	Add(TEXT("dort ayri renk ve oda"), []() {}, [=, this]() { TSet<int32> S; for (APlayerState* O : GS->PlayerArray) { S.Add(CastChecked<AKDPlayerState>(O)->GetSlot()); } return S.Num() == 4; });
	if (Who == 0) { Add(TEXT("saat 08.00"), [GS]() { FKDClock C; C.Minute = 480.f; GS->SetClock(C); GS->bClockPaused = true; }, []() { return true; }); }
	At(TEXT("bulusma 1"), 55.f);
	Add(TEXT("dordu ayni koliye yaklasir"), [=, this]() { Beside(CrateOf(0, 0), Slot * 90.f); }, [this]() { return StepTime > 1.5f; });
	At(TEXT("bulusma 2"), 60.f);
	Add(TEXT("dordu ayni anda E'ye basar"), [=, this]() { AimAt(CrateOf(0, 0)->GetActorLocation()); }, [=, this]() { AimAt(CrateOf(0, 0)->GetActorLocation()); if (StepTime > 0.3f && Held.IsEmpty()) { Press(EKeys::E); } return StepTime > 2.f; });
	Add(TEXT("koli tek kisiye verildi"), []() {}, [=, this]() { int32 Hold = 0; for (TActorIterator<AKDCharacter> It(W); It; ++It) { Hold += It->GetHeld() != nullptr; } return Hold == 1 && Count([](AKDCrate& C) { return C.GetCarrier() != nullptr; }) == 1; });
	At(TEXT("bulusma 3"), 66.f);
	Add(TEXT("tasiyan birakir"), [=, this]() { if (P->GetHeld()) { Press(EKeys::F); } }, [=, this]() { return !P->GetHeld() && Count([](AKDCrate& C) { return C.GetCarrier() != nullptr; }) == 0; });
	At(TEXT("bulusma 4"), 70.f);
	Add(TEXT("herkes farkli koliye"), [=, this]() { Beside(CrateOf(Slot, 1), 0.f); }, [this]() { return StepTime > 1.5f; });
	UseIt(TEXT("5 kendi kolini kaldir"), [=, this]() -> AActor* { return CrateOf(Slot, 1); }, [=, this]() { return P->GetHeld() == CrateOf(Slot, 1); });
	At(TEXT("bulusma 5"), 78.f);
	Add(TEXT("5 herkes dort tasiyani gorur"), []() {}, [=, this]() { return Count([](AKDCrate& C) { return C.GetCarrier() && FVector::Dist2D(C.GetActorLocation(), C.GetCarrier()->GetActorLocation()) < 70.f; }) == 4; });
	At(TEXT("bulusma 6"), 81.f);
	Add(TEXT("kolileri raflara koyar"), [=, this]() { AKDShelf* S = FindOne<AKDShelf>(W, [Slot](AKDShelf& X) { return X.Letter == Slot; }); P->ServerDevPlace(S->GetActorTransform().TransformPosition(FVector(120, 0, 92)), 0.f); }, [this]() { return StepTime > 1.f; });
	UseIt(TEXT("rafa koy"), [=, this]() -> AActor* { return FindOne<AKDShelf>(W, [Slot](AKDShelf& X) { return X.Letter == Slot; }); }, [=, this]() { return !P->GetHeld(); });
	At(TEXT("bulusma 7"), 88.f);
	Add(TEXT("herkes rafta dort koli gorur"), []() {}, [=, this]() { return Count([](AKDCrate& C) { return C.GetShelf() != nullptr; }) == 4; });
	Add(TEXT("konuk kiyafet degistirir, herkes gorur"), [=, this]() { if (Who == 2) { FKDLook L = PS->Get().Look; L.Scarf = 0; L.Pants = 1; P->SendLook(L); } }, [=, this]() { for (TActorIterator<AKDCharacter> It(W); It; ++It) { const FKDLook& L = It->GetLook()->GetLook(); const APlayerState* O = It->GetPlayerState(); if (O && O->GetPlayerName() == TEXT("Bot2") && L.Scarf == 0 && L.Pants == 1) { return true; } } return false; });
	Add(TEXT("depozito 4 kisilik"), []() {}, [=, this]() { return GS->DepositNeeded() == 1700; });
	At(TEXT("bulusma 8"), 92.f);
	if (Who == 0) { Add(TEXT("saat 23.00"), [GS]() { FKDClock C; C.Minute = 1380.f; GS->SetClock(C); }, []() { return true; }); }
	At(TEXT("bulusma 9"), 94.f);
	auto MyBed = [=, this]() { return FindOne<AKDBed>(W, [Slot](AKDBed& B) { return B.Room == Slot; }); };
	Add(TEXT("odaya don"), [=, this]() { P->ServerDevPlace(MyBed()->WakeSpot(), 0.f); }, [this]() { return StepTime > 1.f; });
	if (Slot == 3) { At(TEXT("sonuncu bekler"), 103.f); Add(TEXT("uc kisi uyurken gun degismedi"), []() {}, [=, this]() { int32 N = 0; for (APlayerState* O : GS->PlayerArray) { N += CastChecked<AKDPlayerState>(O)->bSleeping; } return N == 3 && GS->GetClock().Day == 1; }); }
	UseIt(TEXT("yat"), [=, this]() -> AActor* { return MyBed(); }, [=, this]() { return P->IsSleeping(); });
	Add(TEXT("dordu yatinca sabah olur"), []() {}, [=, this]() { return GS->GetClock().Day == 2 && !P->IsSleeping(); }, 25.f);
	At(TEXT("bulusma 10"), 116.f);
	if (Who == 0)
	{
		Add(TEXT("kopan oyuncunun kaydi durur"), []() {}, [GS]() { return GS->PlayerArray.Num() == 1; }, 40.f);
		Add(TEXT("geri donen ayni gorunus ve parayla girer"), []() {}, [GS]() { if (GS->PlayerArray.Num() != 2) { return false; } for (APlayerState* O : GS->PlayerArray) { const AKDPlayerState* S = CastChecked<AKDPlayerState>(O); if (S->GetPlayerName() == TEXT("Bot2")) { return S->Get().Look.Scarf == 0 && S->Get().Look.Pants == 1 && S->Get().Money == 290; } } return false; }, 90.f);
	}
}

// --- Vitrin: gorunusleri ve duruslari disaridan ceker (olcum degil, gozle bakmak icin).

AKDDummy::AKDDummy()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetRelativeRotation(FRotator(0, -90, 0));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Look = CreateDefaultSubobject<UKDLookComponent>(TEXT("Look"));
}

void AKDDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FVector L, R;
	if (Crate) { Crate->Grips(L, R); Pose.bHands = true; Pose.HandL = L; Pose.HandR = R; }
	Look->Anim = Pose;
}

void AKDDevTester::BuildLook()
{
	UWorld* W = GetWorld();
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	FKDClock C; C.Minute = 600.f; GS->SetClock(C); GS->bClockPaused = true;
	if (AKDHUD* H = Cast<AKDHUD>(W->GetFirstPlayerController()->GetHUD())) { H->SetPlain(true); }
	auto Put = [W](const FKDLook& L, EKDOutfit O, FVector At, float Yaw, FKDAnimInput Pose)
	{
		AKDDummy* D = W->SpawnActor<AKDDummy>(At, FRotator(0, Yaw, 0));
		D->Look->Setup(D->Mesh); D->Look->Apply(L, O); D->Pose = Pose;
		return D;
	};
	auto Cam = [this, W](const FString& Name, FVector At, FVector To, float Fov)
	{
		Add(TEXT("kamera ") + Name, [=, this]() {
			ACameraActor* A = W->SpawnActor<ACameraActor>(At, (To - At).Rotation());
			A->GetCameraComponent()->SetFieldOfView(Fov); A->GetCameraComponent()->bConstrainAspectRatio = false;
			W->GetFirstPlayerController()->SetViewTarget(A); }, [this]() { return StepTime > 2.f; });
		Shot(Name);
	};
	const FVector O(4000, 100, 0); // Rihtim, one bakan sira
	for (int32 i = 0; i < 4; ++i)
	{
		Put(FKDLook::Starter(i), EKDOutfit::Kendi, O + FVector(i * 110, 0, 0), 90.f, FKDAnimInput());
		Put(FKDLook::Starter(i), EKDOutfit(i), O + FVector(i * 110 - 700, 0, 0), -90.f, FKDAnimInput());
	}
	const FVector Q(5200, 100, 0);
	FKDAnimInput A[7];
	A[0].Speed = 300; A[1].Speed = 300; A[1].Tired = 1; A[2].Speed = 600; A[3].Shield = 1; A[4].Yawn = 1; A[4].Tired = 1; A[5].Crouch = 1; A[6].Speed = 0;
	for (int32 i = 0; i < 7; ++i)
	{
		AKDDummy* D = Put(FKDLook::Starter(i % 4), i == 6 ? EKDOutfit::DepoYelegi : EKDOutfit::Kendi, Q + FVector(i * 120, 0, 0), 60.f, A[i]);
		if (i == 6)
		{
			D->Crate = W->SpawnActor<AKDCrate>(D->GetActorLocation() + D->GetActorForwardVector() * 42.f + FVector(0, 0, 112), D->GetActorRotation());
			D->Crate->SetActorTickEnabled(false);
		}
	}
	const FVector M(165, 0, 0);
	Cam(TEXT("V1_dort_on"), O + M + FVector(0, 430, 130), O + M + FVector(0, 0, 95), 60.f);
	Cam(TEXT("V2_dort_arka"), O + M + FVector(-700, 430, 130), O + M + FVector(-700, 0, 95), 60.f);
	for (int32 i = 0; i < 4; ++i) { Cam(FString::Printf(TEXT("V3_yuz_%d"), i), O + FVector(i * 110 + 25, 105, 172), O + FVector(i * 110, 0, 163), 40.f); }
	Cam(TEXT("V4_durus"), Q + FVector(360, 640, 130), Q + FVector(360, 0, 90), 75.f);
	Cam(TEXT("V5_koli"), Q + FVector(720 + 110, 230, 140), Q + FVector(735, 15, 110), 50.f);
}
