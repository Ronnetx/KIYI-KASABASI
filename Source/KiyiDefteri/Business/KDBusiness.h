#pragma once
#include "Components/ActorComponent.h"
#include "KDGameState.h"
#include "Business/KDBizData.h"
#include "Business/KDMoney.h"
#include "KDBusiness.generated.h"

class AKDCharacter;
class AKDCrate;
class AKDPlayerState;
class AKDShelf;
class AKDStation;

/** Yonetim ekranindan sunucuya giden istekler. */
UENUM()
enum class EKDBizCmd : uint8 { Yatir, Bolus, Malzeme, Ekipman, Sok, Siparis, Gelistir, Gorev, Yetki, Cikar };

/** Ortagin yetkisi. Herkes uretir, tasir, teslim eder, malzeme ve siparis alir, para yatirir. Kurucu dagitir. */
UENUM()
enum class EKDRole : uint8 { Tam, Yonetici, Satinalma, Calisan };

USTRUCT()
struct FKDPartner
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	/** Eski kayitlar icin: Role'den once yalnizca bu vardi. */
	UPROPERTY() bool bFull = true;
	UPROPERTY() EKDRole Role = EKDRole::Tam;
};

USTRUCT()
struct FKDCustomerOrder
{
	GENERATED_BODY()
	UPROPERTY() int32 Serial = 0;
	UPROPERTY() FName Def;
	UPROPERTY() FString TakenBy;
	UPROPERTY() int32 DueDay = 0;
	UPROPERTY() int32 Delivered = 0;
	UPROPERTY() int32 QualitySum = 0;
	UPROPERTY() EKDOrder State = EKDOrder::Yok;
	UPROPERTY() bool bLate = false;
	UPROPERTY() int32 DoneDay = 0;
};

USTRUCT()
struct FKDEmployee
{
	GENERATED_BODY()
	UPROPERTY() FName Npc;
	UPROPERTY() FString Owner;
	UPROPERTY() int32 Owed = 0;
	/** 0 kendi karar verir, 1 yalnizca tasir, 2 ve sonrasi Products[Duty - 2] paketler. */
	UPROPERTY() int32 Duty = 0;
	/** Hazirladigi paket sayisi: deneyim. */
	UPROPERTY() int32 Exp = 0;
	/** 0-100, gun icinde artar, molada iner. */
	UPROPERTY() float Fatigue = 0.f;
	UPROPERTY() int32 LastWorkDay = 0;
	float TimeMul(int32 Diligence) const { return FMath::Max(0.7f, 1.5f - 0.04f * Diligence - 0.02f * FMath::Min(Exp, 15) + 0.004f * Fatigue); }
	int32 QualityBonus(int32 Diligence) const { return FMath::RoundToInt(Diligence - 10 + 0.5f * FMath::Min(Exp, 20) - 0.1f * Fatigue); }
};

USTRUCT()
struct FKDKept
{
	GENERATED_BODY()
	UPROPERTY() FName Npc;
	UPROPERTY() int32 Count = 0;
};

USTRUCT()
struct FKDEquipSave
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() int32 Serial = 0;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	/** Yarim kalan is. */
	UPROPERTY() FName Product;
	UPROPERTY() float Progress = 0.f;
	UPROPERTY() float Quality = 0.f;
};

USTRUCT()
struct FKDCrateSave
{
	GENERATED_BODY()
	UPROPERTY() FName Item;
	UPROPERTY() int32 Units = 0;
	UPROPERTY() int32 Quality = 0;
	UPROPERTY() bool bPacked = false;
	/** -1 yerde, 0 yapinin kendi rafi, digerleri ekipman numarasi. */
	UPROPERTY() int32 Shelf = -1;
	UPROPERTY() int32 Slot = 0;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
};

USTRUCT()
struct FKDTrikeSave
{
	GENERATED_BODY()
	UPROPERTY() bool bOwned = false;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() int32 CareDay = 1;
	UPROPERTY() int32 FuelDay = 0;
};

/** Isletmenin kayit dosyasindaki hali. Ad, kira durumu, kasa, satilan paket ve itibar UKDSave icindeki eski alanlarindadir. */
USTRUCT()
struct FKDBizSave
{
	GENERATED_BODY()
	UPROPERTY() FGuid Id;
	UPROPERTY() int32 Level = 0;
	UPROPERTY() FString Founder;
	UPROPERTY() TArray<FKDPartner> Partners;
	UPROPERTY() int32 LeaseDay = 0;
	UPROPERTY() int32 Debt = 0;
	UPROPERTY() TArray<FKDCustomerOrder> Orders;
	UPROPERTY() TArray<FKDEmployee> Staff;
	UPROPERTY() TArray<FKDKept> Kept;
	UPROPERTY() TArray<FKDEquipSave> Equipment;
	UPROPERTY() TArray<FKDCrateSave> Crates;
	UPROPERTY() int32 NextSerial = 1;
	UPROPERTY() TArray<FKDTx> Log;
	UPROPERTY() TArray<FKDDaySum> Days;
	UPROPERTY() TArray<FString> Keys;
	UPROPERTY() int32 NextTx = 1;
	/** Ortak triportor. Depo 7 kiralanmadan da alinabilir. */
	UPROPERTY() FKDTrikeSave Trike;
};

/** Ortak isletme: seviye, ekipman, malzeme, musteri siparisi, calisan, gun sonu. Butun degisiklikler sunucudadir. */
UCLASS()
class UKDBusinessComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UKDBusinessComponent();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Depozito tamamlaninca. Ortaklar oyundakilerdir, kurucu en cok yatirandir. */
	void Open();
	void AddPartner(const FString& Name);
	bool IsFull(const FString& Name) const;
	/** Yetki tablosu. Sunucu her istekte bakar. */
	bool Can(const FString& Name, EKDBizCmd Cmd) const;
	static const TCHAR* RoleName(EKDRole R);

	/** Ekrandan gelen istek. Sonuc metni oyuncuya soylenir. */
	bool Command(AKDCharacter& Who, EKDBizCmd Cmd, const FString& Arg, int32 Num, FString& Why);

	// --- Malzeme ve uretim
	int32 Stock(FName Material) const;
	int32 ReadyPackages(FName Product) const;
	/** Bos metin: hazirlanabilir. Degilse neyin eksik oldugunu soyler. Istemcide de calisir. */
	FString WhyNot(FName Product) const;
	/** Malzemeyi raflardan duser ve isi baslatir. Eksikse hicbir sey dusmez. */
	bool StartJob(AKDStation& At, ACharacter& Worker, FName Product, FString& Why);
	AKDCrate* SpawnCrate(FName Item, int32 Units, int32 Quality, bool bPacked, const FVector& Where, float Yaw = 0.f);
	bool BuyMaterial(FName Id, FString& Why);

	// --- Ekipman
	bool BuyEquipment(FName Id, FString& Why);
	int32 CountOf(FName Equip) const;
	bool HasEquipment(FName Equip) const;
	AActor* SpawnEquipment(FName Id, const FVector& Where, float Yaw, int32 InSerial = 0);
	/** Oyuncunun baktigi yere sigar mi? Istemcide onizleme, sunucuda karar. */
	bool FindPlace(const AKDCharacter& Who, FName Equip, FVector& Where, float& Yaw, FString& Why) const;
	bool Install(AKDCharacter& Who, FString& Why);
	bool Uninstall(int32 Serial, FString& Why);

	// --- Musteri
	/** 0 kapali, 1 alinabilir, 2 acik, 3 bugun bitti. */
	int32 OfferState(const FKDBizOrderDef& D, const AKDPlayerState& PS) const;
	bool TakeOrder(AKDPlayerState& PS, FName Def, FString& Why);
	const FKDCustomerOrder* OrderFor(const AKDCrate& C, FName Npc) const;
	bool Deliver(AKDCharacter& Who, AKDCrate& Box, FName Npc, FString& Line);
	void TickOrders();
	int32 KeptBy(FName Npc) const;

	// --- Calisan
	const FKDEmployee* Employee(FName Npc) const { return Staff.FindByPredicate([Npc](const FKDEmployee& E) { return E.Npc == Npc; }); }
	FKDEmployee* Employee(FName Npc) { return Staff.FindByPredicate([Npc](const FKDEmployee& E) { return E.Npc == Npc; }); }
	int32 FreeJobs() const;
	bool Hire(AKDPlayerState& PS, FName Npc);
	void Fire(FName Npc);
	bool WorksNow(FName Npc) const;
	static FString DutyName(int32 Duty);
	/** Calisana siradaki paket: gorevi, yoksa acik siparisin ihtiyaci. */
	FName NextProduct(const FKDEmployee& E) const;
	AKDCrate* NextLoose(const FVector& Near) const;
	AKDShelf* FreeShelf(const FVector& Near) const;
	AKDStation* FreeStation(const FVector& Near) const;

	// --- Gelisim ve gun sonu
	FString UpgradeNeeds(bool& bReady) const;
	bool Upgrade(FString& Why);
	/** Biten gunun gundelik, kira ve bakimi. Ozet metni doner. */
	FString CloseDay(int32 Day);
	int32 UpkeepPerDay() const;
	void AddRep(int32 Amount);

	void Store(FKDBizSave& Out) const;
	/** Kayit, dunya hazir olunca Restore ile kurulur. */
	void Load(const FKDBizSave& In);
	void Restore();
	void Touch();

	UPROPERTY(Replicated) FGuid Id;
	UPROPERTY(ReplicatedUsing = OnRep_Level) int32 Level = 0;
	UPROPERTY(Replicated) FString Founder;
	UPROPERTY(Replicated) TArray<FKDPartner> Partners;
	UPROPERTY(Replicated) int32 LeaseDay = 0;
	UPROPERTY(Replicated) int32 Debt = 0;
	UPROPERTY(Replicated) TArray<FKDCustomerOrder> Orders;
	UPROPERTY(Replicated) TArray<FKDEmployee> Staff;
	UPROPERTY(Replicated) TArray<FKDKept> Kept;
	/** Her degisiklikte artar: acik ekranlar kendini yeniler. */
	UPROPERTY(Replicated) int32 Revision = 0;

	/** Depo 7'nin ic siniri, metre. */
	static bool IsInsideShop(const FVector& P);
protected:
	UFUNCTION() void OnRep_Level();
	class UKDEconomyComponent* Money() const;
	AKDGameState* State() const;
	/** Once kasa. Yetmezse borc yazilir, sonraki gun once o kapanir. */
	void Charge(EKDMoney Kind, int32 Amount, const FString& Note, const FString& Key, FString& Report);
	TArray<AKDCrate*> Crates() const;
	bool DropSpot(FVector& Out) const;
	UPROPERTY() TArray<TObjectPtr<AActor>> Props;
	int32 NextSerial = 1;
	FKDBizSave Pending;
	bool bPending = false;
};
