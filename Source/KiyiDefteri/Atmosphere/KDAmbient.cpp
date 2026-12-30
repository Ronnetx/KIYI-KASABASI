#include "Atmosphere/KDAmbient.h"
#include "KDGameState.h"
#include "KDWeather.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Sound/SoundAttenuation.h"

AKDAmbient::AKDAmbient() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickInterval = 0.2f; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }

void AKDAmbient::BeginPlay()
{
	Super::BeginPlay();
	Next = 5.f + GetUniqueID() % 20;
	if (Sound)
	{
		Audio = NewObject<UAudioComponent>(this);
		Audio->SetSound(Sound);
		Audio->bAutoActivate = false;
		Audio->bOverrideAttenuation = true;
		Audio->AttenuationOverrides.bAttenuate = true;
		Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(Radius * 15.f);
		Audio->AttenuationOverrides.FalloffDistance = Radius * 100.f;
		Audio->SetupAttachment(RootComponent);
		Audio->RegisterComponent();
	}
	if (Effect && FApp::CanEverRender())
	{
		Fx = NewObject<UNiagaraComponent>(this);
		Fx->SetAsset(Effect);
		Fx->SetAutoActivate(false);
		Fx->SetupAttachment(RootComponent);
		Fx->SetCastShadow(false);
		Fx->RegisterComponent();
	}
}

void AKDAmbient::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !PC) { return; }
	const float M = GS->GetClock().Minute;
	bOn = M >= From && M < Until && (MinRain <= 0.f || GS->GetRain() >= MinRain);
	FVector Eye; FRotator R;
	PC->GetPlayerViewPoint(Eye, R);
	const float D = float(FVector::Dist(Eye, GetActorLocation()));
	if (Fx)
	{
		const bool bDraw = bOn && D < DrawTo * 100.f;
		if (bDraw != Fx->IsActive()) { if (bDraw) { Fx->Activate(true); } else { Fx->Deactivate(); } }
	}
	if (!Audio) { return; }
	const bool bNear = bOn && D < Radius * 120.f;
	const AKDWeatherFx* W = AKDWeatherFx::Get(GetWorld());
	const float Open = W ? W->GetOpenness() : 1.f;
	// Dinleyici ile kaynak ayni tarafta degilse arada duvar var sayilir.
	const float Wall = bIndoor ? Open : 1.f - Open;
	Audio->SetVolumeMultiplier(FMath::Max(0.01f, Volume * FMath::Lerp(1.f, 0.35f, Wall)));
	Audio->SetLowPassFilterEnabled(Wall > 0.1f);
	Audio->SetLowPassFilterFrequency(FMath::Lerp(16000.f, 1200.f, Wall));
	if (Every > 0.f)
	{
		if (bNear && (Next -= DeltaSeconds) <= 0.f) { Next = Every * FMath::FRandRange(0.7f, 1.4f); Audio->Play(); }
		return;
	}
	if (bNear != Audio->IsPlaying()) { if (bNear) { Audio->Play(FMath::FRand() * 3.f); } else { Audio->FadeOut(0.8f, 0.f); } }
}
