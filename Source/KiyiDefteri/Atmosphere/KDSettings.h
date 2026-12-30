#pragma once
#include "UObject/Object.h"
#include "KDSettings.generated.h"

/** Oyuncunun kendi goruntu ve ses ayarlari. Yalnizca bu bilgisayarda gecerlidir, agdan gitmez.
 *  Saved/Config/.../GameUserSettings.ini icinde saklanir. Gorus acisi ve fare hizi KDCharacter'dadir. */
UCLASS(Config = GameUserSettings)
class UKDSettings : public UObject
{
	GENERATED_BODY()
public:
	static UKDSettings& Get() { return *GetMutableDefault<UKDSettings>(); }

	/** 0 dusuk, 1 orta, 2 yuksek, 3 ultra. */
	UPROPERTY(Config) int32 Quality = 2;
	/** 0 kapali, 1 dusuk, 2 orta, 3 yuksek. */
	UPROPERTY(Config) int32 MotionBlur = 1;
	UPROPERTY(Config) int32 Bloom = 2;
	UPROPERTY(Config) int32 LensFlare = 0;
	/** Konusurken arka plan yumusar. */
	UPROPERTY(Config) bool bTalkDof = true;
	/** Parlaklik kaydirmasi, durak. */
	UPROPERTY(Config) float Exposure = 0.f;
	/** Renk ayarinin gucu, yuzde. 0: ham goruntu. */
	UPROPERTY(Config) int32 Grading = 100;
	UPROPERTY(Config) bool bLensDrops = false;
	UPROPERTY(Config) bool bLightning = true;
	UPROPERTY(Config) int32 Volume = 80;

	/** Sinematik gorunum (F4). Saklanmaz. */
	bool bCinema = false;

	static const TCHAR* QualityName(int32 Q);
	/** Yagmur katmani ve golge ureten lamba siniri. */
	int32 RainLayers() const { static const int32 N[] = { 1, 2, 3, 4 }; return N[FMath::Clamp(Quality, 0, 3)]; }
	int32 ShadowLamps() const { static const int32 N[] = { 1, 2, 4, 6 }; return N[FMath::Clamp(Quality, 0, 3)]; }
	/** Motorun olceklenebilirlik ayarlarini uygular. */
	void Apply() const;
	/** Uygular ve saklar. Otomatik testte dosyaya yazilmaz. */
	void Commit();
};
