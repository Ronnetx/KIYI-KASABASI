#pragma once
#include "CoreMinimal.h"
#include "KDWeatherData.generated.h"

/** Anlik hava. Sunucu hesaplar, herkes ayni degerleri gorur. Content/Data/Hava.json, "States". */
USTRUCT()
struct FKDWeather
{
	GENERATED_BODY()
	UPROPERTY() float Cloud = 0.f;
	/** Gunesin gecen payi. */
	UPROPERTY() float Sun = 1.f;
	UPROPERTY() float Rain = 0.f;
	UPROPERTY() float Fog = 0.f;
	UPROPERTY() float Wind = 0.2f;
	/** Zeminin varacagi islaklik. Oraya zamanla varir, bkz. AKDGameState::GetGroundWet. */
	UPROPERTY() float Wet = 0.f;
	/** 1: simsek ve gok gurultusu. */
	UPROPERTY() float Storm = 0.f;
	UPROPERTY() float RainSound = 0.f;
	UPROPERTY() float WindSound = 0.f;
	UPROPERTY() float SeaSound = 0.f;
	UPROPERTY() float Saturation = 0.82f;
	UPROPERTY() float Contrast = 1.f;
	UPROPERTY() float Exposure = 0.f;
	UPROPERTY() FString Tint = TEXT("FFFFFF");
	UPROPERTY() FName Id;
	UPROPERTY() FString Name;

	/** Sayilarin tamami, tek yerden: karisim ve yumusak gecis bunlari dolasir. */
	static const TArray<float FKDWeather::*>& Fields();
	static FKDWeather Mix(const FKDWeather& A, const FKDWeather& B, float T);
	/** Her alan en fazla Step kadar hedefe yaklasir. */
	void Approach(const FKDWeather& Goal, float Step);
};

USTRUCT()
struct FKDWeatherSlot
{
	GENERATED_BODY()
	UPROPERTY() int32 Day = 1;
	UPROPERTY() FString At;
	UPROPERTY() FName State;
	UPROPERTY() float Over = 60.f;
	float Minute = 0.f;
};

/** Gunun bir ani. Ardisik iki satir arasi karisir. */
USTRUCT()
struct FKDLightKey
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FString Name;
	UPROPERTY() FString At;
	UPROPERTY() float Pitch = -30.f;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Lux = 0.f;
	UPROPERTY() FString Sun;
	UPROPERTY() float Fog = 0.02f;
	UPROPERTY() FString FogColor;
	UPROPERTY() float Sky = 1.f;
	/** 0 gunduz, 1 gece: pencereler ve neon buna gore yanar. */
	UPROPERTY() float Night = 0.f;
	float Minute = 0.f;
	FLinearColor SunC, FogC;
};

USTRUCT()
struct FKDWeatherSay
{
	GENERATED_BODY()
	UPROPERTY() FName State;
	UPROPERTY() FName Npc;
	UPROPERTY() FString Text;
};

USTRUCT()
struct FKDWeatherTable
{
	GENERATED_BODY()
	UPROPERTY() float MinBlendSeconds = 12.f;
	UPROPERTY() float DrySeconds = 150.f;
	UPROPERTY() float SoakSeconds = 30.f;
	UPROPERTY() TArray<FKDWeather> States;
	UPROPERTY() TArray<FKDWeatherSlot> Week;
	UPROPERTY() TArray<FKDLightKey> Light;
	UPROPERTY() TArray<FKDWeatherSay> Say;
};

struct FKDWeatherData : FKDWeatherTable
{
	static const FKDWeatherData& Get();
	const FKDWeather* State(FName Id) const { return States.FindByPredicate([Id](const FKDWeather& W) { return W.Id == Id; }); }
	/** Haftalik takvimdeki hava. Id, varilan durumdur. */
	FKDWeather Planned(int32 Day, float Minute) const;
	FKDLightKey LightAt(float Minute) const;
	/** "SS.DD" -> gun dakikasi, 07.00'den oncesi ertesi gecedir. */
	static float ParseTime(const FString& T);
	TArray<FString> Problems() const;
};
