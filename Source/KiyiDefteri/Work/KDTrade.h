#pragma once
#include "KDProps.h"
#include "KDTrade.generated.h"

class UKDLookComponent;
class USkeletalMeshComponent;

/** Meslek nesneleri: elde tasinan tabak ya da parca, mutfak ve parca dolabi, musteri masasi, tamir sehpasi.
 *  Butun kararlari sunucu verir. Yazilar ve sayilar Content/Data/Ekonomi.json icindedir. */

/** Lokanta tabagi veya yedek parca. Yerde unutulursa bir sure sonra kaybolur. */
UCLASS()
class AKDTray : public AKDCrate
{
	GENERATED_BODY()
public:
	AKDTray();
	virtual void OnConstruction(const FTransform& T) override {}
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	bool IsDish() const;
	FString NameText() const;
	/** Ayni parca ayni yanlis yer icin bir kez hata yazar. */
	uint32 Tried = 0;
protected:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bowl;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Food;
	float Idle = 0.f;
};

/** Mutfak tezgahi (restoran) veya parca dolabi (tamirhane). */
UCLASS()
class AKDStock : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDStock();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorLocation() + FVector(0, 0, 105); }
	/** Sunucu: secilen seyi oyuncunun eline verir. */
	void Give(AKDCharacter& Who, FName Item);
	UPROPERTY(Replicated) FName Job;
protected:
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> Sign;
};

UENUM()
enum class EKDTable : uint8 { Bos, Siparis, Bekliyor, Yiyor, Kirli };

UCLASS()
class AKDTable : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDTable();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorLocation() + FVector(0, 0, 85); }
	UPROPERTY(Replicated) int32 Number = 1;
	UPROPERTY(ReplicatedUsing = OnRep_State) EKDTable State = EKDTable::Bos;
	UPROPERTY(Replicated) FName Dish;
	/** Kac saniyedir bu durumda. Yalnizca sunucu. */
	float Since = 0.f;
protected:
	void Set(EKDTable New);
	UFUNCTION() void OnRep_State();
	UPROPERTY(ReplicatedUsing = OnRep_State) int32 Guest = 0;
	TWeakObjectPtr<AKDPlayerState> TakenBy;
	int32 ShownGuest = -1;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Top;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> ChairA;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> ChairB;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Plate;
	/** Iki yuzlu numara levhasi: arkadaki yazi onden ters gorunmesin. */
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Card;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> SignA;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> SignB;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UKDLookComponent> Look;
};

UENUM()
enum class EKDRepair : uint8 { Bos, Arizali, Dinlendi, Takiliyor };

UCLASS()
class AKDRepair : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDRepair();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorLocation() + FVector(0, 0, 105); }
	FString SymptomText() const;
	UPROPERTY(Replicated) int32 Number = 1;
	/** false: arac haritadaki liftte zaten duruyor. */
	UPROPERTY(Replicated) bool bOwnVehicle = false;
	UPROPERTY(Replicated) EKDRepair State = EKDRepair::Bos;
	UPROPERTY(Replicated) FName Fault;
	UPROPERTY(Replicated) int32 Symptom = 0;
	UPROPERTY(Replicated) float Progress = 0.f;
	UPROPERTY(Replicated) TObjectPtr<AKDCharacter> Worker;
protected:
	float Rest = 0.f;
	FName LastFault;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Hull;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Dark;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Glass;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Card;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> SignA;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> SignB;
};

namespace KDTrade
{
	inline const FName Garage = TEXT("tamirhane");
	inline const FName Diner = TEXT("restoran");
	/** Sunucu: iki dukkanin nesnelerini kurar. */
	void Spawn(UWorld& W);
	/** Bu iste kac oyuncu calisiyor ve toplam kac gorev kaldi. */
	int32 Crew(const UWorld& W, FName Job, int32& Left);
	/** Ekranin sag ustundeki vardiya yazisi. */
	FString TaskText(const UWorld& W, const AKDPlayerState& PS);
}
