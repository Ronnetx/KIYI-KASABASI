#pragma once
#include "GameFramework/Actor.h"
#include "KDLight.generated.h"

class ULightComponent;
class UPointLightComponent;
class USpotLightComponent;

UENUM()
enum class EKDFlicker : uint8 { Yok, Floresan, Neon, Uyari, Motor };

/** Saate bagli isik: dukkan, neon tabela, far, vinc uyarisi, ic mekan. Haritada elle ayarlanir.
 *  Ustundeki modelin (varsa) isiyan malzemesini de birlikte yakar. */
UCLASS()
class AKDLight : public AActor
{
	GENERATED_BODY()
public:
	AKDLight();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	bool IsOn() const { return Power > 0.01f; }

	/** Gun dakikasi. Until, 1440'i gecebilir. */
	UPROPERTY(EditAnywhere, Category = "Kiyi") float From = 420.f;
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Until = 1740.f;
	UPROPERTY(EditAnywhere, Category = "Kiyi") EKDFlicker Flicker = EKDFlicker::Yok;
	UPROPERTY(EditAnywhere, Category = "Kiyi") bool bConeLight = false;
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Candela = 10.f;
	/** Metre. */
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Radius = 10.f;
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Cone = 40.f;
	UPROPERTY(EditAnywhere, Category = "Kiyi") FLinearColor Color = FLinearColor::White;
	/** Siste gorunen huzme. */
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Beam = 1.f;
	UPROPERTY(EditAnywhere, Category = "Kiyi") bool bShadow = false;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<class UStaticMeshComponent> Mesh;

	/** Kameraya en yakin N lamba golge uretir, digerleri yalnizca aydinlatir. */
	static void LimitShadows(const UWorld* World, const FVector& Eye, int32 Max);
	ULightComponent* Lamp() const;
	bool bWantsShadow = false;
protected:
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UPointLightComponent> Point;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USpotLightComponent> Spot;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Glow;
	float Power = 0.f;
};
