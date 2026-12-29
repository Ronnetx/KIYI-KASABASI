#include "KDWorld.h"
#include "KDGameState.h"
#include "KDModels.h"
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

	/** Renkler 03, bolum 6'dan. Yaw: dogudan gelen isik -180, guneyden -90, batidan 0. */
	struct FSkyKey { float Minute, Pitch, Yaw, Lux; const TCHAR* Sun; float Fog; const TCHAR* FogColor; };
	const FSkyKey Keys[] = {
		{  420.f,  -9.f, -165.f, 5.0f, TEXT("EBCDB0"), 0.045f, TEXT("8FA3AD") },
		{  560.f, -26.f, -130.f, 7.0f, TEXT("E6DCC8"), 0.020f, TEXT("8FA3AD") },
		{  900.f, -24.f,  -40.f, 7.0f, TEXT("E6DCC8"), 0.015f, TEXT("7C8380") },
		{ 1000.f, -10.f,  -20.f, 5.0f, TEXT("E0A878"), 0.018f, TEXT("8A6A66") },
		{ 1080.f,  -3.f,  -12.f, 3.0f, TEXT("C96F3B"), 0.022f, TEXT("6B4A5E") },
		{ 1140.f,  -1.f,   -8.f, 0.0f, TEXT("C96F3B"), 0.025f, TEXT("2F4A5C") },
		{ 1141.f, -38.f,  -60.f, 0.0f, TEXT("7FA0B8"), 0.025f, TEXT("2F4A5C") },
		{ 1200.f, -38.f,  -60.f, 0.12f, TEXT("7FA0B8"), 0.025f, TEXT("101C28") },
		{ 1700.f, -38.f,  -60.f, 0.12f, TEXT("7FA0B8"), 0.040f, TEXT("101C28") },
		{ 1740.f, -38.f,  -60.f, 0.05f, TEXT("7FA0B8"), 0.045f, TEXT("1F3A47") },
	};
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
	const bool bOn = WorldMinute(GetWorld()) >= 1040.f;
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
	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Post->bUnbound = true;
	// Goz alismasi sinirli: gece gunduz gibi aydinlanmasin.
	// Boyalar guneste parlamasin: 03 belgesindeki solgun liman tonu.
	Post->Settings.bOverride_ColorSaturation = true;
	Post->Settings.ColorSaturation = FVector4(1, 1, 1, 0.82);
	Post->Settings.bOverride_AutoExposureMinBrightness = true;
	Post->Settings.AutoExposureMinBrightness = -3.f;
	Post->Settings.bOverride_AutoExposureMaxBrightness = true;
	Post->Settings.AutoExposureMaxBrightness = 3.f;
}

void AKDSky::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float M = WorldMinute(GetWorld());
	int32 i = 0;
	while (i < int32(UE_ARRAY_COUNT(Keys)) - 2 && M >= Keys[i + 1].Minute) { ++i; }
	const FSkyKey& A = Keys[i];
	const FSkyKey& B = Keys[i + 1];
	const float T = FMath::Clamp((M - A.Minute) / (B.Minute - A.Minute), 0.f, 1.f);
	auto Mix = [T](const TCHAR* X, const TCHAR* Y)
	{
		return FMath::Lerp(FLinearColor(FColor::FromHex(X)), FLinearColor(FColor::FromHex(Y)), T);
	};
	Sun->SetWorldRotation(FRotator(FMath::Lerp(A.Pitch, B.Pitch, T), FMath::Lerp(A.Yaw, B.Yaw, T), 0.f));
	// Yagmurda gunes solar, sis yogunlasir. Gece ayi kapanmaz, yol okunur kalir.
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	const float Rain = GS ? GS->GetRain() : 0.f;
	Sun->SetIntensity(FMath::Lerp(A.Lux, B.Lux, T) * FMath::Lerp(1.f, M > 1141.f ? 0.8f : 0.25f, Rain));
	Sun->SetLightColor(Mix(A.Sun, B.Sun));
	// Gece golgeleri tamamen kapanmasin: Arka Gecit karanlik ama yurunebilir olmali.
	SkyLight->SetIntensity(FMath::GetMappedRangeValueClamped(FVector2f(1080.f, 1200.f), FVector2f(1.f, 9.f), M));
	Fog->SetFogDensity(FMath::Lerp(A.Fog, B.Fog, T) + 0.03f * Rain);
	Fog->SetFogInscatteringColor(Mix(A.FogColor, B.FogColor) * 0.25f);
}
