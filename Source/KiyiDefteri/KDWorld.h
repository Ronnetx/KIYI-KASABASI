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
protected:
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Pole;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UPointLightComponent> Light;
};

/** Gunes, ay, sis ve gokyuzu. Saatten okur, kendi durumu yoktur. */
UCLASS()
class AKDSky : public AActor
{
	GENERATED_BODY()
public:
	AKDSky();
	virtual void Tick(float DeltaSeconds) override;
protected:
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UPostProcessComponent> Post;
};
