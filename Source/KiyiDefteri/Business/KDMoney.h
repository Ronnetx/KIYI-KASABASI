#pragma once
#include "CoreMinimal.h"
#include "KDMoney.generated.h"

/** Her para hareketinin turu. Sonuna eklenir: kayit dosyasi sirayi kullanir. */
UENUM()
enum class EKDMoney : uint8 { Diger, Maas, Prim, Gorev, Yasam, Borc, Satis, Malzeme, Kira, Ekipman, Isci, Bakim, Gelistirme, Yatirim, Cekim, Sayi UMETA(Hidden) };

/** Islem gecmisinin bir satiri. */
USTRUCT()
struct FKDTx
{
	GENERATED_BODY()
	UPROPERTY() int32 Id = 0;
	UPROPERTY() int32 Day = 0;
	UPROPERTY() float Minute = 0.f;
	/** Oyuncu adi. Bos: sirket hesabi. */
	UPROPERTY() FString Account;
	UPROPERTY() EKDMoney Kind = EKDMoney::Diger;
	UPROPERTY() int32 Amount = 0;
	UPROPERTY() int32 Balance = 0;
	UPROPERTY() FString Note;
};

/** Sirketin bir gunluk hesabi. By, EKDMoney sirasiyla isaretli toplamlardir. */
USTRUCT()
struct FKDDaySum
{
	GENERATED_BODY()
	UPROPERTY() int32 Day = 0;
	UPROPERTY() TArray<int32> By;
	UPROPERTY() int32 Balance = 0;
	int32 Of(EKDMoney K) const { return By.IsValidIndex(int32(K)) ? By[int32(K)] : 0; }
	/** Ortaklarin koydugu ve cektigi para kazanc sayilmaz. */
	int32 Net() const { int32 N = 0; for (int32 i = 0; i < By.Num(); ++i) { if (i != int32(EKDMoney::Yatirim) && i != int32(EKDMoney::Cekim)) { N += By[i]; } } return N; }
	int32 Income() const { return Of(EKDMoney::Satis); }
	int32 Expense() const { return Net() - Income(); }
};
