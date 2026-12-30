#pragma once
#include "Blueprint/UserWidget.h"
#include "KDHUD.h"
#include "KDBizWidget.generated.h"

/** Isletme yonetim ekrani. Kendi gorunusunu Slate ile kurar.
 *  Bu siniftan turetilen bir Widget Blueprint kendi agacini cizerse o kullanilir; veriyi asagidaki islevlerden alir.
 *  Baglamak icin DefaultGame.ini: [/Script/KiyiDefteri.KDHUD] BizScreen=/Game/UI/WBP_Isletme.WBP_Isletme_C */
UCLASS(Blueprintable)
class UKDBizWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	static constexpr int32 NumTabs = 9;
	static const TCHAR* TabName(int32 Tab);
	/** Bolumun metni ve satirlari. */
	static FString Body(const class AKDCharacter& Me, int32 Tab);
	static TArray<AKDHUD::FRow> MakeRows(AKDHUD& Hud, const AKDCharacter& Me, int32 Tab);

	UFUNCTION(BlueprintCallable, Category = "Kiyi") FText GetTitle() const;
	UFUNCTION(BlueprintCallable, Category = "Kiyi") FText GetBody() const;
	UFUNCTION(BlueprintCallable, Category = "Kiyi") int32 GetNumRows() const;
	UFUNCTION(BlueprintCallable, Category = "Kiyi") FText GetRow(int32 Index) const;
	UFUNCTION(BlueprintCallable, Category = "Kiyi") void PickRow(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Kiyi") void OpenTab(int32 NewTab);

	UPROPERTY(BlueprintReadOnly, Category = "Kiyi") int32 Tab = 0;
	TWeakObjectPtr<AKDHUD> Hud;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
