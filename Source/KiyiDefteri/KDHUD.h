#pragma once
#include "GameFramework/HUD.h"
#include "Widgets/SWidget.h"
#include "KDProps.h"
#include "KDRoutes.h"
#include "KDHUD.generated.h"


/** Ekran: durum, gorev, etkilesim yazisi, mesaj ve secenekli pencere (konusma, aski, defter, menu). */
UCLASS()
class AKDHUD : public AHUD
{
	GENERATED_BODY()
public:
	AKDHUD();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	struct FRow { TFunction<FString()> Text; TFunction<void()> Do; };
	bool IsPanelOpen() const { return Panel.IsValid(); }
	void ClosePanel();
	void Pick(int32 Index);
	int32 NumRows() const { return Rows.Num(); }
	FString RowText(int32 i) const { return Rows.IsValidIndex(i) ? Rows[i].Text() : FString(); }

	void Tell(const FString& Text);
	void OpenTalk(AKDForeman* F, const FString& Line);
	void OpenWardrobe();
	void OpenNaming();
	void OpenBook(bool bBusiness);
	void ToggleMenu();
	void TogglePockets() { bPockets = !bPockets; }
	void SetPlain(bool b) { if (Root) { Root->SetVisibility(b ? EVisibility::Collapsed : EVisibility::HitTestInvisible); } }
	void ToggleStopwatch() { bStopwatch = !bStopwatch; }

protected:
	void OpenPanel(const FString& Title, TFunction<FString()> Body, TArray<FRow> NewRows, TFunction<void()> OnClose, bool bNameBox = false);
	class AKDCharacter* Me() const;
	FString StatusText() const;
	FString TaskText() const;
	FString PromptText() const;
	FString WalkText() const;
	void TickStopwatch();

	TSharedPtr<SWidget> Root, Panel;
	TSharedPtr<class SEditableTextBox> NameBox;
	TArray<FRow> Rows;
	TFunction<void()> Closing;
	FString Message;
	double MessageUntil = 0.0;
	float LabelDelay = 0.f;
	TWeakObjectPtr<AActor> LastFocus;
	bool bPockets = false, bStopwatch = false;

	TArray<FKDRoute> Routes;
	FName LastId, NearId;
	FText LastLabel;
	bool bInside = false, bWasLoaded = false;
	double LeftAt = 0.0, EnteredAt = 0.0;
	FString Result;
};
