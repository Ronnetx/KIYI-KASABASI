#pragma once
#include "Components/ActorComponent.h"
#include "KDLook.generated.h"

class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UStaticMeshComponent;

UENUM()
enum class EKDOutfit : uint8 { Kendi, DepoYelegi, Tulum, Onluk, Devriye };

/** Agdan giden gorunus: toplam 11 bayt. Renk, sapka ve canta oyuncu numarasindan gelir. */
USTRUCT()
struct FKDLook
{
	GENERATED_BODY()
	UPROPERTY() uint8 Slot = 0;
	UPROPERTY() uint8 Body = 0;
	UPROPERTY() uint8 Skin = 1;
	UPROPERTY() uint8 Eyes = 0;
	UPROPERTY() uint8 Hair = 1;
	UPROPERTY() uint8 HairColor = 0;
	UPROPERTY() uint8 Beard = 0;
	UPROPERTY() uint8 Top = 0;
	UPROPERTY() uint8 Pants = 0;
	UPROPERTY() uint8 Shoes = 0;
	UPROPERTY() uint8 Scarf = 1;

	bool operator==(const FKDLook& O) const { return FMemory::Memcmp(this, &O, sizeof(FKDLook)) == 0; }
	bool operator!=(const FKDLook& O) const { return !(*this == O); }

	static constexpr int32 NumFields = 10;
	/** Ozellestirme satirlari: ad, secenek sayisi, deger. Slot disaridan degismez. */
	struct FField { const TCHAR* Name; TArray<const TCHAR*> Options; uint8 FKDLook::* Value; };
	static const TArray<FField>& Fields();
	void Clamp();
	static FKDLook Starter(int32 Slot);
};

/** Canlandirmanin okudugu durum. Sahibi (oyuncu veya NPC) her karede doldurur. */
struct FKDAnimInput
{
	float Speed = 0.f, Direction = 0.f, Pitch = 0.f, TurnYaw = 0.f;
	float Tired = 0.f, Crouch = 0.f, Yawn = 0.f, Shield = 0.f, Talk = 0.f, Work = 0.f;
	float Sit = 0.f, Eat = 0.f, Phone = 0.f, Umbrella = 0.f;
	/** Kisiye ozel zaman kaymasi: ayni hareketi ayni anda yapmazlar. */
	float Seed = 0.f;
	float FootL = 0.f, FootR = 0.f;
	bool bInAir = false, bLying = false, bHands = false, bLookAt = false;
	FVector HandL = FVector::ZeroVector, HandR = FVector::ZeroVector, LookAt = FVector::ZeroVector;
};

/** Oyuncu ve NPC'nin ortak bedeni: govde, renkler, sapka, canta, is kiyafeti, islaklik, yuz. */
UCLASS()
class UKDLookComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UKDLookComponent();
	void Setup(USkeletalMeshComponent* InMesh);
	void Apply(const FKDLook& InLook, EKDOutfit InOutfit);
	void SetFirstPerson(bool bNew);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Fn) override;

	const FKDLook& GetLook() const { return Look; }
	EKDOutfit GetOutfit() const { return Outfit; }
	float GetWet() const { return Wet; }
	bool IsExposed() const { return bExposed; }
	/** Semsiye altinda: ustu acik olsa da islanmaz. */
	bool bCovered = false;
	static FLinearColor PlayerColor(int32 Slot);

	FKDAnimInput Anim;

protected:
	void Rebuild();
	void AddPart(const TCHAR* Model, FName Bone, const FLinearColor& Color);

	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Mesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	/** Mont etegi sert bir parcadir, otururken iskemleye girer: o sirada gizlenir. */
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Skirt;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
	FKDLook Look;
	EKDOutfit Outfit = EKDOutfit::Kendi;
	bool bBuilt = false, bFirstPerson = false;
	float Wet = 0.f, Blink = 2.f, RoofCheck = 0.f, YawnAt = 6.f, ShieldAt = 3.f;
	bool bExposed = false;
};
