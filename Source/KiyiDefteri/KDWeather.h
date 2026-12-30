#pragma once
#include "GameFramework/Actor.h"
#include "KDWeather.generated.h"

class UAudioComponent;
class UNiagaraComponent;

/** Yalnizca yerelde yasar: kameranin cevresinde Niagara yagmuru, hava degerlerinin malzemelere yazilmasi
 *  ve genel ortam sesleri. Agdan yalnizca hava degerleri gelir, damla ve ses gonderilmez.
 *  Catinin altina yagmur dusmez: malzeme, Tools/harita_kur.py'nin cikardigi cati yuksekligi dokusuna bakar. */
UCLASS()
class AKDWeatherFx : public AActor
{
	GENERATED_BODY()
public:
	AKDWeatherFx();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	static const AKDWeatherFx* Get(const UWorld* W);

	enum EBed { Yagmur, Cati, Ruzgar, Deniz, Sokak, NumBeds };
	/** 0 kapali mekan, 1 acik hava. Yumusak degisir. */
	float GetOpenness() const { return Open; }
	float GetLevel(EBed B) const { return Level[B]; }
	int32 GetRainLayers() const { return Layers; }
	bool IsReady() const;
	int32 CountPlaying() const;
protected:
	void TickSound(const struct FKDWeather& W, const FVector& Eye, float DeltaSeconds);
	UPROPERTY() TArray<TObjectPtr<UNiagaraComponent>> Drops;
	UPROPERTY() TArray<TObjectPtr<UNiagaraComponent>> Splashes;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Beds;
	UPROPERTY() TArray<TObjectPtr<class USoundBase>> Thunder;
	UPROPERTY() TObjectPtr<class UMaterialParameterCollection> World;
	float Open = 1.f, OpenGoal = 1.f, ProbeIn = 0.f, ShadowIn = 0.f, ThunderIn = -1.f, WindPhase = 0.f;
	float Level[NumBeds] = {};
	int32 Layers = 0, LastFlash = -1;
};
