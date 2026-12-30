#pragma once
#include "GameFramework/Actor.h"
#include "KDPatrol.generated.h"

class AKDCharacter;
class AKDCrate;
class AKDPlayerState;
class UKDLookComponent;
class USkeletalMeshComponent;
class USpotLightComponent;
struct FKDOrder;

UENUM()
enum class EKDPatrol : uint8 { Yok, Tur, Kos, Sor };

/** Gece devriyesi. 22.00-04.00 arasi Rihtim ve Carsi'da sabit tur atar (yaklasik 90 sn), Arka Gecit'e girmez.
 *  Kacak yuku feneriyle, isikta ve acikta gorur. Kararlar sunucuda, beden ve isik her makinede. */
UCLASS()
class AKDPatrol : public AActor
{
	GENERATED_BODY()
public:
	AKDPatrol();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	static AKDPatrol* Get(const UWorld* W);

	/** Soruya cevap. 0 yalan, 1 teslim, 2 kac. */
	void Answer(AKDCharacter& Who, int32 Choice);
	/** Bu oyuncuyu ne kadar uzaktan secer? Isik, comelme, yagmur ve sis degistirir. */
	float RangeFor(const AKDCharacter& Who) const;
	bool Sees(const AKDCharacter& Who) const;
	/** Tasidigi ya da surdugu aracta duran kacak sandik. */
	static AKDCrate* Loot(const AKDCharacter& Who);
	static bool IsLit(const UWorld& W, const FVector& At);
	float GetAlert(const AKDCharacter& Who) const { const float* A = Alert.Find(&Who); return A ? *A : 0.f; }
	/** Test: turun bir yerine koyar. */
	void DevPlace(const FVector& At, float Yaw);

	static constexpr float From = 1320.f, Until = 1680.f;
	UPROPERTY(Replicated) EKDPatrol State = EKDPatrol::Yok;
	UPROPERTY(Replicated) TObjectPtr<AKDCharacter> Target;
	bool bHold = false;

protected:
	void Think(float Dt);
	void Step(const FVector& To, float Speed, float Dt);
	void Lose();
	void Seize(AKDCharacter* Who, AKDCrate& Box, bool bCaught);
	static void Suspect(AKDPlayerState& PS, int32 Amount);
	UPROPERTY(Replicated) FVector_NetQuantize10 At;
	UPROPERTY(Replicated) uint8 Yaw8 = 0;
	float Yaw = 0.f, SeenAgo = 0.f, AskLeft = 0.f, Stun = 0.f, ThinkIn = 0.f, Moving = 0.f, StepLeft = 0.f;
	int32 Next = 0, AskedNight = 0;
	/** Bir kez kacan ikinci kez soru sorulmadan yakalanir. */
	bool bRan = false;
	FVector LastSeen = FVector::ZeroVector;
	TMap<const AKDCharacter*, float> Alert;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<UKDLookComponent> Look;
	UPROPERTY(VisibleAnywhere, Category = "Kiyi") TObjectPtr<USpotLightComponent> Torch;
};
