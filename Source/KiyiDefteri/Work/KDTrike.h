#pragma once
#include "KDProps.h"
#include "Business/KDMoney.h"
#include "KDTrike.generated.h"

class AKDTrike;
class UAudioComponent;
class USpotLightComponent;

/** Surucunun bildirdigi hal. Diger makineler arayi kendileri doldurur. */
USTRUCT()
struct FKDTrikeMove
{
	GENERATED_BODY()
	UPROPERTY() FVector_NetQuantize10 At;
	UPROPERTY() float Yaw = 0.f;
	/** cm/sn, geri viteste eksi. */
	UPROPERTY() float Speed = 0.f;
	UPROPERTY() float Steer = 0.f;
};

/** Triportorun kasasi: dort yuk. Isletme kolisi ve siparis paketi alir. */
UCLASS()
class AKDCargo : public AKDShelf
{
	GENERATED_BODY()
public:
	AKDCargo();
	virtual void OnConstruction(const FTransform& T) override {}
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorTransform().TransformPosition(FVector(-100, 0, 92)); }
	virtual FTransform SlotAt(int32 Index) const override;
	virtual int32 Capacity() const override { return 4; }
	static constexpr int32 CargoSerial = -7;
	UPROPERTY(Replicated) TObjectPtr<AKDTrike> Trike;
protected:
	virtual void Relabel() override {}
};

/** Ortak triportor. Surusu surenin makinesi hesaplar (gecikme hissedilmez), sunucu hizi ve yeri denetler. */
UCLASS()
class AKDTrike : public AKDInteractable
{
	GENERATED_BODY()
public:
	AKDTrike();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override { return GetActorTransform().TransformPosition(FVector(34, 0, 95)); }

	static AKDTrike* Get(const UWorld* W);
	/** Sunucu: bos bir yere kurar. */
	static AKDTrike* Spawn(UWorld& W, FVector At, float Yaw);
	/** Isletme kasasi varsa oradan, yoksa kisinin cebinden. */
	static bool Pay(AKDCharacter& Who, int32 Amount, EKDMoney Kind, const TCHAR* Note);

	/** Surenin tuslari, her karede. X: saga, Y: ileri. */
	void Drive(const FVector2D& In) { Input = In; }
	void TakeMove(const AKDCharacter& From, const FKDTrikeMove& New);
	void TakeCrash(const AKDCharacter& From);
	bool Leave(FString& Why);
	void Spill();
	FTransform Seat() const;
	void Grips(FVector& L, FVector& R) const;
	FVector ExitSpot() const;
	const FKDTrikeMove& GetMove() const { return Now; }
	float GetSpeed() const { return Now.Speed; }
	bool CareDue() const;
	FString DriveText() const;
	/** Kasadaki koliler araci ayni karede izler. */
	void CarryCargo();
	/** Test: elle tasinan araci yeni yerine alistirir. */
	void DevSync() { Now.At = GetActorLocation(); Now.Yaw = GetActorRotation().Yaw; Now.Speed = 0.f; Move = Now; }

	static constexpr float MaxSpeed = 694.f; // 25 km/sa
	UPROPERTY(ReplicatedUsing = OnRep_Driver) TObjectPtr<AKDCharacter> Driver;
	UPROPERTY(Replicated) TObjectPtr<AKDCargo> Cargo;
	/** Son bakim ve son yakit gunu. */
	UPROPERTY(Replicated) int32 CareDay = 1;
	UPROPERTY(Replicated) int32 FuelDay = 0;
protected:
	UFUNCTION() void OnRep_Driver();
	void Simulate(float Dt);
	bool Fits(const FVector& At, float Yaw) const;
	/** false: orada yol yok (merdiven, deniz, bosluk). */
	bool Ground(const FVector& At, float& Z) const;
	void Settle(float Dt);
	UPROPERTY(Replicated) FKDTrikeMove Move;
	FKDTrikeMove Now;
	UPROPERTY() TObjectPtr<AKDCharacter> Seated;
	FVector2D Input = FVector2D::ZeroVector;
	int32 Tries = 0;
	float SendIn = 0.f, Lean = 0.f, Pitch = 0.f, MoveAge = 0.f, CrashAt = -10.f;
	double LastTake = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USceneComponent> Tilt;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Hull;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Dark;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Glass;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UStaticMeshComponent> Eyes;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USpotLightComponent> Lamp;
	UPROPERTY() TObjectPtr<UAudioComponent> Motor;
};
