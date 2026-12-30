#pragma once
#include "Components/ActorComponent.h"
#include "Business/KDMoney.h"
#include "KDEconomy.generated.h"

class AKDGameState;
class AKDPlayerState;

/** Paranin tek kapisi. Kisisel para FKDRecord::Money, sirket parasi AKDGameState::Till alanindadir; ikisini de yalnizca bu sinif degistirir.
 *  Anahtar verilen islem bir kez gerceklesir: ayni anahtarla ikinci istek reddedilir. */
UCLASS()
class UKDEconomyComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UKDEconomyComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool Personal(AKDPlayerState& PS, EKDMoney Kind, int32 Amount, const FString& Note, const FString& Key = FString());
	bool Company(EKDMoney Kind, int32 Amount, const FString& Note, const FString& Key = FString());
	/** Amount > 0: oyuncudan sirkete. Ya iki hesap da degisir ya hicbiri. */
	bool Transfer(AKDPlayerState& PS, int32 Amount);
	bool WasPaid(const FString& Key) const { return Keys.Contains(Key); }
	/** Gun hesabi hareket olmasa da vardir. */
	FKDDaySum& Sum(int32 Day);

	static const TCHAR* KindName(EKDMoney K);
	/** Sirketin son hareketleri ve son yedi gun. */
	UPROPERTY(Replicated) TArray<FKDTx> Log;
	UPROPERTY(Replicated) TArray<FKDDaySum> Days;
	TArray<FString> Keys;
	int32 NextId = 1;
	/** Gun kapanirken yazilan kira ve gundelik, biten gune islenir. */
	int32 BookDay = 0;
private:
	bool TakeKey(const FString& Key);
	FKDTx Make(const FString& Account, EKDMoney Kind, int32 Amount, int32 Balance, const FString& Note);
	AKDGameState* State() const;
};
