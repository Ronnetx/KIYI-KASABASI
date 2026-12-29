#pragma once
#include "GameFramework/PlayerState.h"
#include "KDLook.h"
#include "KDPlayerState.generated.h"

/** Kisisel durumun kaydedilen kismi. Hem kayit dosyasinda hem kopan oyuncuyu geri almada kullanilir. */
USTRUCT()
struct FKDRecord
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	UPROPERTY() FKDLook Look;
	UPROPERTY() int32 Money = 0;
	UPROPERTY() float Morning = 100.f;
	UPROPERTY() int32 Perf = 50;
	UPROPERTY() int32 Trust = 2;
	UPROPERTY() int32 ShiftDay = 0;
	UPROPERTY() int32 ShiftDone = 0;
	UPROPERTY() int32 ShiftTarget = 0;
	UPROPERTY() int32 ShiftErrors = 0;
	UPROPERTY() bool bOnShift = false;
	UPROPERTY() bool bLate = false;
	UPROPERTY() bool bOvertime = false;
	UPROPERTY() int32 DepositShare = 0;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
};

/** Oyuncuya ait her sey. Yalnizca sunucu yazar. */
UCLASS()
class AKDPlayerState : public APlayerState
{
	GENERATED_BODY()
public:
	AKDPlayerState();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Butun para degisimleri buradan gecer. Para yetmezse hicbir sey olmaz ve false doner. */
	bool ChangeMoney(int32 Amount, const TCHAR* Why);
	void ChangeTrust(int32 Amount);
	void ChangePerf(int32 Amount) { Data.Perf = FMath::Clamp(Data.Perf + Amount, 0, 100); }

	void AddDeposit(int32 Amount) { Data.DepositShare += Amount; }
	void StartShift(int32 Day, float Minute, bool bOvertime);
	void AddShiftError();
	/** Bir koli dogru rafa kondu. Hedef dolunca odemeyi yapar. */
	void AddShiftCrate();
	void EndShift(bool bAbandoned);
	/** Yeni sabah. Uyanma saatinden enerjiyi hesaplar, gunluk yemegi duser. */
	void WakeUp();

	FKDRecord MakeRecord() const;
	void LoadRecord(const FKDRecord& R);

	const FKDRecord& Get() const { return Data; }
	void SetLook(FKDLook L);
	EKDOutfit GetOutfit() const { return Data.bOnShift ? EKDOutfit::DepoYelegi : EKDOutfit::Kendi; }
	float GetEnergy() const;
	int32 GetSlot() const { return Data.Look.Slot; }

	UPROPERTY(Replicated) bool bSleeping = false;
	float BedMinute = -1.f;
	int32 TrustDay = 0;

protected:
	void Tell(const FString& Text) const;
	UPROPERTY(Replicated) FKDRecord Data;
};
