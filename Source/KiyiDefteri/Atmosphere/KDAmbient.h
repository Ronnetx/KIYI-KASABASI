#pragma once
#include "GameFramework/Actor.h"
#include "KDAmbient.generated.h"

/** Haritaya konan ses ve efekt kaynagi: liman makinesi, vapur dudugu, lokanta ugultusu, sacak damlasi, buhar.
 *  Yalnizca yerelde calisir. Saat ve havaya gore acilir. */
UCLASS()
class AKDAmbient : public AActor
{
	GENERATED_BODY()
public:
	AKDAmbient();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	bool IsOn() const { return bOn; }

	UPROPERTY(EditAnywhere, Category = "Kiyi") TObjectPtr<class USoundBase> Sound;
	UPROPERTY(EditAnywhere, Category = "Kiyi") TObjectPtr<class UNiagaraSystem> Effect;
	UPROPERTY(EditAnywhere, Category = "Kiyi") float From = 420.f;
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Until = 1740.f;
	/** Yagmur bu degerin ustundeyse calisir. 0: her havada. */
	UPROPERTY(EditAnywhere, Category = "Kiyi") float MinRain = 0.f;
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Volume = 0.6f;
	/** Metre. */
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Radius = 20.f;
	/** Saniye. 0: surekli. Degilse bu aralikla bir kez calar. */
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Every = 0.f;
	/** Bu uzakliktan sonra efekt cizilmez, metre. */
	UPROPERTY(EditAnywhere, Category = "Kiyi") float DrawTo = 45.f;
	/** Kapali mekandaki kaynak disaridan bogulur. */
	UPROPERTY(EditAnywhere, Category = "Kiyi") bool bIndoor = false;
protected:
	UPROPERTY() TObjectPtr<class UAudioComponent> Audio;
	UPROPERTY() TObjectPtr<class UNiagaraComponent> Fx;
	float Next = 5.f, CheckIn = 0.f;
	bool bOn = false;
};
