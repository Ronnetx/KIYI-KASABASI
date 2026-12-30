#include "KDWeather.h"
#include "KDGameState.h"
#include "KDModels.h"
#include "KDWorld.h"
#include "Atmosphere/KDLight.h"
#include "Atmosphere/KDSettings.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/App.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Sound/SoundWave.h"

AKDWeatherFx::AKDWeatherFx() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }

const AKDWeatherFx* AKDWeatherFx::Get(const UWorld* W) { for (TActorIterator<AKDWeatherFx> It(W); It; ++It) { return *It; } return nullptr; }

void AKDWeatherFx::BeginPlay()
{
	Super::BeginPlay();
	World = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/MPC_Dunya.MPC_Dunya"));
	static const TCHAR* Names[] = { TEXT("S_Yagmur"), TEXT("S_YagmurCati"), TEXT("S_Ruzgar"), TEXT("S_Deniz"), TEXT("S_Sokak") };
	for (const TCHAR* N : Names)
	{
		UAudioComponent* A = NewObject<UAudioComponent>(this);
		A->SetSound(KDSound(N));
		A->bAutoActivate = false; A->bAllowSpatialization = false; A->bIsUISound = false;
		A->RegisterComponent();
		Beds.Add(A);
	}
	for (const TCHAR* N : { TEXT("S_Gok1"), TEXT("S_Gok2") }) { if (USoundBase* S = KDSound(N)) { Thunder.Add(S); } }
	if (!FApp::CanEverRender()) { return; }
	UNiagaraSystem* D = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/NS_YagmurDamla.NS_YagmurDamla"));
	UNiagaraSystem* P = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/NS_Sicrama.NS_Sicrama"));
	auto Make = [this](UNiagaraSystem* S)
	{
		UNiagaraComponent* C = NewObject<UNiagaraComponent>(this);
		C->SetAsset(S);
		C->SetAutoActivate(false);
		C->SetupAttachment(RootComponent);
		C->SetCastShadow(false);
		C->RegisterComponent();
		return C;
	};
	for (int32 i = 0; i < 4; ++i) { Drops.Add(Make(D)); Splashes.Add(Make(P)); }
}

bool AKDWeatherFx::IsReady() const
{
	if (!World || Thunder.Num() < 2) { return false; }
	for (const UAudioComponent* A : Beds) { if (!A->Sound) { return false; } }
	for (const UNiagaraComponent* C : Drops) { if (!C->GetAsset()) { return false; } }
	for (const UNiagaraComponent* C : Splashes) { if (!C->GetAsset()) { return false; } }
	return true;
}

int32 AKDWeatherFx::CountPlaying() const { int32 N = 0; for (const UAudioComponent* A : Beds) { N += A->IsPlaying(); } return N; }

void AKDWeatherFx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !PC) { return; }
	const FKDWeather& W = GS->GetWeather();
	FVector Eye; FRotator Rot;
	PC->GetPlayerViewPoint(Eye, Rot);
	SetActorLocation(Eye);

	if (World)
	{
		WindPhase += DeltaSeconds * (0.25f + W.Wind);
		if (WindPhase > 1000.f) { WindPhase -= 1000.f; }
		auto Set = [this](const TCHAR* N, float V) { UKismetMaterialLibrary::SetScalarParameterValue(this, World, N, V); };
		Set(TEXT("Islaklik"), GS->GetGroundWet());
		Set(TEXT("Yagmur"), W.Rain);
		Set(TEXT("Ruzgar"), W.Wind);
		Set(TEXT("RuzgarFaz"), WindPhase);
		float Night = 0.f;
		for (TActorIterator<AKDSky> It(GetWorld()); It; ++It) { Night = It->GetNight(); break; }
		Set(TEXT("Gece"), Night);
		UKismetMaterialLibrary::SetVectorParameterValue(this, World, TEXT("Goz"), FLinearColor(float(Eye.X), float(Eye.Y), float(Eye.Z), 0.f));
	}

	Layers = W.Rain < 0.03f ? 0 : FMath::Clamp(FMath::CeilToInt(UKDSettings::Get().RainLayers() * W.Rain), 1, 4);
	for (int32 i = 0; i < Drops.Num(); ++i)
	{
		for (UNiagaraComponent* C : { Drops[i].Get(), Splashes[i].Get() })
		{
			const bool bOn = i < Layers;
			if (bOn && !C->IsActive()) { C->Activate(true); }
			else if (!bOn && C->IsActive()) { C->Deactivate(); }
		}
	}
	if ((ShadowIn -= DeltaSeconds) <= 0.f) { ShadowIn = 0.5f; AKDLight::LimitShadows(GetWorld(), Eye, UKDSettings::Get().ShadowLamps()); }

	// Aciklik: yukari ve dort yana egik isinlarin gokyuzune ulasan payi.
	if ((ProbeIn -= DeltaSeconds) <= 0.f)
	{
		ProbeIn = 0.25f;
		FCollisionQueryParams Q;
		Q.AddIgnoredActor(PC->GetPawn());
		int32 Free = 0;
		static const FVector Dirs[] = { FVector(0, 0, 1), FVector(1, 0, 1.2), FVector(-1, 0, 1.2), FVector(0, 1, 1.2), FVector(0, -1, 1.2) };
		for (const FVector& D : Dirs) { FHitResult Hit; Free += !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + D.GetSafeNormal() * 3000.f, ECC_Visibility, Q); }
		OpenGoal = Free / 5.f;
	}
	Open = FMath::FInterpTo(Open, OpenGoal, DeltaSeconds, 3.f);
	TickSound(W, Eye, DeltaSeconds);

	const int32 F = GS->FlashSerial();
	if (F >= 0 && F != LastFlash) { ThunderIn = 0.8f + (F * 37 % 22) * 0.1f; }
	LastFlash = F;
	if (ThunderIn > 0.f && (ThunderIn -= DeltaSeconds) <= 0.f && !Thunder.IsEmpty())
	{
		UGameplayStatics::PlaySound2D(this, Thunder[FMath::RandHelper(Thunder.Num())], FMath::Lerp(0.45f, 1.f, Open));
	}
}

void AKDWeatherFx::TickSound(const FKDWeather& W, const FVector& Eye, float DeltaSeconds)
{
	// Deniz sesi rihtim kenarindan uzaklastikca azalir. Kiyi y = -5 m, Unreal'da +500.
	const float Shore = FMath::Clamp(1.f - FMath::Max(0.f, 500.f - float(Eye.Y)) / 5500.f, 0.f, 1.f);
	const float Muffle = FMath::Lerp(0.25f, 1.f, Open);
	const float M = GetWorld()->GetGameState<AKDGameState>()->GetClock().Minute;
	const float Busy = M < 1200.f ? 1.f : M < 1380.f ? 0.5f : 0.15f;
	const float Want[NumBeds] = {
		W.RainSound * Muffle,
		W.RainSound * (1.f - Open) * 0.9f,
		W.WindSound * Muffle,
		W.SeaSound * (0.12f + 0.88f * Shore * Shore) * Muffle,
		0.35f * Busy * Muffle * (1.f - 0.6f * W.Rain),
	};
	for (int32 i = 0; i < NumBeds; ++i)
	{
		Level[i] = FMath::FInterpTo(Level[i], Want[i], DeltaSeconds, 2.f);
		UAudioComponent* A = Beds[i];
		if (Level[i] < 0.01f) { if (A->IsPlaying()) { A->Stop(); } continue; }
		if (!A->IsPlaying() && A->Sound) { A->Play(FMath::FRand() * 3.f); }
		A->SetVolumeMultiplier(Level[i]);
		// Icerideyken tizler duvarda kalir.
		if (i != Cati) { A->SetLowPassFilterEnabled(Open < 0.95f); A->SetLowPassFilterFrequency(FMath::Lerp(900.f, 18000.f, Open * Open)); }
	}
}
