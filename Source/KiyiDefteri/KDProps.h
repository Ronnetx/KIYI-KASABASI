#pragma once
#include "GameFramework/Actor.h"
#include "UObject/Interface.h"
#include "KDLook.h"
#include "KDProps.generated.h"

class ACharacter;
class AKDCharacter;
class AKDNpc;
class AKDPlayerState;
class UBoxComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UKDUsable : public UInterface { GENERATED_BODY() };

/** Bakilip E ile kullanilan her sey: nesneler ve NPC'ler. */
class IKDUsable
{
	GENERATED_BODY()
public:
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const = 0;
	virtual void Use(AKDCharacter& Who) = 0;
	virtual FVector FocusPoint() const = 0;
};

/** Oyuncunun baktigi her sey. Yeni bir nesne turu icin yalnizca Prompt ve Use yazilir.
 *  Prompt istemcide de calisir (yazi icin), Use yalnizca sunucuda. */
UCLASS(Abstract)
class AKDInteractable : public AActor, public IKDUsable
{
	GENERATED_BODY()
public:
	AKDInteractable();
	/** Bos metin: su an hedef alinamaz. bOk false: gorunur ama kapali, metin nedenini soyler. */
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override { bOk = false; return FString(); }
	virtual void Use(AKDCharacter& Who) override {}
	virtual FVector FocusPoint() const override { return GetActorLocation(); }

	static constexpr float Reach = 230.f;
	static constexpr float ServerReach = 320.f;
protected:
	UStaticMeshComponent* AddMesh(const TCHAR* Name, bool bSolid = true);
	/** Modeli ve malzemeyi oyun acilirken yukler: Blender'dan gelen dosya ayni adla yeter. */
	void Dress(UStaticMeshComponent* C, const TCHAR* Model, const TCHAR* Material) const;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USceneComponent> Root;
};

UCLASS()
class AKDShelf : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDShelf();
	virtual void OnConstruction(const FTransform& T) override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorLocation() + FVector(0, 0, 110); }
	virtual FTransform SlotAt(int32 Index) const;
	virtual int32 Capacity() const { return Slots; }
	int32 FreeSlot() const;
	static constexpr int32 Slots = 6;
	/** 0-3: A, B, C, D. 4: Depo 7 rafi, malzeme ve paket alir. */
	UPROPERTY(EditAnywhere, Replicated, Category = "Kiyi") int32 Letter = 0;
	/** Satin alinan rafin ekipman numarasi. 0: yapinin kendi rafi. */
	UPROPERTY(Replicated) int32 Serial = 0;
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	virtual void Relabel();
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> Sign;
};

/** Koli. Konumu agdan gitmez: kim tasiyor ve nerede duruyor bilgisi gider, her makine kendi hesaplar. */
UCLASS()
class AKDCrate : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDCrate();
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& T) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;

	void PutOn(AKDShelf& InShelf, int32 InSlot);
	void DropAt(const FVector& Where, float Yaw);
	void ResetHome();
	/** Hareketli kasadaki koli, kasayla ayni karede yer degistirir. */
	void Snap() { if (Blend >= 1.f) { SetActorTransform(Goal()); } }
	/** Oyuncu veya NPC. */
	ACharacter* GetCarrier() const { return Carrier; }
	void TakeBy(ACharacter& Who);
	/** Masada hazirlanmis, teslimata hazir paket. */
	bool IsPacked() const { return bPacked; }
	void SetPacked(bool b) { bPacked = b; }
	/** Ortak sevkiyat icin fisi yazilmis depo kolisi. */
	bool IsSealed() const { return bSealed; }
	void SetSealed(bool b);
	/** Isletme kolisi: malzeme, hazir paket veya ekipman. */
	UPROPERTY(Replicated) FName Item;
	/** Malzeme kolisinde kalan paketlik miktar. */
	UPROPERTY(Replicated) int32 Units = 0;
	UPROPERTY(Replicated) int32 Quality = 0;
	bool IsEquipment() const;
	FString ItemText() const;
	AKDShelf* GetShelf() const { return Shelf; }
	int32 GetSlot() const { return Slot; }
	const TCHAR* LetterText() const;
	/** Tutma noktalari, dunya konumu. */
	void Grips(FVector& L, FVector& R) const;
	static constexpr float HalfX = 20.f, HalfY = 24.f, HalfZ = 16.f;

	/** 0-3 depo kolisi, 4 Depo 7 kolisi (Item), 5 siparis paketi. */
	UPROPERTY(EditAnywhere, Replicated, Category = "Kiyi") int32 Letter = 0;
	UPROPERTY(Replicated) FName Order;
	/** Ayni koli ayni yanlis raf icin bir kez ceza yazar. */
	uint8 ErrorMask = 0;
protected:
	FTransform Goal() const;
	void Relabel();
	UFUNCTION() void OnRep_Moved();
	UPROPERTY(ReplicatedUsing = OnRep_Moved) TObjectPtr<ACharacter> Carrier;
	UPROPERTY(Replicated) bool bPacked = false;
	UFUNCTION() void OnRep_Sealed();
	UPROPERTY(ReplicatedUsing = OnRep_Sealed) bool bSealed = false;
	UPROPERTY(ReplicatedUsing = OnRep_Moved) TObjectPtr<AKDShelf> Shelf;
	UPROPERTY(ReplicatedUsing = OnRep_Moved) int32 Slot = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Moved) FVector_NetQuantize Rest;
	UPROPERTY(ReplicatedUsing = OnRep_Moved) float RestYaw = 0.f;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Box;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> LabelA;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> LabelB;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> LabelTop;
	FTransform Home, From;
	float Blend = 1.f, BlendTime = 0.7f;
};

UCLASS()
class AKDBed : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDBed();
	virtual void OnConstruction(const FTransform& T) override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorLocation() + FVector(0, 0, 55); }
	FVector WakeSpot() const { return GetActorTransform().TransformPosition(FVector(-10, 110, 92)); }
	UPROPERTY(EditAnywhere, Category = "Kiyi") int32 Room = 0;
protected:
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Blanket;
};

UCLASS()
class AKDDoor : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDDoor();
	virtual void OnConstruction(const FTransform& T) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override;
	bool IsOpen() const { return bOpen; }
	/** NPC gecerken acilir, arkasindan kapanir. */
	void PassNpc(const AActor& Who);
	/** Metre: genislik ve yukseklik. */
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Width = 1.f;
	UPROPERTY(EditAnywhere, Category = "Kiyi") float Height = 2.1f;
	/** Kepenk yukari toplanir ve Depo 7 kiralanmadan acilmaz. */
	UPROPERTY(EditAnywhere, Category = "Kiyi") bool bShutter = false;
protected:
	UPROPERTY(Replicated) bool bOpen = false;
	UPROPERTY(Replicated) float Side = 1.f;
	float Swing = 0.f, CloseIn = -1.f;
	bool bHeard = false;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Leaf;
};

/** Oda askisi: gorunus degistirme ekranini acar. */
UCLASS()
class AKDWardrobe : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDWardrobe();
	virtual void OnConstruction(const FTransform& T) override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override { bOk = true; return TEXT("Askı: kıyafetini ve görünüşünü değiştir"); }
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorLocation() + FVector(0, 0, 130); }
protected:
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Frame;
};

/** Depo 7'nin kira levhasi. Depozito parca parca, birlikte yatirilabilir. */
UCLASS()
class AKDLease : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDLease();
	virtual void Tick(float DeltaSeconds) override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorLocation() + FVector(0, 0, 150); }
protected:
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Board;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UTextRenderComponent> Text;
};

/** Is tezgahi. Depo 7'de isletme defterini, depoda irsaliyeyi acar; oyuncu acikken calisir gorunur. */
UCLASS()
class AKDBench : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDBench();
	virtual void OnConstruction(const FTransform& T) override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorLocation() + FVector(0, 0, 95); }
	UPROPERTY(EditAnywhere, Category = "Kiyi") bool bBusiness = false;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Depo tezgahinda ayni anda bir kisi yazar. Isletme defterine herkes birlikte bakabilir. */
	AKDCharacter* GetUser() const { return User; }
	void Leave(const AKDCharacter* Who);
protected:
	UPROPERTY(Replicated) TObjectPtr<AKDCharacter> User;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Table;
};

