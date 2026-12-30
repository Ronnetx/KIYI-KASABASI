#pragma once
#include "CoreMinimal.h"
#include "KDBizData.generated.h"

/** Content/Data/Ekonomi.json karsiligi. Fiyat, sure, seviye, siparis ve meslekler buradan degisir, kod derlenmez. */

USTRUCT()
struct FKDJobRank
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	UPROPERTY() int32 Pay = 0;
	/** Bu rutbe icin gereken temiz gorev. */
	UPROPERTY() int32 Clean = 0;
};

USTRUCT()
struct FKDJobDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FString Name;
	UPROPERTY() bool Legal = true;
	/** false: verisi hazir, vardiyasi henuz oynanmaz. */
	UPROPERTY() bool Playable = false;
	UPROPERTY() int32 Tasks = 1;
	/** Rutbe ucretinin gorev basina dagitilan kismi. Kalani temel maastir. */
	UPROPERTY() int32 PerTask = 0;
	/** Bu kalitenin ustu, yorgun olmayana prim getirir. */
	UPROPERTY() int32 BonusAt = 95;
	UPROPERTY() int32 Bonus = 0;
	UPROPERTY() float PayMin = 1.f;
	UPROPERTY() float PayMax = 1.f;
	UPROPERTY() int32 Suspicion = 0;
	UPROPERTY() int32 RepLoss = 0;
	UPROPERTY() TArray<FKDJobRank> Ranks;
	/** Isi veren NPC, sayilan sey, ekrandaki kisa tarif. */
	UPROPERTY() FName Boss;
	UPROPERTY() FString Unit;
	UPROPERTY() FString Hint;
	UPROPERTY() FString Opens;
	UPROPERTY() FString Late;
	UPROPERTY() FString Closes;
	UPROPERTY() bool Sunday = false;
	/** Zamaninda giden tabak basina bahsis. */
	UPROPERTY() int32 Tip = 0;
	float OpenMinute = 420.f, LateMinute = 495.f, CloseMinute = 960.f;

	/** RankPay: rutbe ucreti ve zam. Yarim iste temel oranla, gorev basi ise yapilan kadar odenir. */
	int32 Wage(int32 RankPay, int32 Done, int32 Target) const;
	int32 BonusFor(int32 Done, int32 Target, int32 Quality, int32 Band) const;
};

/** Tamirhane arizasi: belirtiden parcayi bulmak oyuncunun isidir. */
USTRUCT()
struct FKDTrikeDef
{
	GENERATED_BODY()
	UPROPERTY() int32 Price = 400;
	/** Guveni FriendTrust ve ustu olana. */
	UPROPERTY() int32 FriendPrice = 340;
	UPROPERTY() int32 FriendTrust = 80;
	UPROPERTY() int32 Fuel = 5;
	UPROPERTY() int32 Care = 40;
	UPROPERTY() int32 CareDays = 14;
};

/** Gece devriyesi: suphe, ceza ve kaybolan malin borcu. */
USTRUCT()
struct FKDPatrolDef
{
	GENERATED_BODY()
	UPROPERTY() int32 AskAt = 25;
	UPROPERTY() int32 Seen = 10;
	UPROPERTY() int32 Lie = 15;
	UPROPERTY() int32 Caught = 30;
	UPROPERTY() int32 Fine = 150;
	UPROPERTY() int32 Debt = 220;
	UPROPERTY() int32 DebtDays = 3;
};

USTRUCT()
struct FKDFaultDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FString Part;
	UPROPERTY() TArray<FString> Symptoms;
	UPROPERTY() float Seconds = 8.f;
};

USTRUCT()
struct FKDDishDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FString Name;
	UPROPERTY() FString Ask;
	UPROPERTY() FString Material;
};

USTRUCT()
struct FKDMaterialDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FString Name;
	UPROPERTY() FString Label;
	/** Bir koliden kac paketlik malzeme cikar, koli kac lira. */
	UPROPERTY() int32 Units = 1;
	UPROPERTY() int32 Price = 0;
};

USTRUCT()
struct FKDNeed
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() int32 Count = 1;
};

USTRUCT()
struct FKDProductDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FString Name;
	UPROPERTY() TArray<FKDNeed> Materials;
	UPROPERTY() float Seconds = 20.f;
	/** Masadan baska gereken ekipman. */
	UPROPERTY() FName Equipment;
	/** Liste fiyati. Siparisin kendi odemesi gecerlidir. */
	UPROPERTY() int32 Price = 0;
	UPROPERTY() int32 Quality = 80;
};

USTRUCT()
struct FKDEquipDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FString Name;
	UPROPERTY() FString Use;
	UPROPERTY() FString Model;
	UPROPERTY() FString Material;
	UPROPERTY() int32 Price = 0;
	/** Gunluk bakim. */
	UPROPERTY() int32 Upkeep = 0;
	/** Taban yari olculeri, santimetre. */
	UPROPERTY() float HalfX = 40.f;
	UPROPERTY() float HalfY = 40.f;
	UPROPERTY() bool Station = false;
	UPROPERTY() int32 Slots = 0;
	UPROPERTY() int32 Quality = 0;
	/** Seviye basina en fazla adet. */
	UPROPERTY() TArray<int32> Max;
	int32 MaxAt(int32 Level) const { return Max.IsEmpty() ? 0 : Max[FMath::Clamp(Level - 1, 0, Max.Num() - 1)]; }
};

USTRUCT()
struct FKDLevelDef
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	UPROPERTY() int32 Cost = 0;
	UPROPERTY() int32 Packages = 0;
	UPROPERTY() int32 Rep = 0;
	UPROPERTY() int32 Workers = 0;
	UPROPERTY() int32 Rent = 0;
	/** Uretim suresi carpani. */
	UPROPERTY() float Speed = 1.f;
	/** Ekipman kurulabilen alan, harita metresi. */
	UPROPERTY() float X0 = 0.f;
	UPROPERTY() float Y0 = 0.f;
	UPROPERTY() float X1 = 0.f;
	UPROPERTY() float Y1 = 0.f;
};

/** Seviyeyle gelip giden gorsel parca. Candela > 0 ise lamba. */
USTRUCT()
struct FKDPropDef
{
	GENERATED_BODY()
	UPROPERTY() FString Model;
	UPROPERTY() FString Material;
	UPROPERTY() float X = 0.f;
	UPROPERTY() float Y = 0.f;
	UPROPERTY() float Z = 0.f;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float SX = 1.f;
	UPROPERTY() float SY = 1.f;
	UPROPERTY() float SZ = 1.f;
	UPROPERTY() float Candela = 0.f;
	UPROPERTY() bool Solid = false;
	UPROPERTY() int32 From = 1;
	UPROPERTY() int32 To = 3;
};

USTRUCT()
struct FKDBizOrderDef
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FName Customer;
	UPROPERTY() FName Product;
	UPROPERTY() int32 Count = 1;
	UPROPERTY() int32 Pay = 0;
	UPROPERTY() FString Due = TEXT("21.00");
	UPROPERTY() int32 DueDays = 0;
	UPROPERTY() int32 MinQuality = 50;
	/** Acilma kosullari: seviye, isletme itibari, alan oyuncunun kisisel guveni, bu musteriye zamaninda biten siparis. */
	UPROPERTY() int32 Level = 1;
	UPROPERTY() int32 Rep = 0;
	UPROPERTY() int32 Trust = 0;
	UPROPERTY() int32 Kept = 0;
	float DueMinute = 0.f;
};

USTRUCT()
struct FKDBizTable
{
	GENERATED_BODY()
	UPROPERTY() TArray<float> TimeByBand;
	UPROPERTY() TArray<int32> QualityByBand;
	UPROPERTY() int32 RentEvery = 7;
	UPROPERTY() int32 WorkerPay = 40;
	UPROPERTY() FString WorkerFrom = TEXT("17.30");
	UPROPERTY() FString WorkerUntil = TEXT("21.00");
	UPROPERTY() int32 SuspicionLimit = 50;
	UPROPERTY() int32 SuspicionDaily = 15;
	UPROPERTY() FKDTrikeDef Trike;
	UPROPERTY() FKDPatrolDef Patrol;
	UPROPERTY() TArray<FKDJobDef> Jobs;
	UPROPERTY() TArray<FKDFaultDef> Faults;
	UPROPERTY() TArray<FKDDishDef> Dishes;
	UPROPERTY() TArray<FKDMaterialDef> Materials;
	UPROPERTY() TArray<FKDProductDef> Products;
	UPROPERTY() TArray<FKDEquipDef> Equipment;
	UPROPERTY() TArray<FKDLevelDef> Levels;
	UPROPERTY() TArray<FKDPropDef> Props;
	UPROPERTY() TArray<FKDBizOrderDef> Orders;
};

struct FKDBizData : FKDBizTable
{
	TArray<FString> Errors;
	float WorkFrom = 1050.f, WorkUntil = 1260.f;

	static const FKDBizData& Get();
	const FKDJobDef& Job(FName Id) const;
	const FKDMaterialDef* Material(FName Id) const { return Materials.FindByPredicate([Id](const FKDMaterialDef& D) { return D.Id == Id; }); }
	const FKDProductDef* Product(FName Id) const { return Products.FindByPredicate([Id](const FKDProductDef& D) { return D.Id == Id; }); }
	const FKDEquipDef* Equip(FName Id) const { return Equipment.FindByPredicate([Id](const FKDEquipDef& D) { return D.Id == Id; }); }
	const FKDBizOrderDef* Order(FName Id) const { return Orders.FindByPredicate([Id](const FKDBizOrderDef& D) { return D.Id == Id; }); }
	const FKDFaultDef* Fault(FName Id) const { return Faults.FindByPredicate([Id](const FKDFaultDef& D) { return D.Id == Id; }); }
	const FKDDishDef* Dish(FName Id) const { return Dishes.FindByPredicate([Id](const FKDDishDef& D) { return D.Id == Id; }); }
	const FKDLevelDef& Level(int32 L) const { return Levels[FMath::Clamp(L - 1, 0, Levels.Num() - 1)]; }
	/** Malzeme, paket veya ekipman kolisinin adi. */
	FString ItemName(FName Id) const;
	/** Bir paketin malzeme maliyeti, yukari yuvarlanir. */
	int32 CostOf(const FKDProductDef& P) const;
	float TimeFor(int32 Band) const { return TimeByBand.IsValidIndex(Band) ? TimeByBand[Band] : 1.f; }
	int32 QualityFor(int32 Band) const { return QualityByBand.IsValidIndex(Band) ? QualityByBand[Band] : 0; }
	/** Kac vardiya sonra Need lira birikir. Ilk gunun yemegi ertesi sabah odenir. */
	static int32 ShiftsFor(int32 Start, int32 Pay, int32 Living, int32 Need);
private:
	void Load();
	void Verify();
};
