#include "KDWorld.h"
#include "KDGameState.h"
#include "KDModels.h"
#include "KDCharacter.h"
#include "KDHUD.h"
#include "NPC/KDNpc.h"
#include "Atmosphere/KDSettings.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/Scene.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	float WorldMinute(const UWorld* World)
	{
		const AKDGameState* GS = World ? World->GetGameState<AKDGameState>() : nullptr;
		return GS ? GS->GetClock().Minute : FKDClock::DayStart;
	}

}

bool AKDPlace::bShowSigns = false;

AKDPlace::AKDPlace()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Sign = CreateDefaultSubobject<UWidgetComponent>(TEXT("Sign"));
	Sign->SetupAttachment(RootComponent);
	Sign->SetRelativeLocation(FVector(0.f, 0.f, 330.f));
	Sign->SetWidgetSpace(EWidgetSpace::Screen);
	Sign->SetDrawAtDesiredSize(true);
	Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKDPlace::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) { return; }
	Sign->SetSlateWidget(SNew(STextBlock)
		.Visibility_Lambda([]() { return bShowSigns ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		.Text(Label)
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
		.ColorAndOpacity(FLinearColor(FColor::FromHex(TEXT("F2E6CF"))))
		.ShadowOffset(FVector2D(1.f, 1.f))
		.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f)));
}

AKDLamp::AKDLamp()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Pole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pole"));
	Pole->SetupAttachment(RootComponent);
	Pole->SetStaticMesh(Cylinder.Object);
	Pole->SetRelativeScale3D(FVector(0.12f, 0.12f, 4.f));
	Pole->SetRelativeLocation(FVector(0.f, 0.f, 200.f));
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 420.f));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(28.f);
	Light->SetLightColor(FColor::FromHex(TEXT("F0A23A")));
	Light->SetAttenuationRadius(1500.f);
	Light->SetSourceRadius(12.f);
	Light->SetCastShadows(false);
	Light->SetVolumetricScatteringIntensity(1.5f);
	Light->SetVisibility(false);
}

void AKDLamp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (UStaticMesh* M = Pole->GetStaticMesh() && Pole->GetStaticMesh()->GetName() != TEXT("SM_SokakLambasi") ? KDModel(TEXT("SM_SokakLambasi")) : nullptr)
	{
		Pole->SetStaticMesh(M);
		Pole->SetMaterial(0, KDMaterial(TEXT("M_Kapi")));
		Pole->SetRelativeScale3D(FVector(1.f));
		Pole->SetRelativeLocation(FVector::ZeroVector);
		Light->SetRelativeLocation(FVector(62.f, 0.f, 352.f));
	}
	// 17.20 civarinda tek tek yanar.
	const bool bOn = WorldMinute(GetWorld()) >= 1034.f + GetUniqueID() % 13;
	if (Light->IsVisible() != bOn) { Light->SetVisibility(bOn); }
}

AKDSky::AKDSky()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetAtmosphereSunLight(true);
	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);
	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetRealTimeCaptureEnabled(true);
	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetVolumetricFog(true);
	Fog->SetVolumetricFogDistance(9000.f);
	Fog->SetVolumetricFogExtinctionScale(1.f);
	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(RootComponent);
	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Post->bUnbound = true;
	// Goz alismasi sinirli: gece gunduz gibi aydinlanmasin.
	// Boyalar guneste parlamasin: 03 belgesindeki solgun liman tonu.
	Post->Settings.bOverride_AutoExposureMinBrightness = true;
	Post->Settings.AutoExposureMinBrightness = -3.f;
	Post->Settings.bOverride_AutoExposureMaxBrightness = true;
	Post->Settings.AutoExposureMaxBrightness = 3.f;
}

float AKDSky::GetSunPitch() const { return Sun->GetComponentRotation().Pitch; }
float AKDSky::GetSunLux() const { return Sun->Intensity; }
const FPostProcessSettings& AKDSky::GetPost() const { return Post->Settings; }

void AKDSky::BeginPlay()
{
	Super::BeginPlay();
	if (!FApp::CanEverRender()) { return; }
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")))
	{
		CloudLook = UMaterialInstanceDynamic::Create(M, this);
		Clouds->SetMaterial(CloudLook);
	}
	if (UMaterialInterface* M = KDMaterial(TEXT("M_MercekDamla"))) { LensLook = UMaterialInstanceDynamic::Create(M, this); }
}

void AKDSky::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (!GS) { return; }
	const FKDWeather& W = GS->GetWeather();
	const float M = GS->GetClock().Minute;
	const FKDLightKey K = FKDWeatherData::Get().LightAt(M);
	Night = K.Night;
	// Golge onbellegi bosa gitmesin diye gunes saniyede bir kucuk adimla doner.
	SunStep -= DeltaSeconds;
	const FRotator To(K.Pitch, K.Yaw, 0.f);
	if (SunStep <= 0.f || FMath::Abs((Sun->GetComponentRotation() - To).GetNormalized().Yaw) > 0.5f) { SunStep = 1.f; Sun->SetWorldRotation(To); }
	const bool bMoon = M > 1141.f;
	// Parcali bulutta golge gelip gecer. Herkes ayni ani gorsun diye sunucu saatinden okunur.
	const float Patchy = 1.f - FMath::Abs(W.Cloud - 0.45f) / 0.45f;
	const float Pass = 1.f - 0.5f * FMath::Clamp(Patchy, 0.f, 1.f) * FMath::SmoothStep(0.f, 0.35f, FMath::PerlinNoise1D(float(GS->GetServerWorldTimeSeconds()) * 0.05f));
	Sun->SetIntensity(K.Lux * Pass * (bMoon ? FMath::Lerp(1.f, 0.8f, W.Cloud) : W.Sun));
	Sun->SetLightColor(FMath::Lerp(K.SunC, FLinearColor(0.72f, 0.78f, 0.84f) * K.SunC.GetLuminance() * 1.2f, bMoon ? 0.f : 0.6f * W.Cloud));
	Sun->SetLightSourceAngle(FMath::Lerp(0.55f, 4.f, W.Cloud)); // Bulutta golge kenari dagilir.
	Sun->SetVolumetricScatteringIntensity(1.4f);
	const float Flash = UKDSettings::Get().bLightning ? GS->Flash() : 0.f;
	// Gece golgeleri tamamen kapanmasin: Arka Gecit karanlik ama yurunebilir olmali.
	SkyLight->SetIntensity(K.Sky * (1.f + 1.8f * W.Cloud * (1.f - Night)) * (1.f + 5.f * Flash)); // Kapali gunde isik gokten gelir.
	SkyLight->SetLightColor(FMath::Lerp(FLinearColor::White, FLinearColor(0.75f, 0.85f, 1.f), Flash));
	Fog->SetFogDensity(K.Fog + 0.16f * W.Fog + 0.01f * W.Rain);
	const FLinearColor Grey(0.16f, 0.19f, 0.21f);
	Fog->SetFogInscatteringColor(FMath::Lerp(K.FogC, bMoon ? K.FogC : Grey, 0.6f * W.Cloud) * 0.25f * (1.f + 6.f * Flash));
	Fog->SetVolumetricFogAlbedo(FColor(235, 240, 245));
	// Bulut ortusu yavas degisir, her karede malzeme yazilmaz.
	if (CloudLook && FMath::Abs(CloudShown - W.Cloud) > 0.01f)
	{
		CloudShown = W.Cloud;
		CloudLook->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), FMath::Lerp(-0.42f, 0.10f, W.Cloud)); // Goruntuyle ayarlandi: 0.1 ustunde katman doyup gok yeniden aciliyor.
		CloudLook->SetScalarParameterValue(TEXT("Cloud_GlobalDensity"), 0.01f + 0.05f * W.Cloud);
	}
	TickPost(W, DeltaSeconds);
}

void AKDSky::TickPost(const FKDWeather& W, float DeltaSeconds)
{
	const UKDSettings& S = UKDSettings::Get();
	FPostProcessSettings& P = Post->Settings;
	const float G = S.bCinema ? 1.f : S.Grading / 100.f;
	P.bOverride_ColorSaturation = true; P.ColorSaturation = FVector4(1, 1, 1, FMath::Lerp(1.f, W.Saturation, G));
	P.bOverride_ColorContrast = true; P.ColorContrast = FVector4(1, 1, 1, FMath::Lerp(1.f, W.Contrast, G));
	const FLinearColor Tint = FMath::Lerp(FLinearColor::White, FLinearColor(FColor::FromHex(W.Tint)), G);
	TintNow = TintNow + (Tint - TintNow) * FMath::Min(1.f, DeltaSeconds * 0.3f);
	P.bOverride_ColorGain = true; P.ColorGain = FVector4(TintNow.R, TintNow.G, TintNow.B, 1.f);
	P.bOverride_AutoExposureBias = true; P.AutoExposureBias = S.Exposure + W.Exposure * G;

	static const float Blur[] = { 0.f, 0.15f, 0.3f, 0.5f };
	P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = S.bCinema && S.MotionBlur ? 0.5f : Blur[FMath::Clamp(S.MotionBlur, 0, 3)];
	P.bOverride_MotionBlurMax = true; P.MotionBlurMax = S.MotionBlur ? 3.f : 0.f;
	static const float Bloom[] = { 0.f, 0.25f, 0.5f, 0.9f };
	P.bOverride_BloomIntensity = true; P.BloomIntensity = Bloom[FMath::Clamp(S.Bloom, 0, 3)];
	static const float Flare[] = { 0.f, 0.15f, 0.35f, 0.7f };
	P.bOverride_LensFlareIntensity = true; P.LensFlareIntensity = S.bCinema ? 0.35f : Flare[FMath::Clamp(S.LensFlare, 0, 3)];
	P.bOverride_VignetteIntensity = true; P.VignetteIntensity = S.bCinema ? 0.45f : 0.15f;
	P.bOverride_FilmGrainIntensity = true; P.FilmGrainIntensity = S.bCinema ? 0.12f : 0.f;

	// Alan derinligi yalnizca konusurken ve sinematik gorunumde. Oynarken her sey nettir.
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AKDHUD* H = PC ? Cast<AKDHUD>(PC->GetHUD()) : nullptr;
	const AActor* Talk = H ? H->GetTalkPartner() : nullptr;
	const bool bDof = S.bCinema || (S.bTalkDof && Talk);
	P.bOverride_DepthOfFieldFocalDistance = P.bOverride_DepthOfFieldFstop = true;
	float Want = 0.f;
	if (bDof && PC)
	{
		FVector Eye; FRotator R;
		PC->GetPlayerViewPoint(Eye, R);
		FHitResult Hit;
		FCollisionQueryParams Q;
		Q.AddIgnoredActor(PC->GetPawn());
		Want = Talk ? float(FVector::Dist(Eye, Talk->GetActorLocation() + FVector(0, 0, 60))) : GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + R.Vector() * 6000.f, ECC_Visibility, Q) ? FMath::Max(80.f, Hit.Distance) : 6000.f;
	}
	Focus = Want <= 0.f ? 0.f : Focus <= 0.f ? Want : FMath::FInterpTo(Focus, Want, DeltaSeconds, 4.f);
	P.DepthOfFieldFocalDistance = Focus;
	P.DepthOfFieldFstop = S.bCinema ? 2.8f : 4.f;

	// Mercek damlasi: istege bagli, omuz kamerasinda ve icerde yok.
	const AKDCharacter* C = PC ? Cast<AKDCharacter>(PC->GetPawn()) : nullptr;
	const bool bWet = S.bLensDrops && C && !C->IsShoulderView() && C->GetLook()->IsExposed() && W.Rain > 0.05f;
	LensWet = FMath::FInterpConstantTo(LensWet, bWet ? W.Rain : 0.f, DeltaSeconds, 0.35f);
	if (LensLook)
	{
		LensLook->SetScalarParameterValue(TEXT("Guc"), LensWet);
		P.WeightedBlendables.Array.Reset();
		if (LensWet > 0.01f) { P.WeightedBlendables.Array.Add(FWeightedBlendable(1.f, LensLook)); }
	}
}
