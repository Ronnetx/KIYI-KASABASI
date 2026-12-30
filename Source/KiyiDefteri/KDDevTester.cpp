#include "KDDevTester.h"
#include "KDCharacter.h"
#include "Business/KDBusiness.h"
#include "Business/KDEconomy.h"
#include "Business/KDStation.h"
#include "Engine/PointLight.h"
#include "KDGameState.h"
#include "Online/KDTeam.h"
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
#include "NPC/KDNpc.h"
#include "NPC/KDNpcDirector.h"
#include "NPC/KDTalk.h"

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
	for (const TCHAR* M : { TEXT("PlayTest"), TEXT("LoadTest"), TEXT("CoopTest"), TEXT("LookTest"), TEXT("NpcTest"), TEXT("NpcDay"), TEXT("BizTest"), TEXT("BizLoad"), TEXT("AtmosTest"), TEXT("AtmosShot"), TEXT("AtmosPerf"), TEXT("WorkTest"), TEXT("RideTest"), TEXT("RideHost"), TEXT("RideGuest"), TEXT("SafeTest"), TEXT("SafeSave"), TEXT("PatrolTest") }) { if (FParse::Param(FCommandLine::Get(), M)) { Mode = M; } }
	FParse::Value(FCommandLine::Get(), TEXT("Bot="), Who);
}

bool AKDDevTester::IsWanted()
{
	for (const TCHAR* M : { TEXT("RouteTest"), TEXT("InputTest"), TEXT("Shots"), TEXT("PlayTest"), TEXT("LoadTest"), TEXT("CoopTest"), TEXT("LookTest"), TEXT("NpcTest"), TEXT("NpcDay"), TEXT("BizTest"), TEXT("BizLoad"), TEXT("AtmosTest"), TEXT("AtmosShot"), TEXT("AtmosPerf"), TEXT("WorkTest"), TEXT("RideTest"), TEXT("RideHost"), TEXT("RideGuest"), TEXT("SafeTest"), TEXT("SafeSave"), TEXT("PatrolTest") }) { if (FParse::Param(FCommandLine::Get(), M)) { return true; } }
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
		AActor* A = Find();
		const IKDUsable* T = Cast<IKDUsable>(A);
		AKDCharacter* P = Cast<AKDCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
		if (!T) { return false; }
		AimAt(T->FocusPoint());
		return P->GetFocus() == A && P->IsFocusOk();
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
		if (Mode == TEXT("PlayTest")) { BuildPlay(Pawn); } else if (Mode == TEXT("LoadTest")) { BuildLoad(Pawn); } else if (Mode == TEXT("LookTest")) { BuildLook(); } else if (Mode.StartsWith(TEXT("Biz"))) { BuildBiz(Pawn); } else if (Mode.StartsWith(TEXT("Atmos"))) { BuildAtmos(Pawn); } else if (Mode == TEXT("PatrolTest")) { BuildPatrol(Pawn); } else if (Mode.StartsWith(TEXT("Safe"))) { BuildSafe(Pawn); } else if (Mode.StartsWith(TEXT("Ride"))) { BuildRide(Pawn); } else if (Mode == TEXT("WorkTest")) { BuildWork(Pawn); } else if (Mode.StartsWith(TEXT("Npc"))) { BuildNpc(Pawn); } else { BuildCoop(Pawn); }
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
		if (Mode == TEXT("PlayTest") || Mode == TEXT("BizTest")) { GetWorld()->GetAuthGameMode<AKDGameMode>()->SaveGame(); }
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
	AKDNpc* NpcOf(UWorld* W, const TCHAR* Id) { return FindOne<AKDNpc>(W, [Id](AKDNpc& N) { return N.Id == Id; }); }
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
	auto Murat = [W]() -> AActor* { return NpcOf(W, TEXT("Murat")); };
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
	const FVector2D MuratAt(107.85, 10.0);
	GoTo(TEXT("Murat'in yanina"), { FVector2D(115, 6), MuratAt });
	UseIt(TEXT("4 Murat ile konus"), Murat, [H]() { return H->IsPanelOpen(); });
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
	Add(TEXT("6-7 ucret ve performans"), []() {}, [=, this]() { return !PS->Get().bOnShift && PS->Get().Money == 390 && PS->Get().Perf == 52 && PS->TrustOf(TEXT("Murat")) == 48 && PS->Get().Shifts.Num() == 1 && PS->Get().Shifts[0].Quality == 90; });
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
	Add(TEXT("11 aksam lokanta"), [=, this]() { Clock(1, 1110.f); P->ServerDevPlace(FVector(6400, -4340, 95), -90.f); }, [this]() { return StepTime > 1.f; });
	auto Selin = [W]() -> AActor* { return NpcOf(W, TEXT("Selin")); };
	UseIt(TEXT("11 Selin ile konus"), Selin, [H]() { return H->IsPanelOpen(); });
	Shot(TEXT("K6_lokanta"));
	auto PickRow = [H](const TCHAR* Part) { for (int32 i = 0; i < H->NumRows(); ++i) { if (H->RowText(i).Contains(Part)) { H->Pick(i); return; } } };
	Add(TEXT("11 is firsati: teslimat sozu"), [=]() { PickRow(TEXT("Balıkhane")); }, [=]() { return GS->OrderState(TEXT("selin_balik"), PS->GetPlayerName()) == 1; });
	Add(TEXT("11 konusma biter"), [=, this]() { if (H->IsPanelOpen()) { Press(EKeys::Escape); } }, [=]() { return !H->IsPanelOpen() && NpcOf(W, TEXT("Selin"))->GetPartner() == nullptr; });
	Sleep(TEXT("7-9 gece 02.00'de yat, yorgun uyan"), 1, 1560.f, 2);
	Add(TEXT("12 ertesi sabah depo"), [=, this]() { Clock(2, 480.f); P->ServerDevPlace(FVector(10785, -1000, 95), 180.f); }, [this]() { return StepTime > 1.f; });
	UseIt(TEXT("12 Murat dunku vardiyayi hatirlar"), Murat, [=]() { return H->IsPanelOpen() && NpcOf(W, TEXT("Murat"))->GetLine().Contains(TEXT("Dün")); });
	Shot(TEXT("K7_ertesi_gun"));
	Add(TEXT("12 konusma biter"), [=, this]() { Press(EKeys::Escape); }, [H]() { return !H->IsPanelOpen(); });
	Add(TEXT("12 Selin tutulmayan sozu hatirlar"), []() {}, [=]() { const FKDRel* R = PS->Get().FindRel(TEXT("Selin")); return R && R->Broken == 1 && R->Recall(TEXT("soz_bozuldu")) && R->Trust == 33; });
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
	Add(TEXT("kayda acik siparis, kasa ve calisan"), [=]() { FString Why; AKDNpcDirector::Get(W)->TakeOrder(*PS, TEXT("eren_fener"), Why); GS->Till = 35; FKDEmployee E; E.Npc = TEXT("Deniz"); E.Owner = PS->GetPlayerName(); GS->Biz->Staff.Add(E); }, [=]() { return GS->OrderState(TEXT("eren_fener"), PS->GetPlayerName()) == 1; });
}

void AKDDevTester::BuildLoad(AKDCharacter& Pawn)
{
	AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	AKDCharacter* P = &Pawn;
	Add(TEXT("6 kayit: gun, para, guven"), []() {}, [=, this]() { return GS->GetClock().Day == 4 && PS->Get().Money == 60 && PS->TrustOf(TEXT("Murat")) == 42 && PS->Get().Perf == 52; });
	Add(TEXT("G kayit: Selin sozu, Murat vardiyayi hatirlar"), []() {}, [=, this]() { const FKDRel* R = PS->Get().FindRel(TEXT("Selin")); const FKDRel* M = PS->Get().FindRel(TEXT("Murat")); return R && R->Trust == 33 && R->Broken == 1 && R->Recall(TEXT("soz_bozuldu")) && M && M->Recall(TEXT("gorev_tamam")) && PS->Get().ShiftCount == 1; });
	Add(TEXT("G kayit: acik siparis ve paketi, kasa, calisan"), []() {}, [=, this]() { return GS->OrderState(TEXT("eren_fener"), PS->GetPlayerName()) == 1 && GS->Till == 35 && GS->Biz->Employee(FName(TEXT("Deniz"))) && GS->Biz->Level == 1 && GS->Biz->Founder == PS->GetPlayerName() && FindOne<AKDCrate>(GetWorld(), [](AKDCrate& C) { return C.Order == TEXT("eren_fener"); }); });
	Add(TEXT("G kayit: NPC'ler saatin gerektirdigi yerde"), []() {}, [=, this]() { int32 N = 0; for (TActorIterator<AKDNpc> It(GetWorld()); It; ++It) { ++N; if (It->GetGoalPlace().IsNone()) { return false; } } return N == 5; });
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
	auto MuratN = [W]() { return NpcOf(W, TEXT("Murat")); };
	AKDHUD* H = Cast<AKDHUD>(P->GetController<APlayerController>()->GetHUD());
	Add(TEXT("H herkes Murat'i ayni yerde gorur"), [=, this]() { P->ServerDevPlace(FVector(10785, -895 - 70 * Slot, 95), 180.f); }, [=, this]() { return StepTime > 1.5f && MuratN() && !MuratN()->IsInside() && FVector::Dist2D(MuratN()->GetActorLocation(), FVector(10600, -1000, 0)) < 60.f; }, 10.f);
	At(TEXT("bulusma 7b"), 98.f);
	Add(TEXT("F dordu ayni anda Murat'a basvurur"), [=, this]() { AimAt(MuratN()->FocusPoint()); }, [=, this]() { AimAt(MuratN()->FocusPoint()); if (StepTime > 0.3f && Held.IsEmpty()) { Press(EKeys::E); } return StepTime > 2.f; });
	Add(TEXT("F yalnizca biri konusur, digerleri dolu oldugunu gorur"), []() {}, [=]() { const bool bMine = MuratN()->GetPartner() == P; return MuratN()->GetPartner() && H->IsPanelOpen() == bMine && (bMine || (P->GetFocus() == MuratN() && !P->IsFocusOk())); });
	At(TEXT("bulusma 7c"), 104.f);
	Add(TEXT("F konusan kapatir"), [=, this]() { if (H->IsPanelOpen()) { Press(EKeys::Escape); } }, [=]() { return !H->IsPanelOpen() && !MuratN()->GetPartner(); });
	if (Who == 0) { Add(TEXT("ayri iliskiler ve tek siparis"), [=, this]()
	{
		AKDNpcDirector* Dir = AKDNpcDirector::Get(W);
		int32 Ok = 0;
		for (APlayerState* O : GS->PlayerArray)
		{
			AKDPlayerState* S = CastChecked<AKDPlayerState>(O);
			FString Why;
			Ok += Dir->TakeOrder(*S, TEXT("selin_balik"), Why);
			if (S->GetPlayerName() == TEXT("Bot1")) { Dir->Report(S, TEXT("yarim_birakti"), TEXT("Murat")); }
			if (S->GetPlayerName() == TEXT("Bot2")) { Dir->Report(S, TEXT("gorev_tamam"), TEXT("Murat")); }
		}
		Before.X = Ok;
	}, [this]() { return Before.X == 1.0; }); }
	Add(TEXT("Murat her oyuncuyu ayri bilir, herkes ayni siparisi gorur"), []() {}, [=, this]()
	{
		const FString Me = PS->GetPlayerName();
		return PS->TrustOf(TEXT("Murat")) == (Me == TEXT("Bot1") ? 33 : Me == TEXT("Bot2") ? 45 : 40) && GS->Orders.Num() == 1;
	});
	if (Who != 0) { Add(TEXT("baskasinin parasi ve gecmisi bu makineye gelmez"), []() {}, [=]() { for (APlayerState* O : GS->PlayerArray) { const AKDPlayerState* S = CastChecked<AKDPlayerState>(O); if (S != PS && (S->Get().Money != UKDRules::Get().StartMoney || !S->Get().Id.IsEmpty())) { return false; } } return true; }); }
	// H: dordu ayri yerde. Saat akarken Cem 16.30'da mola yerine yurur, digerleri programinda kalir.
	static const TCHAR* Near[] = { TEXT("Murat"), TEXT("Selin"), TEXT("Cem"), TEXT("Eren") };
	static const FVector2D Stand[] = { { 108, 12 }, { 64, 43 }, { 38.5, 1 }, { 92, -1 } };
	static const FVector2D Expect[] = { { 106, 10 }, { 64, 45.2 }, { 38.5, 2.9 }, { 95, -2.6 } };
	if (Who == 0) { Add(TEXT("H saat 16.20"), [GS]() { FKDClock C; C.Minute = 980.f; GS->SetClock(C); GS->bClockPaused = false; }, []() { return true; }); }
	At(TEXT("bulusma 8"), 112.f);
	Add(TEXT("H dort ayri yere dagilir"), [=, this]() { P->ServerDevPlace(FVector(Stand[Slot].X * 100, -Stand[Slot].Y * 100, 95), 90.f); }, [this]() { return StepTime > 1.f; });
	Add(TEXT("H her oyuncu yakinindaki NPC'yi programindaki yerde gorur"), []() {}, [=]() { const AKDNpc* X = NpcOf(W, Near[Slot]); return GS->GetClock().Minute > 991.f && X && !X->IsInside() && FVector2D::Distance(Map(X->GetActorLocation()), Expect[Slot]) < 2.3f; }, 32.f);
	if (Who == 0) { Add(TEXT("H sunucuda besi de programinda, kurtarma yok"), []() {}, [=]() { for (AKDNpc* X : AKDNpcDirector::Get(W)->All()) { if (!X->HasArrived() || X->GetRescues()) { return false; } } return true; }, 25.f); }
	At(TEXT("bulusma 8b"), 145.f);
	// Ortak isletme: herkesin parasi ayri, malzeme ve kasa ortak.
	UKDBusinessComponent* B = GS->Biz;
	auto Desk = [W](int32 i) { TArray<AKDStation*> A; for (TActorIterator<AKDStation> It(W); It; ++It) { A.Add(*It); } A.Sort([](const AKDStation& X, const AKDStation& Y) { return X.Serial < Y.Serial; }); return A.IsValidIndex(i) ? A[i] : nullptr; };
	auto Busy = [W]() { int32 K = 0; for (TActorIterator<AKDStation> It(W); It; ++It) { K += !It->Product.IsNone(); } return K; };
	if (Who == 0) { Add(TEXT("I ortak isletme acilir"), [=]()
	{
		GS->bClockPaused = true;
		B->Open(); B->Level = 2; GS->Eco->Company(EKDMoney::Yatirim, 200, TEXT("test"));
		B->SpawnEquipment(TEXT("masa"), FVector(7550, -970, 2), -90.f); B->SpawnEquipment(TEXT("masa"), FVector(7550, -1450, 2), 90.f);
		AKDShelf* S = FindOne<AKDShelf>(W, [](AKDShelf& X) { return X.Letter == 4; });
		B->SpawnCrate(TEXT("ambalaj"), 4, 0, false, FVector(7160, -1100, 18))->PutOn(*S, 0);
		B->SpawnCrate(TEXT("gida"), 1, 0, false, FVector(7160, -1220, 18))->PutOn(*S, 1);
	}, [=]() { return B->Partners.Num() == 4; }); }
	At(TEXT("bulusma I1"), 149.f);
	Add(TEXT("I herkes ortak hesabi, stogu ve masalari gorur"), []() {}, [=]() { return GS->bLeased && GS->Till == 200 && B->Partners.Num() == 4 && B->Stock(TEXT("gida")) == 1 && Desk(1); });
	if (Slot == 1 || Slot == 2)
	{
		Add(TEXT("I iki oyuncu iki masaya"), [=]() { P->ServerDevPlace(Desk(Slot - 1)->Front() + FVector(0, 0, 93), 0.f); }, [this]() { return StepTime > 1.f; });
		UseIt(TEXT("I masa acilir"), [=]() -> AActor* { return Desk(Slot - 1); }, [=]() { return H->IsPanelOpen(); });
	}
	else { Add(TEXT("I digerleri depoda"), [=]() { P->ServerDevPlace(FVector(7750, -700 - 60 * Slot, 95), 0.f); }, [this]() { return StepTime > 1.f; }); }
	At(TEXT("bulusma I2"), 158.f);
	// NPC denetimlerinden sonra: firtinada disaridakiler siginir.
	if (Who == 0) { Add(TEXT("sunucu havayi firtinaya cevirir"), [GS]() { GS->ForcedState = TEXT("firtina"); }, []() { return true; }); }
	Add(TEXT("I ayni anda tek paketlik malzeme"), [=]() { if (Slot == 1 || Slot == 2) { H->Pick(0); } }, [this]() { return StepTime > 2.f; });
	Add(TEXT("I yalnizca bir uretim basladi, malzeme eksiye dusmedi"), []() {}, [=]() { return Busy() == 1 && B->Stock(TEXT("gida")) == 0 && B->Stock(TEXT("ambalaj")) == 3; });
	Add(TEXT("I iki ortak ayni anda para yatirir"), [=]() { if (Slot == 1 || Slot == 2) { P->SendBiz(EKDBizCmd::Yatir, FString(), 50); } }, [=]() { return GS->Till == 300 && PS->Get().Money == (Slot == 1 || Slot == 2 ? 250 : 300); });
	At(TEXT("bulusma I3"), 165.f);
	Add(TEXT("herkes ayni hava gecisini gorur"), []() {}, [=, this]()
	{
		// Gecis 12 sn surer: baslangic ayni oldugu icin ayni anda ayni degerler gorulmeli.
		const FKDWeather& X = GS->GetWeather();
		UE_LOG(LogTemp, Display, TEXT("OYUN SONUC HAVA bot %d: %s yagmur %.2f ruzgar %.2f islak %.2f saat %.1f"), Who, *X.Id.ToString(), X.Rain, X.Wind, GS->GetGroundWet(), GS->GetServerWorldTimeSeconds());
		return X.Rain > 0.4f && X.Rain < 0.95f && GS->GetGroundWet() > 0.02f; // Ad gecisin ikinci yarisinda degisir.
	}, 0.1f);
	if (Who == 0) { Add(TEXT("hava takvime doner"), [GS]() { GS->ForcedState = NAME_None; }, []() { return true; }); }
	if (Slot == 0) { Add(TEXT("I kurucu Bot2'nin yetkisini kisar"), [=]() { P->SetWorking(true); P->SendBiz(EKDBizCmd::Yetki, TEXT("Bot2"), 4); P->SetWorking(false); }, [=]() { return !B->IsFull(TEXT("Bot2")); }); }
	Add(TEXT("I herkes yetkiyi gorur"), []() {}, [=]() { return !B->IsFull(TEXT("Bot2")) && B->IsFull(TEXT("Bot1")); });
	Add(TEXT("I yetkisiz ortak kasayi bolusemez, ekipman alamaz"), [=]() { if (PS->GetPlayerName() == TEXT("Bot2")) { P->SendBiz(EKDBizCmd::Bolus); P->SendBiz(EKDBizCmd::Ekipman, TEXT("raf")); } }, [=, this]() { return StepTime > 1.5f && GS->Till == 300 && B->CountOf(TEXT("raf")) == 0; });
	At(TEXT("bulusma I4"), 183.f);
	Add(TEXT("I tek paket cikti, herkes gorur"), []() {}, [=]() { return B->ReadyPackages(TEXT("kuru")) == 1 && Busy() == 0; }, 10.f);
	Add(TEXT("I ekran kapanir"), [=, this]() { if (H->IsPanelOpen()) { Press(EKeys::Escape); } }, [=]() { return !H->IsPanelOpen(); });
	if (Who == 0) { Add(TEXT("saat 23.00"), [GS]() { FKDClock C; C.Minute = 1380.f; GS->SetClock(C); GS->bClockPaused = true; }, []() { return true; }); }
	At(TEXT("bulusma 9"), 189.f);
	auto MyBed = [=, this]() { return FindOne<AKDBed>(W, [Slot](AKDBed& B) { return B.Room == Slot; }); };
	Add(TEXT("odaya don"), [=, this]() { P->ServerDevPlace(MyBed()->WakeSpot(), 0.f); }, [this]() { return StepTime > 1.f; });
	if (Slot == 3) { At(TEXT("sonuncu bekler"), 198.f); Add(TEXT("uc kisi uyurken gun degismedi"), []() {}, [=, this]() { int32 N = 0; for (APlayerState* O : GS->PlayerArray) { N += CastChecked<AKDPlayerState>(O)->bSleeping; } return N == 3 && GS->GetClock().Day == 1; });
		Add(TEXT("6 digerleri uyurken calisir (yaklas)"), [=, this]() { Beside(CrateOf(3, 0), 0.f); }, [this]() { return StepTime > 1.f; });
		UseIt(TEXT("6 digerleri uyurken koli kaldirir"), [=]() -> AActor* { return CrateOf(3, 0); }, [=, this]() { return P->GetHeld() != nullptr && StepTime > 2.f; });
		Add(TEXT("6 birakip odasina doner"), [this]() { Press(EKeys::F); }, [=]() { return !P->GetHeld(); });
		Add(TEXT("6 oda"), [=, this]() { P->ServerDevPlace(MyBed()->WakeSpot(), 0.f); }, [this]() { return StepTime > 1.f; }); }
	UseIt(TEXT("yat"), [=, this]() -> AActor* { return MyBed(); }, [=, this]() { return P->IsSleeping(); });
	Add(TEXT("dordu yatinca sabah olur"), []() {}, [=, this]() { return GS->GetClock().Day == 2 && !P->IsSleeping(); }, 25.f);
	At(TEXT("bulusma 10"), 216.f);
	// Ortak sevkiyat: tezgaha iki kisi birden, sonra biri fis yazar, ucu tasir.
	auto Bench = [W]() { return FindOne<AKDBench>(W, [](AKDBench& X) { return !X.bBusiness; }); };
	auto ToBench = [=]() { const FVector F = Bench()->GetActorTransform().TransformPosition(FVector(65, (Slot == 1 ? 85 : -85), 93)); P->ServerDevPlace(F, 0.f); };
	UKDTeamComponent* T = GS->Team;
	if (Who == 0) { Add(TEXT("saat 09.00"), [GS]() { FKDClock C; C.Day = 2; C.Minute = 540.f; GS->SetClock(C); GS->bClockPaused = true; }, []() { return true; }); }
	if (Slot < 2)
	{
		Add(TEXT("S iki kisi ayni tezgaha"), ToBench, [this]() { return StepTime > 1.f; });
		At(TEXT("bulusma S1"), 219.f);
		Add(TEXT("S ayni anda E"), [=, this]() { AimAt(Bench()->FocusPoint()); }, [=, this]() { if (!H->IsPanelOpen()) { AimAt(Bench()->FocusPoint()); } if (StepTime > 0.3f && Held.IsEmpty()) { Press(EKeys::E); } return StepTime > 1.5f; });
		Add(TEXT("S tezgah tek kisiye acildi, digeri kimin kullandigini gorur"), []() {}, [=]() { const bool bMine = Bench()->GetUser() == P; bool bOk = false; return Bench()->GetUser() && H->IsPanelOpen() == bMine && (bMine || Bench()->Prompt(*P, bOk).Contains(TEXT("kullanıyor"))); });
		At(TEXT("bulusma S2"), 223.f);
		Add(TEXT("S tezgah bosalir"), [=, this]() { if (H->IsPanelOpen()) { Press(EKeys::Escape); } }, [=]() { return !H->IsPanelOpen() && !Bench()->GetUser(); });
	}
	At(TEXT("bulusma S3"), 225.f);
	if (Slot == 0)
	{
		UseIt(TEXT("S tezgaha oturur"), [=]() -> AActor* { return Bench(); }, [=]() { return H->IsPanelOpen() && Bench()->GetUser() == P; });
		Add(TEXT("S sevkiyat baslar"), [=]() { H->Pick(0); }, [=]() { return T->bActive; });
		Add(TEXT("S sekiz fis yazilir"), []() {}, [=, this]() { if (StepTime - float(Before.X) > 0.5f || StepTime < Before.X) { Before.X = StepTime; if (T->Waiting()) { H->Pick(0); } } return T->Sealed() == 8; }, 60.f);
		Add(TEXT("S tezgahtan kalkar"), [=, this]() { Press(EKeys::Escape); }, [=]() { return !H->IsPanelOpen(); });
	}
	else
	{
		Add(TEXT("S herkes sevkiyati ve sekiz yuk hedefini gorur"), []() {}, [=]() { return T->bActive && T->Target == 8; }, 10.f);
		const int32 L = Slot - 1;
		auto MyShelf = [=]() { return FindOne<AKDShelf>(W, [L](AKDShelf& X) { return X.Letter == L; }); };
		auto ToShelf = [=]() { P->ServerDevPlace(MyShelf()->GetActorTransform().TransformPosition(FVector(120, 0, 92)), 0.f); };
		const int32 N = Slot == 3 ? 2 : 3;
		for (int32 i = 0; i < N; ++i)
		{
			Add(FString::Printf(TEXT("S koli %d yanina"), i), [=]() { Beside(CrateOf(L, i), 0.f); }, [this]() { return StepTime > 0.8f; });
			UseIt(FString::Printf(TEXT("S koli %d kaldir"), i), [=]() -> AActor* { return CrateOf(L, i); }, [=]() { return P->GetHeld() != nullptr; });
			Add(TEXT("S rafa git"), ToShelf, [this]() { return StepTime > 0.8f; });
			UseIt(TEXT("S rafa koy"), [=]() -> AActor* { return MyShelf(); }, [=]() { return !P->GetHeld(); });
		}
		for (int32 i = 0; i < N; ++i)
		{
			Add(TEXT("S fisli koli bekler"), ToShelf, [=, this]() { return StepTime > 0.8f && CrateOf(L, i)->IsSealed(); }, 60.f);
			UseIt(FString::Printf(TEXT("S fisli koli %d raftan"), i), [=]() -> AActor* { return CrateOf(L, i); }, [=]() { return P->GetHeld() == CrateOf(L, i); });
			Add(TEXT("S yukleme alanina git"), [=]() { AKDDock* D = T->Dock(); P->ServerDevPlace(D->GetActorTransform().TransformPosition(FVector(120, (Slot - 2) * 80, 93)), 0.f); }, [this]() { return StepTime > 0.8f; });
			UseIt(TEXT("S yukle"), [=]() -> AActor* { return T->Dock(); }, [=]() { return !P->GetHeld(); });
		}
	}
	Add(TEXT("S sevkiyat biter, pay bir kez ve esit odenir"), []() {}, [=]() { return !T->bActive && T->DoneDay == 2 && T->Loaded == 8 && T->Crew.Num() == 4 && PS->Get().Money == (Slot == 1 || Slot == 2 ? 290 : 340); }, 60.f);
	if (Who == 0) { Add(TEXT("E kasada tek raflik para"), [=]() { GS->Eco->Company(EKDMoney::Yatirim, 90 - GS->Till, TEXT("test")); B->Founder = PS->GetPlayerName(); }, [=]() { return GS->Till == 90; }); }
	// Kurucu ve yetkisi kisilmamis ilk konuk, gercek isletme tezgahinda.
	bool bBuyer = Slot == 0;
	if (PS->GetPlayerName() != TEXT("Bot2")) { bBuyer = true; for (APlayerState* O : GS->PlayerArray) { const int32 X = CastChecked<AKDPlayerState>(O)->GetSlot(); if (Slot > 0 && X > 0 && X < Slot && O->GetPlayerName() != TEXT("Bot2")) { bBuyer = false; } } }
	auto Desk7 = [W]() { return FindOne<AKDBench>(W, [](AKDBench& X) { return X.bBusiness; }); };
	if (bBuyer)
	{
		Add(TEXT("E isletme tezgahina"), [=]() { P->ServerDevPlace(Desk7()->GetActorTransform().TransformPosition(FVector(100, Slot ? 45 : -45, 93)), 0.f); }, [this]() { return StepTime > 1.f; });
		UseIt(TEXT("E tezgah iki kisiye birden acilir"), [=]() -> AActor* { return Desk7(); }, [=]() { return H->IsPanelOpen() && P->IsWorking(); });
	}
	At(TEXT("bulusma E"), 292.f);
	Add(TEXT("E iki yetkili ayni anda raf alir"), [=]() { if (bBuyer) { P->SendBiz(EKDBizCmd::Ekipman, TEXT("raf")); } }, [this]() { return StepTime > 2.f; });
	Add(TEXT("E tek raf alindi, para bir kez dustu"), []() {}, [=]() { return B->CountOf(TEXT("raf")) == 1 && GS->Till == 0; });
	At(TEXT("bulusma 11"), 298.f);
	if (Who == 0)
	{
		Add(TEXT("geri donen ayni gorunus ve parayla girer"), []() {}, [GS]() { if (GS->PlayerArray.Num() != 2) { return false; } for (APlayerState* O : GS->PlayerArray) { const AKDPlayerState* S = CastChecked<AKDPlayerState>(O); if (S->GetPlayerName() == TEXT("Bot2")) { return S->Get().Look.Scarf == 0 && S->Get().Look.Pants == 1 && (S->Get().Money == 290 || S->Get().Money == 340); } } return false; }, 90.f);
		Add(TEXT("I ortaklar ayrilinca sirket surer: hesap, ekipman, paket, ortaklik"), []() {}, [=]() { return GS->Till == 0 && B->Partners.Num() == 4 && B->CountOf(TEXT("masa")) == 2 && B->ReadyPackages(TEXT("kuru")) == 1; });
	}
}

/** Isletme: kiradan ikinci siparise butun akis, gercek tuslarla. Sinir durumlari sunucuda dogrudan denenir. */
void AKDDevTester::BuildBiz(AKDCharacter& Pawn)
{
	UWorld* W = GetWorld();
	AKDCharacter* P = &Pawn;
	AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	UKDBusinessComponent* B = GS->Biz;
	UKDEconomyComponent* E = GS->Eco;
	AKDHUD* H = Cast<AKDHUD>(P->GetController<APlayerController>()->GetHUD());
	auto Clock = [GS](int32 Day, float M) { FKDClock C; C.Day = Day; C.Minute = M; GS->SetClock(C); };
	auto Put = [P](double X, double Y, float Yaw) { P->ServerDevPlace(FVector(X * 100, -Y * 100, 95), Yaw); };
	auto Has = [H](const TCHAR* Part) { for (int32 i = 0; i < H->NumRows(); ++i) { if (H->RowText(i).Contains(Part)) { return true; } } return false; };
	auto Pick = [H](const TCHAR* Part) { for (int32 i = 0; i < H->NumRows(); ++i) { if (H->RowText(i).Contains(Part)) { H->Pick(i); return; } } };
	auto Box = [W](const TCHAR* Item) { return FindOne<AKDCrate>(W, [Item](AKDCrate& C) { return C.Item == Item && !C.GetCarrier() && !C.GetShelf(); }); };
	auto Table = [W]() { return FindOne<AKDStation>(W, [](AKDStation& S) { return S.Equip == TEXT("masa"); }); };
	auto Shelf = [W]() { return FindOne<AKDShelf>(W, [](AKDShelf& S) { return S.Letter == 4 && S.Serial == 0; }); };
	auto Selin = [W]() -> AActor* { return NpcOf(W, TEXT("Selin")); };

	if (Mode == TEXT("BizLoad"))
	{
		Add(TEXT("isletme kimligi, seviye, sahip, hesap"), []() {}, [=]() { return GS->bLeased && B->Id.IsValid() && B->Level == 2 && B->Founder == PS->GetPlayerName() && B->Partners.Num() == 1 && GS->Till == 77 && GS->BizRep == 60; });
		Add(TEXT("ekipman yerinde: masa, raf, tarti"), []() {}, [=]() { return Table() && FVector2D::Distance(Map(Table()->GetActorLocation()), FVector2D(75.5, 9.7)) < 0.3 && B->CountOf(TEXT("raf")) == 1 && B->HasEquipment(TEXT("tarti")); });
		Add(TEXT("malzeme rafta, hazir paket kaliteyle duruyor"), []() {}, [=]() { return B->Stock(TEXT("ambalaj")) == 1 && B->Stock(TEXT("gida")) == 0 && B->ReadyPackages(TEXT("kuru")) == 1; });
		Add(TEXT("acik siparis, calisan ve gorevi"), []() {}, [=]() { const FKDEmployee* D = B->Employee(FName(TEXT("Deniz"))); return B->Orders.ContainsByPredicate([](const FKDCustomerOrder& O) { return O.Def == TEXT("selin_ikili") && O.State == EKDOrder::Acik; }) && D && D->Duty == 2 && D->Exp == 3 && B->KeptBy(TEXT("Selin")) == 1; });
		Add(TEXT("islem gecmisi ve anahtarlar: eski odeme tekrarlanamaz"), []() {}, [=]() { const int32 T = GS->Till; return E->Log.Num() > 5 && E->Days.Num() > 0 && !E->Company(EKDMoney::Satis, 60, TEXT("tekrar"), TEXT("siparis:1")) && !E->Keys.IsEmpty() && GS->Till == T; });
		Add(TEXT("seviye gorseli kurulu"), []() {}, [=]() { return FindOne<APointLight>(W, [](APointLight& L) { return FVector::Dist(L.GetActorLocation(), FVector(8000, -1800, 460)) < 5.f; }) != nullptr; });
		return;
	}

	GS->bClockPaused = true;
	Add(TEXT("1-2 vardiya ucreti bir kez odenir, temiz ise prim"), [=]() { Clock(1, 480.f); PS->StartShift(1, 480.f, false); for (int32 i = 0; i < 3; ++i) { PS->AddShiftCrate(); } PS->AddShiftCrate(); }, [=]()
	{
		const FString Key = FString::Printf(TEXT("vardiya:%s:%d"), *PS->GetPlayerName(), PS->Get().ShiftSerial);
		return PS->Get().Money == 400 && !PS->ChangeMoney(90, TEXT("tekrar"), EKDMoney::Maas, Key) && PS->Get().Money == 400 && PS->Get().Log.Num() == 2;
	});
	Add(TEXT("3 para birikir, levhaya git"), [=]() { Clock(1, 1050.f); PS->ChangeMoney(500, TEXT("birikim")); AKDLease* L = FindOne<AKDLease>(W, [](AKDLease&) { return true; }); P->ServerDevPlace(L->GetActorTransform().TransformPosition(FVector(150, 0, 92)), 0.f); }, [this]() { return StepTime > 0.5f; });
	for (int32 i = 1; i <= 6; ++i) { UseIt(FString::Printf(TEXT("4 depozito %d"), i), [W]() -> AActor* { return FindOne<AKDLease>(W, [](AKDLease&) { return true; }); }, [=]() { return GS->DepositPaid == i * 100; }); }
	Add(TEXT("4 isim ve kurucu"), [=]() { Pick(TEXT("Yedi Numara")); }, [=]() { return GS->BusinessName == TEXT("Yedi Numara") && B->Level == 1 && B->Founder == PS->GetPlayerName() && !H->IsPanelOpen(); });
	auto Desk = [=, this](const FString& Name)
	{
		Add(Name + TEXT(": tezgaha git"), [=]() { AKDBench* X = FindOne<AKDBench>(W, [](AKDBench& K) { return FVector::Dist2D(K.GetActorLocation(), FVector(8050, -1300, 0)) < 60.f; }); P->ServerDevPlace(X->GetActorTransform().TransformPosition(FVector(115, 0, 92)), 0.f); }, [this]() { return StepTime > 0.5f; });
		UseIt(Name + TEXT(": ekran acilir"), [W]() -> AActor* { return FindOne<AKDBench>(W, [](AKDBench& K) { return FVector::Dist2D(K.GetActorLocation(), FVector(8050, -1300, 0)) < 60.f; }); }, [=]() { return H->IsPanelOpen() && P->IsWorking(); });
	};
	auto Leave = [=, this]() { Add(TEXT("ekran kapanir"), [this]() { Press(EKeys::Escape); }, [=]() { return !H->IsPanelOpen() && !P->IsWorking(); }); };
	Desk(TEXT("5"));
	Shot(TEXT("B1_genel"));
	Add(TEXT("5 bos kasayla masa alinamaz"), [=]() { H->OpenBusiness(5); Pick(TEXT("Paketleme masası al")); }, [=, this]() { return StepTime > 0.4f && B->CountOf(TEXT("masa")) == 0 && GS->Till == 0; });
	Add(TEXT("sirkete para yatirilir, hesaplar ayri"), [=]() { H->OpenBusiness(1); Pick(TEXT("100 lira yatır")); Pick(TEXT("100 lira yatır")); }, [=]() { return GS->Till == 200 && PS->Get().Money == 100; });
	Add(TEXT("5 masa alinir"), [=]() { H->OpenBusiness(5); Pick(TEXT("Paketleme masası al")); }, [=]() { return Box(TEXT("masa")) && GS->Till == 50; });
	Add(TEXT("seviye siniri: ikinci masa alinamaz"), [=]() { E->Transfer(*PS, 100); Pick(TEXT("Paketleme masası al")); }, [=, this]() { const bool bOk = B->CountOf(TEXT("masa")) == 1 && GS->Till == 150; if (StepTime < 0.4f) { return false; } if (bOk) { E->Transfer(*PS, -100); } return bOk; });
	Add(TEXT("6 ambalaj ve gida alinir"), [=]() { H->OpenBusiness(3); Pick(TEXT("Ambalaj al")); Pick(TEXT("Kuru gıda al")); }, [=]() { return Box(TEXT("ambalaj")) && Box(TEXT("gida")) && GS->Till == 0; });
	Shot(TEXT("B2_depo"));
	Leave();
	auto Lift = [=, this](const FString& Name, const TCHAR* Item)
	{
		Add(Name + TEXT(": yanina"), [=]() { P->ServerDevPlace(Box(Item)->GetActorLocation() + FVector(125, 0, 80), 180.f); }, [this]() { return StepTime > 0.5f; });
		UseIt(Name + TEXT(": kaldir"), [=]() -> AActor* { AKDCrate* C = Box(Item); return C ? C : P->GetHeld(); }, [=]() { return P->GetHeld() && P->GetHeld()->Item == Item && !P->IsBusy(); });
	};
	auto Set = [=, this](const FString& Name, const TCHAR* Item, double X, double Y, float Yaw)
	{
		Add(Name + TEXT(": yer uygun"), [=]() { Put(X, Y, Yaw); P->GetController()->SetControlRotation(FRotator(-15, Yaw, 0)); }, [=, this]() { return StepTime > 0.6f && P->IsPlacing() && P->IsFocusOk(); });
		if (FCString::Strcmp(Item, TEXT("masa")) == 0) { Shot(TEXT("B3_yerlestirme")); }
		Add(Name + TEXT(": kurulur"), [this]() { Press(EKeys::E); }, [=]() { return !P->GetHeld() && B->CountOf(Item) == 1 && !Box(Item); });
	};
	Lift(TEXT("masa kolisi"), TEXT("masa"));
	Add(TEXT("5 duvar dibine kurulamaz"), [=]() { Put(74, 22, 180.f); P->GetController()->SetControlRotation(FRotator(-15, 180, 0)); }, [=, this]() { return StepTime > 0.6f && P->IsPlacing() && !P->IsFocusOk(); });
	Set(TEXT("5 masa"), TEXT("masa"), 75.5, 11.0, 90.f);
	auto AtTable = [=, this](const FString& Name)
	{
		Add(Name + TEXT(": masanin onu"), [=]() { P->ServerDevPlace(Table()->Front() + FVector(0, 0, 93), 0.f); }, [this]() { return StepTime > 0.5f; });
		UseIt(Name + TEXT(": masa acilir"), [=]() -> AActor* { return Table(); }, [=]() { return H->IsPanelOpen() && P->IsWorking(); });
	};
	AtTable(TEXT("eksik malzeme"));
	Add(TEXT("yerdeki malzemeyle uretim baslamaz, eksik yazilir"), [=]() { H->Pick(0); }, [=, this]() { return StepTime > 0.6f && Table()->Product.IsNone() && H->RowText(0).Contains(TEXT("Eksik malzeme")); });
	Shot(TEXT("B4_eksik"));
	Leave();
	for (const TCHAR* M : { TEXT("ambalaj"), TEXT("gida") })
	{
		Lift(FString(TEXT("8 ")) + M, M);
		Add(TEXT("rafin onu"), [=]() { P->ServerDevPlace(Shelf()->GetActorTransform().TransformPosition(FVector(120, 0, 92)), 0.f); }, [this]() { return StepTime > 0.5f; });
		UseIt(FString(TEXT("8 rafa koy ")) + M, [=]() -> AActor* { return Shelf(); }, [=]() { return !P->GetHeld() && B->Stock(M) > 0; });
	}
	Add(TEXT("7 lokanta"), [=]() { Clock(1, 1080.f); Put(64, 43.4, -90.f); }, [this]() { return StepTime > 1.f; });
	UseIt(TEXT("7 Selin ile konus"), Selin, [H]() { return H->IsPanelOpen(); });
	Add(TEXT("7 siparis kabul edilir"), [=]() { Pick(TEXT("İşletmemle")); }, [=]() { return B->Orders.Num() == 1 && B->Orders[0].State == EKDOrder::Acik; });
	Add(TEXT("konusma biter"), [=, this]() { if (H->IsPanelOpen()) { Press(EKeys::Escape); } }, [=]() { return !H->IsPanelOpen(); });
	AtTable(TEXT("8 uretim"));
	Add(TEXT("8 paket baslar, malzeme bir kez duser"), [=]() { H->Pick(0); H->Pick(0); }, [=, this]() { return StepTime > 0.5f && Table()->Product == TEXT("kuru") && B->Stock(TEXT("ambalaj")) == 3 && B->Stock(TEXT("gida")) == 2; });
	Shot(TEXT("B5_uretim"));
	Add(TEXT("8 masadan ayrilinca is durur"), [this]() { Press(EKeys::Escape); }, [=, this]() { if (StepTime < 0.5f) { Before.X = Table()->Progress; return false; } return StepTime > 1.5f && Table()->Progress == float(Before.X) && Before.X > 0.0; });
	UseIt(TEXT("8 ise donulur"), [=]() -> AActor* { return Table(); }, [=]() { return Table()->Worker == P; });
	Add(TEXT("11 yorgun olcumu: dinc"), [=, this]() { PS->Edit().Morning = 100.f; Before.Y = Table()->Progress; }, [=, this]() { if (StepTime < 3.f) { return false; } Before.Z = Table()->Progress - Before.Y; return Before.Z > 0.1; });
	Add(TEXT("11 yorgun olcumu: bitkin, 1,6 kat yavas"), [=, this]() { PS->Edit().Morning = 5.f; Before.Y = Table()->Progress; }, [=, this]() { if (StepTime < 3.f) { return false; } const double R = Before.Z / (Table()->Progress - Before.Y); UE_LOG(LogTemp, Display, TEXT("OYUN olcum: hiz orani %.2f"), R); return FMath::IsNearlyEqual(R, 1.6, 0.08); });
	Add(TEXT("8 paket hazir, ekran kapanir"), [=]() { PS->Edit().Morning = 100.f; }, [=]() { return Table()->GetOutput() && !H->IsPanelOpen() && !P->IsWorking(); }, 30.f);
	Shot(TEXT("B6_paket"));
	UseIt(TEXT("9 paketi al"), [=]() -> AActor* { AKDCrate* C = Table()->GetOutput(); return C ? C : P->GetHeld(); }, [=]() { return P->GetHeld() && P->GetHeld()->IsPacked() && !P->IsBusy(); });
	Add(TEXT("9 lokantaya"), [=, this]() { Put(64, 43.4, -90.f); Before.X = PS->Get().Money; Before.Y = PS->TrustOf(TEXT("Selin")); }, [this]() { return StepTime > 1.f; });
	UseIt(TEXT("9-10 teslim: odeme sirkete, kisisel para ayni"), Selin, [=, this]() { return !P->GetHeld() && GS->Till == 60 && PS->Get().Money == Before.X && GS->BizRep == 55 && B->KeptBy(TEXT("Selin")) == 1 && PS->TrustOf(TEXT("Selin")) > Before.Y; });
	Add(TEXT("ayni siparis ikinci kez odenmez"), []() {}, [=]() { return !E->Company(EKDMoney::Satis, 60, TEXT("tekrar"), FString::Printf(TEXT("siparis:%d"), B->Orders[0].Serial)) && GS->Till == 60; });

	Desk(TEXT("11"));
	Add(TEXT("4 sartlar eksikken gelistirilemez"), [=]() { H->OpenBusiness(8); Pick(TEXT("2. seviyeye")); }, [=, this]() { return StepTime > 0.4f && B->Level == 1; });
	Add(TEXT("4 sartlar tamam: 2. seviye"), [=]() { GS->BizDone = 6; E->Company(EKDMoney::Yatirim, 840, TEXT("test")); H->OpenBusiness(8); Pick(TEXT("2. seviyeye")); }, [=]() { return B->Level == 2 && GS->Till == 500; });
	Shot(TEXT("B7_gelistirme"));
	Add(TEXT("6 zamaninda teslim yeni siparis acar, ekrandan alinir"), [=]() { H->OpenBusiness(4); Pick(TEXT("2 x Kuru")); }, [=]() { return B->Orders.ContainsByPredicate([](const FKDCustomerOrder& O) { return O.Def == TEXT("selin_ikili") && O.State == EKDOrder::Acik; }); });
	Add(TEXT("9 raf ve tarti alinir"), [=]() { H->OpenBusiness(5); Pick(TEXT("Metal raf al")); Pick(TEXT("Elektronik tartı al")); }, [=]() { return GS->Till == 290 && Box(TEXT("raf")) && Box(TEXT("tarti")); });
	Shot(TEXT("B8_ekipman"));
	Leave();
	Lift(TEXT("raf kolisi"), TEXT("raf"));
	Set(TEXT("9 raf"), TEXT("raf"), 78, 16.6, -90.f);
	Lift(TEXT("tarti kolisi"), TEXT("tarti"));
	Set(TEXT("9 tarti"), TEXT("tarti"), 79.6, 9.0, 0.f);
	Add(TEXT("7 Deniz ise alinir, gorev verilir"), [=]() { PS->Edit().Rel(TEXT("Deniz")).Trust = 60; FString Why; KDTalk::Do(TEXT("ise_al"), P, *PS, TEXT("Deniz"), Why); P->SetWorking(true); B->Command(*P, EKDBizCmd::Gorev, TEXT("Deniz"), 2, Why); P->SetWorking(false); GS->bClockPaused = false; Clock(1, 1050.f); Put(80, 7.6, 180.f); }, [=]() { const FKDEmployee* D = B->Employee(FName(TEXT("Deniz"))); return D && D->Duty == 2 && NpcOf(W, TEXT("Deniz"))->GetGoalPlace() == TEXT("Depo7.Isci"); });
	Add(TEXT("7 Deniz masada paket hazirlar"), []() {}, [=]() { return Table()->Worker == NpcOf(W, TEXT("Deniz")); }, 160.f);
	Shot(TEXT("B9_calisan"));
	Add(TEXT("7 Deniz paketi rafa koyar"), []() {}, [=]() { return FindOne<AKDCrate>(W, [](AKDCrate& C) { return C.IsPacked() && C.GetShelf(); }) != nullptr; }, 90.f);
	Add(TEXT("8 gun sonu: gundelik ve bakim, bir kez"), [=, this]() { Before.X = GS->Till; Before.Y = PS->Get().Money; Clock(2, 420.f); }, [=, this]()
	{
		const int32 T = GS->Till;
		if (GS->GetClock().Day != 2 || StepTime < 0.5f) { return false; }
		B->CloseDay(1);
		const FKDDaySum* S = E->Days.FindByPredicate([](const FKDDaySum& X) { return X.Day == 1; });
		return T == int32(Before.X) - 45 && GS->Till == T && S && S->Of(EKDMoney::Isci) == -40 && S->Of(EKDMoney::Bakim) == -5 && S->Of(EKDMoney::Satis) == 60 && S->Net() == 60 - 50 - 150 - 210 - 400 - 45 && S->Balance == GS->Till;
	});
	Add(TEXT("8 yedinci gunde kira, yetmeyen kisim borc"), [=, this]() { E->Company(EKDMoney::Cekim, -(GS->Till - 100), TEXT("test")); B->CloseDay(8); }, [=]() { return GS->Till == 0 && B->Debt == 55 && !E->Company(EKDMoney::Kira, -1, TEXT("tekrar"), TEXT("kira:8")); });
	Add(TEXT("borcluyken ekipman alinamaz"), []() {}, [=]() { FString Why; return !B->BuyEquipment(TEXT("masa"), Why) && Why.Contains(TEXT("borc")); });
	Add(TEXT("2 kacak is: suphe yasal isi kapatir"), [=]() { PS->Edit().Suspicion = 60; }, [=]() { const bool bShut = B->OfferState(*FKDBizData::Get().Order(TEXT("selin_kuru")), *PS) == 0; return bShut; });
	Add(TEXT("kayit icin durum"), [=]()
	{
		PS->Edit().Suspicion = 0; B->Debt = 0; E->Company(EKDMoney::Yatirim, 77, TEXT("test")); GS->BizRep = 60; GS->bClockPaused = true;
		B->Employee(FName(TEXT("Deniz")))->Exp = 3;
		// Rafta bir ambalaj ve bir hazir paket kalsin.
		int32 Ready = 0;
		for (TActorIterator<AKDCrate> It(W); It; ++It) { if (It->Letter != 4) { continue; } if (It->IsPacked()) { if (Ready++) { It->Destroy(); } } else if (It->Item == TEXT("ambalaj")) { It->Units = 1; } else if (It->Item == TEXT("gida")) { It->Destroy(); } }
		for (TActorIterator<AKDStation> It(W); It; ++It) { It->Product = NAME_None; It->Worker = nullptr; }
	}, [=]() { return GS->Till == 77 && B->ReadyPackages(TEXT("kuru")) == 1; });
}

/** Sehir yasami. Sunucu islevleri dogrudan cagrilir, NPC'nin yurumesi ve karari gercektir. */
void AKDDevTester::BuildNpc(AKDCharacter& Pawn)
{
	UWorld* W = GetWorld();
	AKDCharacter* P = &Pawn;
	AKDPlayerState* PS = Pawn.GetPlayerState<AKDPlayerState>();
	AKDGameState* GS = W->GetGameState<AKDGameState>();
	AKDHUD* H = Cast<AKDHUD>(P->GetController<APlayerController>()->GetHUD());
	AKDNpcDirector* Dir = AKDNpcDirector::Get(W);
	auto N = [W](const TCHAR* Id) { return NpcOf(W, Id); };
	auto Clock = [GS](int32 Day, float M) { FKDClock C; C.Day = Day; C.Minute = M; GS->SetClock(C); };
	auto Put = [P](double X, double Y, float Yaw, double Z = 0.0) { P->ServerDevPlace(FVector(X * 100, -Y * 100, Z * 100 + 95), Yaw); };
	auto Pick = [H](const TCHAR* Part) { for (int32 i = 0; i < H->NumRows(); ++i) { if (H->RowText(i).Contains(Part)) { H->Pick(i); return; } } };
	auto At = [](const AKDNpc* X, double MX, double MY, double R) { return FVector2D::Distance(Map(X->GetActorLocation()), FVector2D(MX, MY)) < R; };
	auto Paket = [W](const TCHAR* Order) { return FindOne<AKDCrate>(W, [Order](AKDCrate& C) { return C.Order == Order; }); };
	auto Packed = [W]() { int32 K = 0; for (TActorIterator<AKDCrate> It(W); It; ++It) { K += It->IsPacked() && It->GetShelf(); } return K; };
	auto Walkers = [Dir]() { int32 K = 0; for (AKDNpc* X : Dir->All()) { K += X->GetRescues(); } return K; };
	GS->ClockSpeed = 1.f;

	if (Mode == TEXT("NpcDay"))
	{
		// --- H: kalabalik bir gun kesintisiz akar
		Add(TEXT("pazar: depo kapali, Murat ve Cem disarida"), [=]() { Clock(7, 770.f); Put(20, 0, 0.f); }, [=, this]() { return StepTime > 1.f && N(TEXT("Murat"))->GetGoalPlace() == TEXT("Lokanta.Masa") && N(TEXT("Cem"))->GetGoalPlace() == TEXT("Rihtim.Bank") && KDTalk::Value(*PS, TEXT("Murat"), TEXT("haftasonu")) == 1.f; });
		Add(TEXT("carsamba kantar bozulur, Cem depoya yurur"), [=]() { Clock(10, 595.f); Put(20, 0, 0.f); }, [=]() { return KDTalk::Value(*PS, TEXT("Murat"), TEXT("sehir:makine_bozuk")) == 1.f && N(TEXT("Cem"))->GetGoalPlace() == TEXT("Depo.Makine") && N(TEXT("Cem"))->HasArrived() && At(N(TEXT("Cem")), 100.2, 20, 1.0); }, 120.f);
		Add(TEXT("firtinali gece herkes iceride"), [=]() { Clock(10, 1250.f); GS->ForcedRain = 1.f; }, [=]() { for (AKDNpc* X : Dir->All()) { const FKDPlaceDef* Q = FKDNpcData::Get().Place(X->GetGoalPlace()); if (!X->HasArrived() || !(X->IsInside() || (Q && Q->Inside))) { return false; } } return true; }, 60.f);
		Add(TEXT("H oyuncu yokken butun gun"), [=]() { Clock(15, 420.f); GS->ForcedRain = -1.f; Put(20, 0, 0.f); Dir->Report(PS, TEXT("kacak_goruldu"), TEXT("Murat")); }, [=]() { return GS->GetClock().Minute > 1590.f; }, 1700.f);
		Add(TEXT("Murat gordugunu yemekte Deniz'e anlatti, etkisi yarim"), []() {}, [=]() { const FKDRel* R = PS->Get().FindRel(TEXT("Deniz")); const FKDMemory* M = R ? R->Recall(TEXT("kacak_goruldu")) : nullptr; return M && M->How == EKDHow::Duydu && R->Trust == 41; });
		Add(TEXT("H 02.30'da herkes evinde, kimse takilmadi"), []() {}, [=]() { return N(TEXT("Eren"))->IsInside() && N(TEXT("Murat"))->IsInside() && N(TEXT("Deniz"))->IsInside() && N(TEXT("Selin"))->IsInside() && N(TEXT("Cem"))->IsInside() && Walkers() == 0; });
		return;
	}

	// --- A: sabah evden ise, oyuncunun yanindan gecerek
	Add(TEXT("A 07.00 evde"), [=]() { Clock(1, 420.f); Put(41.2, 50, -90.f, 1.9); }, [=, this]() { return StepTime > 0.6f && Dir->All().Num() == 5 && At(N(TEXT("Murat")), 35, 71, 4.0); });
	Add(TEXT("A Murat depoya yuruyerek varir"), []() {}, [=]() { return N(TEXT("Murat"))->HasArrived() && At(N(TEXT("Murat")), 106, 10, 0.8); }, 260.f);
	Add(TEXT("A 08.00'den once"), []() {}, [=]() { return GS->GetClock().Minute < 480.f; });
	Add(TEXT("A herkes yerinde, kimse isinlanmadi"), []() {}, [=]() { for (AKDNpc* X : Dir->All()) { if (!X->HasArrived()) { return false; } } return Walkers() == 0; }, 160.f);

	// --- C: gec kalma
	Add(TEXT("C 08.40 depo"), [=]() { Clock(1, 520.f); Put(107.85, 10, 180.f); }, [this]() { return StepTime > 1.f; });
	UseIt(TEXT("C Murat ile konus"), [=]() -> AActor* { return N(TEXT("Murat")); }, [H]() { return H->IsPanelOpen(); });
	Add(TEXT("B vardiya baslar"), [=]() { Pick(TEXT("Vardiyaya")); }, [=]() { return PS->Get().bOnShift && PS->Get().bLate && !H->IsPanelOpen() && PS->TrustOf(TEXT("Murat")) == 36; });
	Add(TEXT("C Murat kaldigi ise doner"), []() {}, [=]() { return N(TEXT("Murat"))->GetState() == EKDNpcState::Calisiyor; }, 8.f);
	Add(TEXT("C gec kalan uyari alir"), [=]() { for (int32 i = 0; i < 3; ++i) { PS->AddShiftCrate(); } }, [=]() { return !PS->Get().bOnShift && PS->Get().Warnings == 1 && PS->Get().Shifts.Last().Quality == 85; });
	// --- D: temiz vardiya
	Add(TEXT("D ertesi gun zamaninda ve hatasiz"), [=, this]() { Clock(2, 480.f); Before.X = PS->TrustOf(TEXT("Murat")); PS->StartShift(2, 480.f, false); for (int32 i = 0; i < 3; ++i) { PS->AddShiftCrate(); } }, [=, this]() { return PS->TrustOf(TEXT("Murat")) == Before.X + 8 && PS->Get().Warnings == 0; });

	// --- Ogle: yemek ve sohbet
	Add(TEXT("oglen Murat ve Deniz masaya oturur"), [=]() { Clock(2, 700.f); Put(126, 23, -90.f); }, [=]() { return N(TEXT("Murat"))->IsSeated() && N(TEXT("Deniz"))->IsSeated(); }, 70.f);
	Add(TEXT("NPC'ler birbiriyle konusur"), []() {}, [=]() { return N(TEXT("Murat"))->GetPartner() == N(TEXT("Deniz")) && N(TEXT("Deniz"))->IsLineFresh(); }, 70.f);
	Shot(TEXT("N1_ogle"));

	// --- Yol verme
	Add(TEXT("aksam Murat eve doner, oyuncu onunde durur"), [=]() { Clock(2, 1012.f); Put(68, 20, -90.f); }, [=]() { return At(N(TEXT("Murat")), 68, 14, 3.0); }, 120.f);
	Add(TEXT("Murat oyuncunun yanindan gecer"), [=]() { const FVector A = N(TEXT("Murat"))->GetActorLocation(); P->ServerDevPlace(A + FVector(0, -170, 5), 90.f); }, [=]() { return N(TEXT("Murat"))->GetActorLocation().Y < P->GetActorLocation().Y - 250.f; }, 25.f);

	// --- E: hava
	Add(TEXT("E carsamba"), [=]() { Clock(3, 900.f); GS->ForcedRain = 0.f; }, [this]() { return StepTime > 1.f; });
	Add(TEXT("E Eren rihtimda"), [=]() { Put(91.5, -0.6, 28.f); }, [=]() { return N(TEXT("Eren"))->GetGoalPlace() == TEXT("Rihtim.Bank") && N(TEXT("Eren"))->HasArrived(); });
	Add(TEXT("E hafif yagmurda yerinde kalir"), [=]() { GS->ForcedRain = 0.4f; }, [=, this]() { return StepTime > 12.f && N(TEXT("Eren"))->GetGoalPlace() == TEXT("Rihtim.Bank") && N(TEXT("Eren"))->FindComponentByClass<UKDLookComponent>()->Anim.Umbrella > 0.f; }, 15.f);
	Shot(TEXT("N2_semsiye"));
	Add(TEXT("E firtinada lokantaya siginir"), [=]() { GS->ForcedRain = 1.f; }, [=]() { return N(TEXT("Eren"))->GetGoalPlace() == N(TEXT("Eren"))->GetDef()->Shelter && N(TEXT("Eren"))->HasArrived() && At(N(TEXT("Eren")), 66, 43, 9.0); }, 120.f);

	// --- Siparis ve soz
	Add(TEXT("Selin'in siparisi alinir"), [=]() { GS->ForcedRain = 0.f; Clock(3, 1060.f); FString Why; Dir->TakeOrder(*PS, TEXT("selin_balik"), Why); }, [=]() { return Paket(TEXT("selin_balik")) != nullptr; });
	Add(TEXT("paketin yanina"), [=]() { P->ServerDevPlace(Paket(TEXT("selin_balik"))->GetActorLocation() + FVector(130, 0, 80), 180.f); }, [this]() { return StepTime > 0.6f; });
	UseIt(TEXT("paketi kaldir"), [=]() -> AActor* { return Paket(TEXT("selin_balik")); }, [=]() { return P->GetHeld() && !P->IsBusy(); });
	Add(TEXT("lokantaya"), [=, this]() { Put(64, 43.4, -90.f); Before.X = PS->Get().Money; Before.Y = PS->TrustOf(TEXT("Selin")); }, [this]() { return StepTime > 1.f; });
	UseIt(TEXT("Selin paketi alir, oder, guvenir"), [=]() -> AActor* { return N(TEXT("Selin")); }, [=, this]() { return !P->GetHeld() && PS->Get().Money == Before.X + 40 && PS->TrustOf(TEXT("Selin")) == Before.Y + 6 && PS->Get().FindRel(TEXT("Selin"))->Kept == 1; });
	Shot(TEXT("N3_lokanta"));

	// --- Taniklik: yalnizca goren bilir
	Add(TEXT("kacak sandik alinir"), [=]() { Clock(4, 600.f); GS->ForcedFog = 0.f; FString Why; Dir->TakeOrder(*PS, TEXT("eren_gece"), Why); }, [=]() { return Paket(TEXT("eren_gece")) != nullptr; });
	Add(TEXT("sandigin yanina"), [=]() { P->ServerDevPlace(Paket(TEXT("eren_gece"))->GetActorLocation() + FVector(130, 0, 80), 180.f); }, [this]() { return StepTime > 0.6f; });
	UseIt(TEXT("sandigi kaldir"), [=]() -> AActor* { return Paket(TEXT("eren_gece")); }, [=]() { return P->GetHeld() && !P->IsBusy(); });
	Add(TEXT("Murat'in onunden gecer: Murat gorur, Cem bilmez"), [=, this]() { Before.X = PS->TrustOf(TEXT("Murat")); Put(109, 10, 180.f); }, [=, this]() { const FKDRel* C = PS->Get().FindRel(TEXT("Cem")); return PS->TrustOf(TEXT("Murat")) == Before.X - 8 && (!C || !C->Recall(TEXT("kacak_goruldu"))); });
	Add(TEXT("sandik birakilir"), [=]() { P->DropHeld(); }, [=]() { return !P->GetHeld(); });

	// --- Calisan
	Add(TEXT("Deniz ise alinir"), [=]() { GS->Biz->Open(); GS->Biz->Level = 2; GS->Till = 100; GS->Biz->SpawnEquipment(TEXT("masa"), FVector(7550, -970, 2), -90.f); GS->Biz->SpawnCrate(TEXT("ambalaj"), 4, 0, false, FVector(7160, -1100, 18)); GS->Biz->SpawnCrate(TEXT("gida"), 3, 0, false, FVector(7160, -1220, 18)); PS->Edit().Suspicion = 0; Clock(4, 1050.f); FString Why; GS->Biz->TakeOrder(*PS, TEXT("selin_kuru"), Why); KDTalk::Do(TEXT("ise_al"), P, *PS, TEXT("Deniz"), Why); Put(80, 8, 180.f); }, [=]() { return GS->Biz->Employee(FName(TEXT("Deniz"))) && GS->Biz->Orders.Num() == 1 && N(TEXT("Deniz"))->GetGoalPlace() == TEXT("Depo7.Isci"); });
	Add(TEXT("Deniz ilk malzemeyi tasir"), []() {}, [=]() { return N(TEXT("Deniz"))->GetHeld() != nullptr; }, 120.f);
	Shot(TEXT("N4_calisan"));
	Add(TEXT("Deniz siparisin paketini kendisi hazirlar ve rafa koyar"), []() {}, [=]() { return Packed() == 1 && GS->Biz->Stock(TEXT("ambalaj")) == 3; }, 200.f);
	Add(TEXT("gece gunluk ve bakim odenir, paket rafta kalir"), [=]() { Clock(5, 420.f); }, [=]() { return GS->Till == 100 - 40 - 2 && Packed() == 1 && GS->GetClock().Day == 5; });
	Add(TEXT("cuma Deniz gelmez, Murat ek gorev verir"), [=]() { Clock(5, 600.f); Put(107.85, 10, 180.f); }, [=, this]() { return StepTime > 1.f && N(TEXT("Deniz"))->IsInside() && KDTalk::Value(*PS, TEXT("Murat"), TEXT("sehir:deniz_yok")) == 1.f; });

	// --- Terfi
	Add(TEXT("eksik sartla terfi yok"), []() {}, [=]() { return PS->Get().Rank == 0 && KDTalk::Value(*PS, TEXT("Murat"), TEXT("terfi_eksik")) > 0.f; });
	Add(TEXT("sartlar tamam, temiz vardiyada terfi"), [=]() { FKDRecord& R = PS->Edit(); R.Perf = 80; R.ShiftCount = 5; R.Warnings = 0; R.Rel(TEXT("Murat")).Trust = 60; PS->StartShift(5, 480.f, false); for (int32 i = 0; i < 3; ++i) { PS->AddShiftCrate(); } }, [=]() { return PS->Get().Rank == 1 && PS->Get().ShiftPay() >= 110; });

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
