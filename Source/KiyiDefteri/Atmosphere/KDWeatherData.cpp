#include "Atmosphere/KDWeatherData.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const TArray<float FKDWeather::*>& FKDWeather::Fields()
{
	static const TArray<float FKDWeather::*> F = { &FKDWeather::Cloud, &FKDWeather::Sun, &FKDWeather::Rain, &FKDWeather::Fog, &FKDWeather::Wind, &FKDWeather::Wet, &FKDWeather::Storm,
		&FKDWeather::RainSound, &FKDWeather::WindSound, &FKDWeather::SeaSound, &FKDWeather::Saturation, &FKDWeather::Contrast, &FKDWeather::Exposure };
	return F;
}

FKDWeather FKDWeather::Mix(const FKDWeather& A, const FKDWeather& B, float T)
{
	FKDWeather W = B;
	for (float FKDWeather::* F : Fields()) { W.*F = FMath::Lerp(A.*F, B.*F, T); }
	W.Tint = T < 0.5f ? A.Tint : B.Tint;
	return W;
}

void FKDWeather::Approach(const FKDWeather& Goal, float Step)
{
	for (float FKDWeather::* F : Fields()) { this->*F = FMath::Clamp(Goal.*F, this->*F - Step, this->*F + Step); }
	Id = Goal.Id; Name = Goal.Name; Tint = Goal.Tint;
}

float FKDWeatherData::ParseTime(const FString& T)
{
	FString H, M;
	if (!T.Split(TEXT("."), &H, &M)) { return -1.f; }
	const float V = FCString::Atoi(*H) * 60.f + FCString::Atoi(*M);
	return V < 420.f ? V + 1440.f : V;
}

const FKDWeatherData& FKDWeatherData::Get()
{
	static const FKDWeatherData D = []()
	{
		FKDWeatherData N;
		FString Text;
		FText Why;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/Hava.json"))) || !FJsonObjectConverter::JsonObjectStringToUStruct(Text, static_cast<FKDWeatherTable*>(&N), 0, 0, false, &Why))
		{
			UE_LOG(LogTemp, Error, TEXT("HAVA VERI okunamadi: %s"), *Why.ToString());
		}
		for (FKDWeatherSlot& S : N.Week) { S.Minute = S.Day * 1440.f + ParseTime(S.At); }
		N.Week.Sort([](const FKDWeatherSlot& A, const FKDWeatherSlot& B) { return A.Minute < B.Minute; });
		for (FKDLightKey& K : N.Light)
		{
			K.Minute = ParseTime(K.At);
			K.SunC = FLinearColor(FColor::FromHex(K.Sun));
			K.FogC = FLinearColor(FColor::FromHex(K.FogColor));
		}
		for (const FString& P : N.Problems()) { UE_LOG(LogTemp, Error, TEXT("HAVA VERI %s"), *P); }
		return N;
	}();
	return D;
}

FKDWeather FKDWeatherData::Planned(int32 Day, float Minute) const
{
	if (Week.IsEmpty() || States.IsEmpty()) { return FKDWeather(); }
	const float Now = ((Day - 1) % 7 + 1) * 1440.f + Minute;
	int32 i = Week.FindLastByPredicate([Now](const FKDWeatherSlot& S) { return S.Minute <= Now; });
	const bool bWrapped = i == INDEX_NONE;
	if (bWrapped) { i = Week.Num() - 1; }
	const FKDWeather* To = State(Week[i].State);
	const FKDWeather* From = State(Week[(i + Week.Num() - 1) % Week.Num()].State);
	if (!To || !From) { return FKDWeather(); }
	return FKDWeather::Mix(*From, *To, bWrapped ? 1.f : FMath::Clamp((Now - Week[i].Minute) / FMath::Max(1.f, Week[i].Over), 0.f, 1.f));
}

FKDLightKey FKDWeatherData::LightAt(float M) const
{
	if (Light.Num() < 2) { return FKDLightKey(); }
	int32 i = 0;
	while (i < Light.Num() - 2 && M >= Light[i + 1].Minute) { ++i; }
	const FKDLightKey& A = Light[i];
	const FKDLightKey& B = Light[i + 1];
	const float T = FMath::Clamp((M - A.Minute) / FMath::Max(0.01f, B.Minute - A.Minute), 0.f, 1.f);
	FKDLightKey K = M >= B.Minute ? B : A;
	for (float FKDLightKey::* F : { &FKDLightKey::Pitch, &FKDLightKey::Yaw, &FKDLightKey::Lux, &FKDLightKey::Fog, &FKDLightKey::Sky, &FKDLightKey::Night }) { K.*F = FMath::Lerp(A.*F, B.*F, T); }
	K.SunC = FMath::Lerp(A.SunC, B.SunC, T);
	K.FogC = FMath::Lerp(A.FogC, B.FogC, T);
	return K;
}

TArray<FString> FKDWeatherData::Problems() const
{
	TArray<FString> P;
	for (const TCHAR* Id : { TEXT("acik"), TEXT("parcali"), TEXT("kapali"), TEXT("hafif"), TEXT("siddetli"), TEXT("sis"), TEXT("firtina") }) { if (!State(Id)) { P.Add(FString::Printf(TEXT("durum eksik: %s"), Id)); } }
	for (const FKDWeather& W : States) { for (float FKDWeather::* F : { &FKDWeather::Cloud, &FKDWeather::Sun, &FKDWeather::Rain, &FKDWeather::Fog, &FKDWeather::Wind, &FKDWeather::Wet, &FKDWeather::Storm }) { if (W.*F < 0.f || W.*F > 1.f) { P.Add(W.Id.ToString() + TEXT(": oran 0-1 disinda")); } } }
	for (const FKDWeatherSlot& S : Week) { if (!State(S.State) || S.Minute < 1440.f || S.Day < 1 || S.Day > 7) { P.Add(FString::Printf(TEXT("takvim satiri hatali: gun %d %s"), S.Day, *S.At)); } }
	for (int32 i = 0; i < Light.Num(); ++i) { if (Light[i].Minute < 0.f || (i && Light[i].Minute <= Light[i - 1].Minute)) { P.Add(TEXT("isik saatleri sirali degil: ") + Light[i].At); } }
	if (Light.Num() < 2) { P.Add(TEXT("isik satiri yok")); }
	return P;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKDWeatherTest, "KiyiDefteri.Hava", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FKDWeatherTest::RunTest(const FString&)
{
	const FKDWeatherData& D = FKDWeatherData::Get();
	for (const FString& P : D.Problems()) { AddError(P); }
	TestEqual(TEXT("yedi durum"), D.States.Num(), 7);
	TestEqual(TEXT("sali aksam yagmur"), D.Planned(2, 1260.f).Rain, 0.7f, 0.001f);
	TestEqual(TEXT("sali ogleden sonra hafif"), D.Planned(2, 1000.f).Rain, 0.35f, 0.001f);
	TestEqual(TEXT("cumartesi firtina"), D.Planned(6, 960.f).Storm, 1.f, 0.001f);
	TestEqual(TEXT("persembe sabahi sis"), D.Planned(4, 480.f).Fog, 1.f, 0.001f);
	TestEqual(TEXT("ikinci hafta ayni takvim"), D.Planned(9, 1260.f).Rain, D.Planned(2, 1260.f).Rain, 0.001f);
	// Hicbir an ziplamaz: bir oyun dakikasinda yagmur en fazla 0.05 degisir.
	float Worst = 0.f;
	for (int32 Day = 1; Day <= 7; ++Day) { for (float M = 421.f; M <= 1740.f; M += 1.f) { Worst = FMath::Max(Worst, FMath::Abs(D.Planned(Day, M).Rain - D.Planned(Day, M - 1.f).Rain)); } }
	TestTrue(TEXT("yagmur yumusak degisir"), Worst < 0.05f);
	TSet<FName> Seen;
	float Jump = 0.f;
	for (float M = 420.f; M <= 1740.f; M += 1.f)
	{
		const FKDLightKey K = D.LightAt(M);
		Seen.Add(K.Id);
		if (M > 420.f) { Jump = FMath::Max(Jump, FMath::Abs(K.Lux - D.LightAt(M - 1.f).Lux)); }
	}
	TestEqual(TEXT("alti zaman dilimi"), Seen.Num(), 6);
	TestTrue(TEXT("isik yumusak degisir"), Jump < 0.1f);
	return true;
}
#endif
