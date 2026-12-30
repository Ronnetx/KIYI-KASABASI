#pragma once
#include "GameFramework/Character.h"
#include "KDLook.h"
#include "KDProps.h"
#include "NPC/KDNpcData.h"
#include "KDNpc.generated.h"

class AKDNpcDirector;

UENUM()
enum class EKDNpcState : uint8 { Bosta, Yuruyor, Calisiyor, Konusuyor, Yemek, Mola, Alisveris, EveDonuyor, Uyuyor, Tepki };

/** Sehirde yasayan bir NPC. Kararlari yalnizca sunucu verir; istemciler konum, durum ve soylenen satiri gorur.
 *  Oncelik sirasi: konusma > olaya tepki > sehir olayi > Depo 7 mesaisi > hava > gunluk program. */
UCLASS()
class AKDNpc : public ACharacter, public IKDUsable
{
	GENERATED_BODY()
public:
	AKDNpc();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual FString Prompt(const AKDCharacter& Who, bool& bOk) const override;
	virtual void Use(AKDCharacter& Who) override;
	virtual FVector FocusPoint() const override;

	const FKDNpcDef* GetDef() const;
	EKDNpcState GetState() const { return State; }
	static const TCHAR* StateName(EKDNpcState S);
	bool IsInside() const { return bInside; }
	bool IsSeated() const { return bSeated; }
	AKDCrate* GetHeld() const { return Held; }
	FTransform HoldTransform() const;
	/** Soylenen satir. Yakindaki herkes altyazi olarak gorur. */
	const FString& GetLine() const { return Line; }
	bool IsLineFresh() const;
	AActor* GetPartner() const { return Partner; }

	// --- Sunucu
	void Bark(const FString& Text);
	void Choose(AKDCharacter& Who, int32 Choice);
	void EndTalk(const AKDCharacter* Who);
	/** Donup bakar, kisiligine gore gecikir ve bir sey soyler. */
	void React(const FVector& At, FName Event, const FString& Fallback = FString());
	void Chat(AActor* With, float Seconds) { ChatWith = With; ChatLeft = Seconds; }
	bool IsFreeToChat() const;
	/** Ayakta ve bostaysa Delay sonra soyler. Soyleyecekse true. */
	bool NoticeWeather(const FString& Text, float Delay);
	bool IsChatting() const { return ChatLeft > 0.f; }
	bool CanSee(const AActor& Target) const;
	/** Saat atladiginda (uyku, kayit) programin gerektirdigi yere koyar. */
	void Snap();
	FName GetGoalPlace() const { return GoalPlace; }
	bool HasArrived() const { return bArrived; }
	bool IsVirtual() const { return bVirtual; }
	int32 GetRescues() const { return Rescues; }
	FString TalkerName() const;

	UPROPERTY(ReplicatedUsing = OnRep_Id) FName Id;

protected:
	struct FGoal { FName Place; EKDAct Act = EKDAct::Bekle; FName Why; };
	FGoal Wanted();
	void SetGoal(const FGoal& G);
	void Arrive();
	void Think(float Dt);
	void WorkerTick(float Dt);
	void LeaveStation();
	bool WalkTo(const FVector& Dest, float Dt, float Accept = 35.f);
	/** Yol bulunamadi. Kimse gormuyorsa hedefe konur, goren varsa bekler ve yedek yeri dener. */
	bool Fail(const FVector& Dest);
	void StopWalk();
	void SetVirtual(bool bNew);
	void SetInside(bool bNew);
	void OpenDoors();
	float PlayerDistance() const;
	void ShowTalk(AKDCharacter& Who, const FString& Text, FName Node);
	void Dress();
	UFUNCTION() void OnRep_Id();
	UFUNCTION() void OnRep_Inside();
	UFUNCTION() void OnRep_Line();

	UPROPERTY(Replicated) EKDNpcState State = EKDNpcState::Bosta;
	UPROPERTY(ReplicatedUsing = OnRep_Inside) bool bInside = false;
	UPROPERTY(Replicated) bool bSeated = false;
	UPROPERTY(Replicated) TObjectPtr<AActor> Partner;
	UPROPERTY(Replicated) TObjectPtr<AKDCrate> Held;
	UPROPERTY(ReplicatedUsing = OnRep_Line) FString Line;
	UPROPERTY(ReplicatedUsing = OnRep_Line) uint8 LineSerial = 0;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UKDLookComponent> Look;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Umbrella;

	// --- Yalnizca sunucuda
	UPROPERTY() TObjectPtr<AKDCharacter> Talker;
	UPROPERTY() TObjectPtr<AActor> ChatWith;
	UPROPERTY() TObjectPtr<AKDCrate> Package;
	UPROPERTY() TObjectPtr<class AKDStation> Station;
	TArray<int32> Offered;
	float TalkIdle = 0.f;
	mutable bool bOthersWait = false;
	FVector ReactAt = FVector::ZeroVector;
	FString ReactLine, WeatherLine;
	float WeatherIn = -1.f;
	float StepLeft = 0.f;
	float ReactIn = -1.f, ReactLeft = 0.f, ChatLeft = 0.f, RestLeft = 0.f, ThinkIn = 0.f, ThinkGap = 0.f, GiveUpLeft = 0.f, LiftLeft = 0.f;
	FName GoalPlace, GoalWhy;
	EKDAct GoalAct = EKDAct::Bekle;
	FVector Target = FVector::ZeroVector;
	float TargetYaw = 0.f;
	bool bArrived = false, bWalking = false, bVirtual = false, bSheltered = false, bGoing = false;
	FVector WalkDest = FVector::ZeroVector, Progress = FVector::ZeroVector;
	float StillFor = 0.f, BlockedFor = 0.f, GhostLeft = 0.f;
	int32 Tries = 0, Rescues = 0, Packed = 0;
	TArray<FVector> FarPath;
	double LineAt = -100.0;
	float FaceYaw = 0.f;
	bool bFace = false;
};
