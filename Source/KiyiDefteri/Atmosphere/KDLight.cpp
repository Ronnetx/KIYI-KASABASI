#include "Atmosphere/KDLight.h"
#include "KDGameState.h"
#include "KDWorld.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

AKDLight::AKDLight()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionProfileName(TEXT("NoCollision"));
	Mesh->SetCanEverAffectNavigation(false);
	Point = CreateDefaultSubobject<UPointLightComponent>(TEXT("Point"));
	Spot = CreateDefaultSubobject<USpotLightComponent>(TEXT("Spot"));
	for (UPointLightComponent* L : { Point.Get(), static_cast<UPointLightComponent*>(Spot.Get()) })
	{
		L->SetupAttachment(RootComponent);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetSourceRadius(8.f);
		L->SetVisibility(false);
	}
}

ULightComponent* AKDLight::Lamp() const { return bConeLight ? static_cast<ULightComponent*>(Spot) : Point; }

void AKDLight::BeginPlay()
{
	Super::BeginPlay();
	UPointLightComponent* L = bConeLight ? Spot.Get() : Point.Get();
	L->SetAttenuationRadius(Radius * 100.f);
	L->SetLightColor(Color);
	L->SetVolumetricScatteringIntensity(Beam);
	L->SetCastShadows(false);
	if (bConeLight) { Spot->SetOuterConeAngle(Cone); Spot->SetInnerConeAngle(Cone * 0.55f); }
	if (Mesh->GetStaticMesh() && Mesh->GetMaterial(0)) { Glow = Mesh->CreateDynamicMaterialInstance(0); }
}

void AKDLight::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AKDGameState* GS = GetWorld()->GetGameState<AKDGameState>();
	if (!GS) { return; }
	const float M = GS->GetClock().Minute;
	const float T = GS->GetServerWorldTimeSeconds() + GetUniqueID() % 97;
	const bool bWant = M >= From && M < Until;
	// Yanma ve sonme bir saniyede olur.
	Power = FMath::FInterpConstantTo(Power, bWant ? 1.f : 0.f, DeltaSeconds, 1.2f);
	float K = Power;
	if (K > 0.f)
	{
		const float N = FMath::PerlinNoise1D(T * 9.f);
		switch (Flicker)
		{
		case EKDFlicker::Floresan: if (FMath::PerlinNoise1D(T * 0.35f) > 0.25f) { K *= N > 0.f ? 1.f : 0.25f; } break;
		case EKDFlicker::Neon: K *= FMath::PerlinNoise1D(T * 0.5f) > 0.35f ? (N > 0.f ? 1.f : 0.35f) : 0.97f + 0.03f * N; break;
		case EKDFlicker::Uyari: K *= FMath::Fmod(T, 2.4f) < 0.5f ? 1.f : 0.f; break;
		case EKDFlicker::Motor: K *= 0.95f + 0.08f * N; break;
		default: break;
		}
	}
	ULightComponent* L = Lamp();
	const bool bOn = Candela > 0.f && K > 0.01f;
	if (L->IsVisible() != bOn) { L->SetVisibility(bOn); }
	if (bOn) { L->SetIntensity(Candela * K); }
	if (Glow) { Glow->SetScalarParameterValue(TEXT("Guc"), K); }
}

void AKDLight::LimitShadows(const UWorld* World, const FVector& Eye, int32 Max)
{
	struct FItem { ULightComponent* L; float D; };
	TArray<FItem> A;
	for (TActorIterator<AKDLight> It(World); It; ++It) { if (It->bShadow && It->IsOn()) { A.Add({ It->Lamp(), float(FVector::DistSquared(It->GetActorLocation(), Eye)) }); } }
	for (TActorIterator<AKDLamp> It(World); It; ++It) { if (It->GetLight()->IsVisible()) { A.Add({ It->GetLight(), float(FVector::DistSquared(It->GetActorLocation(), Eye)) }); } }
	A.Sort([](const FItem& X, const FItem& Y) { return X.D < Y.D; });
	for (int32 i = 0; i < A.Num(); ++i) { const bool b = i < Max; if (A[i].L->CastShadows != b) { A[i].L->SetCastShadows(b); } }
}
