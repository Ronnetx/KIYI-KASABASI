#include "Atmosphere/KDSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Scalability.h"

const TCHAR* UKDSettings::QualityName(int32 Q)
{
	static const TCHAR* N[] = { TEXT("Düşük"), TEXT("Orta"), TEXT("Yüksek"), TEXT("Ultra") };
	return N[FMath::Clamp(Q, 0, 3)];
}

void UKDSettings::Apply() const
{
	const int32 Q = FMath::Clamp(Quality, 0, 3);
	static const float Res[] = { 60.f, 67.f, 77.f, 100.f };
	Scalability::FQualityLevels L;
	L.SetFromSingleQualityLevel(Q);
	L.ResolutionQuality = Res[Q];
	Scalability::SetQualityLevels(L, true);
	// Motorun hazir seviyelerine ek olarak bu sahneye ozgu olanlar.
	struct FRow { const TCHAR* Name; int32 V[4]; };
	static const FRow Rows[] = {
		{ TEXT("r.VolumetricFog"),               { 0, 1, 1, 1 } },
		{ TEXT("r.VolumetricFog.GridPixelSize"), { 16, 16, 12, 8 } },
		{ TEXT("r.VolumetricFog.GridSizeZ"),     { 48, 64, 80, 128 } },
		{ TEXT("r.VolumetricCloud"),             { 0, 0, 1, 1 } },
		{ TEXT("r.ContactShadows"),              { 0, 1, 1, 1 } },
		// GPU dokumunde Ultra'nin en pahali kalemleri: tam cozunurluklu yansima ve sik isik ornegi.
		{ TEXT("r.Lumen.Reflections.DownsampleFactor"),       { 2, 2, 2, 2 } },
		{ TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"), { 32, 32, 16, 16 } },
	};
	for (const FRow& R : Rows) { if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(R.Name)) { V->Set(R.V[Q], ECVF_SetByGameSetting); } }
	UE_LOG(LogTemp, Display, TEXT("GRAFIK %s, cozunurluk %%%.0f"), QualityName(Q), Res[Q]);
}

void UKDSettings::Commit()
{
	Apply();
	if (!FApp::IsUnattended()) { SaveConfig(); }
}
