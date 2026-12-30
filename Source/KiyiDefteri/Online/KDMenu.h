#pragma once
#include "GameFramework/GameModeBase.h"
#include "KDHUD.h"
#include "KDMenu.generated.h"

/** Ana menu: ayni harita, durmus saat, oyuncu bedeni yok, kayit yok. */
UCLASS()
class AKDMenuMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AKDMenuMode();
	virtual void BeginPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* PC) override {}
};

/** Menu ekranlari. Pencere ve ayar sayfalari AKDHUD'dan gelir. */
UCLASS()
class AKDMenuHUD : public AKDHUD
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void ToggleMenu() override { OpenHome(); }

	void OpenHome();
	/** Yeni oyun ya da ortak oyun: uc kayit yeri. */
	void OpenSlots(bool bHost);
	void OpenSlot(int32 Index, bool bHost);
	void OpenLoad();
	void OpenLoadSlot(int32 Index);
	void OpenJoin();
	void OpenName();
	static FString SlotName(int32 Index);
	static bool HasSave(int32 Index);
	static FString SlotText(int32 Index);
protected:
	FRow Row(const FString& Text, TFunction<void(AKDMenuHUD&)> Do);
	FString Note() const;
	void Launch(int32 Index, bool bNew, bool bHost);
	TSharedPtr<SWidget> Title;
	bool bJoinPage = false;
	int32 ShownFound = -1;
};
