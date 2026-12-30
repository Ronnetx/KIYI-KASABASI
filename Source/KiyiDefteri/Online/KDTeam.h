#pragma once
#include "Components/ActorComponent.h"
#include "KDProps.h"
#include "KDTeam.generated.h"

class AKDCharacter;
class AKDPlayerState;

UENUM()
enum class EKDTeamCmd : uint8 { Baslat, Fis };

/** Ortak sevkiyat: koliyi rafa koy > tezgahta sevk fisi yaz > raftan al > yukleme alanina koy.
 *  Her adimi herhangi biri yapabilir, tek oyuncu sirayla hepsini yapar. Hedef oyuncu sayisina gore degisir. */
UCLASS()
class UKDTeamComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UKDTeamComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Fn) override;

	// --- Sunucu
	bool Command(AKDCharacter& Who, EKDTeamCmd Cmd, FString& Why);
	void AddCrew(const AKDPlayerState* PS);
	void OnLoaded(AKDPlayerState* PS);
	/** Biri katildi ya da ayrildi: hedef uyar, bitmis sayilan is kapanir. */
	void OnPlayers();
	/** Gun bitti: yuklenen kadari odenir. */
	void CloseDay(int32 Day);

	// --- Herkes
	int32 WantFor(int32 Players) const;
	int32 Waiting() const;
	int32 Sealed() const;
	FString TaskText() const;
	/** Bos: tezgahtaki satirda ne yazacagi. */
	FString BenchText() const;
	class AKDDock* Dock() const;

	UPROPERTY(Replicated) bool bActive = false;
	UPROPERTY(Replicated) int32 Target = 0;
	UPROPERTY(Replicated) int32 Loaded = 0;
	UPROPERTY(Replicated) int32 DoneDay = 0;
	UPROPERTY(Replicated) TArray<FString> Crew;
protected:
	void Finish(bool bAll, int32 Day);
	void Say(const FString& Text) const;
	class AKDGameState* State() const;
	struct FJob { TWeakObjectPtr<AKDCharacter> Who; TWeakObjectPtr<AKDCrate> Box; float Left = 0.f; };
	TArray<FJob> Jobs;
};

/** Yukleme alani: yalnizca sevk fisi yazilmis koli alir. */
UCLASS()
class AKDDock : public AKDShelf
{
	GENERATED_BODY()
public:
	AKDDock();
	virtual void OnConstruction(const FTransform& T) override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorLocation() + FVector(0, 0, 60); }
	virtual FTransform SlotAt(int32 Index) const override;
	virtual int32 Capacity() const override { return 8; }
protected:
	virtual void Relabel() override;
};
