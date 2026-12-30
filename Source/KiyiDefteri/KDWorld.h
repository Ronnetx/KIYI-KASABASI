#pragma once
#include "GameFramework/Actor.h"
#include "KDWorld.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UPointLightComponent;
class UPostProcessComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMeshComponent;
class UWidgetComponent;

/** Adi olan yer. Ekranda etiketini gosterir, sureolcer buna gore calisir. */
UCLASS()
class AKDPlace : public AActor
{
	GENERATED_BODY()
public:
	AKDPlace();
	/** Yer adlari yalnizca F3 acikken gorunur: gelistirici bilgisidir. */
	static bool bShowSigns;
	virtual void BeginPlay() override;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kiyi") FName PlaceId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kiyi") FText Label;
protected:
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UWidgetComponent> Sign;
};

/** Sokak lambasi. Aksam yanar, sabah soner. */
UCLASS()
class AKDLamp : public AActor
{
	GENERATED_BODY()
public:
	AKDLamp();
	virtual void Tick(float DeltaSeconds) override;
	UPointLightComponent* GetLight() const { return Light; }
protected:
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Pole;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UPointLightComponent> Light;
};

/** Gunes, ay, bulut, sis, simsek ve goruntu ayari. Saat ve havadan okur (Hava.json), kendi durumu yoktur. */
UCLASS()
class AKDSky : public AActor
{
	GENERATED_BODY()
public:
	AKDSky();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	float GetSunPitch() const;
	float GetSunLux() const;
	const struct FPostProcessSettings& GetPost() const;
	/** 0 gunduz, 1 gece. */
	float GetNight() const { return Night; }
protected:
	void TickPost(const struct FKDWeather& W, float DeltaSeconds);
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<class UVolumetricCloudComponent> Clouds;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> CloudLook;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> LensLook;
	float Night = 0.f, SunStep = 0.f, Focus = 0.f, LensWet = 0.f, CloudShown = -1.f;
	FLinearColor TintNow = FLinearColor::White;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UPostProcessComponent> Post;
};
